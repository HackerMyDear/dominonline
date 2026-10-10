// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPlayerController.h"
#include "DominoTablePresentation.h"
#include "DominoPresentationTiming.h"

#include "DominoGameMode.h"
#include "DominoPrototypeHUDWidget.h"
#include "Blueprint/UserWidget.h"
#include "Domino3DPrototype.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "InputCoreTypes.h"
#include "DominoPlayerState.h"
#include "DominoGameState.h"
#include "DominoCharacterPresentation.h"
#include "DominoCafeEnvironment.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoMainMenuWidget.h"
#include "DominoShufflePresentation.h"
#include "Kismet/GameplayStatics.h"

static EDominoCharacterRole GetRelativeCharacterRole(int32 LocalSeat, int32 OpponentSeat, bool bV2 = false)
{
	if (LocalSeat < 0 || LocalSeat > 3 || OpponentSeat < 0 || OpponentSeat > 3 || LocalSeat == OpponentSeat)
	{
		return EDominoCharacterRole::Invalid;
	}
	if (OpponentSeat == (LocalSeat + 1) % 4) return bV2 ? EDominoCharacterRole::Left : EDominoCharacterRole::Right;
	if (OpponentSeat == (LocalSeat + 2) % 4) return EDominoCharacterRole::Across;
	if (OpponentSeat == (LocalSeat + 3) % 4) return bV2 ? EDominoCharacterRole::Right : EDominoCharacterRole::Left;
	return EDominoCharacterRole::Invalid;
}

namespace DominoPresentation
{
	constexpr float LookKeyStepDegrees = 12.f;
}

ADominoPlayerController::ADominoPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
	PrototypeHUDWidgetClass = UDominoPrototypeHUDWidget::StaticClass();
}

void ADominoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::V, IE_Pressed, this, &ADominoPlayerController::ToggleViewMode);
		InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ADominoPlayerController::ResetImmersiveLook);
		InputComponent->BindKey(EKeys::MiddleMouseButton, IE_Pressed, this, &ADominoPlayerController::ResetImmersiveLook);
		InputComponent->BindKey(EKeys::A, IE_Pressed, this, &ADominoPlayerController::LookLeft);
		InputComponent->BindKey(EKeys::A, IE_Repeat, this, &ADominoPlayerController::LookLeft);
		InputComponent->BindKey(EKeys::Left, IE_Pressed, this, &ADominoPlayerController::LookLeft);
		InputComponent->BindKey(EKeys::Left, IE_Repeat, this, &ADominoPlayerController::LookLeft);
		InputComponent->BindKey(EKeys::D, IE_Pressed, this, &ADominoPlayerController::LookRight);
		InputComponent->BindKey(EKeys::D, IE_Repeat, this, &ADominoPlayerController::LookRight);
		InputComponent->BindKey(EKeys::Right, IE_Pressed, this, &ADominoPlayerController::LookRight);
		InputComponent->BindKey(EKeys::Right, IE_Repeat, this, &ADominoPlayerController::LookRight);
	}
}

void ADominoPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	ViewRig = GetWorld()->SpawnActor<ADominoViewRig>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (ViewRig)
	{
		ViewRig->ApplyViewMode(ViewMode);
		SetViewTarget(ViewRig);
	}

	BoardVisualizer = GetWorld()->SpawnActor<ADominoBoardVisualizer>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (BoardVisualizer) BoardVisualizer->AddTickPrerequisiteActor(this);

	if (GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
		TArray<AActor*> ExistingV2Environments;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), ADominoCafeEnvironmentV2::StaticClass(), ExistingV2Environments);
		CafeEnvironmentV2 = ExistingV2Environments.Num() > 0
			? Cast<ADominoCafeEnvironmentV2>(ExistingV2Environments[0])
			: GetWorld()->SpawnActor<ADominoCafeEnvironmentV2>(FVector::ZeroVector, FRotator::ZeroRotator);
		// The saved environment is the V2 presentation coordinate space. Chair
		// adjustments stay independent of character seat anchors within this space.
		if (CafeEnvironmentV2)
		{
			if (ViewRig) ViewRig->SetActorTransform(CafeEnvironmentV2->GetActorTransform());
			if (BoardVisualizer) BoardVisualizer->SetActorTransform(CafeEnvironmentV2->GetActorTransform());
		}
	}
	else
	{
		CafeEnvironment = GetWorld()->SpawnActor<ADominoCafeEnvironment>(FVector::ZeroVector, FRotator::ZeroRotator);
	}

	// V2 uses the same placed lights in editor and runtime, not this V1 wash.
	if (!CafeEnvironmentV2)
	if (APointLight* PrototypeLight = GetWorld()->SpawnActor<APointLight>(
		FVector(0.0f, 0.0f, 650.0f), FRotator::ZeroRotator))
	{
		if (UPointLightComponent* LightComponent =
			Cast<UPointLightComponent>(PrototypeLight->GetLightComponent()))
		{
			LightComponent->SetIntensity(60000.0f);
			LightComponent->SetAttenuationRadius(1800.0f);
			LightComponent->SetCastShadows(false);
			LightComponent->SetUseTemperature(true);
			LightComponent->SetTemperature(3400.f);
		}
	}

	if (PrototypeHUDWidgetClass)
	{
		PrototypeHUDWidget = CreateWidget<UDominoPrototypeHUDWidget>(
			this,
			PrototypeHUDWidgetClass);
		if (PrototypeHUDWidget)
		{
			PrototypeHUDWidget->InitializeForPlayer(this);
			PrototypeHUDWidget->AddToViewport();
			UE_LOG(LogTemp, Display, TEXT("Domino prototype HUD created for local player"));
			bShowMouseCursor = true;
			FInputModeGameAndUI InputMode;
			InputMode.SetHideCursorDuringCapture(false);
			SetInputMode(InputMode);
		}
	}

	MainMenuWidget = CreateWidget<UDominoMainMenuWidget>(this, UDominoMainMenuWidget::StaticClass());
	if (MainMenuWidget)
	{
		MainMenuWidget->InitializeForPlayer(this);
		MainMenuWidget->AddToViewport(100);
		if (PrototypeHUDWidget)
		{
			PrototypeHUDWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
		bInMainMenu = true;
		if (ViewRig) ViewRig->SetFrontEndComposition(true);
		if (CafeEnvironmentV2) CafeEnvironmentV2->SetFrontEndPresentation(true);
		bShowMouseCursor = true;
		FInputModeUIOnly MenuInputMode;
		SetInputMode(MenuInputMode);
	}
}

void ADominoPlayerController::SetViewMode(EDominoViewMode NewMode)
{
	if (NewMode != EDominoViewMode::ClassicTable && NewMode != EDominoViewMode::ImmersiveSeated)
	{
		return;
	}
	ViewMode = NewMode;
	if (ViewRig)
	{
		ViewRig->ApplyViewMode(NewMode);
	}
	UpdateLocalHandPresentation();
}

void ADominoPlayerController::ToggleViewMode()
{
	SetViewMode(ViewMode == EDominoViewMode::ClassicTable
		? EDominoViewMode::ImmersiveSeated : EDominoViewMode::ClassicTable);
}

void ADominoPlayerController::AddImmersiveLookInput(float YawDelta)
{
	if (ViewMode != EDominoViewMode::ImmersiveSeated) return;
	bIsRecenteringLook = false;
	SetImmersiveLookYaw(CurrentImmersiveYaw + YawDelta);
}

void ADominoPlayerController::LookLeft()
{
	AddImmersiveLookInput(-DominoPresentation::LookKeyStepDegrees);
}

void ADominoPlayerController::LookRight()
{
	AddImmersiveLookInput(DominoPresentation::LookKeyStepDegrees);
}

void ADominoPlayerController::ResetImmersiveLook()
{
	if (ViewMode != EDominoViewMode::ImmersiveSeated) return;
	bIsRecenteringLook = true;
}

