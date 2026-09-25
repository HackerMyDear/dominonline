// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPrototypeHUDWidget.h"

#include "DominoBoard.h"
#include "DominoExtensionVoteRules.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBox.h"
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
	if (ViewModeButton && OwningDominoController)
	{
		if (UTextBlock* Label = Cast<UTextBlock>(ViewModeButton->GetContent()))
		{
			Label->SetText(FText::FromString(
				OwningDominoController->GetViewMode() == EDominoViewMode::ClassicTable
					? TEXT("Seated View") : TEXT("Table View")));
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
		DisplayedPublicHandCounts = DominoGameState->PublicSeatHandCounts;

		// --- Phase / turn ---
		const int32 LocalSeat = DominoPlayerState ? DominoPlayerState->SeatIndex : INDEX_NONE;
		const bool bInputPhase =
			DominoGameState->GameplayPhase == EDominoGameplayPhase::WaitingForOpeningMove
			|| DominoGameState->GameplayPhase == EDominoGameplayPhase::TurnInProgress;

		bGameplayInputEnabled = bInputPhase
			&& LocalSeat >= 0 && LocalSeat < 4
			&& LocalSeat == DominoGameState->CurrentPlayerIndex;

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

			if (bBot)
			{
				SeatSummaryText += FString::Printf(
					TEXT("Seat %d | Team %s | BOT | Tiles %d%s%s"),
					SeatIdx,
					TeamIndex == 0 ? TEXT("A") : TEXT("B"),
					PublicCount,
					bOccupied ? TEXT("") : TEXT(" (disconnected seat)"),
					SeatIdx < 3 ? TEXT("\n") : TEXT(""));
			}
			else
			{
				SeatSummaryText += FString::Printf(
					TEXT("Seat %d | Team %s | %s | %s | Human | Tiles %d%s%s"),
					SeatIdx,
					TeamIndex == 0 ? TEXT("A") : TEXT("B"),
					bOccupied ? TEXT("Occupied") : TEXT("Free"),
					bConnected ? TEXT("Connected") : TEXT("Disconnected"),
					PublicCount,
					bIsLocalSeat ? TEXT(" [You]") : TEXT(""),
					SeatIdx < 3 ? TEXT("\n") : TEXT(""));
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
	}

	if (bHandChanged && HandButtonBox)
	{
		RebuildHandButtons();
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
			TileSlot->SetPadding(FMargin(4.0f, 2.0f));
		}
	}
}

// ---------------------------------------------------------------------------
// Widget tree construction
// ---------------------------------------------------------------------------

