// Main menu club panels: the play record and achievement badges.
#include "DominoMainMenuWidget.h"
#include "DominoAchievements.h"
#include "DominoDailyTasks.h"
#include "DominonlineDailySubsystem.h"
#include "Engine/GameInstance.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "DominoDailyPuzzle.h"
#include "DominoTileFaceWidget.h"
#include "DominoPlayerStats.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UDominoMainMenuWidget::BuildClubControls(UVerticalBox* ScrollContent)
{
	using namespace DominoPresentationStyle;
	AchievementControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AchievementControls"));
	ScrollContent->AddChildToVerticalBox(AchievementControls)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	auto Line = [&](UVerticalBox* Parent, FName Name, int32 Size, const FLinearColor& Tint)
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Text(Block, Size, Tint); Block->SetAutoWrapText(true);
		Parent->AddChildToVerticalBox(Block);
		return Block;
	};
	// A small gold "+coins" button carrying its key; hidden until there is something to collect.
	auto ClaimButton = [&](UHorizontalBox* Parent, FName Name, const FString& Key)
	{
		UDominoFriendRoomButton* Claim = WidgetTree->ConstructWidget<UDominoFriendRoomButton>(UDominoFriendRoomButton::StaticClass(), Name);
		Button(Claim, true); Claim->InitializeRoom(Key);
		UTextBlock* Caption = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *(Name.ToString() + TEXT("Label")));
		Text(Caption, 17, OnGold); Caption->SetJustification(ETextJustify::Center); Caption->SetColorAndOpacity(FSlateColor::UseForeground());
		Claim->SetContent(Caption);
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetMinDesiredWidth(112.f); Size->SetMinDesiredHeight(56.f); Size->SetContent(Claim);
		UHorizontalBoxSlot* ClaimSlot = Parent->AddChildToHorizontalBox(Size);
		ClaimSlot->SetVerticalAlignment(VAlign_Center); ClaimSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		Claim->SetVisibility(ESlateVisibility::Collapsed);
		return Claim;
	};
	UBorder* StatsCard = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("StatsCard"));
	GlassPanel(StatsCard, true); StatsCard->SetPadding(FMargin(16.f, 12.f));
	AchievementControls->AddChildToVerticalBox(StatsCard)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	UVerticalBox* StatsBody = WidgetTree->ConstructWidget<UVerticalBox>();
	StatsCard->SetContent(StatsBody);
	BrandText(Line(StatsBody, TEXT("StatsHeading"), 22, AntiqueGold), 22);
	StatsSummaryText = Line(StatsBody, TEXT("StatsSummary"), 19, Ivory);

	AchievementRows.Reset(); AchievementStatusTexts.Reset();
	for (int32 Index = 0; Index < DominoAchievements::Count(); ++Index)
	{
		const FDominoAchievement& Badge = DominoAchievements::Get(Index);
		UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("Achievement_%s"), Badge.Key));
		GlassPanel(Row, true); Row->SetPadding(FMargin(14.f, 8.f));
		AchievementControls->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 3.f));
		UHorizontalBox* Face = WidgetTree->ConstructWidget<UHorizontalBox>();
		Row->SetContent(Face);
		UVerticalBox* Words = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* WordsSlot = Face->AddChildToHorizontalBox(Words);
		WordsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); WordsSlot->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Title = Line(Words, NAME_None, 19, Ivory); BrandText(Title, 19); Title->SetText(DominoText::Text(Badge.Title));
		Line(Words, NAME_None, 15, Muted)->SetText(DominoText::Text(Badge.Description));
		UTextBlock* Status = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("AchievementStatus_%s"), Badge.Key));
		Text(Status, 17, Muted); Status->SetJustification(ETextJustify::Right);
		UHorizontalBoxSlot* StatusSlot = Face->AddChildToHorizontalBox(Status);
		StatusSlot->SetVerticalAlignment(VAlign_Center); StatusSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		UDominoFriendRoomButton* Claim = ClaimButton(Face, *FString::Printf(TEXT("AchievementClaim_%s"), Badge.Key), Badge.Key);
		Claim->OnRoomChosen.AddDynamic(this, &UDominoMainMenuWidget::HandleAchievementClaimChosen);
		AchievementRows.Add(Row); AchievementStatusTexts.Add(Status); AchievementClaimButtons.Add(Claim);
	}
	AchievementControls->SetVisibility(ESlateVisibility::Collapsed);

	// Daily: seven-day bonus ladder, then today's three tasks.
	DailyControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DailyControls"));
	ScrollContent->AddChildToVerticalBox(DailyControls)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	DailyMessageText = Line(DailyControls, TEXT("DailyMessage"), 18, Secondary);
	UHorizontalBox* Ladder = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("DailyLadder"));
	DailyControls->AddChildToVerticalBox(Ladder)->SetPadding(FMargin(0.f, 8.f));
	DailyLadderCells.Reset(); DailyLadderTexts.Reset();
	for (int32 Day = 1; Day <= 7; ++Day)
	{
		UBorder* Cell = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("DailyDay%d"), Day));
		GlassPanel(Cell, true); Cell->SetPadding(FMargin(4.f, 8.f));
		UHorizontalBoxSlot* CellSlot = Ladder->AddChildToHorizontalBox(Cell);
		CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); CellSlot->SetPadding(FMargin(2.f, 0.f));
		UTextBlock* CellText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("DailyDayText%d"), Day));
		Text(CellText, 15, Ivory); CellText->SetJustification(ETextJustify::Center);
		Cell->SetContent(CellText);
		DailyLadderCells.Add(Cell); DailyLadderTexts.Add(CellText);
	}
	DailyClaimButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("DailyClaim"));
	Button(DailyClaimButton, true);
	DailyClaimLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DailyClaimLabel"));
	Text(DailyClaimLabel, 22, OnGold); DailyClaimLabel->SetJustification(ETextJustify::Center);
	DailyClaimLabel->SetColorAndOpacity(FSlateColor::UseForeground());
	DailyClaimButton->SetContent(DailyClaimLabel);
	USizeBox* ClaimSize = WidgetTree->ConstructWidget<USizeBox>(); ClaimSize->SetMinDesiredHeight(72.f); ClaimSize->SetContent(DailyClaimButton);
	DailyControls->AddChildToVerticalBox(ClaimSize)->SetPadding(FMargin(0.f, 4.f, 0.f, 14.f));
	DailyClaimButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleDailyClaimClicked);
	BrandText(Line(DailyControls, TEXT("DailyTasksHeading"), 22, AntiqueGold), 22);
	DailyTaskRows.Reset(); DailyTaskTexts.Reset(); DailyTaskButtons.Reset();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), *FString::Printf(TEXT("DailyTask%d"), Index));
		GlassPanel(Row, true); Row->SetPadding(FMargin(14.f, 8.f));
		DailyControls->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 3.f));
		UHorizontalBox* Face = WidgetTree->ConstructWidget<UHorizontalBox>();
		Row->SetContent(Face);
		UTextBlock* Words = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("DailyTaskText%d"), Index));
		Text(Words, 18, Ivory); Words->SetAutoWrapText(true);
		UHorizontalBoxSlot* WordsSlot = Face->AddChildToHorizontalBox(Words);
		WordsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); WordsSlot->SetVerticalAlignment(VAlign_Center);
		UDominoFriendRoomButton* Claim = ClaimButton(Face, *FString::Printf(TEXT("DailyTaskClaim%d"), Index), FString());
		Claim->OnRoomChosen.AddDynamic(this, &UDominoMainMenuWidget::HandleDailyTaskChosen);
		DailyTaskRows.Add(Row); DailyTaskTexts.Add(Words); DailyTaskButtons.Add(Claim);
	}

	// Daily puzzle: play the whole hand out from the double on the table.
	UTextBlock* PuzzleHeading = Line(DailyControls, TEXT("PuzzleHeading"), 22, AntiqueGold); BrandText(PuzzleHeading, 22);
	if (UVerticalBoxSlot* HeadingSlot = Cast<UVerticalBoxSlot>(PuzzleHeading->Slot)) HeadingSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 2.f));
	Line(DailyControls, TEXT("PuzzleRule"), 16, Muted);
	PuzzleEndsText = Line(DailyControls, TEXT("PuzzleEnds"), 24, Ivory); BrandText(PuzzleEndsText, 24);
	PuzzleEndsText->SetJustification(ETextJustify::Center);
	UWrapBox* PuzzleHand = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass(), TEXT("PuzzleHand"));
	PuzzleHand->SetExplicitWrapSize(true); PuzzleHand->SetWrapSize(620.f); PuzzleHand->SetHorizontalAlignment(HAlign_Center);
	DailyControls->AddChildToVerticalBox(PuzzleHand)->SetHorizontalAlignment(HAlign_Center);
	PuzzleTileButtons.Reset(); PuzzleTileFaces.Reset();
	for (int32 Index = 0; Index < DominoDailyPuzzle::HandSize; ++Index)
	{
		UDominoFriendRoomButton* TileButton = WidgetTree->ConstructWidget<UDominoFriendRoomButton>(UDominoFriendRoomButton::StaticClass(), *FString::Printf(TEXT("PuzzleTile%d"), Index));
		Button(TileButton); TileButton->InitializeRoom(FString::FromInt(Index));
		TileButton->OnRoomChosen.AddDynamic(this, &UDominoMainMenuWidget::HandlePuzzleTileChosen);
		UDominoTileFaceWidget* Face = WidgetTree->ConstructWidget<UDominoTileFaceWidget>(UDominoTileFaceWidget::StaticClass(), *FString::Printf(TEXT("PuzzleTileFace%d"), Index));
		USizeBox* FaceSize = WidgetTree->ConstructWidget<USizeBox>(); FaceSize->SetWidthOverride(52.f); FaceSize->SetHeightOverride(96.f);
		FaceSize->SetContent(Face); TileButton->SetContent(FaceSize);
		PuzzleHand->AddChildToWrapBox(TileButton)->SetPadding(FMargin(4.f));
		PuzzleTileButtons.Add(TileButton); PuzzleTileFaces.Add(Face);
	}
	UHorizontalBox* SideRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PuzzleSideRow"));
	PuzzleSideRow = SideRow;
	DailyControls->AddChildToVerticalBox(SideRow)->SetPadding(FMargin(0.f, 6.f));
	auto Choice = [&](FName Name)
	{
		UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name); Button(Control, true);
		UTextBlock* Caption = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *(Name.ToString() + TEXT("Label")));
		Text(Caption, 19, OnGold); Caption->SetJustification(ETextJustify::Center); Caption->SetColorAndOpacity(FSlateColor::UseForeground());
		Control->SetContent(Caption);
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetMinDesiredHeight(60.f); Size->SetContent(Control);
		UHorizontalBoxSlot* ChoiceSlot = SideRow->AddChildToHorizontalBox(Size);
		ChoiceSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); ChoiceSlot->SetPadding(FMargin(4.f, 0.f));
		return Control;
	};
	Choice(TEXT("PuzzleLeft"))->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePuzzleLeftClicked);
	Choice(TEXT("PuzzleRight"))->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePuzzleRightClicked);
	PuzzleStatusText = Line(DailyControls, TEXT("PuzzleStatus"), 18, Secondary);
	PuzzleStatusText->SetJustification(ETextJustify::Center);
	UButton* Reset = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("PuzzleReset")); Button(Reset);
	UTextBlock* ResetCaption = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PuzzleResetLabel"));
	Text(ResetCaption, 18, Ivory); ResetCaption->SetJustification(ETextJustify::Center); ResetCaption->SetColorAndOpacity(FSlateColor::UseForeground());
	Reset->SetContent(ResetCaption);
	USizeBox* ResetSize = WidgetTree->ConstructWidget<USizeBox>(); ResetSize->SetMinDesiredHeight(56.f); ResetSize->SetContent(Reset);
	DailyControls->AddChildToVerticalBox(ResetSize)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	Reset->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePuzzleResetClicked);
	DailyControls->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoMainMenuWidget::RefreshAchievementControls()
{
	using namespace DominoPresentationStyle;
	const FDominoPlayerStats Stats = DominoPlayerStats::Load(GGameUserSettingsIni);
	const UDominonlineDailySubsystem* Daily = GetDaily();
	if (UTextBlock* Heading = Cast<UTextBlock>(GetWidgetFromName(TEXT("StatsHeading")))) Heading->SetText(DominoText::Text(TEXT("YOUR RECORD")));
	if (StatsSummaryText)
		StatsSummaryText->SetText(FText::FromString(FString::Join(TArray<FString>{
			DominoText::Format(TEXT("Matches: %d   Won: %d (%d%%)"), Stats.MatchesPlayed, Stats.MatchesWon, Stats.WinPercent()),
			DominoText::Format(TEXT("Best streak: %d   Current: %d"), Stats.BestStreak, Stats.CurrentStreak),
			DominoText::Format(TEXT("Hands: %d   Won: %d   Closed by you: %d"), Stats.HandsPlayed, Stats.HandsWon, Stats.DominoCloses),
			DominoText::Format(TEXT("Fish: %d   Dry sets: %d   Best hand: %d points"), Stats.BlockedWins, Stats.DryWins, Stats.BestHandPoints),
			DominoText::Format(TEXT("Online: %d matches, %d won"), Stats.OnlinePlayed, Stats.OnlineWon),
			Daily && Daily->GetRating().bValid
				? DominoText::Format(TEXT("Rating: %d   %s   Place: %d"), Daily->GetRating().Rating,
					DominoText::String(DominonlineDailyProtocol::LeagueName(Daily->GetRating().League)), Daily->GetRating().Rank)
				: DominoText::String(TEXT("Sign in and play online to get a rating."))}, TEXT("\n"))));
	for (int32 Index = 0; Index < AchievementStatusTexts.Num() && Index < DominoAchievements::Count(); ++Index)
	{
		const FDominoAchievement& Badge = DominoAchievements::Get(Index);
		const bool bUnlocked = DominoAchievements::IsUnlocked(Index, GGameUserSettingsIni);
		AchievementStatusTexts[Index]->SetText(bUnlocked ? DominoText::Text(TEXT("EARNED"))
			: FText::FromString(FString::Printf(TEXT("%d / %d"), DominoAchievements::ProgressOf(Index, Stats), Badge.Target)));
		AchievementStatusTexts[Index]->SetColorAndOpacity(bUnlocked ? Secondary : Muted);
		AchievementRows[Index]->SetRenderOpacity(bUnlocked ? 1.f : .72f);
		if (!AchievementClaimButtons.IsValidIndex(Index)) continue;
		const bool bClaimable = bUnlocked && Daily && Daily->IsAvailable() && Daily->GetStatus().bValid
			&& !Daily->GetStatus().AchievementsClaimed.Contains(Badge.Key);
		AchievementClaimButtons[Index]->SetVisibility(bClaimable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		AchievementClaimButtons[Index]->SetIsEnabled(!Daily || !Daily->IsBusy());
		if (UTextBlock* Caption = Cast<UTextBlock>(AchievementClaimButtons[Index]->GetContent()))
			Caption->SetText(FText::FromString(FString::Printf(TEXT("+%d"), Badge.Coins)));
	}
}

void UDominoMainMenuWidget::HandleAchievementsClicked()
{
	PlayClick();
	ShowPanel(TEXT("ACHIEVEMENTS"), TEXT("Your record on this device and the badges you have earned."));
	// Signed-in players also learn which badge coins are still waiting.
	if (UDominonlineDailySubsystem* Daily = GetDaily(); Daily && Daily->IsAvailable()) Daily->Refresh();
	RefreshAchievementControls();
}

UDominonlineDailySubsystem* UDominoMainMenuWidget::GetDaily() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineDailySubsystem>() : nullptr;
}

