// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPrototypeHUDWidget.h"

#include "DominoBoard.h"
#include "DominoExtensionVoteRules.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

namespace DominoPrototypeHUDPrivate
{
	FString GameplayPhaseText(EDominoGameplayPhase Phase)
	{
		switch (Phase)
		{
		case EDominoGameplayPhase::WaitingForPlayers: return TEXT("Waiting For Players");
		case EDominoGameplayPhase::PreparingSet: return TEXT("Preparing Set");
		case EDominoGameplayPhase::Dealing: return TEXT("Dealing");
		case EDominoGameplayPhase::WaitingForOpeningMove: return TEXT("Opening Move");
		case EDominoGameplayPhase::TurnInProgress: return TEXT("Turn In Progress");
		case EDominoGameplayPhase::ResolvingHand: return TEXT("Resolving Hand");
		case EDominoGameplayPhase::SetComplete: return TEXT("Set Complete");
		case EDominoGameplayPhase::ExtensionVote: return TEXT("Extension Vote");
		case EDominoGameplayPhase::MatchComplete: return TEXT("Match Complete");
		default: return TEXT("Unknown");
		}
	}

	FString TimerModeText(EDominoPublicTimerMode Mode)
	{
		switch (Mode)
		{
		case EDominoPublicTimerMode::NormalMove: return TEXT("Move");
		case EDominoPublicTimerMode::Pass: return TEXT("Pass");
		default: return TEXT("None");
		}
	}

	FString PipText(int32 Pip)
	{
		return Pip == INDEX_NONE ? TEXT("-") : FString::FromInt(Pip);
	}
}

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
	SetBackgroundColor(bSelected
		? FLinearColor(0.95f, 0.75f, 0.15f, 1.0f)
		: FLinearColor::White);

	UTextBlock* LabelWidget = NewObject<UTextBlock>(this);
	LabelWidget->SetText(Label);
	SetContent(LabelWidget);
}