void ADominoPlayerController::SetImmersiveLookYaw(float Yaw)
{
	const float LookLimit = CafeEnvironmentV2 ? 30.f : 65.f;
	CurrentImmersiveYaw = FMath::Clamp(Yaw, -LookLimit, LookLimit);
	if (ViewRig && ViewRig->ImmersiveLookPivot)
	{
		FRotator Rot = ViewRig->ImmersiveLookPivot->GetRelativeRotation();
		Rot.Yaw = CurrentImmersiveYaw;
		ViewRig->ImmersiveLookPivot->SetRelativeRotation(Rot);
	}
}

void ADominoPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsLocalController())
	{
		if (ViewMode == EDominoViewMode::ImmersiveSeated)
		{
			float LookYawInput = 0.f;
			if (IsInputKeyDown(EKeys::RightMouseButton))
			{
				float MouseX = 0.f, MouseY = 0.f;
				GetInputMouseDelta(MouseX, MouseY);
				LookYawInput += MouseX * 0.5f;
			}
			if (LookYawInput != 0.f)
			{
				AddImmersiveLookInput(LookYawInput);
			}
			else if (bIsRecenteringLook)
			{
				float NewYaw = FMath::FInterpTo(CurrentImmersiveYaw, 0.f, DeltaTime, 6.f);
				if (FMath::IsNearlyZero(NewYaw, 0.1f))
				{
					NewYaw = 0.f;
					bIsRecenteringLook = false;
				}
				SetImmersiveLookYaw(NewYaw);
			}
		}

		if (ShufflePresentation)
		{
			if (const auto* GS = GetWorld()->GetGameState<ADominoGameState>()) ShufflePresentation->Observe(*GS);
			if (bPendingVsComputerAfterShuffle && !ShufflePresentation->IsPresenting())
			{ bPendingVsComputerAfterShuffle = false; RequestStartVsComputerFromHUD(3); }
			if (BoardVisualizer)
			{
				const bool bResult = ShufflePresentation->GetStage() == EDominoShuffleStage::ResultHold;
				BoardVisualizer->SetPresentationHistory(bResult ? &ShufflePresentation->GetResult().FinalBoard : nullptr,
					ShufflePresentation->GetStage() == EDominoShuffleStage::Mixing || ShufflePresentation->GetStage() == EDominoShuffleStage::AwaitingDeal);
			}
			if (LocalShuffleBody) LocalShuffleBody->SetPresentationHidden(ShufflePresentation->GetStage() != EDominoShuffleStage::Mixing
				|| !GetPlayerState<ADominoPlayerState>() || ShufflePresentation->GetShuffleSeat() != GetPlayerState<ADominoPlayerState>()->SeatIndex);
		}
		RefreshLocalHandVisuals();
		UpdateCharacterPresentation();
	}
}

void ADominoPlayerController::RefreshLocalHandVisuals()
{
	ADominoPlayerState* PS = GetPlayerState<ADominoPlayerState>();
	if (!PS) return;

	if (PS->PrivateHand.Num() != LastRenderedHandCount)
	{
		LastRenderedHandCount = PS->PrivateHand.Num();
		for (AActor* A : LocalHandVisuals) { if (A) A->Destroy(); }
		LocalHandVisuals.Empty();

		for (int32 i = 0; i < PS->PrivateHand.Num(); ++i)
		{
			ADominoTileActor* NewTile = GetWorld()->SpawnActor<ADominoTileActor>();
			NewTile->SetPips(PS->PrivateHand[i].Left, PS->PrivateHand[i].Right);
			NewTile->SetAsHandTile();
			NewTile->HandIndex = i;
			LocalHandVisuals.Add(NewTile);
		}
		UpdateLocalHandPresentation();
	}

	int32 SelectedIndex = INDEX_NONE;
	if (PrototypeHUDWidget)
	{
		SelectedIndex = PrototypeHUDWidget->GetSelectedHandIndex();
	}

	for (int32 i = 0; i < LocalHandVisuals.Num(); ++i)
	{
		if (LocalHandVisuals[i])
		{
			LocalHandVisuals[i]->SetSelected(i == SelectedIndex);
		}
	}
	// Reapply the active view's absolute anchor transforms after any selection
	// transition so the raised hand tile cannot accumulate positional drift.
	UpdateLocalHandPresentation();
}

