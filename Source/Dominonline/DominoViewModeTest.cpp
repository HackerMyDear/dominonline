// Test-only accessors reach private members, so the whole file is excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
#include "DominoViewRig.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoGameState.h"
#include "DominoPrototypeHUDWidget.h"
#include "Domino3DPrototype.h"
#include "DominoCharacterPresentation.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominonlineAccountSubsystem.h"
#include "Engine/GameInstance.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoViewModeTest, "Dominonline.DominoViewMode",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

struct FDominoViewModeTestAccessor
{
	static void BindRig(ADominoPlayerController& Controller, ADominoViewRig& Rig)
	{
		Controller.ViewRig = &Rig;
		Rig.ApplyViewMode(Controller.GetViewMode());
	}
	static void BindHand(ADominoPlayerController& Controller, ADominoTileActor& Tile)
	{
		Controller.LocalHandVisuals.Add(&Tile);
		Controller.UpdateLocalHandPresentation();
	}
};

bool FDominoViewModeTest::RunTest(const FString& Parameters)
{
	UWorld* World = NewObject<UWorld>(GetTransientPackage());
	World->WorldType = EWorldType::GamePreview;
	FWorldContext& Context = GEngine->CreateNewWorldContext(World->WorldType);
	Context.SetCurrentWorld(World);
	World->InitializeNewWorld(UWorld::InitializationValues()
		.AllowAudioPlayback(false).CreatePhysicsScene(false).RequiresHitProxies(false)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false)
		.SetTransactional(false));

	ADominoPlayerController* Controller = World->SpawnActor<ADominoPlayerController>();
	ADominoViewRig* Rig = World->SpawnActor<ADominoViewRig>();
	ADominoGameState* GameState = World->SpawnActor<ADominoGameState>();
	ADominoPlayerState* PlayerState = World->SpawnActor<ADominoPlayerState>();
	if (!TestNotNull(TEXT("Controller"), Controller) || !TestNotNull(TEXT("View rig"), Rig) ||
		!TestNotNull(TEXT("Public game state"), GameState) || !TestNotNull(TEXT("Private player state"), PlayerState))
	{
		World->CleanupWorld(); GEngine->DestroyWorldContext(World); World->ReleasePhysicsScene();
		return false;
	}
	FDominoViewModeTestAccessor::BindRig(*Controller, *Rig);
	ADominoTileActor* HandVisual = World->SpawnActor<ADominoTileActor>();
	if (TestNotNull(TEXT("Local hand visual"), HandVisual))
	{
		FDominoViewModeTestAccessor::BindHand(*Controller, *HandVisual);
	}
	TestEqual(TEXT("Default view is Classic Table"), Controller->GetViewMode(), EDominoViewMode::ClassicTable);
	TestTrue(TEXT("Classic camera is active"), Rig->ClassicCamera->IsActive() && !Rig->ImmersiveCamera->IsActive());
	TestTrue(TEXT("Second camera has a distinct position and pitch"),
		!Rig->ClassicCamera->GetComponentLocation().Equals(Rig->ImmersiveCamera->GetComponentLocation()) &&
		!Rig->ClassicCamera->GetComponentRotation().Equals(Rig->ImmersiveCamera->GetComponentRotation()));
	TestTrue(TEXT("Board, hand, look, and four seat anchors initialize"), Rig->BoardFocusAnchor &&
		Rig->ClassicHandAnchor && Rig->ImmersiveHandAnchor && Rig->ImmersiveLookPivot &&
		Rig->LocalSeatAnchor && Rig->LeftOpponentAnchor && Rig->AcrossOpponentAnchor && Rig->RightOpponentAnchor);
	TestTrue(TEXT("Immersive camera is attached to the future constrained-look pivot"),
		Rig->ImmersiveCamera->GetAttachParent() == Rig->ImmersiveLookPivot);
	TestFalse(TEXT("View rig is local, not replicated"), Rig->GetIsReplicated());
	const FProperty* ViewProperty = FindFProperty<FProperty>(ADominoPlayerController::StaticClass(), TEXT("ViewMode"));
	TestTrue(TEXT("View mode is not a replicated property"), ViewProperty && !ViewProperty->HasAnyPropertyFlags(CPF_Net));

	GameState->PublicPlayedTiles.Add({6, 6, 6, 6, 0, INDEX_NONE});
	GameState->PlayedTileCount = 1;
	GameState->CurrentPlayerIndex = 2;
	GameState->CurrentTimerMode = EDominoPublicTimerMode::NormalMove;
	GameState->CurrentTimerDurationSeconds = 20;
	GameState->ServerTimerEndTime = 123.f;
	GameState->TeamASetScore = 42;
	PlayerState->PrivateHand.Add(FDominoTile(2, 5));
	const auto BoardBefore = GameState->PublicPlayedTiles;
	const auto HandBefore = PlayerState->PrivateHand;
	const int32 TurnBefore = GameState->CurrentPlayerIndex;
	const float TimerBefore = GameState->ServerTimerEndTime;
	const int32 ScoreBefore = GameState->TeamASetScore;

	Controller->ToggleViewMode();
	TestEqual(TEXT("Second view activates"), Controller->GetViewMode(), EDominoViewMode::ImmersiveSeated);
	TestTrue(TEXT("Only immersive camera is active"), Rig->ImmersiveCamera->IsActive() && !Rig->ClassicCamera->IsActive());
	TestTrue(TEXT("Same rig and board survive the switch"), Controller->GetViewRig() == Rig &&
		GameState->PublicPlayedTiles == BoardBefore && GameState->PlayedTileCount == 1);
	TestTrue(TEXT("Private hand survives the switch"), PlayerState->PrivateHand == HandBefore);
	if (HandVisual)
	{
		TestTrue(TEXT("Same hand actor moves to seated tabletop position"),
			Controller->GetViewRig() == Rig && FMath::IsNearlyEqual(HandVisual->GetActorLocation().X, -390.f) &&
			FMath::IsNearlyEqual(HandVisual->GetActorLocation().Z, 2.5f));
	}
	TestTrue(TEXT("Turn, timer, and score survive the switch"),
		GameState->CurrentPlayerIndex == TurnBefore && GameState->ServerTimerEndTime == TimerBefore &&
		GameState->CurrentTimerMode == EDominoPublicTimerMode::NormalMove &&
		GameState->CurrentTimerDurationSeconds == 20 && GameState->TeamASetScore == ScoreBefore);
	Controller->ToggleViewMode();
	TestTrue(TEXT("Switching back restores Classic camera"), Controller->GetViewMode() == EDominoViewMode::ClassicTable &&
		Rig->ClassicCamera->IsActive() && !Rig->ImmersiveCamera->IsActive());
	if (HandVisual)
	{
		TestTrue(TEXT("Classic hand presentation is restored without respawning"),
			FMath::IsNearlyEqual(HandVisual->GetActorLocation().X, -340.f) &&
			FMath::IsNearlyEqual(HandVisual->GetActorLocation().Z, 14.f));
	}

	World->CleanupWorld(); GEngine->DestroyWorldContext(World); World->ReleasePhysicsScene();
	return true;
}

