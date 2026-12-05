#include "DominoSeasonWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DominoPresentationStyle.h"
#include "DominoSeason.h"
#include "DominoText.h"
#include "DominoUiKit.h"
#include "DominonlineInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	UTextBlock* SeasonLabel(UWidgetTree* Tree, int32 Size, const FLinearColor& Color = DominoPresentationStyle::TextMain)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Text->SetFont(Font);
		Text->SetColorAndOpacity(Color);
		Text->SetAutoWrapText(true);
		return Text;
	}

	UProgressBar* SeasonBar(UWidgetTree* Tree, const FLinearColor& Fill)
	{
		UProgressBar* Bar = Tree->ConstructWidget<UProgressBar>();
		Bar->SetFillColorAndOpacity(Fill);
		Bar->SetPercent(0.f);
		return Bar;
	}

	FString Grouped(int64 Value)
	{
		return FText::AsNumber(Value).ToString();
	}
}

TSharedRef<SWidget> UDominoSeasonWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) Build();
	return Super::RebuildWidget();
}

void UDominoSeasonWidget::Build()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Root;
	UBorder* Scrim = DominoUi::MakeModalScrim(*WidgetTree);
	UOverlaySlot* ScrimSlot = Root->AddChildToOverlay(Scrim);
	ScrimSlot->SetHorizontalAlignment(HAlign_Fill);
	ScrimSlot->SetVerticalAlignment(VAlign_Fill);

	USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>();
	Frame->SetMaxDesiredWidth(760.f);
	UOverlaySlot* FrameSlot = Root->AddChildToOverlay(Frame);
	FrameSlot->SetHorizontalAlignment(HAlign_Center);
	FrameSlot->SetVerticalAlignment(VAlign_Fill);
	FrameSlot->SetPadding(FMargin(16.f, 24.f));
	UDominoGlassBorder* Glass = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel);
	Glass->SetPadding(FMargin(20.f, 16.f));
	Frame->SetContent(Glass);
	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	Glass->SetContent(Content);

	UButton* Back = nullptr;
	UTextBlock* Title = nullptr;
	Content->AddChildToVerticalBox(DominoUi::MakeScreenHeader(*WidgetTree, DominoText::Text(TEXT("Season")), true, false, nullptr, &Back, &Title));
	Headline = Title;
	if (Back) Back->OnClicked.AddDynamic(this, &UDominoSeasonWidget::HandleClose);

	Chapter = SeasonLabel(WidgetTree, 17, DominoPresentationStyle::TextDim);
	Content->AddChildToVerticalBox(Chapter)->SetPadding(FMargin(0, 4));
	CountdownText = SeasonLabel(WidgetTree, 22, DominoPresentationStyle::AntiqueGold);
	CountdownText->SetVisibility(ESlateVisibility::Collapsed);
	Content->AddChildToVerticalBox(CountdownText)->SetPadding(FMargin(0, 2));

	TierText = SeasonLabel(WidgetTree, 20);
	Content->AddChildToVerticalBox(TierText)->SetPadding(FMargin(0, 8, 0, 4));
	TierBar = SeasonBar(WidgetTree, DominoPresentationStyle::AntiqueGold);
	USizeBox* TierBarBox = WidgetTree->ConstructWidget<USizeBox>();
	TierBarBox->SetHeightOverride(14.f);
	TierBarBox->SetContent(TierBar);
	Content->AddChildToVerticalBox(TierBarBox);
	TodayText = SeasonLabel(WidgetTree, 15, DominoPresentationStyle::TextDim);
	Content->AddChildToVerticalBox(TodayText)->SetPadding(FMargin(0, 4, 0, 10));

	CommunityLabel = DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("Let's restore the cafe together")));
	Content->AddChildToVerticalBox(CommunityLabel);
	CommunityText = SeasonLabel(WidgetTree, 16);
	Content->AddChildToVerticalBox(CommunityText)->SetPadding(FMargin(0, 4));
	CommunityBar = SeasonBar(WidgetTree, DominoPresentationStyle::Mint);
	USizeBox* CommunityBarBox = WidgetTree->ConstructWidget<USizeBox>();
	CommunityBarBox->SetHeightOverride(10.f);
	CommunityBarBox->SetContent(CommunityBar);
	Content->AddChildToVerticalBox(CommunityBarBox)->SetPadding(FMargin(0, 0, 0, 10));

	Content->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("Rewards"))));
	// No scrolling (UI rule since the no-scroll pass): a fixed page of rows and the shared pager.
	Ladder = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBoxSlot* LadderSlot = Content->AddChildToVerticalBox(Ladder);
	LadderSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LadderSlot->SetPadding(FMargin(0, 4));
	UButton* Prev = nullptr;
	UButton* NextButton = nullptr;
	UTextBlock* Label = nullptr;
	Pager = DominoUi::MakePager(*WidgetTree, TEXT("SeasonLadder"), Prev, Label, NextButton);
	PagePrev = Prev;
	PageNext = NextButton;
	PageLabel = Label;
	PagePrev->OnClicked.AddDynamic(this, &UDominoSeasonWidget::HandlePrevPage);
	PageNext->OnClicked.AddDynamic(this, &UDominoSeasonWidget::HandleNextPage);
	Content->AddChildToVerticalBox(Pager)->SetHorizontalAlignment(HAlign_Center);

	StatusText = SeasonLabel(WidgetTree, 15, DominoPresentationStyle::TextDim);
	Content->AddChildToVerticalBox(StatusText)->SetPadding(FMargin(0, 4));

	UHorizontalBox* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
	Content->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0, 6, 0, 0));
	UTextBlock* ClaimText = nullptr;
	ClaimButton = DominoUi::MakeButton(*WidgetTree, DominoUi::EButtonKind::Primary, DominoText::Text(TEXT("Collect")), false, NAME_None, &ClaimText);
	ClaimCaption = ClaimText;
	ClaimButton->OnClicked.AddDynamic(this, &UDominoSeasonWidget::HandleClaim);
	UHorizontalBoxSlot* ClaimSlot = Actions->AddChildToHorizontalBox(DominoUi::TouchTarget(*WidgetTree, ClaimButton));
	ClaimSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ClaimSlot->SetPadding(FMargin(0, 0, 6, 0));
	UTextBlock* PassText = nullptr;
	PassButton = DominoUi::MakeButton(*WidgetTree, DominoUi::EButtonKind::Secondary, DominoText::Text(TEXT("Festive pass")), false, NAME_None, &PassText);
	PassCaption = PassText;
	PassButton->OnClicked.AddDynamic(this, &UDominoSeasonWidget::HandleBuyPass);
	UHorizontalBoxSlot* PassSlot = Actions->AddChildToHorizontalBox(DominoUi::TouchTarget(*WidgetTree, PassButton));
	PassSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	PassSlot->SetPadding(FMargin(6, 0, 0, 0));
}

void UDominoSeasonWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MenuLayerGuard.Acquire(this);
	UGameInstance* GI = GetGameInstance();
	Season = GI ? GI->GetSubsystem<UDominoSeasonSubsystem>() : nullptr;
	Inventory = GI ? GI->GetSubsystem<UDominonlineInventorySubsystem>() : nullptr;
	if (Season) SeasonHandle = Season->OnSeasonChanged.AddUObject(this, &UDominoSeasonWidget::Refresh);
	if (Inventory) Inventory->OnInventoryChanged.AddUniqueDynamic(this, &UDominoSeasonWidget::HandleInventoryChanged);
	if (UWorld* World = GetWorld())
		World->GetTimerManager().SetTimer(CountdownTimer, FTimerDelegate::CreateUObject(this, &UDominoSeasonWidget::TickCountdown), 1.f, true);
	Refresh();
}

void UDominoSeasonWidget::NativeDestruct()
{
	if (Season) Season->OnSeasonChanged.Remove(SeasonHandle);
	if (Inventory) Inventory->OnInventoryChanged.RemoveDynamic(this, &UDominoSeasonWidget::HandleInventoryChanged);
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(CountdownTimer);
	Season = nullptr;
	Inventory = nullptr;
	MenuLayerGuard.Release();
	Super::NativeDestruct();
}