void ADominoPlayerController::UpdateLocalHandPresentation()
{
	if (!ViewRig)
	{
		return;
	}

	for (int32 Index = 0; Index < LocalHandVisuals.Num(); ++Index)
	{
		ADominoTileActor* Tile = LocalHandVisuals[Index];
		if (!IsValid(Tile)) continue;
		Tile->SetActorTransform(ViewRig->GetHandTileTransform(
			ViewMode,
			Index,
			LocalHandVisuals.Num(),
			Tile->bIsSelected));
		Tile->SetActorHiddenInGame(IsGameplayPresentationBusy());
	}
}

void ADominoPlayerController::UpdateCharacterPresentation()
{
	if (!ViewRig) return;

	ADominoPlayerState* PS = GetPlayerState<ADominoPlayerState>();
	ADominoGameState* GS = GetWorld() ? GetWorld()->GetGameState<ADominoGameState>() : nullptr;

	if (!PS || !PS->HasValidSeat() || !GS)
	{
		// Clean up if no longer seated or missing state
		for (auto& KVP : OpponentCharacters)
		{
			if (KVP.Value) KVP.Value->Destroy();
		}
		OpponentCharacters.Empty();
		return;
	}

	const int32 LocalSeat = PS->SeatIndex;
	const bool bV2Presentation = GetWorld()->GetMapName().Contains(TEXT("V2"));
	const bool bHiddenMode = !bV2Presentation && ViewMode == EDominoViewMode::ClassicTable;

	// Rotate the entire ViewRig so that the local presentation is physically
	// aligned with the correct side of the world-space domino board.
	const FQuat SeatRotation = FRotator(0.f, LocalSeat * (bV2Presentation ? 90.f : -90.f), 0.f).Quaternion();
	ViewRig->SetActorRotation(CafeEnvironmentV2
		? CafeEnvironmentV2->GetActorQuat() * SeatRotation : SeatRotation);
	if (bV2Presentation)
	{
		const bool bSideSeat = LocalSeat % 2 != 0;
		const float Primary = bSideSeat ? DominoTablePresentation::SeatY : DominoTablePresentation::SeatX;
		const float Secondary = bSideSeat ? DominoTablePresentation::SeatX : DominoTablePresentation::SeatY;
		ViewRig->LocalSeatAnchor->SetRelativeLocation(FVector(-Primary, 0.f, 45.f));
		ViewRig->AcrossOpponentAnchor->SetRelativeLocation(FVector(Primary, 0.f, 45.f));
		ViewRig->LeftOpponentAnchor->SetRelativeLocation(FVector(0.f, -Secondary, 45.f));
		ViewRig->RightOpponentAnchor->SetRelativeLocation(FVector(0.f, Secondary, 45.f));
	}


	for (int32 i = 0; i < 4; ++i)
	{
		if (i == LocalSeat) continue;

		EDominoCharacterRole VisualRole = GetRelativeCharacterRole(LocalSeat, i, bV2Presentation);
		if (VisualRole == EDominoCharacterRole::Invalid) continue;

		ADominoCharacterPresentation* CharAct = OpponentCharacters.FindRef(i);
		if (!CharAct)
		{
			CharAct = GetWorld()->SpawnActor<ADominoCharacterPresentation>();
			OpponentCharacters.Add(i, CharAct);
		}

		if (CharAct)
		{
			CharAct->SetPresentationRole(VisualRole, i);

			const bool bIsBot = GS->PublicSeatBotControlled.IsValidIndex(i) && GS->PublicSeatBotControlled[i];
			const bool bActiveTurn = (GS->CurrentPlayerIndex == i);
			CharAct->UpdateState(bIsBot, bActiveTurn);
			if (GS->PublicSeatHandCounts.IsValidIndex(i)) CharAct->SetPublicHandCount(GS->PublicSeatHandCounts[i]);

			CharAct->SetPresentationHidden(bHiddenMode || (bV2Presentation && bInMainMenu));
			if (bV2Presentation) CharAct->SetTableViewPresentation(ViewMode == EDominoViewMode::ClassicTable
				&& !(ShufflePresentation && ShufflePresentation->GetStage() == EDominoShuffleStage::Mixing && ShufflePresentation->GetShuffleSeat() == i));
			if (IsGameplayPresentationBusy()) CharAct->SetPublicHandCount(0);

			// Map to correct anchor
			USceneComponent* Anchor = nullptr;
			switch (VisualRole)
			{
			case EDominoCharacterRole::Left: Anchor = ViewRig->LeftOpponentAnchor; break;
			case EDominoCharacterRole::Across: Anchor = ViewRig->AcrossOpponentAnchor; break;
			case EDominoCharacterRole::Right: Anchor = ViewRig->RightOpponentAnchor; break;
			default: break;
			}

			if (Anchor)
			{
				CharAct->SetActorTransform(Anchor->GetComponentTransform());
				// Face the board center (0,0,0 relative to presentation root, which is BoardFocusAnchor)
				if (ViewRig->BoardFocusAnchor)
				{
					FVector Dir = ViewRig->BoardFocusAnchor->GetComponentLocation() - CharAct->GetActorLocation();
					Dir.Z = 0;
					CharAct->SetActorRotation(Dir.Rotation());
				}
			}
		}
	}

	DispatchCharacterPresentationEvents(*GS);
}