namespace
{
	struct FDominoRenderedValidationState
	{
		TArray<FDominoPublicBoardTile> Board;
		TArray<FDominoTile> Hand;
		int32 CurrentPlayer = INDEX_NONE;
		float TimerEnd = 0.f;
		int32 TeamAScore = 0;
		int32 TeamBScore = 0;
	};

	ADominoPlayerController* GetRenderedValidationController()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		return World ? Cast<ADominoPlayerController>(UGameplayStatics::GetPlayerController(World, 0)) : nullptr;
	}

	void RequestRenderedValidationScreenshot(const TCHAR* Filename)
	{
		FString OutputName(Filename);
		if (ADominoPlayerController* Controller = GetRenderedValidationController())
		{
			if (!Controller->GetWorld()->GetMapName().Contains(TEXT("V2")))
			{
				OutputName = TEXT("V1_") + OutputName;
			}
		}
		FScreenshotRequest::RequestScreenshot(
			FPaths::Combine(FPaths::ProjectSavedDir(), OutputName), true, false);
	}

	void ValidateRenderedOpponentCharacters(
		FAutomationTestBase* Test, UWorld* World, bool bExpectedHidden, int32 ExpectedActiveSeat)
	{
		TArray<AActor*> Characters;
		UGameplayStatics::GetAllActorsOfClass(World, ADominoCharacterPresentation::StaticClass(), Characters);
		Test->TestEqual(TEXT("Rendered view has exactly three opponent characters"), Characters.Num(), 3);
		TSet<int32> AssignedSeats;
		TSet<EDominoCharacterRole> Roles;
		int32 ActiveCharacters = 0;
		for (AActor* Actor : Characters)
		{
			ADominoCharacterPresentation* Character = Cast<ADominoCharacterPresentation>(Actor);
			if (!Character) continue;
			AssignedSeats.Add(Character->GetAssignedSeatIndex());
			Roles.Add(Character->GetRole());
			Test->TestEqual(TEXT("Character visibility follows the active view"),
				Character->IsHidden(), bExpectedHidden);
			if (World->GetMapName().Contains(TEXT("V2")))
			{
			const USkeletalMeshComponent* Mesh = Character->FindComponentByClass<USkeletalMeshComponent>();
			Test->TestTrue(TEXT("V2 opponent retains the seated skeletal character asset"),
				Mesh && Mesh->GetSkeletalMeshAsset());
			if (Mesh)
			{
				const ADominoPlayerController* Controller = GetRenderedValidationController();
				// Classic table view keeps the public racks and hides the seated bodies.
				Test->TestEqual(TEXT("V2 seated body visibility follows the active view"),
					Mesh->IsVisible(), Controller && Controller->GetViewMode() == EDominoViewMode::ImmersiveSeated);
			}
			}
			if (Character->IsActiveTurn())
			{
				++ActiveCharacters;
				Test->TestEqual(TEXT("Active turn character maps to the current opponent seat"),
					Character->GetAssignedSeatIndex(), ExpectedActiveSeat);
			}
		}
		Test->TestEqual(TEXT("Rendered characters use three unique opponent seats"), AssignedSeats.Num(), 3);
		Test->TestFalse(TEXT("Rendered characters never include the local seat"), AssignedSeats.Contains(0));
		Test->TestTrue(TEXT("Rendered characters include Left"), Roles.Contains(EDominoCharacterRole::Left));
		Test->TestTrue(TEXT("Rendered characters include Across"), Roles.Contains(EDominoCharacterRole::Across));
		Test->TestTrue(TEXT("Rendered characters include Right"), Roles.Contains(EDominoCharacterRole::Right));
		Test->TestEqual(TEXT("Exactly one rendered opponent carries active-turn presentation"),
			ActiveCharacters, ExpectedActiveSeat == INDEX_NONE ? 0 : 1);
	}
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FPrepareDominoRenderedValidation,
	FAutomationTestBase*, Test,
	TSharedPtr<FDominoRenderedValidationState>, State);