void UDominoPrototypeHUDWidget::BuildWidgetTree()
{
	UScrollBox* RootScroll = WidgetTree->ConstructWidget<UScrollBox>(
		UScrollBox::StaticClass(), TEXT("PrototypeHUDRoot"));
	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("PrototypeHUDContent"));
	RootScroll->AddChild(Content);
	WidgetTree->RootWidget = RootScroll;

	// Helper to add a labelled text block to the vertical layout.
	auto AddText = [this, Content](const FName Name, FLinearColor Color = FLinearColor::White) -> UTextBlock*
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(), Name);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetAutoWrapText(true);
		Content->AddChildToVerticalBox(Text)->SetPadding(FMargin(8.0f, 3.0f));
		return Text;
	};

	auto AddHRule = [this, Content]()
	{
		// A short spacer text block to visually separate sections.
		UTextBlock* Spacer = WidgetTree->ConstructWidget<UTextBlock>();
		Spacer->SetText(FText::FromString(TEXT("─────────────────────")));
		Spacer->SetColorAndOpacity(FSlateColor(FLinearColor(0.3f, 0.3f, 0.3f, 1.0f)));
		Content->AddChildToVerticalBox(Spacer);
	};

	auto AddButton = [this](UHorizontalBox* Row, const FName Name, const TCHAR* Label)
		-> UButton*
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(
			UButton::StaticClass(), Name);
		UTextBlock* ButtonLabel = WidgetTree->ConstructWidget<UTextBlock>();
		ButtonLabel->SetText(FText::FromString(Label));
		ButtonLabel->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
		Button->SetContent(ButtonLabel);
		UHorizontalBoxSlot* ButtonSlot = Row->AddChildToHorizontalBox(Button);
		if (ButtonSlot)
		{
			ButtonSlot->SetPadding(FMargin(4.0f, 2.0f));
		}
		return Button;
	};

	// Turn indicator (big, prominent).
	TurnIndicatorTextBlock = AddText(TEXT("TurnIndicator"),
		FLinearColor(0.85f, 0.85f, 0.85f, 1.0f));
	FSlateFontInfo TurnFont = TurnIndicatorTextBlock->GetFont();
	TurnFont.Size = 24;
	TurnIndicatorTextBlock->SetFont(TurnFont);

	AddHRule();

	// Phase + timer on one line.
	PhaseTextBlock = AddText(TEXT("PhaseStatus"),
		FLinearColor(0.75f, 0.80f, 1.00f, 1.0f));
	TimerTextBlock = AddText(TEXT("TimerStatus"),
		FLinearColor(1.00f, 0.65f, 0.05f, 1.0f));

	AddHRule();

	// Score panel.
	ScorePanelTextBlock = AddText(TEXT("ScorePanel"),
		FLinearColor(0.90f, 0.90f, 0.90f, 1.0f));

	AddHRule();

	// Board state.
	BoardTextBlock = AddText(TEXT("BoardState"),
		FLinearColor(0.85f, 0.75f, 0.95f, 1.0f));

	AddHRule();

	// Seat overview.
	SeatTextBlock = AddText(TEXT("SeatStatus"),
		FLinearColor(0.80f, 0.80f, 0.80f, 1.0f));

	AddHRule();

	// Hand section.
	HandTextBlock = AddText(TEXT("HandStatus"),
		FLinearColor(0.95f, 0.90f, 0.75f, 1.0f));

	HandButtonBox = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("HandButtons"));
	Content->AddChildToVerticalBox(HandButtonBox);

	// Legal placement hint line (under the hand).
	LegalMoveTextBlock = AddText(TEXT("LegalMoveHint"),
		FLinearColor(0.75f, 0.95f, 0.75f, 1.0f));

	// Pass state label.
	PassStateTextBlock = AddText(TEXT("PassState"),
		FLinearColor(1.0f, 0.45f, 0.1f, 1.0f));

	AddHRule();

	// Action row: Play Left, Play Right, Pass.
	UHorizontalBox* ActionRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ActionButtons"));
	Content->AddChildToVerticalBox(ActionRow);
	PlayLeftButton  = AddButton(ActionRow, TEXT("PlayLeft"),   TEXT("Play Left"));
	PlayRightButton = AddButton(ActionRow, TEXT("PlayRight"),  TEXT("Play Right"));
	PassButton      = AddButton(ActionRow, TEXT("Pass"),       TEXT("Pass"));
	StartMatchButton = AddButton(ActionRow, TEXT("StartMatch"), TEXT("Start Match"));
	VsComputerButton = AddButton(ActionRow, TEXT("VsComputer"), TEXT("VS COMPUTER"));

	PlayLeftButton->OnClicked.AddDynamic(
		this, &UDominoPrototypeHUDWidget::HandlePlayLeftClicked);
	PlayRightButton->OnClicked.AddDynamic(
		this, &UDominoPrototypeHUDWidget::HandlePlayRightClicked);
	PassButton->OnClicked.AddDynamic(
		this, &UDominoPrototypeHUDWidget::HandlePassClicked);
	StartMatchButton->OnClicked.AddDynamic(
		this, &UDominoPrototypeHUDWidget::HandleStartMatchClicked);
	VsComputerButton->OnClicked.AddDynamic(
		this, &UDominoPrototypeHUDWidget::HandleVsComputerClicked);
	// Keep this control inside the HUD's narrow hit-test region, even when the
	// gameplay action row extends visually beyond it.
	UHorizontalBox* ViewRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ViewModeRow"));
	Content->AddChildToVerticalBox(ViewRow);
	ViewModeButton = AddButton(ViewRow, TEXT("ViewMode"), TEXT("Seated View"));
	ViewModeButton->OnClicked.AddDynamic(
		this, &UDominoPrototypeHUDWidget::HandleViewModeClicked);

	AddHRule();

	// Vote panel (hidden by default).
	VotePanel = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ExtensionVotePanel"));
	Content->AddChildToVerticalBox(VotePanel);
	VotePromptTextBlock = WidgetTree->ConstructWidget<UTextBlock>();
	VotePromptTextBlock->SetText(FText::FromString(TEXT("Extend match?")));
	VotePromptTextBlock->SetColorAndOpacity(
		FSlateColor(FLinearColor(0.2f, 0.6f, 1.0f, 1.0f)));
	VotePanel->AddChildToHorizontalBox(VotePromptTextBlock);
	UButton* YesButton = AddButton(VotePanel, TEXT("VoteYes"), TEXT("YES"));
	UButton* NoButton  = AddButton(VotePanel, TEXT("VoteNo"),  TEXT("NO"));
	YesButton->OnClicked.AddDynamic(
		this, &UDominoPrototypeHUDWidget::HandleVoteYesClicked);
	NoButton->OnClicked.AddDynamic(
		this, &UDominoPrototypeHUDWidget::HandleVoteNoClicked);

	AddHRule();

	// Feedback and legacy summary blocks (kept for existing test assertions).
	FeedbackTextBlock = AddText(TEXT("Feedback"));

	// Hidden legacy blocks for test compatibility — not shown prominently.
	LobbyTextBlock = AddText(TEXT("LobbyStatus"),
		FLinearColor(0.6f, 0.6f, 0.6f, 1.0f));
	GameTextBlock  = AddText(TEXT("GameStatus"),
		FLinearColor(0.6f, 0.6f, 0.6f, 1.0f));
	GameTextBlock->SetVisibility(ESlateVisibility::Collapsed);

	RefreshFromReplicatedState();
	RebuildHandButtons();
}

// ---------------------------------------------------------------------------
// Public interaction API
// ---------------------------------------------------------------------------

bool UDominoPrototypeHUDWidget::TrySelectHandIndex(int32 HandIndex)
{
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

	SelectedHandIndex = HandIndex;
	// Recompute legal directions for the newly selected tile.
	RefreshFromReplicatedState();
	SetFeedbackText(FString::Printf(TEXT("Selected tile %d"), HandIndex));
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
	OwningDominoController->RequestPlayTileFromHUD(
		SelectedHandIndex,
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
	RequestPlayLeft();
}

void UDominoPrototypeHUDWidget::HandlePlayRightClicked()
{
	RequestPlayRight();
}

void UDominoPrototypeHUDWidget::HandlePassClicked()
{
	RequestPass();
}

void UDominoPrototypeHUDWidget::HandleVoteYesClicked()
{
	RequestVoteYes();
}

void UDominoPrototypeHUDWidget::HandleVoteNoClicked()
{
	RequestVoteNo();
}

void UDominoPrototypeHUDWidget::HandleStartMatchClicked()
{
	RequestStartMatch();
}

void UDominoPrototypeHUDWidget::HandleVsComputerClicked()
{
	RequestVsComputer();
}

void UDominoPrototypeHUDWidget::HandleViewModeClicked()
{
	RequestToggleView();
}