void ADominoPlayerController::DispatchCharacterPresentationEvents(const ADominoGameState& GameState)
{
	if (IsGameplayPresentationBusy()) { bHasCharacterEventSnapshot = false; return; }
	const int32 CurrentSeat = GameState.CurrentPlayerIndex;
	const int32 PlayedCount = GameState.PlayedTileCount;
	if (bHasCharacterEventSnapshot)
	{
		if (PlayedCount > LastCharacterPlayedTileCount)
		{
			if (ADominoCharacterPresentation* Presentation = OpponentCharacters.FindRef(LastCharacterActiveSeat))
			{
				FTransform Placement;
				int32 LeftPip, RightPip, Sequence;
				// Animate only one observed confirmed move, not a replication catch-up
				// batch where the identity of the last player is ambiguous.
				if (PlayedCount == LastCharacterPlayedTileCount + 1 && BoardVisualizer &&
					BoardVisualizer->GetLatestTilePresentation(GameState.PublicPlayedTiles, Placement, LeftPip, RightPip, Sequence) &&
					Presentation->TriggerConfirmedTilePlay(LeftPip, RightPip, Placement))
				{
					BoardVisualizer->DeferTileReveal(Sequence, DominoPresentationTiming::TileLanding);
				}
				else Presentation->TriggerPlayReaction();
			}
		}
		else if (PlayedCount == LastCharacterPlayedTileCount && CurrentSeat != LastCharacterActiveSeat && LastCharacterActiveSeat != INDEX_NONE)
		{
			if (ADominoCharacterPresentation* Presentation = OpponentCharacters.FindRef(LastCharacterActiveSeat))
			{
				Presentation->TriggerPassReaction();
			}
		}
		if (CurrentSeat != LastCharacterActiveSeat)
		{
			if (ADominoCharacterPresentation* Presentation = OpponentCharacters.FindRef(CurrentSeat))
			{
				Presentation->TriggerTurnAwareness();
			}
		}
	}
	else if (ADominoCharacterPresentation* Presentation = OpponentCharacters.FindRef(CurrentSeat))
	{
		Presentation->TriggerTurnAwareness();
	}

	// A hand can score and immediately redeal without retaining WinningTeamIndex.
	// Observe only the replicated score delta; never inspect server/private hands.
	int32 ResultTeam = GameState.WinningTeamIndex;
	bool bScoredHand = false;
	if (CafeEnvironmentV2 && bHasCharacterEventSnapshot && PlayedCount < LastCharacterPlayedTileCount)
	{
		const bool bAScored = GameState.TeamASetScore > LastCharacterTeamAScore;
		const bool bBScored = GameState.TeamBSetScore > LastCharacterTeamBScore;
		if (bAScored != bBScored)
		{
			ResultTeam = bAScored ? 0 : 1;
			bScoredHand = true;
		}
	}
	if (ResultTeam != INDEX_NONE && (bScoredHand || !bCharacterResultHandled))
	{
		for (const TPair<int32, TObjectPtr<ADominoCharacterPresentation>>& Pair : OpponentCharacters)
		{
			const int32 Team = GameState.PublicSeatTeamIndices.IsValidIndex(Pair.Key)
				? GameState.PublicSeatTeamIndices[Pair.Key] : Pair.Key % 2;
			if (Pair.Value) Pair.Value->TriggerResultReaction(Team == ResultTeam);
		}
		bCharacterResultHandled = true;
	}
	if (GameState.WinningTeamIndex == INDEX_NONE) bCharacterResultHandled = false;

	bHasCharacterEventSnapshot = true;
	LastCharacterActiveSeat = CurrentSeat;
	LastCharacterPlayedTileCount = PlayedCount;
	LastCharacterTeamAScore = GameState.TeamASetScore;
	LastCharacterTeamBScore = GameState.TeamBSetScore;
}