void UDominoSeasonWidget::Refresh()
{
	if (!WidgetTree || !WidgetTree->RootWidget || !Headline) return;
	const FDominoSeasonStatus Empty;
	const FDominoSeasonStatus& S = Season ? Season->GetStatus() : Empty;
	const bool bBusy = Season && Season->IsBusy();
	const FDateTime Now = DominoSeason::ServerNow(S);
	TickCountdown();
	CommunityLabel->SetText(DominoSeason::CommunityTitle(S));
	Ladder->ClearChildren();
	LadderTotal = 0;
	DominoUi::UpdatePager(Pager, PagePrev, PageLabel, PageNext, PageIndex, 0, RowsPerPage);
	const FString Message = Season ? Season->GetMessage() : FString();
	StatusText->SetText(Message.IsEmpty() ? FText::GetEmpty() : DominoText::Text(Message));

	if (!S.bHasSeason)
	{
		Headline->SetText(DominoText::Text(TEXT("Season")));
		if (S.bHasNext)
		{
			const int32 Days = FMath::Max(0, (int32)FMath::CeilToDouble((S.NextStartsAt - Now).GetTotalDays()));
			Chapter->SetText(FText::AsCultureInvariant(DominoText::Format(TEXT("%s season starts in %d days."), *S.NextTitle, Days)));
		}
		else Chapter->SetText(DominoText::Text(bBusy ? TEXT("Loading…") : TEXT("No season is running right now.")));
		TierText->SetText(FText::GetEmpty());
		TodayText->SetText(FText::GetEmpty());
		CommunityText->SetText(FText::GetEmpty());
		TierBar->SetPercent(0.f);
		CommunityBar->SetPercent(0.f);
		ClaimButton->SetVisibility(ESlateVisibility::Collapsed);
		PassButton->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	Headline->SetText(FText::AsCultureInvariant(S.Title));
	const FDominoSeasonChapter* Current = DominoSeason::CurrentChapter(S, Now);
	const int32 DaysLeft = DominoSeason::DaysLeft(S, Now);
	FString ChapterLine = Current ? Current->Title : S.Subtitle;
	ChapterLine += TEXT(" · ") + (DaysLeft >= 0 ? DominoText::Format(TEXT("%d days left"), DaysLeft) : DominoText::String(TEXT("Collect your rewards before the cafe closes the season.")));
	const FString Bonus = DominoSeason::BonusDayText(S);
	if (!Bonus.IsEmpty()) ChapterLine += TEXT(" · ") + Bonus;
	Chapter->SetText(FText::AsCultureInvariant(ChapterLine));

	TierText->SetText(FText::AsCultureInvariant(DominoText::Format(TEXT("Tier %d / %d"), S.Tier, S.MaxTier)
		+ TEXT(" · ") + (S.Tier >= S.MaxTier ? DominoText::String(TEXT("Track complete!")) : DominoText::Format(TEXT("%d XP to the next tier"), DominoSeason::XpToNextTier(S)))));
	TierBar->SetFillColorAndOpacity(S.Primary);
	TierBar->SetPercent(DominoSeason::TierFraction(S));
	TodayText->SetText(S.bGuest ? DominoText::Text(TEXT("Sign in to collect season rewards."))
		: FText::AsCultureInvariant(DominoText::Format(TEXT("Today's match XP: %d / %d"), S.TodayMatchXp, S.DailyMatchXpCap)));

	const FDominoSeasonStage* NextStage = S.Stages.FindByPredicate([](const FDominoSeasonStage& G) { return !G.bReached; });
	if (NextStage)
		CommunityText->SetText(FText::AsCultureInvariant(DominoText::Format(TEXT("Next: %s"), *NextStage->Title)
			+ TEXT(" (") + Grouped(S.CommunityProgress) + TEXT(" / ") + Grouped(NextStage->Target) + TEXT(")")));
	else CommunityText->SetText(DominoText::Text(TEXT("The whole cafe is decorated. Thank you, everyone!")));
	CommunityBar->SetPercent(DominoSeason::CommunityFraction(S));

	// One row per tier that carries a reward on either track, then the community stages.
	struct FRow { FString Text; FLinearColor Color; };
	TArray<FRow> Rows;
	TArray<int32> Tiers;
	for (const FDominoSeasonReward& R : S.Rewards) Tiers.AddUnique(R.Tier);
	for (int32 TierIndex : Tiers)
	{
		FString Row = DominoText::Format(TEXT("Tier %d"), TierIndex);
		bool bAny = false;
		for (const FDominoSeasonReward& R : S.Rewards)
		{
			if (R.Tier != TierIndex) continue;
			const FString State = R.bClaimed ? DominoText::String(TEXT("Collected"))
				: R.bReached && (!R.bPremium || S.bPremium) ? DominoText::String(TEXT("Ready to collect"))
				: R.bPremium && !S.bPremium ? DominoText::String(TEXT("Pass needed")) : FString();
			Row += FString(bAny ? TEXT("  |  ") : TEXT(" · ")) + (R.bPremium ? TEXT("★ ") : TEXT("")) + R.DisplayName + (State.IsEmpty() ? FString() : TEXT(" (") + State + TEXT(")"));
			bAny = true;
		}
		Rows.Add({Row, TierIndex <= S.Tier ? DominoPresentationStyle::TextMain : DominoPresentationStyle::TextDim});
	}
	for (const FDominoSeasonStage& G : S.Stages)
	{
		const FString State = G.bClaimed ? DominoText::String(TEXT("Collected")) : G.bReached ? DominoText::String(TEXT("Ready to collect")) : FString();
		Rows.Add({G.Title + TEXT(" · ") + G.DisplayName + (State.IsEmpty() ? FString() : TEXT(" (") + State + TEXT(")")),
			G.bReached ? DominoPresentationStyle::Mint : DominoPresentationStyle::TextDim});
	}
	LadderTotal = Rows.Num();
	DominoUi::UpdatePager(Pager, PagePrev, PageLabel, PageNext, PageIndex, Rows.Num(), RowsPerPage);
	for (int32 Index = PageIndex * RowsPerPage; Index < Rows.Num() && Index < (PageIndex + 1) * RowsPerPage; ++Index)
	{
		UTextBlock* Line = SeasonLabel(WidgetTree, 16, Rows[Index].Color);
		Line->SetText(FText::AsCultureInvariant(Rows[Index].Text));
		Ladder->AddChildToVerticalBox(Line)->SetPadding(FMargin(0, 3));
	}

	const int32 Claimable = DominoSeason::ClaimableCount(S);
	ClaimButton->SetVisibility(S.bGuest ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	ClaimCaption->SetText(Claimable > 0 ? FText::AsCultureInvariant(DominoText::Format(TEXT("Collect (%d)"), Claimable)) : DominoText::Text(TEXT("Nothing to collect yet")));
	ClaimButton->SetIsEnabled(!bBusy && Season && Season->CanClaim());

	const FDominonlineCosmeticItem* Pass = Inventory && !S.PremiumItemKey.IsEmpty() ? Inventory->FindItem(S.PremiumItemKey) : nullptr;
	const bool bShowPass = !S.bGuest && !S.bPremium && S.bEarning && S.bHasPremiumPrice;
	PassButton->SetVisibility(bShowPass ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	PassCaption->SetText(FText::AsCultureInvariant(DominoText::Format(TEXT("Festive pass · %lld coins"), S.PremiumPrice)));
	PassButton->SetIsEnabled(!bBusy && Pass && Inventory->CanPurchase(S.PremiumItemKey));
}

void UDominoSeasonWidget::TickCountdown()
{
	if (!CountdownText) return;
	const FDominoSeasonStatus Empty;
	const FDominoSeasonStatus& S = Season ? Season->GetStatus() : Empty;
	const FText Banner = DominoSeason::CountdownBanner(S, DominoSeason::ServerNow(S));
	CountdownText->SetText(Banner);
	CountdownText->SetVisibility(Banner.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UDominoSeasonWidget::HandleClose()
{
	if (Season) Season->HideSeason();
	else RemoveFromParent();
}

void UDominoSeasonWidget::HandleClaim()
{
	if (Season) Season->Claim();
}

void UDominoSeasonWidget::HandleBuyPass()
{
	if (!Season || !Inventory) return;
	const FString& Key = Season->GetStatus().PremiumItemKey;
	if (!Key.IsEmpty() && Inventory->CanPurchase(Key)) Inventory->Purchase(Key);
}

void UDominoSeasonWidget::HandlePrevPage()
{
	PageIndex = FMath::Max(0, PageIndex - 1);
	Refresh();
}

void UDominoSeasonWidget::HandleNextPage()
{
	++PageIndex;
	Refresh();
}

void UDominoSeasonWidget::HandleInventoryChanged()
{
	// A finished pass purchase unlocks the premium track: ask the server again.
	if (Season && Inventory && Inventory->GetInventoryState() == EDominonlineInventoryState::Ready && !Season->GetStatus().bPremium
		&& Inventory->GetPurchaseResult().ItemKey == Season->GetStatus().PremiumItemKey && !Season->GetStatus().PremiumItemKey.IsEmpty())
		Season->Refresh();
	Refresh();
}

#if WITH_DEV_AUTOMATION_TESTS
void UDominoSeasonWidget::BindForTest(UDominoSeasonSubsystem* InSeason)
{
	if (Season) Season->OnSeasonChanged.Remove(SeasonHandle);
	Season = InSeason;
	if (Season) SeasonHandle = Season->OnSeasonChanged.AddUObject(this, &UDominoSeasonWidget::Refresh);
	Refresh();
}
FString UDominoSeasonWidget::GetHeadlineForTest() const { return Headline ? Headline->GetText().ToString() : FString(); }
FString UDominoSeasonWidget::GetClaimCaptionForTest() const { return ClaimCaption ? ClaimCaption->GetText().ToString() : FString(); }
bool UDominoSeasonWidget::IsClaimEnabledForTest() const { return ClaimButton && ClaimButton->GetIsEnabled() && ClaimButton->GetVisibility() == ESlateVisibility::Visible; }
bool UDominoSeasonWidget::IsPassVisibleForTest() const { return PassButton && PassButton->GetVisibility() == ESlateVisibility::Visible; }
int32 UDominoSeasonWidget::GetLadderRowsForTest() const { return Ladder ? Ladder->GetChildrenCount() : 0; }
FString UDominoSeasonWidget::GetCommunityTextForTest() const { return CommunityText ? CommunityText->GetText().ToString() : FString(); }
FString UDominoSeasonWidget::GetCountdownTextForTest() const
{
	return CountdownText && CountdownText->GetVisibility() != ESlateVisibility::Collapsed ? CountdownText->GetText().ToString() : FString();
}
FString UDominoSeasonWidget::GetCommunityTitleForTest() const { return CommunityLabel ? CommunityLabel->GetText().ToString() : FString(); }
FString UDominoSeasonWidget::GetChapterTextForTest() const { return Chapter ? Chapter->GetText().ToString() : FString(); }
#endif