bool FPrepareDominoRenderedValidation::Update()
{
	ADominoPlayerController* Controller = GetRenderedValidationController();
	if (!Controller || !Controller->GetPrototypeHUDWidget()) return false;
	ADominoGameState* GameState = Controller->GetWorld()->GetGameState<ADominoGameState>();
	ADominoPlayerState* PlayerState = Controller->GetPlayerState<ADominoPlayerState>();
	if (!GameState || !PlayerState) return false;
	const bool bIsV2Map = Controller->GetWorld()->GetMapName().Contains(TEXT("V2"));
	if (bIsV2Map)
	{
		TArray<AActor*> CafeActors;
		UGameplayStatics::GetAllActorsOfClass(Controller->GetWorld(), ADominoCafeEnvironmentV2::StaticClass(), CafeActors);
		Test->TestEqual(TEXT("V2 runtime has one café environment"), CafeActors.Num(), 1);
		if (CafeActors.Num() == 1)
		{
			const ADominoCafeEnvironmentV2* Cafe = Cast<ADominoCafeEnvironmentV2>(CafeActors[0]);
			Test->TestTrue(TEXT("Blender hero table is live in V2"), Cafe && Cafe->IsUsingBlenderHeroTable());
			Test->TestEqual(TEXT("Four live seats reuse Blender café chair asset"),
				Cafe ? Cafe->GetBlenderHeroChairCount() : 0, 4);
			Test->TestEqual(TEXT("Two Fab café table sets are live in V2"),
				Cafe ? Cafe->GetFabBackgroundTableCount() : 0, 2);
			Test->TestEqual(TEXT("Four Fab background patrons are live in V2"),
				Cafe ? Cafe->GetFabBackgroundPatronCount() : 0, 4);
		}
	}

	if (GameState->GameplayPhase == EDominoGameplayPhase::WaitingForPlayers)
	{
		Controller->StartVsComputerFromMainMenu();
	}
	if (GameState->GameplayPhase == EDominoGameplayPhase::WaitingForPlayers) return false;

	GameState->PublicPlayedTiles.Reset();
	GameState->PublicPlayedTiles.Add({6, 6, 6, 6, 0, INDEX_NONE});
	for (int32 Sequence = 1; Sequence < 18; ++Sequence)
	{
		const bool bDouble = Sequence == 4 || Sequence == 11;
		const int32 Side = Sequence % 2;
		GameState->PublicPlayedTiles.Add({6, bDouble ? 6 : 5, 6, bDouble ? 6 : 5,
			Sequence, Side});
	}
	GameState->PlayedTileCount = GameState->PublicPlayedTiles.Num();
	GameState->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
	GameState->CurrentPlayerIndex = 0;
	GameState->LeftOpenPip = 6;
	GameState->RightOpenPip = 6;
	GameState->CurrentTimerMode = EDominoPublicTimerMode::NormalMove;
	GameState->CurrentTimerDurationSeconds = 20;
	GameState->ServerTimerEndTime = GameState->GetServerWorldTimeSeconds() + 20.f;
	Controller->GetPrototypeHUDWidget()->RefreshFromReplicatedState();
	int32 SelectedIndex = 0;
	for (int32 Index = 0; Index < PlayerState->PrivateHand.Num(); ++Index)
	{
		if (PlayerState->PrivateHand[Index].Contains(6))
		{
			SelectedIndex = Index;
			break;
		}
	}
	if (!PlayerState->PrivateHand.IsEmpty())
	{
		Controller->GetPrototypeHUDWidget()->TrySelectHandIndex(SelectedIndex);
	}

	State->Board = GameState->PublicPlayedTiles;
	State->Hand = PlayerState->PrivateHand;
	State->CurrentPlayer = GameState->CurrentPlayerIndex;
	State->TimerEnd = GameState->ServerTimerEndTime;
	State->TeamAScore = GameState->TeamASetScore;
	State->TeamBScore = GameState->TeamBSetScore;
	Test->TestEqual(TEXT("Rendered runtime uses an 18-tile board"), GameState->PlayedTileCount, 18);
	Test->TestEqual(TEXT("Rendered runtime starts with one human and three bots"),
		GameState->PublicSeatBotControlled.FilterByPredicate([](bool bBot) { return bBot; }).Num(), 3);
	TArray<AActor*> Visualizers;
	UGameplayStatics::GetAllActorsOfClass(
		Controller->GetWorld(), ADominoBoardVisualizer::StaticClass(), Visualizers);
	for (AActor* Visualizer : Visualizers)
	{
		if (ADominoBoardVisualizer* Board = Cast<ADominoBoardVisualizer>(Visualizer))
		{
			Board->Tick(0.f);
		}
	}
	TArray<AActor*> TileActors;
	UGameplayStatics::GetAllActorsOfClass(Controller->GetWorld(), ADominoTileActor::StaticClass(), TileActors);
	const bool bHasImportedTile = TileActors.ContainsByPredicate([](AActor* Actor)
	{
		const ADominoTileActor* Tile = Cast<ADominoTileActor>(Actor);
		return Tile && Tile->IsUsingV2TileAsset();
	});
	if (bIsV2Map)
	{
		Test->TestTrue(TEXT("V2 gameplay uses the imported domino tile mesh"), bHasImportedTile);
	}
	Controller->Tick(0.f);
	ValidateRenderedOpponentCharacters(Test, Controller->GetWorld(), !bIsV2Map, INDEX_NONE);
	UGameplayStatics::SetGamePaused(Controller->GetWorld(), true);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(
	FCaptureDominoRenderedValidation,
	const TCHAR*, Filename);

bool FCaptureDominoRenderedValidation::Update()
{
	RequestRenderedValidationScreenshot(Filename);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(
	FSetDominoRenderedLookYaw,
	float, Yaw);

bool FSetDominoRenderedLookYaw::Update()
{
	ADominoPlayerController* Controller = GetRenderedValidationController();
	if (!Controller) return false;
	Controller->SetImmersiveLookYaw(Yaw);
	if (Controller->PlayerCameraManager) Controller->PlayerCameraManager->UpdateCamera(0.f);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND(FSetDominoEnvironmentReviewCamera);

bool FSetDominoEnvironmentReviewCamera::Update()
{
	ADominoPlayerController* Controller = GetRenderedValidationController();
	if (!Controller) return false;
	const FVector Location(60.f, -400.f, 170.f);
	const FRotator Rotation = (FVector(340.f, -170.f, 85.f) - Location).Rotation();
	ACameraActor* ReviewCamera = Controller->GetWorld()->SpawnActor<ACameraActor>(Location, Rotation);
	if (!ReviewCamera) return false;
	ReviewCamera->GetCameraComponent()->SetFieldOfView(95.f);
	Controller->SetViewTarget(ReviewCamera);
	if (Controller->PlayerCameraManager) Controller->PlayerCameraManager->UpdateCamera(0.f);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND(FRestoreDominoRenderedCamera);

bool FRestoreDominoRenderedCamera::Update()
{
	ADominoPlayerController* Controller = GetRenderedValidationController();
	if (!Controller || !Controller->GetViewRig()) return false;
	Controller->SetViewTarget(Controller->GetViewRig());
	if (Controller->PlayerCameraManager) Controller->PlayerCameraManager->UpdateCamera(0.f);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND(FSetDominoEyeCloseupCamera);

bool FSetDominoEyeCloseupCamera::Update()
{
	ADominoPlayerController* Controller = GetRenderedValidationController();
	if (!Controller) return false;
	TArray<AActor*> Characters;
	UGameplayStatics::GetAllActorsOfClass(Controller->GetWorld(), ADominoCharacterPresentation::StaticClass(), Characters);
	for (AActor* Actor : Characters)
	{
		ADominoCharacterPresentation* Presentation = Cast<ADominoCharacterPresentation>(Actor);
		if (!Presentation || Presentation->GetRole() != EDominoCharacterRole::Across) continue;
		USkeletalMeshComponent* Mesh = Presentation->FindComponentByClass<USkeletalMeshComponent>();
		if (!Mesh) return false;
		const FVector LeftEye = Mesh->GetBoneLocation(TEXT("CC_Base_L_Eye"));
		const FVector RightEye = Mesh->GetBoneLocation(TEXT("CC_Base_R_Eye"));
		const FVector EyeCenter = (LeftEye + RightEye) * 0.5f;
		const FVector Location = EyeCenter + Mesh->GetRightVector() * 42.f + FVector(0.f, 0.f, 3.f);
		ACameraActor* Camera = Controller->GetWorld()->SpawnActor<ACameraActor>(Location, (EyeCenter - Location).Rotation());
		if (!Camera) return false;
		Camera->GetCameraComponent()->SetFieldOfView(28.f);
		Controller->SetViewTarget(Camera);
		if (Controller->PlayerCameraManager) Controller->PlayerCameraManager->UpdateCamera(0.f);
		return true;
	}
	return false;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FSwitchDominoRenderedValidationView,
	FAutomationTestBase*, Test,
	TSharedPtr<FDominoRenderedValidationState>, State,
	EDominoViewMode, ExpectedMode);

bool FSwitchDominoRenderedValidationView::Update()
{
	ADominoPlayerController* Controller = GetRenderedValidationController();
	if (!Controller) return false;
	ADominoGameState* GameState = Controller->GetWorld()->GetGameState<ADominoGameState>();
	ADominoPlayerState* PlayerState = Controller->GetPlayerState<ADominoPlayerState>();
	if (!GameState || !PlayerState) return false;

	if (ExpectedMode == EDominoViewMode::ImmersiveSeated)
	{
		GameState->CurrentPlayerIndex = 1;
		Controller->GetPrototypeHUDWidget()->RefreshFromReplicatedState();
		Controller->Tick(0.f);
	}

	const TArray<FDominoPublicBoardTile> BoardBefore = GameState->PublicPlayedTiles;
	const TArray<FDominoTile> HandBefore = PlayerState->PrivateHand;
	const int32 CurrentPlayerBefore = GameState->CurrentPlayerIndex;
	const float TimerEndBefore = GameState->ServerTimerEndTime;
	const int32 TeamAScoreBefore = GameState->TeamASetScore;
	const int32 TeamBScoreBefore = GameState->TeamBSetScore;
	Controller->SetViewMode(ExpectedMode);
	if (Controller->PlayerCameraManager) Controller->PlayerCameraManager->UpdateCamera(0.f);
	Controller->Tick(0.f);
	Test->TestEqual(TEXT("Rendered view switch reaches expected camera"), Controller->GetViewMode(), ExpectedMode);
	Test->TestTrue(TEXT("Rendered view switch preserves board"), GameState->PublicPlayedTiles == BoardBefore);
	Test->TestTrue(TEXT("Rendered view switch preserves local hand"), PlayerState->PrivateHand == HandBefore);
	Test->TestEqual(TEXT("Rendered view switch preserves turn"), GameState->CurrentPlayerIndex, CurrentPlayerBefore);
	Test->TestEqual(TEXT("Rendered view switch preserves timer deadline"), GameState->ServerTimerEndTime, TimerEndBefore);
	Test->TestEqual(TEXT("Rendered view switch preserves Team A score"), GameState->TeamASetScore, TeamAScoreBefore);
	Test->TestEqual(TEXT("Rendered view switch preserves Team B score"), GameState->TeamBSetScore, TeamBScoreBefore);
	const bool bV1Classic = !Controller->GetWorld()->GetMapName().Contains(TEXT("V2")) &&
		ExpectedMode == EDominoViewMode::ClassicTable;
	ValidateRenderedOpponentCharacters(Test, Controller->GetWorld(), bV1Classic, 1);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(
	FTestDominoImmersiveLookInput,
	FAutomationTestBase*, Test);

bool FTestDominoImmersiveLookInput::Update()
{
	ADominoPlayerController* Controller = GetRenderedValidationController();
	if (!Controller) return false;
	ADominoViewRig* Rig = Controller->GetViewRig();
	if (!Rig || !Rig->ImmersiveLookPivot) return false;

	Controller->SetImmersiveLookYaw(0.f);
	Controller->AddImmersiveLookInput(40.f);
	Test->TestEqual(TEXT("Immersive Look applies properly"), Rig->ImmersiveLookPivot->GetRelativeRotation().Yaw, 40.0);

	Controller->AddImmersiveLookInput(100.f);
	Test->TestEqual(TEXT("Immersive Look clamps positive"), Rig->ImmersiveLookPivot->GetRelativeRotation().Yaw, 65.0);

	Controller->SetImmersiveLookYaw(-100.f);
	Test->TestEqual(TEXT("Immersive Look clamps negative"), Rig->ImmersiveLookPivot->GetRelativeRotation().Yaw, -65.0);

	Controller->SetImmersiveLookYaw(0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoClassicRenderedRuntimeTest,
	"Dominonline.ClassicRenderedRuntime",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDominoClassicRenderedRuntimeTest::RunTest(const FString& Parameters)
{
	const TSharedPtr<FDominoRenderedValidationState> State = MakeShared<FDominoRenderedValidationState>();
	ADD_LATENT_AUTOMATION_COMMAND(FPrepareDominoRenderedValidation(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("A_ClassicTable.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FSwitchDominoRenderedValidationView(
		this, State, EDominoViewMode::ImmersiveSeated));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FTestDominoImmersiveLookInput(this));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("B_ImmersiveForward.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FSetDominoRenderedLookYaw(-45.f));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("C_ImmersiveLeft.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FSetDominoRenderedLookYaw(45.f));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("D_ImmersiveRight.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FSetDominoEyeCloseupCamera());
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("E_EyeCloseup.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRestoreDominoRenderedCamera());
	ADD_LATENT_AUTOMATION_COMMAND(FSetDominoRenderedLookYaw(65.f));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FSetDominoEnvironmentReviewCamera());
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("BackgroundTableValidation.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRestoreDominoRenderedCamera());
	ADD_LATENT_AUTOMATION_COMMAND(FSetDominoRenderedLookYaw(0.f));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FSwitchDominoRenderedValidationView(
		this, State, EDominoViewMode::ClassicTable));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("ClassicReturnValidation.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FSwitchDominoRenderedValidationView(
		this, State, EDominoViewMode::ImmersiveSeated));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("ImmersiveReturnValidation.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	return true;
}

// Palette review uses the existing real scene fixture without changing gameplay or camera controls.
#if WITH_DEV_AUTOMATION_TESTS
namespace DominoPaletteRuntime
{
    class FSessionStore final : public IDominonlineSessionStore
    {
    public:
        bool Load(FString&) override { return false; }
        bool Save(const FString&) override { return true; }
        bool Clear() override { return true; }
    };
    class FTransport final : public IDominonlineAccountTransport
    {
        struct FPending { EDominonlineAccountRequest Kind; FDominonlineHttpCompletion Complete; };
        TArray<FPending> Pending;
    public:
        TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,
            const FString&, const FString&, const FString&, FDominonlineHttpCompletion Complete) override
        { Pending.Add({Kind, MoveTemp(Complete)}); return nullptr; }
        void Reply(EDominonlineAccountRequest Kind, const FString& Json)
        {
            const int32 Index = Pending.IndexOfByPredicate([&](const auto& P) { return P.Kind == Kind; });
            if (Index == INDEX_NONE) return;
            auto P = MoveTemp(Pending[Index]); Pending.RemoveAt(Index); P.Complete({true, 200, Json});
        }
    };
}
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FPrepareDominoPaletteMenu, FAutomationTestBase*, Test);
bool FPrepareDominoPaletteMenu::Update()
{
    auto* Controller = GetRenderedValidationController();
    if (!Controller || !Controller->GetGameInstance()) return false;
    auto* Account = Controller->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
    if (!Account) return false;
    auto Transport = MakeShared<DominoPaletteRuntime::FTransport>();
    Account->InstallTestServices(Transport, MakeShared<DominoPaletteRuntime::FSessionStore>());
    const FString User = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
    Account->Login(TEXT("palette@example.invalid"), TEXT("fixture-password"));
    Transport->Reply(EDominonlineAccountRequest::Login, FString::Printf(TEXT("{\"access_token\":\"palette.fixture.token\",\"refresh_token\":\"palette-fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *User));
    Transport->Reply(EDominonlineAccountRequest::Profile, FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"rashad_92\",\"display_name\":\"Rəşad\",\"level\":5,\"xp\":425,\"coins\":2000}]"), *User));
    Transport->Reply(EDominonlineAccountRequest::Role, TEXT("\"player\""));
    Transport->Reply(EDominonlineAccountRequest::Progression, TEXT("[{\"level\":5,\"total_xp\":425,\"level_start_xp\":400,\"next_level\":6,\"next_level_xp\":500}]"));
    Test->TestTrue(TEXT("Real menu uses isolated in-memory account data"), Account->IsReady());
    return true;
}
DEFINE_LATENT_AUTOMATION_COMMAND(FSetDominoPaletteOpponentTurn);
bool FSetDominoPaletteOpponentTurn::Update()
{
	ADominoPlayerController* Controller = GetRenderedValidationController();
	if (!Controller || !Controller->GetPrototypeHUDWidget()) return false;
	auto* State = Controller->GetWorld()->GetGameState<ADominoGameState>();
	if (!State) return false;
	State->CurrentPlayerIndex = 1;
	Controller->GetPrototypeHUDWidget()->RefreshFromReplicatedState();
	Controller->Tick(0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoPaletteRuntimeVisualTest, "Dominonline.Palette.Visual.Runtime",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoPaletteRuntimeVisualTest::RunTest(const FString&)
{
	const auto State = MakeShared<FDominoRenderedValidationState>();
	ADD_LATENT_AUTOMATION_COMMAND(FPrepareDominoPaletteMenu(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(2.f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("PaletteValidation/Screens/MainMenuScene.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FPrepareDominoRenderedValidation(this, State));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(2.f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("PaletteValidation/Screens/GameplayHUD.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FSetDominoPaletteOpponentTurn());
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("PaletteValidation/Screens/GameplayHUD-Opponent.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FSetDominoEnvironmentReviewCamera());
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(2.f));
	ADD_LATENT_AUTOMATION_COMMAND(FCaptureDominoRenderedValidation(TEXT("PaletteValidation/Screens/Environment.png")));
	ADD_LATENT_AUTOMATION_COMMAND(FEngineWaitLatentCommand(1.f));
	ADD_LATENT_AUTOMATION_COMMAND(FRestoreDominoRenderedCamera());
	return true;
}
#endif
#endif