void ADominoPlayerController::ServerRequestPlayTile_Implementation(
	int32 HandTileIndex,
	int32 BoardSide)
{
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		SendGameFlowFeedback(
			DominoMode->TryPlayTileForController(this, HandTileIndex, BoardSide),
			TEXT("Move accepted"));
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Game server is unavailable"), false);
}

void ADominoPlayerController::ServerRequestPass_Implementation()
{
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		SendGameFlowFeedback(
			DominoMode->TryPassForController(this),
			TEXT("Pass accepted"),
			true);
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Game server is unavailable"), false);
}

void ADominoPlayerController::ServerSubmitExtensionVote_Implementation(int32 Vote)
{
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		SendGameFlowFeedback(
			DominoMode->SubmitExtensionVoteForController(
				this,
				static_cast<EDominoExtensionVote>(Vote)),
			TEXT("Vote submitted"));
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Game server is unavailable"), false);
}

void ADominoPlayerController::ServerRequestStartMatch_Implementation(
	int32 InitialMatchTarget)
{
	if (!IsLocalController())
	{
		ClientReceiveDominoActionFeedback(TEXT("Only the host can start the match"), false);
		return;
	}

	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		SendGameFlowFeedback(
			DominoMode->TryStartMatchFromLobby(
				InitialMatchTarget,
				FRandomStream(FMath::Rand())),
			TEXT("Match started"));
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Game server is unavailable"), false);
}

void ADominoPlayerController::ServerRequestStartVsComputer_Implementation(
	int32 InitialMatchTarget)
{
	if (ADominoGameMode* DominoMode = GetWorld()
		? GetWorld()->GetAuthGameMode<ADominoGameMode>()
		: nullptr)
	{
		SendGameFlowFeedback(
			DominoMode->TryStartVsComputerFromLobby(
				this,
				InitialMatchTarget,
				FRandomStream(FMath::Rand())),
			TEXT("Starting match against computers"));
		return;
	}
	ClientReceiveDominoActionFeedback(TEXT("Game server is unavailable"), false);
}

void ADominoPlayerController::ClientReceiveDominoActionFeedback_Implementation(
	const FString& Message,
	bool bSuccess)
{
	LatestActionFeedback = Message;
	bLatestActionSuccessful = bSuccess;
	++ActionFeedbackRevision;
	if (PrototypeHUDWidget)
	{
		PrototypeHUDWidget->SetFeedbackText(Message, bSuccess);
	}
}

