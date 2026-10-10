// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPrototypeHUDWidget.h"

#include "DominoBoard.h"
#include "DominoExtensionVoteRules.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoPresentationStyle.h"
#include "DominoTileFaceWidget.h"
#include "DominoHandEndWidget.h"
#include "DominoPresentationAudio.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

namespace DominoPrototypeHUDPrivate
{
	FString GameplayPhaseText(EDominoGameplayPhase Phase)
	{
		switch (Phase)
		{
		case EDominoGameplayPhase::WaitingForPlayers:    return TEXT("Waiting For Players");
		case EDominoGameplayPhase::PreparingSet:         return TEXT("Preparing Set");
		case EDominoGameplayPhase::Dealing:              return TEXT("Dealing");
		case EDominoGameplayPhase::WaitingForOpeningMove:return TEXT("Opening Move");
		case EDominoGameplayPhase::TurnInProgress:       return TEXT("Turn In Progress");
		case EDominoGameplayPhase::ResolvingHand:        return TEXT("Resolving Hand");
		case EDominoGameplayPhase::SetComplete:          return TEXT("Set Complete");
		case EDominoGameplayPhase::ExtensionVote:        return TEXT("Extension Vote");
		case EDominoGameplayPhase::MatchComplete:        return TEXT("Match Complete");
		default:                                         return TEXT("Unknown");
		}
	}

	/** Short label used for timer mode. */
	FString TimerModeLabel(EDominoPublicTimerMode Mode)
	{
		switch (Mode)
		{
		case EDominoPublicTimerMode::NormalMove: return TEXT("Turn");
		case EDominoPublicTimerMode::Pass:       return TEXT("Pass");
		default:                                 return TEXT("None");
		}
	}

	FString PipText(int32 Pip)
	{
		return Pip == INDEX_NONE ? TEXT("-") : FString::FromInt(Pip);
	}

	/**
	 * Derive whether the given tile can be placed on a board side using only
	 * the public pips visible in GameState (LeftOpenPip / RightOpenPip).
	 * The server still performs authoritative validation before accepting the move.
	 */
	bool CanPlaceOnSide(const FDominoTile& Tile, int32 OpenPip, bool bBoardEmpty)
	{
		if (!Tile.IsValid())
		{
			return false;
		}
		if (bBoardEmpty)
		{
			// Any valid tile may open the board.
			return true;
		}
		if (OpenPip == INDEX_NONE)
		{
			return false;
		}
		return Tile.Contains(OpenPip);
	}
}

// ---------------------------------------------------------------------------
// UDominoPrototypeTileButton
// ---------------------------------------------------------------------------

void UDominoPrototypeTileButton::Configure(
	UDominoPrototypeHUDWidget* InOwnerWidget,
	int32 InHandIndex,
	const FText& Label,
	bool bSelected)
{
	OwnerWidget = InOwnerWidget;
	HandIndex = InHandIndex;
	OnClicked.Clear();
	OnClicked.AddDynamic(this, &UDominoPrototypeTileButton::HandleClicked);

	// Selected: warm amber highlight. Unselected: near-white.
	SetBackgroundColor(bSelected
		? FLinearColor(0.95f, 0.72f, 0.10f, 1.0f)
		: FLinearColor(0.92f, 0.92f, 0.92f, 1.0f));

	UTextBlock* LabelWidget = NewObject<UTextBlock>(this);
	LabelWidget->SetText(Label);
	LabelWidget->SetColorAndOpacity(FSlateColor(FLinearColor(0.05f, 0.05f, 0.05f, 1.0f)));
	SetContent(LabelWidget);
	if (InOwnerWidget && InOwnerWidget->GetWorld() && InOwnerWidget->GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
		const TArray<FDominoTile>& Hand = InOwnerWidget->GetDisplayedPrivateHand();
		if (Hand.IsValidIndex(InHandIndex))
		{
			DominoPresentationStyle::Button(this);
			FButtonStyle TileStyle = GetStyle();
			TileStyle.SetNormalPadding(FMargin(6.f, 2.f));
			TileStyle.SetPressedPadding(FMargin(6.f, 3.f, 6.f, 1.f));
			TileStyle.SetNormal(FSlateRoundedBoxBrush(FLinearColor::Transparent, 7.f));
			TileStyle.SetHovered(FSlateRoundedBoxBrush(DominoPresentationStyle::Green.CopyWithNewOpacity(0.6f), 7.f,
				DominoPresentationStyle::Brass.CopyWithNewOpacity(0.5f), 1.f));
			TileStyle.SetPressed(FSlateRoundedBoxBrush(DominoPresentationStyle::Ink, 7.f));
			SetStyle(TileStyle);
			SetRenderTranslation(FVector2D(0.f, bSelected ? -7.f : 0.f));
			UDominoTileFaceWidget* Face = NewObject<UDominoTileFaceWidget>(this);
			Face->Configure(Hand[InHandIndex].Left, Hand[InHandIndex].Right, bSelected);
			SetContent(Face);
		}
	}
}

void UDominoPrototypeTileButton::HandleClicked()
{
	if (OwnerWidget)
	{
		OwnerWidget->TrySelectHandIndex(HandIndex);
	}
}

// ---------------------------------------------------------------------------
// UDominoPrototypeHUDWidget — public API
// ---------------------------------------------------------------------------

void UDominoPrototypeHUDWidget::InitializeForPlayer(
	ADominoPlayerController* InController)
{
	InitializeWithState(
		InController,
		InController && InController->GetWorld()
			? InController->GetWorld()->GetGameState<ADominoGameState>()
			: nullptr,
		InController ? InController->GetPlayerState<ADominoPlayerState>() : nullptr);
}

void UDominoPrototypeHUDWidget::InitializeWithState(
	ADominoPlayerController* InController,
	ADominoGameState* InGameState,
	ADominoPlayerState* InPlayerState)
{
	OwningDominoController = InController;
	DominoGameState = InGameState;
	DominoPlayerState = InPlayerState;
	ObservedFeedbackRevision = InController
		? InController->GetActionFeedbackRevision()
		: INDEX_NONE;
	RefreshFromReplicatedState();
}

TSharedRef<SWidget> UDominoPrototypeHUDWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildWidgetTree();
		if (auto* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget))
		{
			HandEndPanel = WidgetTree->ConstructWidget<UDominoHandEndWidget>(UDominoHandEndWidget::StaticClass(), TEXT("HandEndBreakdown"));
			auto* HandEndSlot = Root->AddChildToCanvas(HandEndPanel);
			HandEndSlot->SetAnchors(FAnchors(0, 0, 1, 1)); HandEndSlot->SetOffsets(FMargin(0)); HandEndSlot->SetZOrder(1000);
			HandEndPanel->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	return Super::RebuildWidget();
}

void UDominoPrototypeHUDWidget::NativeTick(
	const FGeometry& MyGeometry,
	float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshFromReplicatedState();
}