void UDominoPrototypeTileButton::HandleClicked()
{
	if (OwnerWidget)
	{
		OwnerWidget->TrySelectHandIndex(HandIndex);
	}
}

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

	const TArray<FDominoTile> NewPrivateHand = DominoPlayerState
		? DominoPlayerState->PrivateHand
		: TArray<FDominoTile>{};
	const bool bHandChanged = DisplayedPrivateHand != NewPrivateHand;
	if (bHandChanged)
	{
		DisplayedPrivateHand = NewPrivateHand;
		SelectedHandIndex = INDEX_NONE;
	}

	PrivateHandSummaryText.Reset();
	for (int32 HandIndex = 0; HandIndex < DisplayedPrivateHand.Num(); ++HandIndex)
	{
		if (HandIndex > 0)
		{
			PrivateHandSummaryText += TEXT("   ");
		}
		const FDominoTile& Tile = DisplayedPrivateHand[HandIndex];
		PrivateHandSummaryText += FString::Printf(
			TEXT("%d | %d"),
			Tile.Left,
			Tile.Right);
	}

	if (DominoGameState)
	{
		DisplayedPublicHandCounts = DominoGameState->PublicSeatHandCounts;
		LobbySummaryText = FString::Printf(
			TEXT("Lobby players: %d / 4    Can start: %s"),
			DominoGameState->LobbyPlayerCount,
			DominoGameState->bCanStartMatch ? TEXT("Yes") : TEXT("No"));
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
			*DominoPrototypeHUDPrivate::TimerModeText(
				DominoGameState->CurrentTimerMode),
			DominoGameState->CurrentTimerDurationSeconds);

		SeatSummaryText.Reset();
		for (int32 SeatIndex = 0; SeatIndex < 4; ++SeatIndex)
		{
			const bool bOccupied = DominoGameState->PublicSeatOccupied.IsValidIndex(SeatIndex)
				&& DominoGameState->PublicSeatOccupied[SeatIndex];
			const bool bConnected = DominoGameState->PublicSeatConnected.IsValidIndex(SeatIndex)
				&& DominoGameState->PublicSeatConnected[SeatIndex];
			const bool bBot = DominoGameState->PublicSeatBotControlled.IsValidIndex(SeatIndex)
				&& DominoGameState->PublicSeatBotControlled[SeatIndex];
			const int32 TeamIndex = DominoGameState->PublicSeatTeamIndices.IsValidIndex(SeatIndex)
				? DominoGameState->PublicSeatTeamIndices[SeatIndex]
				: SeatIndex % 2;
			const int32 PublicCount = DisplayedPublicHandCounts.IsValidIndex(SeatIndex)
				? DisplayedPublicHandCounts[SeatIndex]
				: 0;
			SeatSummaryText += FString::Printf(
				TEXT("Seat %d | Team %s | %s | %s | %s | Tiles %d%s"),
				SeatIndex,
				TeamIndex == 0 ? TEXT("A") : TEXT("B"),
				bOccupied ? TEXT("Occupied") : TEXT("Free"),
				bConnected ? TEXT("Connected") : TEXT("Disconnected"),
				bBot ? TEXT("Bot") : TEXT("Human"),
				PublicCount,
				SeatIndex < 3 ? TEXT("\n") : TEXT(""));
		}

		const int32 LocalSeat = DominoPlayerState
			? DominoPlayerState->SeatIndex
			: INDEX_NONE;
		const bool bInputPhase =
			DominoGameState->GameplayPhase == EDominoGameplayPhase::WaitingForOpeningMove
			|| DominoGameState->GameplayPhase == EDominoGameplayPhase::TurnInProgress;
		bGameplayInputEnabled = bInputPhase
			&& LocalSeat != INDEX_NONE
			&& LocalSeat == DominoGameState->CurrentPlayerIndex;
		bVotePanelVisible =
			DominoGameState->GameplayPhase == EDominoGameplayPhase::ExtensionVote
			&& DominoGameState->bExtensionVoteActive;

		if (DominoGameState->CurrentTimerMode != EDominoPublicTimerMode::None)
		{
			float Remaining = FMath::Max(0.0f, DominoGameState->ServerTimerEndTime - DominoGameState->GetServerWorldTimeSeconds());
			TimerSummaryText = FString::Printf(TEXT("Timer: %.1f sec (%s)"), Remaining, DominoGameState->CurrentTimerMode == EDominoPublicTimerMode::Pass ? TEXT("Pass") : TEXT("Turn"));
		}
		else
		{
			TimerSummaryText = TEXT("");
		}
	}
	else
	{
		DisplayedPublicHandCounts.Reset();
		LobbySummaryText = TEXT("Waiting for replicated lobby state");
		GameSummaryText = TEXT("Waiting for replicated game state");
		SeatSummaryText.Reset();
		bGameplayInputEnabled = false;
		bVotePanelVisible = false;
		TimerSummaryText = TEXT("");
	}

	if (LobbyTextBlock)
	{
		LobbyTextBlock->SetText(FText::FromString(LobbySummaryText));
		GameTextBlock->SetText(FText::FromString(GameSummaryText));
				SeatTextBlock->SetText(FText::FromString(SeatSummaryText));
		TimerTextBlock->SetText(FText::FromString(TimerSummaryText));
		HandTextBlock->SetText(FText::FromString(
			FString::Printf(TEXT("Your hand: %s"), *PrivateHandSummaryText)));
		PlayLeftButton->SetIsEnabled(bGameplayInputEnabled && SelectedHandIndex != INDEX_NONE);
		PlayRightButton->SetIsEnabled(bGameplayInputEnabled && SelectedHandIndex != INDEX_NONE);
		PassButton->SetIsEnabled(bGameplayInputEnabled);
		VotePanel->SetVisibility(bVotePanelVisible
			? ESlateVisibility::Visible
			: ESlateVisibility::Collapsed);
		VotePromptTextBlock->SetText(FText::FromString(FString::Printf(
			TEXT("Extend match to %d wins?"),
			DominoGameState ? DominoGameState->ProposedMatchTarget : 0)));
		const bool bHostCanStart = OwningDominoController
			&& OwningDominoController->IsLocalController()
			&& OwningDominoController->HasAuthority()
			&& DominoGameState
			&& DominoGameState->bCanStartMatch;
		StartMatchButton->SetVisibility(
			OwningDominoController
				&& OwningDominoController->HasAuthority()
				&& DominoGameState
				&& DominoGameState->GameplayPhase == EDominoGameplayPhase::WaitingForPlayers
				? ESlateVisibility::Visible
				: ESlateVisibility::Collapsed);
		StartMatchButton->SetIsEnabled(bHostCanStart);
	}

	if (bHandChanged && HandButtonBox)
	{
		RebuildHandButtons();
	}
}