void ADominoPlayerController::RequestPlayTileFromHUD(
	int32 HandTileIndex,
	int32 BoardSide)
{
	LastHUDHandTileIndex = HandTileIndex;
	LastHUDBoardSide = BoardSide;
	++HUDRequestRevision;
	ServerRequestPlayTile(HandTileIndex, BoardSide);
}

void ADominoPlayerController::RequestPassFromHUD()
{
	LastHUDHandTileIndex = INDEX_NONE;
	LastHUDBoardSide = INDEX_NONE;
	++HUDRequestRevision;
	ServerRequestPass();
}

void ADominoPlayerController::RequestContinueHandFromHUD(int32 ResultSerial)
{
	ServerContinueHand(ResultSerial);
}

void ADominoPlayerController::ServerContinueHand_Implementation(int32 ResultSerial)
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ADominoGameMode>())
		SendGameFlowFeedback(Mode->TryContinueHandForController(this, ResultSerial), TEXT("Hand review confirmed"));
}

void ADominoPlayerController::RequestExtensionVoteFromHUD(int32 Vote)
{
	LastHUDVote = Vote;
	++HUDRequestRevision;
	ServerSubmitExtensionVote(Vote);
}

void ADominoPlayerController::RequestStartMatchFromHUD(int32 InitialMatchTarget)
{
	++HUDRequestRevision;
	ServerRequestStartMatch(InitialMatchTarget);
}

void ADominoPlayerController::RequestStartVsComputerFromHUD(int32 InitialMatchTarget)
{
	++HUDRequestRevision;
	ServerRequestStartVsComputer(InitialMatchTarget);
}

void ADominoPlayerController::StartVsComputerFromMainMenu()
{
	if (!bInMainMenu)
	{
		return;
	}

	bInMainMenu = false;
	if (ViewRig) ViewRig->SetFrontEndComposition(false);
	if (CafeEnvironmentV2) CafeEnvironmentV2->SetFrontEndPresentation(false);
	if (MainMenuWidget)
	{
		MainMenuWidget->RemoveFromParent();
		MainMenuWidget = nullptr;
	}
	if (PrototypeHUDWidget)
	{
		PrototypeHUDWidget->SetVisibility(ESlateVisibility::Visible);
	}
	bShowMouseCursor = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
	if (CafeEnvironmentV2)
	{
		ShufflePresentation = GetWorld()->SpawnActor<ADominoShufflePresentation>();
		ShufflePresentation->SetOwner(this);
		AddTickPrerequisiteActor(ShufflePresentation);
		ShufflePresentation->SetActorTransform(CafeEnvironmentV2->GetActorTransform());
		if (BoardVisualizer) BoardVisualizer->AddTickPrerequisiteActor(this);
		const auto* PS = GetPlayerState<ADominoPlayerState>();
		bPendingVsComputerAfterShuffle = true;
		ShufflePresentation->StartInitial(PS ? (PS->SeatIndex + 2) % 4 : 2);
	}
	else RequestStartVsComputerFromHUD(3);
}

bool ADominoPlayerController::IsGameplayPresentationBusy() const
{ return ShufflePresentation && ShufflePresentation->IsPresenting(); }