void UDominoPrototypeHUDWidget::RefreshFromReplicatedState()
{
	const int32 PreviousSelection = SelectedHandIndex;
	const bool bPreviouslyEnabled = bGameplayInputEnabled;
	if (OwningDominoController && WidgetTree && GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
		if (UTextBlock* ViewLabel = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("DominonlineSubBrand"))))
		{
			ViewLabel->SetText(FText::FromString(OwningDominoController->GetViewMode() == EDominoViewMode::ClassicTable
				? TEXT("CLASSIC TABLE") : TEXT("SEATED VIEW")));
		}
	}
	if (ViewModeButton && OwningDominoController)
	{
		if (UTextBlock* Label = Cast<UTextBlock>(ViewModeButton->GetContent()))
		{
			Label->SetText(FText::FromString(
				OwningDominoController->GetViewMode() == EDominoViewMode::ClassicTable
					? (bCafeLayout ? TEXT("Seated") : TEXT("Seated View")) : (bCafeLayout ? TEXT("Table") : TEXT("Table View"))));
		}
	}
	// ---- Resolve live pointers ----
	if (OwningDominoController)
	{
		if (!DominoGameState && OwningDominoController->GetWorld())
		{
			DominoGameState =
				OwningDominoController->GetWorld()->GetGameState<ADominoGameState>();
		}
		if (ADominoPlayerState* CurrentPlayerState =
			OwningDominoController->GetPlayerState<ADominoPlayerState>())
		{
			DominoPlayerState = CurrentPlayerState;
		}

		const int32 FeedbackRevision =
			OwningDominoController->GetActionFeedbackRevision();
		if (FeedbackRevision != ObservedFeedbackRevision)
		{
			ObservedFeedbackRevision = FeedbackRevision;
			if (!OwningDominoController->WasLatestActionSuccessful()) bPlacementRequestPending = false;
			SetFeedbackText(
				OwningDominoController->GetLatestActionFeedback(),
				OwningDominoController->WasLatestActionSuccessful());
		}
	}

	// ---- Own hand ----
	const TArray<FDominoTile> NewPrivateHand = DominoPlayerState
		? DominoPlayerState->PrivateHand
		: TArray<FDominoTile>{};
	const bool bHandChanged = DisplayedPrivateHand != NewPrivateHand;
	if (bHandChanged)
	{
		DisplayedPrivateHand = NewPrivateHand;
		bPlacementRequestPending = false;
		SelectedHandIndex = INDEX_NONE;
	}

	// Build private hand summary string (kept for legacy test compatibility).
	PrivateHandSummaryText.Reset();
	for (int32 Idx = 0; Idx < DisplayedPrivateHand.Num(); ++Idx)
	{
		if (Idx > 0)
		{
			PrivateHandSummaryText += TEXT("   ");
		}
		const FDominoTile& Tile = DisplayedPrivateHand[Idx];
		PrivateHandSummaryText += FString::Printf(TEXT("%d | %d"), Tile.Left, Tile.Right);
	}

	if (DominoGameState)
	{
		const bool bCafeV2 = GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2"));
		DisplayedPublicHandCounts = DominoGameState->PublicSeatHandCounts;

		// --- Phase / turn ---
		const int32 LocalSeat = DominoPlayerState ? DominoPlayerState->SeatIndex : INDEX_NONE;
		const bool bInputPhase =
			DominoGameState->GameplayPhase == EDominoGameplayPhase::WaitingForOpeningMove
			|| DominoGameState->GameplayPhase == EDominoGameplayPhase::TurnInProgress;

		bGameplayInputEnabled = bInputPhase
			&& (!OwningDominoController || !OwningDominoController->IsGameplayPresentationBusy())
			&& LocalSeat >= 0 && LocalSeat < 4
			&& LocalSeat == DominoGameState->CurrentPlayerIndex
			&& !bPlacementRequestPending;
		if (bCafeLayout && ((bPreviouslyEnabled && !bGameplayInputEnabled) || !bInputPhase
			|| (OwningDominoController && OwningDominoController->IsGameplayPresentationBusy()))) SelectedHandIndex = INDEX_NONE;

		bLocalPlayerTurn = bGameplayInputEnabled;

		bVotePanelVisible =
			DominoGameState->GameplayPhase == EDominoGameplayPhase::ExtensionVote
			&& DominoGameState->bExtensionVoteActive;

		// --- Turn indicator text ---
		if (bLocalPlayerTurn)
		{
			TurnIndicatorText = TEXT("YOUR TURN");
		}
		else if (DominoGameState->CurrentPlayerIndex != INDEX_NONE && bInputPhase)
		{
			TurnIndicatorText = FString::Printf(
				TEXT("Seat %d's turn"), DominoGameState->CurrentPlayerIndex);
		}
		else
		{
			TurnIndicatorText = DominoPrototypeHUDPrivate::GameplayPhaseText(
				DominoGameState->GameplayPhase);
		}

		// --- Score panel (dedicated, concise block) ---
		ScorePanelText = FString::Printf(
			TEXT("Team A  %d pts  |  %d set wins\n")
			TEXT("Team B  %d pts  |  %d set wins\n")
			TEXT("Target: %d set wins"),
			DominoGameState->TeamASetScore,
			DominoGameState->TeamAMatchWins,
			DominoGameState->TeamBSetScore,
			DominoGameState->TeamBMatchWins,
			DominoGameState->MatchTarget);

		// --- Board open pips ---
		const bool bBoardEmpty = DominoGameState->LeftOpenPip == INDEX_NONE
			&& DominoGameState->RightOpenPip == INDEX_NONE;
		FString BoardLine;
		if (bBoardEmpty)
		{
			BoardLine = FDominoTile::IsValidPip(DominoGameState->RequiredStartingDoublePip)
				? FString::Printf(TEXT("Opening tile: [%d|%d]"),
					DominoGameState->RequiredStartingDoublePip, DominoGameState->RequiredStartingDoublePip)
				: TEXT("Board: empty");
		}
		else
		{
			BoardLine = FString::Printf(
				TEXT("Board: [%s] ... [%s]   Tiles played: %d"),
				*DominoPrototypeHUDPrivate::PipText(DominoGameState->LeftOpenPip),
				*DominoPrototypeHUDPrivate::PipText(DominoGameState->RightOpenPip),
				DominoGameState->PlayedTileCount);
		}

		// --- Legal move legality for selected tile ---
		UpdateLegalMoveLegality();

		// --- Pass required state ---
		bPassRequired =
			bInputPhase
			&& DominoGameState->CurrentTimerMode == EDominoPublicTimerMode::Pass;

		// --- Timer text ---
		TimerModeLabel = bVotePanelVisible ? TEXT("Vote")
			: DominoPrototypeHUDPrivate::TimerModeLabel(DominoGameState->CurrentTimerMode);

		if (bVotePanelVisible || (bInputPhase
			&& DominoGameState->CurrentTimerMode != EDominoPublicTimerMode::None))
		{
			const float Remaining = FMath::Max(0.0f,
				DominoGameState->ServerTimerEndTime
				- DominoGameState->GetServerWorldTimeSeconds());
			TimerSummaryText = FString::Printf(
				TEXT("[%s] %.1f s"), *TimerModeLabel, Remaining);
		}
		else
		{
			TimerSummaryText.Reset();
		}

		// --- Seat summary ---
		SeatSummaryText.Reset();
		for (int32 SeatIdx = 0; SeatIdx < 4; ++SeatIdx)
		{
			const bool bOccupied = DominoGameState->PublicSeatOccupied.IsValidIndex(SeatIdx)
				&& DominoGameState->PublicSeatOccupied[SeatIdx];
			const bool bConnected = DominoGameState->PublicSeatConnected.IsValidIndex(SeatIdx)
				&& DominoGameState->PublicSeatConnected[SeatIdx];
			const bool bBot = DominoGameState->PublicSeatBotControlled.IsValidIndex(SeatIdx)
				&& DominoGameState->PublicSeatBotControlled[SeatIdx];
			const int32 TeamIndex = DominoGameState->PublicSeatTeamIndices.IsValidIndex(SeatIdx)
				? DominoGameState->PublicSeatTeamIndices[SeatIdx]
				: SeatIdx % 2;
			const int32 PublicCount = DisplayedPublicHandCounts.IsValidIndex(SeatIdx)
				? DisplayedPublicHandCounts[SeatIdx]
				: 0;
			const bool bIsLocalSeat = (SeatIdx == LocalSeat);
			FString SeatPanelLine;

			if (bBot)
			{
				SeatPanelLine = FString::Printf(
					TEXT("Seat %d | Team %s | BOT | Tiles %d%s%s"),
					SeatIdx,
					TeamIndex == 0 ? TEXT("A") : TEXT("B"),
					PublicCount,
					bOccupied ? TEXT("") : TEXT(" (disconnected seat)"),
					TEXT(""));
			}
			else
			{
				SeatPanelLine = FString::Printf(
					TEXT("Seat %d | Team %s | %s | %s | Human | Tiles %d%s%s"),
					SeatIdx,
					TeamIndex == 0 ? TEXT("A") : TEXT("B"),
					bOccupied ? TEXT("Occupied") : TEXT("Free"),
					bConnected ? TEXT("Connected") : TEXT("Disconnected"),
					PublicCount,
					bIsLocalSeat ? TEXT(" [You]") : TEXT(""),
					TEXT(""));
			}

			SeatSummaryText += SeatPanelLine;
			if (SeatIdx < 3) SeatSummaryText += TEXT("\n");
			if (SeatPanelTextBlocks.IsValidIndex(SeatIdx) && SeatPanelTextBlocks[SeatIdx])
			{
				const FString VisibleSeatLine = bCafeV2
					? FString::Printf(TEXT("%s  |  %d"), SeatIdx == LocalSeat ? TEXT("You") :
						(SeatIdx == (LocalSeat + 1) % 4 ? TEXT("Left") : SeatIdx == (LocalSeat + 2) % 4 ? TEXT("Across") : TEXT("Right")), PublicCount)
					: SeatPanelLine;
				SeatPanelTextBlocks[SeatIdx]->SetText(FText::FromString(VisibleSeatLine));
				SeatPanelTextBlocks[SeatIdx]->SetColorAndOpacity(FSlateColor(
					SeatIdx == DominoGameState->CurrentPlayerIndex
						? FLinearColor(0.35f, 1.f, 0.45f, 1.f)
						: FLinearColor(0.96f, 0.90f, 0.73f, 1.f)));
			}
			if (SeatPanelBorders.IsValidIndex(SeatIdx) && SeatPanelBorders[SeatIdx])
			{
				SeatPanelBorders[SeatIdx]->SetBrushColor(
					SeatIdx == DominoGameState->CurrentPlayerIndex
						? FLinearColor(0.12f, 0.95f, 0.30f, 1.f)
						: (TeamIndex == 0
							? FLinearColor(0.10f, 0.48f, 0.78f, 1.f)
							: FLinearColor(0.72f, 0.16f, 0.12f, 1.f)));

				bool bImmersive = OwningDominoController &&
					OwningDominoController->GetViewMode() == EDominoViewMode::ImmersiveSeated;
				SeatPanelBorders[SeatIdx]->SetVisibility(
					(bImmersive && !bIsLocalSeat)
						? ESlateVisibility::Collapsed
						: ESlateVisibility::Visible);
			}
		}

		// --- Lobby summary ---
		int32 OccupiedLobbySeats = 0;
		for (bool bOccupied : DominoGameState->PublicSeatOccupied)
		{
			OccupiedLobbySeats += bOccupied ? 1 : 0;
		}
		LobbySummaryText = FString::Printf(
			TEXT("Lobby humans: %d    Seats ready: %d / 4    Can start: %s"),
			DominoGameState->LobbyPlayerCount,
			OccupiedLobbySeats,
			DominoGameState->bCanStartMatch ? TEXT("Yes") : TEXT("No"));

		// --- Legacy monolithic game summary (kept for test compatibility) ---
		GameSummaryText = FString::Printf(
			TEXT("Phase: %s    Current Player: Seat %d\n")
			TEXT("Team A 101 score: %d    Team B 101 score: %d\n")
			TEXT("Team A match wins: %d    Team B match wins: %d    Target: %d\n")
			TEXT("Board: %s | ... | %s    Played tiles: %d    Timer: %s (%d)"),
			*DominoPrototypeHUDPrivate::GameplayPhaseText(DominoGameState->GameplayPhase),
			DominoGameState->CurrentPlayerIndex,
			DominoGameState->TeamASetScore,
			DominoGameState->TeamBSetScore,
			DominoGameState->TeamAMatchWins,
			DominoGameState->TeamBMatchWins,
			DominoGameState->MatchTarget,
			*DominoPrototypeHUDPrivate::PipText(DominoGameState->LeftOpenPip),
			*DominoPrototypeHUDPrivate::PipText(DominoGameState->RightOpenPip),
			DominoGameState->PlayedTileCount,
			*DominoPrototypeHUDPrivate::TimerModeLabel(DominoGameState->CurrentTimerMode),
			DominoGameState->CurrentTimerDurationSeconds);

		// --- Update widget text ---
		if (TurnIndicatorTextBlock)
		{
			TurnIndicatorTextBlock->SetText(FText::FromString(TurnIndicatorText));
			TurnIndicatorTextBlock->SetColorAndOpacity(bLocalPlayerTurn
				? FSlateColor(FLinearColor(0.15f, 0.95f, 0.25f, 1.0f))  // bright green
				: FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 1.0f))); // light grey
		}
		if (PhaseTextBlock)
		{
			PhaseTextBlock->SetText(FText::FromString(
				DominoPrototypeHUDPrivate::GameplayPhaseText(DominoGameState->GameplayPhase)));
		}
		if (ScorePanelTextBlock)
		{
			ScorePanelTextBlock->SetText(FText::FromString(ScorePanelText));
		}
		if (BoardTextBlock)
		{
			BoardTextBlock->SetText(FText::FromString(BoardLine));
		}
		if (TimerTextBlock)
		{
			TimerTextBlock->SetText(FText::FromString(TimerSummaryText));

			// Color: pass = red, turn = orange, vote = blue.
			FLinearColor TimerColor = FLinearColor(0.7f, 0.7f, 0.7f, 1.0f);
			if (DominoGameState->CurrentTimerMode == EDominoPublicTimerMode::Pass)
			{
				TimerColor = FLinearColor(1.0f, 0.25f, 0.15f, 1.0f);
			}
			else if (DominoGameState->CurrentTimerMode == EDominoPublicTimerMode::NormalMove)
			{
				TimerColor = FLinearColor(1.0f, 0.65f, 0.05f, 1.0f);
			}
			else if (bVotePanelVisible)
			{
				TimerColor = FLinearColor(0.2f, 0.6f, 1.0f, 1.0f);
			}
			TimerTextBlock->SetColorAndOpacity(FSlateColor(TimerColor));
		}
		if (SeatTextBlock)
		{
			SeatTextBlock->SetText(FText::FromString(SeatSummaryText));
		}
		if (HandTextBlock)
		{
			HandTextBlock->SetText(FText::FromString(
				FString::Printf(TEXT("Your hand (%d tiles)"), DisplayedPrivateHand.Num())));
		}

		// Legal move hints for selected tile.
		if (LegalMoveTextBlock)
		{
			FString LegalText;
			if (bGameplayInputEnabled && DisplayedPrivateHand.IsValidIndex(SelectedHandIndex))
			{
				LegalText = FString::Printf(
					TEXT("Play Left: %s   Play Right: %s"),
					bPlayLeftLegal ? TEXT("OK") : TEXT("--"),
					bPlayRightLegal ? TEXT("OK") : TEXT("--"));
			}
			else if (bGameplayInputEnabled)
			{
				LegalText = TEXT("Select a tile to see placement options");
			}
			else
			{
				LegalText.Reset();
			}
			LegalMoveTextBlock->SetText(FText::FromString(LegalText));
		}

		// Pass state label.
		if (PassStateTextBlock)
		{
			FString PassText;
			if (bPassRequired && bLocalPlayerTurn)
			{
				PassText = TEXT("No legal move - waiting for auto-pass");
			}
			else if (bPassRequired && bInputPhase)
			{
				PassText = TEXT("Current player has no legal move");
			}
			PassStateTextBlock->SetText(FText::FromString(PassText));
			PassStateTextBlock->SetColorAndOpacity(
				FSlateColor(FLinearColor(1.0f, 0.45f, 0.1f, 1.0f)));
		}

		if (LobbyTextBlock)
		{
			LobbyTextBlock->SetText(FText::FromString(LobbySummaryText));
		}
		if (GameTextBlock)
		{
			GameTextBlock->SetText(FText::FromString(GameSummaryText));
		}

		// Action buttons.
		if (PlayLeftButton)
		{
			const bool bLeftEnabled = bGameplayInputEnabled
				&& SelectedHandIndex != INDEX_NONE
				&& bPlayLeftLegal;
			PlayLeftButton->SetIsEnabled(bLeftEnabled);

			// Tint disabled direction grey so it's visually distinct.
			PlayLeftButton->SetBackgroundColor(bLeftEnabled
				? FLinearColor(0.2f, 0.7f, 1.0f, 1.0f)
				: FLinearColor(0.35f, 0.35f, 0.35f, 1.0f));
		}
		if (PlayRightButton)
		{
			const bool bRightEnabled = bGameplayInputEnabled
				&& SelectedHandIndex != INDEX_NONE
				&& bPlayRightLegal;
			PlayRightButton->SetIsEnabled(bRightEnabled);
			PlayRightButton->SetBackgroundColor(bRightEnabled
				? FLinearColor(0.2f, 0.7f, 1.0f, 1.0f)
				: FLinearColor(0.35f, 0.35f, 0.35f, 1.0f));
		}
		if (PassButton)
		{
			// Passing is presented as an automatic timed action.
			PassButton->SetIsEnabled(false);
			PassButton->SetVisibility(ESlateVisibility::Collapsed);
		}

		if (VotePanel)
		{
			VotePanel->SetVisibility(bVotePanelVisible
				? ESlateVisibility::Visible
				: ESlateVisibility::Collapsed);
		}
		if (VoteContainerBorder)
		{
			VoteContainerBorder->SetVisibility(bVotePanelVisible
				? ESlateVisibility::Visible
				: ESlateVisibility::Collapsed);
		}
		if (VotePromptTextBlock)
		{
			VotePromptTextBlock->SetText(FText::FromString(FString::Printf(
				TEXT("Extend match to %d wins?  %s"),
				DominoGameState->ProposedMatchTarget, *TimerSummaryText)));
		}

		const bool bHostCanStart = OwningDominoController
			&& OwningDominoController->IsLocalController()
			&& OwningDominoController->HasAuthority()
			&& DominoGameState
			&& DominoGameState->bCanStartMatch;
		if (StartMatchButton)
		{
			StartMatchButton->SetVisibility(
				OwningDominoController
					&& OwningDominoController->HasAuthority()
					&& DominoGameState
					&& DominoGameState->GameplayPhase == EDominoGameplayPhase::WaitingForPlayers
					? ESlateVisibility::Visible
					: ESlateVisibility::Collapsed);
			StartMatchButton->SetIsEnabled(bHostCanStart);
		}
		if (VsComputerButton)
		{
			const bool bHostCanStartVsComputer = OwningDominoController
				&& OwningDominoController->IsLocalController()
				&& OwningDominoController->HasAuthority()
				&& DominoGameState->bCanStartVsComputer;
			VsComputerButton->SetVisibility(
				OwningDominoController
					&& OwningDominoController->HasAuthority()
					&& DominoGameState->GameplayPhase == EDominoGameplayPhase::WaitingForPlayers
					? ESlateVisibility::Visible
					: ESlateVisibility::Collapsed);
			VsComputerButton->SetIsEnabled(bHostCanStartVsComputer);
		}
	}
	else
	{
		// No GameState yet.
		DisplayedPublicHandCounts.Reset();
		LobbySummaryText = TEXT("Waiting for replicated lobby state");
		GameSummaryText = TEXT("Waiting for replicated game state");
		SeatSummaryText.Reset();
		TurnIndicatorText = TEXT("Connecting...");
		ScorePanelText.Reset();
		TimerSummaryText.Reset();
		TimerModeLabel.Reset();
		bGameplayInputEnabled = false;
		bVotePanelVisible = false;
		bLocalPlayerTurn = false;
		bPlayLeftLegal = false;
		bPlayRightLegal = false;
		bPassRequired = false;
		for (UButton* Button : { PlayLeftButton.Get(), PlayRightButton.Get(),
			PassButton.Get(), StartMatchButton.Get(), VsComputerButton.Get() })
		{
			if (Button) Button->SetIsEnabled(false);
		}
		if (StartMatchButton) StartMatchButton->SetVisibility(ESlateVisibility::Collapsed);
		if (VsComputerButton) VsComputerButton->SetVisibility(ESlateVisibility::Collapsed);
		if (PassButton) PassButton->SetVisibility(ESlateVisibility::Collapsed);
		for (UTextBlock* Text : { PhaseTextBlock.Get(), ScorePanelTextBlock.Get(),
			BoardTextBlock.Get(), TimerTextBlock.Get(), SeatTextBlock.Get(),
			HandTextBlock.Get(), LegalMoveTextBlock.Get(), PassStateTextBlock.Get(), GameTextBlock.Get() })
		{
			if (Text) Text->SetText(FText::GetEmpty());
		}

		if (LobbyTextBlock)
		{
			LobbyTextBlock->SetText(FText::FromString(LobbySummaryText));
		}
		if (TurnIndicatorTextBlock)
		{
			TurnIndicatorTextBlock->SetText(FText::FromString(TurnIndicatorText));
		}
		if (VotePanel)
		{
			VotePanel->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (VoteContainerBorder)
		{
			VoteContainerBorder->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if ((bHandChanged || PreviousSelection != SelectedHandIndex) && HandButtonBox)
	{
		RebuildHandButtons();
	}
	if (bCafeLayout) UpdateCafePresentation();
	if (HandEndPanel)
	{
		if (DominoGameState) HandEndPanel->Present(DominoGameState->LastHandResult, DominoPlayerState ? DominoPlayerState->SeatIndex : INDEX_NONE,
			DominoGameState->GetServerWorldTimeSeconds(), OwningDominoController);
		else HandEndPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
}

// ---------------------------------------------------------------------------
// Legality helper
// ---------------------------------------------------------------------------

void UDominoPrototypeHUDWidget::UpdateLegalMoveLegality()
{
	if (!DominoGameState || !bGameplayInputEnabled
		|| DominoGameState->CurrentTimerMode == EDominoPublicTimerMode::Pass)
	{
		bPlayLeftLegal = false;
		bPlayRightLegal = false;
		return;
	}

	const bool bBoardEmpty = DominoGameState->LeftOpenPip == INDEX_NONE
		&& DominoGameState->RightOpenPip == INDEX_NONE;

	if (!DisplayedPrivateHand.IsValidIndex(SelectedHandIndex))
	{
		// No tile selected: neither direction is legal for UI purposes.
		bPlayLeftLegal = false;
		bPlayRightLegal = false;
		return;
	}

	const FDominoTile& SelectedTile = DisplayedPrivateHand[SelectedHandIndex];

	if (bBoardEmpty)
	{
		// The required opening double is public; no opponent hand is consulted.
		const int32 RequiredPip = DominoGameState->RequiredStartingDoublePip;
		bPlayLeftLegal = SelectedTile.IsValid()
			&& (RequiredPip == INDEX_NONE
				|| (SelectedTile.Left == RequiredPip && SelectedTile.Right == RequiredPip));
		bPlayRightLegal = bPlayLeftLegal;
	}
	else
	{
		bPlayLeftLegal = DominoPrototypeHUDPrivate::CanPlaceOnSide(
			SelectedTile, DominoGameState->LeftOpenPip, false);
		bPlayRightLegal = DominoPrototypeHUDPrivate::CanPlaceOnSide(
			SelectedTile, DominoGameState->RightOpenPip, false);
	}
}

// ---------------------------------------------------------------------------
// Hand buttons
// ---------------------------------------------------------------------------

void UDominoPrototypeHUDWidget::RebuildHandButtons()
{
	if (!HandButtonBox || !WidgetTree)
	{
		return;
	}
	HandButtonBox->ClearChildren();
	for (int32 HandIndex = 0; HandIndex < DisplayedPrivateHand.Num(); ++HandIndex)
	{
		const FDominoTile& Tile = DisplayedPrivateHand[HandIndex];
		UDominoPrototypeTileButton* TileButton =
			WidgetTree->ConstructWidget<UDominoPrototypeTileButton>();
		TileButton->Configure(
			this,
			HandIndex,
			FText::FromString(FString::Printf(TEXT("[%d|%d]"), Tile.Left, Tile.Right)),
			HandIndex == SelectedHandIndex);
		TileButton->SetIsEnabled(
			DominoGameState
			&& DominoGameState->GameplayPhase != EDominoGameplayPhase::MatchComplete);

		// Add a small visual slot padding between tiles.
		UHorizontalBoxSlot* TileSlot =
			HandButtonBox->AddChildToHorizontalBox(TileButton);
		if (TileSlot)
		{
			TileSlot->SetPadding(bCafeLayout ? FMargin(4.f, 9.f, 4.f, 0.f) : FMargin(4.f, 2.f));
		}
	}
}

// ---------------------------------------------------------------------------
// Widget tree construction
// ---------------------------------------------------------------------------

void UDominoPrototypeHUDWidget::BuildWidgetTree()
{
	if (GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2"))) BuildCafeWidgetTree();
	else BuildClassicWidgetTree();
}

void UDominoPrototypeHUDWidget::BuildClassicWidgetTree()
{
	const bool bCafeV2 = GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2"));
	const FLinearColor DeepGreen(0.008f, 0.055f, 0.035f, 0.94f);
	const FLinearColor PanelGreen(0.012f, 0.095f, 0.060f, 0.94f);
	const FLinearColor Gold(0.72f, 0.43f, 0.10f, 1.f);
	const FLinearColor Ivory(0.96f, 0.90f, 0.73f, 1.f);
	const FLinearColor Muted(0.72f, 0.75f, 0.68f, 1.f);

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("ClassicHUDRoot"));
	WidgetTree->RootWidget = RootCanvas;

	auto AddPanel = [this, RootCanvas, DeepGreen, Gold, bCafeV2](
		const FName Name, const FAnchors& Anchors, const FVector2D& Alignment,
		const FVector2D& Position, const FVector2D& Size, UBorder*& OutBorder,
		const FLinearColor& FillColor) -> UVerticalBox*
	{
		OutBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		OutBorder->SetBrushColor(Gold);
		OutBorder->SetPadding(FMargin(2.f));
		UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(OutBorder);
		CanvasSlot->SetAnchors(Anchors);
		CanvasSlot->SetAlignment(Alignment);
		CanvasSlot->SetPosition(Position);
		CanvasSlot->SetSize(Size);
		if (bCafeV2)
		{
			if (Name == TEXT("BrandPanel")) CanvasSlot->SetSize(FVector2D(270, 78));
			// Keep score/turn controls, but free the across player's face and reduce
			// redundant seat-card density. V1 retains its existing prototype layout.
			if (Name == TEXT("MatchScorePanel")) CanvasSlot->SetSize(FVector2D(350, 96));
			if (Name == TEXT("TurnPanel")) CanvasSlot->SetSize(FVector2D(230, 118));
			if (Name.ToString().StartsWith(TEXT("SeatPanel")))
			{
				CanvasSlot->SetSize(FVector2D(170, 42));
				if (Name == TEXT("SeatPanel2")) CanvasSlot->SetPosition(FVector2D(0, 126));
			}
			if (Name == TEXT("ActionPanel")) CanvasSlot->SetSize(FVector2D(370, 90));
		}

		UBorder* Inner = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), *FString::Printf(TEXT("%s_Inner"), *Name.ToString()));
		Inner->SetBrushColor(FillColor);
		Inner->SetPadding(FMargin(10.f, 7.f));
		OutBorder->SetContent(Inner);

		UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(
			UVerticalBox::StaticClass(), *FString::Printf(TEXT("%s_Content"), *Name.ToString()));
		Inner->SetContent(Content);
		return Content;
	};

	auto AddText = [this, Ivory](UVerticalBox* Parent, const FName Name,
		int32 Size, const FLinearColor& Color, ETextJustify::Type Justification = ETextJustify::Left)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetAutoWrapText(true);
		Text->SetJustification(Justification);
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Text->SetFont(Font);
		Parent->AddChildToVerticalBox(Text)->SetPadding(FMargin(3.f, 1.f));
		return Text;
	};

	auto AddButton = [this, Ivory, Gold](UHorizontalBox* Row, const FName Name, const TCHAR* Label)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		Button->SetBackgroundColor(FLinearColor(0.025f, 0.22f, 0.13f, 1.f));
		UTextBlock* ButtonLabel = WidgetTree->ConstructWidget<UTextBlock>();
		ButtonLabel->SetText(FText::FromString(Label));
		ButtonLabel->SetColorAndOpacity(FSlateColor(Ivory));
		ButtonLabel->SetJustification(ETextJustify::Center);
		FSlateFontInfo Font = ButtonLabel->GetFont();
		Font.Size = 17;
		ButtonLabel->SetFont(Font);
		Button->SetContent(ButtonLabel);
		UHorizontalBoxSlot* Slot = Row->AddChildToHorizontalBox(Button);
		Slot->SetPadding(FMargin(5.f, 3.f));
		Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		return Button;
	};

	UBorder* TitleBorder = nullptr;
	UVerticalBox* TitlePanel = AddPanel(TEXT("BrandPanel"), FAnchors(0.f, 0.f),
		FVector2D::ZeroVector, FVector2D(20.f, 18.f), FVector2D(270.f, 66.f),
		TitleBorder, PanelGreen);
	UTextBlock* Brand = AddText(TitlePanel, TEXT("DominonlineBrand"), 30, Ivory);
	Brand->SetText(FText::FromString(TEXT("DOMINONLINE")));
	UTextBlock* BrandSub = AddText(TitlePanel, TEXT("DominonlineSubBrand"), 11, Gold);
	BrandSub->SetText(FText::FromString(TEXT("CLASSIC TABLE")));

	UBorder* TurnBorder = nullptr;
	UVerticalBox* TurnPanel = AddPanel(TEXT("TurnPanel"), FAnchors(0.f, 0.f),
		FVector2D::ZeroVector, FVector2D(20.f, 98.f), FVector2D(270.f, 132.f),
		TurnBorder, DeepGreen);
	TurnIndicatorTextBlock = AddText(TurnPanel, TEXT("TurnIndicator"), 25, Ivory);
	PhaseTextBlock = AddText(TurnPanel, TEXT("PhaseStatus"), 14, Muted);
	TimerTextBlock = AddText(TurnPanel, TEXT("TimerStatus"), 23, Gold);

	UBorder* ScoreBorder = nullptr;
	UVerticalBox* ScorePanel = AddPanel(TEXT("MatchScorePanel"), FAnchors(0.5f, 0.f),
		FVector2D(0.5f, 0.f), FVector2D(0.f, 14.f), FVector2D(470.f, 110.f),
		ScoreBorder, DeepGreen);
	ScorePanelTextBlock = AddText(ScorePanel, TEXT("ScorePanel"), 18, Ivory, ETextJustify::Center);

	UBorder* ViewBorder = nullptr;
	UVerticalBox* ViewPanel = AddPanel(TEXT("ViewPanel"), FAnchors(1.f, 0.f),
		FVector2D(1.f, 0.f), FVector2D(-20.f, 18.f), FVector2D(170.f, 62.f),
		ViewBorder, DeepGreen);
	UHorizontalBox* ViewRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ViewModeRow"));
	ViewPanel->AddChildToVerticalBox(ViewRow);
	ViewModeButton = AddButton(ViewRow, TEXT("ViewMode"), TEXT("Seated View"));
	ViewModeButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleViewModeClicked);

	SeatPanelTextBlocks.Reset();
	SeatPanelBorders.Reset();
	const FAnchors SeatAnchors[4] = {
		FAnchors(0.5f, 1.f), FAnchors(0.f, 0.5f), FAnchors(0.5f, 0.f), FAnchors(1.f, 0.5f)
	};
	const FVector2D SeatAlignments[4] = {
		FVector2D(0.5f, 1.f), FVector2D(0.f, 0.5f), FVector2D(0.5f, 0.f), FVector2D(1.f, 0.5f)
	};
	const FVector2D SeatPositions[4] = {
		FVector2D(0.f, -34.f), FVector2D(20.f, -16.f), FVector2D(0.f, 136.f), FVector2D(-20.f, -16.f)
	};
	const FVector2D SeatSizes[4] = {
		FVector2D(270.f, 66.f), FVector2D(230.f, 78.f), FVector2D(230.f, 72.f), FVector2D(230.f, 78.f)
	};
	for (int32 Seat = 0; Seat < 4; ++Seat)
	{
		UBorder* SeatBorder = nullptr;
		UVerticalBox* SeatPanel = AddPanel(
			*FString::Printf(TEXT("SeatPanel%d"), Seat), SeatAnchors[Seat], SeatAlignments[Seat],
			SeatPositions[Seat], SeatSizes[Seat], SeatBorder, PanelGreen);
		UTextBlock* SeatText = AddText(SeatPanel,
			*FString::Printf(TEXT("SeatPanelText%d"), Seat), 15, Ivory, ETextJustify::Center);
		SeatPanelBorders.Add(SeatBorder);
		SeatPanelTextBlocks.Add(SeatText);
	}
	// The local player already has the dedicated hand panel. Hiding the redundant
	// local seat card keeps the physical 3D hand and bottom-center table edge clear.
	SeatPanelBorders[0]->SetVisibility(ESlateVisibility::Collapsed);

	UBorder* HandBorder = nullptr;
	UVerticalBox* HandPanel = AddPanel(TEXT("HandPanel"), FAnchors(0.f, 1.f),
		FVector2D(0.f, 1.f), FVector2D(20.f, -34.f), FVector2D(510.f, 154.f),
		HandBorder, DeepGreen);
	HandTextBlock = AddText(HandPanel, TEXT("HandStatus"), 17, Ivory);
	HandButtonBox = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("HandButtons"));
	HandPanel->AddChildToVerticalBox(HandButtonBox)->SetPadding(FMargin(0.f, 3.f));
	LegalMoveTextBlock = AddText(HandPanel, TEXT("LegalMoveHint"), 13,
		FLinearColor(0.44f, 0.95f, 0.58f, 1.f));
	PassStateTextBlock = AddText(HandPanel, TEXT("PassState"), 13,
		FLinearColor(1.f, 0.48f, 0.12f, 1.f));
	FeedbackTextBlock = AddText(HandPanel, TEXT("Feedback"), 12, Muted);

	UBorder* ActionBorder = nullptr;
	UVerticalBox* ActionPanel = AddPanel(TEXT("ActionPanel"), FAnchors(1.f, 1.f),
		FVector2D(1.f, 1.f), FVector2D(-20.f, -34.f), FVector2D(430.f, 112.f),
		ActionBorder, DeepGreen);
	UHorizontalBox* ActionRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ActionButtons"));
	ActionPanel->AddChildToVerticalBox(ActionRow);
	PlayLeftButton = AddButton(ActionRow, TEXT("PlayLeft"), TEXT("PLAY LEFT"));
	PlayRightButton = AddButton(ActionRow, TEXT("PlayRight"), TEXT("PLAY RIGHT"));
	PassButton = AddButton(ActionRow, TEXT("Pass"), TEXT("PASS"));
	StartMatchButton = AddButton(ActionRow, TEXT("StartMatch"), TEXT("START MATCH"));
	VsComputerButton = AddButton(ActionRow, TEXT("VsComputer"), TEXT("VS COMPUTER"));
	PlayLeftButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandlePlayLeftClicked);
	PlayRightButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandlePlayRightClicked);
	PassButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandlePassClicked);
	StartMatchButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleStartMatchClicked);
	VsComputerButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleVsComputerClicked);

	UBorder* FooterBorder = nullptr;
	UVerticalBox* FooterPanel = AddPanel(TEXT("BoardFooter"), FAnchors(1.f, 0.f),
		FVector2D(1.f, 0.f), FVector2D(-20.f, 90.f), FVector2D(270.f, 54.f),
		FooterBorder, FLinearColor(0.004f, 0.025f, 0.018f, 0.92f));
	UHorizontalBox* FooterRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("FooterRow"));
	FooterPanel->AddChildToVerticalBox(FooterRow);
	BoardTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BoardState"));
	BoardTextBlock->SetColorAndOpacity(FSlateColor(Ivory));
	BoardTextBlock->SetAutoWrapText(true);
	BoardTextBlock->SetJustification(ETextJustify::Center);
	FSlateFontInfo BoardFont = BoardTextBlock->GetFont();
	BoardFont.Size = 16;
	BoardTextBlock->SetFont(BoardFont);
	FooterRow->AddChildToHorizontalBox(BoardTextBlock)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LobbyTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("LobbyStatus"));
	LobbyTextBlock->SetColorAndOpacity(FSlateColor(Muted));
	LobbyTextBlock->SetJustification(ETextJustify::Right);
	LobbyTextBlock->SetVisibility(ESlateVisibility::Collapsed);
	FooterRow->AddChildToHorizontalBox(LobbyTextBlock)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UBorder* VoteBorder = nullptr;
	UVerticalBox* VoteContainer = AddPanel(TEXT("VoteContainer"), FAnchors(0.5f, 0.5f),
		FVector2D(0.5f, 0.5f), FVector2D(0.f, 160.f), FVector2D(420.f, 72.f),
		VoteBorder, DeepGreen);
	VoteContainerBorder = VoteBorder;
	VotePanel = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ExtensionVotePanel"));
	VoteContainer->AddChildToVerticalBox(VotePanel);
	VotePromptTextBlock = WidgetTree->ConstructWidget<UTextBlock>();
	VotePromptTextBlock->SetColorAndOpacity(FSlateColor(Ivory));
	VotePanel->AddChildToHorizontalBox(VotePromptTextBlock)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UButton* YesButton = AddButton(VotePanel, TEXT("VoteYes"), TEXT("YES"));
	UButton* NoButton = AddButton(VotePanel, TEXT("VoteNo"), TEXT("NO"));
	YesButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleVoteYesClicked);
	NoButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleVoteNoClicked);
	VoteContainerBorder->SetVisibility(ESlateVisibility::Collapsed);

	UVerticalBox* HiddenCompatibility = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("HiddenCompatibility"));
	RootCanvas->AddChildToCanvas(HiddenCompatibility);
	HiddenCompatibility->SetVisibility(ESlateVisibility::Collapsed);
	SeatTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SeatStatus"));
	HiddenCompatibility->AddChildToVerticalBox(SeatTextBlock);
	GameTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("GameStatus"));
	HiddenCompatibility->AddChildToVerticalBox(GameTextBlock);

	RefreshFromReplicatedState();
	RebuildHandButtons();
}

