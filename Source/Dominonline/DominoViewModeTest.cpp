#include "DominoViewRig.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoGameState.h"
#include "Domino3DPrototype.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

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
			FMath::IsNearlyEqual(HandVisual->GetActorLocation().X, -250.f) &&
			FMath::IsNearlyEqual(HandVisual->GetActorLocation().Z, 350.f));
	}

	World->CleanupWorld(); GEngine->DestroyWorldContext(World); World->ReleasePhysicsScene();
	return true;
}