ADominoCharacterPresentation* ADominoPlayerController::GetCharacterForShuffle(int32 Seat)
{
	if (ADominoCharacterPresentation* Existing = OpponentCharacters.FindRef(Seat)) return Existing;
	const auto* PS = GetPlayerState<ADominoPlayerState>();
	if (!ViewRig || !PS || Seat != PS->SeatIndex) return nullptr;
	if (!LocalShuffleBody)
	{
		LocalShuffleBody = GetWorld()->SpawnActor<ADominoCharacterPresentation>();
		LocalShuffleBody->SetPresentationRole(EDominoCharacterRole::Left, Seat);
		LocalShuffleBody->SetOwnerShuffleArmsOnly();
		// The local camera sees the owner's arms, without a second head blocking
		// the mixing pool. Opponent meshes retain all of their head bones.
		if (auto* Mesh = LocalShuffleBody->FindComponentByClass<USkeletalMeshComponent>())
		{
			Mesh->HideBoneByName(TEXT("CC_Base_Head"), EPhysBodyOp::PBO_None);
			// The raised board camera can start with the resting arms below frame.
			// They must advance into view even before their first rendered frame.
			Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
	}
	LocalShuffleBody->SetActorTransform(ViewRig->LocalSeatAnchor->GetComponentTransform());
	LocalShuffleBody->SetActorRotation(ViewRig->GetActorRotation());
	LocalShuffleBody->SetPresentationHidden(false);
	LocalShuffleBody->SetTableViewPresentation(false);
	LocalShuffleBody->SetPublicHandCount(0);
	return LocalShuffleBody;
}

UDominoPrototypeHUDWidget* ADominoPlayerController::GetPrototypeHUDWidget() const
{
	return PrototypeHUDWidget;
}

void ADominoPlayerController::ReturnToMainMenu()
{
	// Reload the standalone shell so every match actor and widget is owned by a
	// fresh world. Never use this local route to travel an authoritative server.
	if (IsLocalController() && GetNetMode() == NM_Standalone)
	{
		UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
	}
}

const FString& ADominoPlayerController::GetLatestActionFeedback() const
{
	return LatestActionFeedback;
}

int32 ADominoPlayerController::GetActionFeedbackRevision() const
{
	return ActionFeedbackRevision;
}

bool ADominoPlayerController::WasLatestActionSuccessful() const
{
	return bLatestActionSuccessful;
}

int32 ADominoPlayerController::GetHUDRequestRevision() const
{
	return HUDRequestRevision;
}

int32 ADominoPlayerController::GetLastHUDHandTileIndex() const
{
	return LastHUDHandTileIndex;
}

int32 ADominoPlayerController::GetLastHUDBoardSide() const
{
	return LastHUDBoardSide;
}

int32 ADominoPlayerController::GetLastHUDVote() const
{
	return LastHUDVote;
}

void ADominoPlayerController::SendGameFlowFeedback(
	const FDominoGameFlowResult& Result,
	const FString& SuccessMessage,
	bool bPassRequest)
{
	if (Result.IsSuccess())
	{
		ClientReceiveDominoActionFeedback(SuccessMessage, true);
		return;
	}

	FString Message = TEXT("Action rejected");
	switch (Result.Failure)
	{
	case EDominoGameFlowFailure::NotCurrentPlayer:
		Message = TEXT("Not your turn");
		break;
	case EDominoGameFlowFailure::InvalidTileIndex:
		Message = TEXT("Select a valid tile");
		break;
	case EDominoGameFlowFailure::MandatoryStartingDoubleRequired:
		Message = TEXT("Required starting double must be played");
		break;
	case EDominoGameFlowFailure::ImmediateLockMoveForbidden:
	case EDominoGameFlowFailure::InvalidBoardSide:
		Message = TEXT("Illegal move");
		break;
	case EDominoGameFlowFailure::TurnActionFailed:
		Message = bPassRequest || Result.TurnFailure == EDominoTurnActionFailure::LegalMoveAvailable
			? TEXT("Cannot pass")
			: TEXT("Illegal move");
		break;
	case EDominoGameFlowFailure::LobbyNotFull:
		Message = TEXT("Four seated players are required");
		break;
	case EDominoGameFlowFailure::InvalidVsComputerLobby:
		Message = TEXT("VS COMPUTER requires exactly one human in the lobby");
		break;
	case EDominoGameFlowFailure::MatchAlreadyStarted:
		Message = TEXT("Match already started");
		break;
	case EDominoGameFlowFailure::ExtensionVoteOperationFailed:
		Message = TEXT("Vote unavailable or already submitted");
		break;
	case EDominoGameFlowFailure::InvalidPhase:
		Message = TEXT("Action unavailable in the current phase");
		break;
	case EDominoGameFlowFailure::InvalidPlayerIndex:
		Message = TEXT("No gameplay seat assigned");
		break;
	default:
		break;
	}
	ClientReceiveDominoActionFeedback(Message, false);
}