// Public interaction API
// ---------------------------------------------------------------------------

bool UDominoPrototypeHUDWidget::TrySelectHandIndex(int32 HandIndex)
{
	if (bCafeLayout && bPlacementRequestPending) return false;
	if (!DisplayedPrivateHand.IsValidIndex(HandIndex))
	{
		SelectedHandIndex = INDEX_NONE;
		RefreshFromReplicatedState();
		SetFeedbackText(TEXT("Select a valid tile"));
		if (HandButtonBox)
		{
			RebuildHandButtons();
		}
		return false;
	}

	SelectedHandIndex = bCafeLayout && SelectedHandIndex == HandIndex ? INDEX_NONE : HandIndex;
	if (bCafeLayout) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::TileSelect);
	// Recompute legal directions for the newly selected tile.
	RefreshFromReplicatedState();
	SetFeedbackText(bCafeLayout ? FString() : FString::Printf(TEXT("Selected tile %d"), HandIndex), bCafeLayout);
	if (HandButtonBox)
	{
		RebuildHandButtons();
	}
	return true;
}

bool UDominoPrototypeHUDWidget::RequestPlayLeft()
{
	return RoutePlay(true);
}

bool UDominoPrototypeHUDWidget::RequestPlayRight()
{
	return RoutePlay(false);
}