void UDominoMainMenuWidget::RefreshDailyControls()
{
	using namespace DominoPresentationStyle;
	const UDominonlineDailySubsystem* Daily = GetDaily();
	if (!Daily || !DailyMessageText) return;
	const FDominonlineDailyStatus& Status = Daily->GetStatus();
	FString Message = Daily->GetMessage();
	if (Message.IsEmpty() && !Status.bValid) Message = Daily->IsBusy() ? TEXT("Loading...") : TEXT("Daily rewards are unavailable right now.");
	DailyMessageText->SetText(DominoText::Text(Message));
	DailyMessageText->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	if (UWidget* Ladder = GetWidgetFromName(TEXT("DailyLadder")))
		Ladder->SetVisibility(Status.bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	for (int32 Index = 0; Index < DailyLadderCells.Num(); ++Index)
	{
		const int32 Day = Index + 1;
		const bool bToday = Status.bValid && Day == Status.StreakDay;
		const bool bDone = Status.bValid && (Day < Status.StreakDay || (bToday && Status.bClaimedToday));
		const int64 Coins = Status.Ladder.IsValidIndex(Index) ? Status.Ladder[Index] : 0;
		DailyLadderTexts[Index]->SetText(FText::FromString(DominoText::Format(TEXT("Day %d"), Day) + FString::Printf(TEXT("\n+%lld"), Coins)));
		DailyLadderTexts[Index]->SetColorAndOpacity(bToday ? OnGold : (bDone ? Secondary : Ivory));
		if (bToday) DailyLadderCells[Index]->SetBrush(FSlateRoundedBoxBrush(AntiqueGold, 10.f));
		else GlassPanel(DailyLadderCells[Index], true);
		DailyLadderCells[Index]->SetPadding(FMargin(4.f, 8.f));
		DailyLadderCells[Index]->SetRenderOpacity(bDone && !bToday ? .6f : 1.f);
	}
	DailyClaimButton->SetIsEnabled(Status.bValid && !Status.bClaimedToday && !Daily->IsBusy());
	DailyClaimButton->SetVisibility(Status.bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	const int64 TodayCoins = Status.Ladder.IsValidIndex(Status.StreakDay - 1) ? Status.Ladder[Status.StreakDay - 1] : 0;
	DailyClaimLabel->SetText(Status.bClaimedToday ? DominoText::Text(TEXT("Come back tomorrow"))
		: FText::FromString(DominoText::Format(TEXT("Collect +%d coins"), int32(TodayCoins))));
	if (UTextBlock* Heading = Cast<UTextBlock>(GetWidgetFromName(TEXT("DailyTasksHeading"))))
	{
		Heading->SetText(DominoText::Text(TEXT("TODAY'S TASKS")));
		Heading->SetVisibility(Status.Tasks.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	for (int32 Index = 0; Index < DailyTaskRows.Num(); ++Index)
	{
		const bool bShown = Status.Tasks.IsValidIndex(Index);
		DailyTaskRows[Index]->SetVisibility(bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bShown) continue;
		const FDominonlineDailyTask& Task = Status.Tasks[Index];
		const int32 Progress = FMath::Min(Daily->GetTaskProgress(Task.Key), Task.Target);
		const FString Description = DominoText::Format(DominoDailyTasks::Description(Task.Key), Task.Target);
		DailyTaskTexts[Index]->SetText(FText::FromString(Task.bClaimed ? Description + TEXT("  \u2713")
			: FString::Printf(TEXT("%s   %d / %d"), *Description, Progress, Task.Target)));
		DailyTaskTexts[Index]->SetColorAndOpacity(Task.bClaimed ? Secondary : Ivory);
		UDominoFriendRoomButton* Claim = DailyTaskButtons[Index];
		Claim->InitializeRoom(Task.Key);
		Claim->SetVisibility(!Task.bClaimed && Progress >= Task.Target ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Claim->SetIsEnabled(!Daily->IsBusy());
		if (UTextBlock* Caption = Cast<UTextBlock>(Claim->GetContent()))
			Caption->SetText(FText::FromString(FString::Printf(TEXT("+%lld"), Task.Coins)));
	}
}

void UDominoMainMenuWidget::HandleDailyClicked()
{
	PlayClick();
	// Guests and offline players still get the puzzle; the bonus asks them to sign in.
	ShowPanel(TEXT("DAILY"), TEXT("Come back every day: the bonus grows for seven days in a row."));
	if (UDominonlineDailySubsystem* Daily = GetDaily()) Daily->Refresh();
	StartPuzzle();
	RefreshDailyControls();
}

namespace
{
	FString PuzzleDay(const FDateTime& Date) { return FString::Printf(TEXT("%04d-%02d-%02d"), Date.GetYear(), Date.GetMonth(), Date.GetDay()); }
}

void UDominoMainMenuWidget::StartPuzzle()
{
	const FDateTime Today = FDateTime::Now();
	PuzzleDayKey = PuzzleDay(Today);
	PuzzleState = DominoDailyPuzzle::Generate(DominoDailyPuzzle::SeedForDate(Today.GetYear(), Today.GetMonth(), Today.GetDay()));
	PuzzleSelected = INDEX_NONE;
	PuzzleMessage = DominoDailyPuzzle::IsSolvedOn(PuzzleDayKey, GGameUserSettingsIni) ? TEXT("Solved today. Play it again or come back tomorrow.") : FString();
	RefreshPuzzleControls();
}

void UDominoMainMenuWidget::RefreshPuzzleControls()
{
	using namespace DominoPresentationStyle;
	if (!PuzzleEndsText) return;
	if (UTextBlock* Heading = Cast<UTextBlock>(GetWidgetFromName(TEXT("PuzzleHeading")))) Heading->SetText(DominoText::Text(TEXT("PUZZLE OF THE DAY")));
	if (UTextBlock* Rule = Cast<UTextBlock>(GetWidgetFromName(TEXT("PuzzleRule"))))
		Rule->SetText(DominoText::Text(TEXT("Everyone else has passed. Play your whole hand on the two open ends. A careless order leads to a dead end.")));
	PuzzleEndsText->SetText(FText::FromString(DominoText::Format(TEXT("Left end %d     Right end %d"), PuzzleState.LeftEnd, PuzzleState.RightEnd)));
	for (int32 Index = 0; Index < PuzzleTileButtons.Num(); ++Index)
	{
		const bool bShown = PuzzleState.Hand.IsValidIndex(Index);
		PuzzleTileButtons[Index]->SetVisibility(bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bShown) continue;
		const FDominoTile& Tile = PuzzleState.Hand[Index];
		PuzzleTileFaces[Index]->Configure(Tile.Left, Tile.Right, Index == PuzzleSelected);
		const bool bFits = DominoDailyPuzzle::CanPlay(PuzzleState, Index, true) || DominoDailyPuzzle::CanPlay(PuzzleState, Index, false);
		PuzzleTileButtons[Index]->SetRenderOpacity(bFits ? 1.f : .5f);
	}
	if (PuzzleSideRow) PuzzleSideRow->SetVisibility(PuzzleSelected != INDEX_NONE ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (UTextBlock* Left = Cast<UTextBlock>(GetWidgetFromName(TEXT("PuzzleLeftLabel"))))
		Left->SetText(FText::FromString(DominoText::Format(TEXT("On the left (%d)"), PuzzleState.LeftEnd)));
	if (UTextBlock* Right = Cast<UTextBlock>(GetWidgetFromName(TEXT("PuzzleRightLabel"))))
		Right->SetText(FText::FromString(DominoText::Format(TEXT("On the right (%d)"), PuzzleState.RightEnd)));
	if (UTextBlock* Reset = Cast<UTextBlock>(GetWidgetFromName(TEXT("PuzzleResetLabel")))) Reset->SetText(DominoText::Text(TEXT("Start again")));
	FString Status = PuzzleMessage;
	if (Status.IsEmpty()) Status = DominoText::Format(TEXT("Tiles left: %d"), PuzzleState.Hand.Num());
	PuzzleStatusText->SetText(DominoText::Text(Status));
	PuzzleStatusText->SetColorAndOpacity(DominoDailyPuzzle::IsStuck(PuzzleState) ? DangerText : Secondary);
}

void UDominoMainMenuWidget::PlayPuzzleTile(int32 Index, bool bLeftEnd)
{
	if (!DominoDailyPuzzle::Play(PuzzleState, Index, bLeftEnd)) return;
	PlayClick();
	PuzzleSelected = INDEX_NONE;
	PuzzleMessage.Reset();
	if (PuzzleState.IsSolved())
	{
		const int32 Streak = DominoDailyPuzzle::RecordSolved(PuzzleDayKey, PuzzleDay(FDateTime::Now() - FTimespan::FromDays(1)), GGameUserSettingsIni);
		PuzzleMessage = DominoText::Format(TEXT("Well done! Puzzle solved. Streak: %d days"), Streak);
	}
	else if (DominoDailyPuzzle::IsStuck(PuzzleState)) PuzzleMessage = TEXT("Dead end: no tile fits. Start again.");
	RefreshPuzzleControls();
}

void UDominoMainMenuWidget::HandlePuzzleTileChosen(const FString& Index)
{
	const int32 Tile = FCString::Atoi(*Index);
	const bool bLeft = DominoDailyPuzzle::CanPlay(PuzzleState, Tile, true), bRight = DominoDailyPuzzle::CanPlay(PuzzleState, Tile, false);
	if (!bLeft && !bRight)
	{
		PuzzleSelected = INDEX_NONE;
		PuzzleMessage = TEXT("That tile fits neither end.");
		RefreshPuzzleControls();
		return;
	}
	// Equal ends make both sides the same move.
	if (bLeft && bRight && PuzzleState.LeftEnd != PuzzleState.RightEnd)
	{
		PlayClick();
		PuzzleSelected = Tile;
		PuzzleMessage = TEXT("It fits both ends. Choose a side.");
		RefreshPuzzleControls();
		return;
	}
	PlayPuzzleTile(Tile, bLeft);
}

void UDominoMainMenuWidget::HandlePuzzleLeftClicked() { if (PuzzleSelected != INDEX_NONE) PlayPuzzleTile(PuzzleSelected, true); }
void UDominoMainMenuWidget::HandlePuzzleRightClicked() { if (PuzzleSelected != INDEX_NONE) PlayPuzzleTile(PuzzleSelected, false); }
void UDominoMainMenuWidget::HandlePuzzleResetClicked() { PlayClick(); StartPuzzle(); }

void UDominoMainMenuWidget::HandleDailyClaimClicked()
{
	PlayClick();
	if (UDominonlineDailySubsystem* Daily = GetDaily()) Daily->ClaimDailyReward();
	RefreshDailyControls();
}

void UDominoMainMenuWidget::HandleDailyTaskChosen(const FString& Key)
{
	PlayClick();
	if (UDominonlineDailySubsystem* Daily = GetDaily()) Daily->ClaimTask(Key);
	RefreshDailyControls();
}

void UDominoMainMenuWidget::HandleAchievementClaimChosen(const FString& Key)
{
	PlayClick();
	if (UDominonlineDailySubsystem* Daily = GetDaily()) Daily->ClaimAchievement(Key);
	RefreshAchievementControls();
}