bool UDominoPrototypeHUDWidget::TrySelectHandIndex(int32 HandIndex)
{
	if (!DisplayedPrivateHand.IsValidIndex(HandIndex))
	{
		SelectedHandIndex = INDEX_NONE;
		SetFeedbackText(TEXT("Select a valid tile"));
		if (HandButtonBox)
		{
			RebuildHandButtons();
		}
		return false;
	}

	SelectedHandIndex = HandIndex;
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

const FString& UDominoPrototypeHUDWidget::GetFeedbackText() const
{
	return FeedbackText;
}

void UDominoPrototypeHUDWidget::BuildWidgetTree()
{
	UScrollBox* RootScroll = WidgetTree->ConstructWidget<UScrollBox>(
		UScrollBox::StaticClass(), TEXT("PrototypeHUDRoot"));
	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("PrototypeHUDContent"));
	RootScroll->AddChild(Content);
	WidgetTree->RootWidget = RootScroll;

	auto AddText = [this, Content](const FName Name) -> UTextBlock*
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(), Name);
		Content->AddChildToVerticalBox(Text);
		return Text;
	};
	auto AddButton = [this](UHorizontalBox* Row, const FName Name, const TCHAR* Label)
		-> UButton*
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(
			UButton::StaticClass(), Name);
		UTextBlock* ButtonLabel = WidgetTree->ConstructWidget<UTextBlock>();
		ButtonLabel->SetText(FText::FromString(Label));
		Button->SetContent(ButtonLabel);
		Row->AddChildToHorizontalBox(Button);
		return Button;
	};

	LobbyTextBlock = AddText(TEXT("LobbyStatus"));
	GameTextBlock = AddText(TEXT("GameStatus"));
	SeatTextBlock = AddText(TEXT("SeatStatus"));
	HandTextBlock = AddText(TEXT("HandStatus"));
	TimerTextBlock = AddText(TEXT("TimerStatus"));
	HandButtonBox = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("HandButtons"));
	Content->AddChildToVerticalBox(HandButtonBox);

	UHorizontalBox* ActionRow = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ActionButtons"));
	Content->AddChildToVerticalBox(ActionRow);
	PlayLeftButton = AddButton(ActionRow, TEXT("PlayLeft"), TEXT("Play Left"));
	PlayRightButton = AddButton(ActionRow, TEXT("PlayRight"), TEXT("Play Right"));
	PassButton = AddButton(ActionRow, TEXT("Pass"), TEXT("Pass"));
	StartMatchButton = AddButton(ActionRow, TEXT("StartMatch"), TEXT("Start Match"));
	PlayLeftButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandlePlayLeftClicked);
	PlayRightButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandlePlayRightClicked);
	PassButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandlePassClicked);
	StartMatchButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleStartMatchClicked);

	VotePanel = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ExtensionVotePanel"));
	Content->AddChildToVerticalBox(VotePanel);
	VotePromptTextBlock = WidgetTree->ConstructWidget<UTextBlock>();
	VotePromptTextBlock->SetText(FText::FromString(TEXT("Extend match?")));
	VotePanel->AddChildToHorizontalBox(VotePromptTextBlock);
	UButton* YesButton = AddButton(VotePanel, TEXT("VoteYes"), TEXT("YES"));
	UButton* NoButton = AddButton(VotePanel, TEXT("VoteNo"), TEXT("NO"));
	YesButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleVoteYesClicked);
	NoButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleVoteNoClicked);

	FeedbackTextBlock = AddText(TEXT("Feedback"));
	RefreshFromReplicatedState();
	RebuildHandButtons();
}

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
			FText::FromString(FString::Printf(TEXT("%d | %d"), Tile.Left, Tile.Right)),
			HandIndex == SelectedHandIndex);
		TileButton->SetIsEnabled(
			DominoGameState
			&& DominoGameState->GameplayPhase != EDominoGameplayPhase::MatchComplete);
		HandButtonBox->AddChildToHorizontalBox(TileButton);
	}
}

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

const FString& UDominoPrototypeHUDWidget::GetTimerSummaryText() const
{
	return TimerSummaryText;
}