bool UDominoPrototypeHUDWidget::RequestPass()
{
	if (!CanRouteGameplayAction())
	{
		return false;
	}
	LastRoutedAction = EDominoPrototypeHUDAction::Pass;
	OwningDominoController->RequestPassFromHUD();
	return true;
}

bool UDominoPrototypeHUDWidget::RequestVoteYes()
{
	if (!CanRouteVote())
	{
		return false;
	}
	LastRoutedAction = EDominoPrototypeHUDAction::VoteYes;
	OwningDominoController->RequestExtensionVoteFromHUD(
		static_cast<int32>(EDominoExtensionVote::Yes));
	return true;
}

bool UDominoPrototypeHUDWidget::RequestVoteNo()
{
	if (!CanRouteVote())
	{
		return false;
	}
	LastRoutedAction = EDominoPrototypeHUDAction::VoteNo;
	OwningDominoController->RequestExtensionVoteFromHUD(
		static_cast<int32>(EDominoExtensionVote::No));
	return true;
}

bool UDominoPrototypeHUDWidget::RequestStartMatch()
{
	if (!OwningDominoController
		|| !OwningDominoController->IsLocalController()
		|| !OwningDominoController->HasAuthority()
		|| !DominoGameState
		|| !DominoGameState->bCanStartMatch)
	{
		SetFeedbackText(TEXT("Four seated players are required"));
		return false;
	}
	LastRoutedAction = EDominoPrototypeHUDAction::StartMatch;
	OwningDominoController->RequestStartMatchFromHUD(3);
	return true;
}

bool UDominoPrototypeHUDWidget::RequestVsComputer()
{
	if (!OwningDominoController
		|| !OwningDominoController->IsLocalController()
		|| !OwningDominoController->HasAuthority()
		|| !DominoGameState
		|| !DominoGameState->bCanStartVsComputer)
	{
		SetFeedbackText(TEXT("VS COMPUTER requires exactly one human in the lobby"));
		return false;
	}
	LastRoutedAction = EDominoPrototypeHUDAction::VsComputer;
	OwningDominoController->RequestStartVsComputerFromHUD(3);
	return true;
}

bool UDominoPrototypeHUDWidget::RequestToggleView()
{
	if (!OwningDominoController || !OwningDominoController->IsLocalController())
	{
		return false;
	}
	OwningDominoController->ToggleViewMode();
	RefreshFromReplicatedState();
	return true;
}

void UDominoPrototypeHUDWidget::SetFeedbackText(
	const FString& Message,
	bool bSuccess)
{
	FeedbackText = bSuccess
		? FString::Printf(TEXT("OK: %s"), *Message)
		: Message;
	bFeedbackWasSuccessful = bSuccess;
	FeedbackUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + 2.5f : 0.f;
	if (bCafeLayout && !bSuccess) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::InvalidAction);
	if (FeedbackTextBlock)
	{
		FeedbackTextBlock->SetText(FText::FromString(FeedbackText));
		FeedbackTextBlock->SetColorAndOpacity(bSuccess
			? FSlateColor(FLinearColor(0.2f, 0.8f, 0.2f, 1.0f))
			: FSlateColor(FLinearColor(1.0f, 0.35f, 0.2f, 1.0f)));
	}
}

// ---------------------------------------------------------------------------
// Query accessors
// ---------------------------------------------------------------------------

bool UDominoPrototypeHUDWidget::IsInitializedForPlayer() const
{
	return OwningDominoController && DominoGameState && DominoPlayerState;
}

bool UDominoPrototypeHUDWidget::IsGameplayInputEnabled() const
{
	return bGameplayInputEnabled;
}

bool UDominoPrototypeHUDWidget::IsVotePanelVisible() const
{
	return bVotePanelVisible;
}

bool UDominoPrototypeHUDWidget::IsLocalPlayerTurn() const
{
	return bLocalPlayerTurn;
}

bool UDominoPrototypeHUDWidget::IsPlayLeftLegal() const
{
	return bPlayLeftLegal;
}

bool UDominoPrototypeHUDWidget::IsPlayRightLegal() const
{
	return bPlayRightLegal;
}

bool UDominoPrototypeHUDWidget::IsPassRequired() const
{
	return bPassRequired;
}

int32 UDominoPrototypeHUDWidget::GetSelectedHandIndex() const
{
	return SelectedHandIndex;
}

int32 UDominoPrototypeHUDWidget::GetDisplayedPublicHandCount(int32 SeatIndex) const
{
	return DisplayedPublicHandCounts.IsValidIndex(SeatIndex)
		? DisplayedPublicHandCounts[SeatIndex]
		: INDEX_NONE;
}

const TArray<FDominoTile>& UDominoPrototypeHUDWidget::GetDisplayedPrivateHand() const
{
	return DisplayedPrivateHand;
}

EDominoPrototypeHUDAction UDominoPrototypeHUDWidget::GetLastRoutedAction() const
{
	return LastRoutedAction;
}

const FString& UDominoPrototypeHUDWidget::GetLobbySummaryText() const
{
	return LobbySummaryText;
}

const FString& UDominoPrototypeHUDWidget::GetGameSummaryText() const
{
	return GameSummaryText;
}

const FString& UDominoPrototypeHUDWidget::GetSeatSummaryText() const
{
	return SeatSummaryText;
}

const FString& UDominoPrototypeHUDWidget::GetPrivateHandSummaryText() const
{
	return PrivateHandSummaryText;
}

const FString& UDominoPrototypeHUDWidget::GetTimerSummaryText() const
{
	return TimerSummaryText;
}

const FString& UDominoPrototypeHUDWidget::GetFeedbackText() const
{
	return FeedbackText;
}

FString UDominoPrototypeHUDWidget::GetDisplayedSeatPanelText(int32 SeatIndex) const
{
	return SeatPanelTextBlocks.IsValidIndex(SeatIndex) && SeatPanelTextBlocks[SeatIndex]
		? SeatPanelTextBlocks[SeatIndex]->GetText().ToString()
		: FString();
}

const FString& UDominoPrototypeHUDWidget::GetTurnIndicatorText() const
{
	return TurnIndicatorText;
}

const FString& UDominoPrototypeHUDWidget::GetTimerModeLabel() const
{
	return TimerModeLabel;
}

const FString& UDominoPrototypeHUDWidget::GetScorePanelText() const
{
	return ScorePanelText;
}

// ---------------------------------------------------------------------------
// Internal routing helpers
// ---------------------------------------------------------------------------

bool UDominoPrototypeHUDWidget::CanRouteGameplayAction()
{
	if (!OwningDominoController || !OwningDominoController->IsLocalController())
	{
		SetFeedbackText(TEXT("Local player controller unavailable"));
		return false;
	}
	if (!DominoGameState
		|| DominoGameState->GameplayPhase == EDominoGameplayPhase::MatchComplete)
	{
		SetFeedbackText(TEXT("Gameplay input disabled"));
		return false;
	}
	if (!DominoPlayerState
		|| DominoPlayerState->SeatIndex != DominoGameState->CurrentPlayerIndex)
	{
		SetFeedbackText(TEXT("Not your turn"));
		return false;
	}
	if (!bGameplayInputEnabled)
	{
		SetFeedbackText(TEXT("Action unavailable in the current phase"));
		return false;
	}
	return true;
}

bool UDominoPrototypeHUDWidget::CanRouteVote()
{
	if (!OwningDominoController || !OwningDominoController->IsLocalController())
	{
		SetFeedbackText(TEXT("Local player controller unavailable"));
		return false;
	}
	if (!bVotePanelVisible)
	{
		SetFeedbackText(TEXT("Extension vote is not active"));
		return false;
	}
	return true;
}

bool UDominoPrototypeHUDWidget::RoutePlay(bool bLeftSide)
{
	if (!CanRouteGameplayAction())
	{
		return false;
	}
	if (!DisplayedPrivateHand.IsValidIndex(SelectedHandIndex))
	{
		SelectedHandIndex = INDEX_NONE;
		SetFeedbackText(TEXT("Select a tile"));
		return false;
	}

	LastRoutedAction = bLeftSide
		? EDominoPrototypeHUDAction::PlayLeft
		: EDominoPrototypeHUDAction::PlayRight;
	const int32 RequestedIndex = SelectedHandIndex;
	if (bCafeLayout)
	{
		bPlacementRequestPending = true;
		SelectedHandIndex = INDEX_NONE;
		RefreshFromReplicatedState();
	}
	OwningDominoController->RequestPlayTileFromHUD(
		RequestedIndex,
		static_cast<int32>(bLeftSide
			? EDominoBoardSide::Left
			: EDominoBoardSide::Right));
	return true;
}

// ---------------------------------------------------------------------------
// Button handlers
// ---------------------------------------------------------------------------

void UDominoPrototypeHUDWidget::HandlePlayLeftClicked()
{
	if (bCafeLayout) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
	RequestPlayLeft();
}

void UDominoPrototypeHUDWidget::HandlePlayRightClicked()
{
	if (bCafeLayout) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
	RequestPlayRight();
}

void UDominoPrototypeHUDWidget::HandlePassClicked()
{
	RequestPass();
}

void UDominoPrototypeHUDWidget::HandleVoteYesClicked()
{
	if (bCafeLayout) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
	RequestVoteYes();
}

void UDominoPrototypeHUDWidget::HandleVoteNoClicked()
{
	if (bCafeLayout) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
	RequestVoteNo();
}

void UDominoPrototypeHUDWidget::HandleStartMatchClicked()
{
	if (bCafeLayout) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
	RequestStartMatch();
}

void UDominoPrototypeHUDWidget::HandleVsComputerClicked()
{
	if (bCafeLayout) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
	RequestVsComputer();
}

void UDominoPrototypeHUDWidget::HandleViewModeClicked()
{
	if (bCafeLayout) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
	RequestToggleView();
}
