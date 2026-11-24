#include "DominonlineRewardWidget.h"
#include "DominoUiKit.h"
#include "DominoGlass.h"
#include "DominoUiMotion.h"
#include "Components/ScrollBoxSlot.h"
#include "DominoText.h"
#include "Internationalization/Internationalization.h"
#include "DominonlineRewardSubsystem.h"
#include "DominoPresentationStyle.h"
#include "DominoMobilePresentation.h"
#include "DominoTileFaceWidget.h"
#include "Engine/GameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "InputCoreTypes.h"

TSharedRef<SWidget> UDominonlineRewardWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) Build();
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (bPreviewMode) UpdatePreviewAnimation();
#endif
	return Super::RebuildWidget();
}

void UDominonlineRewardWidget::NativeConstruct()
{
	Super::NativeConstruct();
    if(ResultFrame)DominoUiMotion::EnterPanel(ResultFrame);
    FInternationalization::Get().OnCultureChanged().AddWeakLambda(this,[this]()
    {
        AnimatedCoins=-1;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
        if(bPreviewMode){UpdatePreviewAnimation();return;}
#endif
        Refresh(Rewards?Rewards->GetRewardState():EDominonlineRewardState::Idle);
    });
	Rewards = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>() : nullptr;
	if (Rewards) Rewards->OnRewardChanged.AddUniqueDynamic(this, &UDominonlineRewardWidget::Refresh);
	const FVector2D Viewport = UWidgetLayoutLibrary::GetViewportSize(this);
	UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Viewport.X), FMath::RoundToInt(Viewport.Y)));
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (bPreviewMode)
	{
		UpdatePreviewAnimation();
		if (PreviewReplay) PreviewReplay->SetKeyboardFocus();
		return;
	}
#endif
	Refresh(Rewards ? Rewards->GetRewardState() : EDominonlineRewardState::Idle);
	if (Back) Back->SetKeyboardFocus();
}

FReply UDominonlineRewardWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
	if(Event.GetKey()==EKeys::Escape||Event.GetKey()==EKeys::Android_Back){Close();return FReply::Handled();}
	return Super::NativeOnPreviewKeyDown(Geometry,Event);
}

void UDominonlineRewardWidget::NativeDestruct()
{
    FInternationalization::Get().OnCultureChanged().RemoveAll(this);
	if (Rewards) Rewards->OnRewardChanged.RemoveDynamic(this, &UDominonlineRewardWidget::Refresh);
	Rewards = nullptr;
	Super::NativeDestruct();
}

void UDominonlineRewardWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FVector2D ViewportSize = MyGeometry.GetLocalSize();
	UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(ViewportSize.X), FMath::RoundToInt(ViewportSize.Y)));
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (bPreviewMode && PreviewElapsed < 2.4f)
	{
		PreviewElapsed = FMath::Min(PreviewElapsed + InDeltaTime, 2.4f);
		UpdatePreviewAnimation();
	}
#endif
}

void UDominonlineRewardWidget::UpdateResponsiveLayout(FIntPoint Viewport)
{
	if (!ResultFrame || !DesignSize || Viewport.X <= 0 || Viewport.Y <= 0 || Viewport == LastLayoutViewport) return;
	LastLayoutViewport = Viewport;
	bPortraitLayout = DominoMobilePresentation::IsPortrait(Viewport);
	// Same canvas as the HUD so the shade reaches the edges of wide phones.
	const FVector2D Design = DominoMobilePresentation::HudDesignSize(Viewport);
	DesignSize->SetWidthOverride(Design.X);
	DesignSize->SetHeightOverride(Design.Y);

	if (UCanvasPanelSlot* FrameSlot = Cast<UCanvasPanelSlot>(ResultFrame->Slot))
	{
		// Sized to its content: two reward cards and the actions, without an empty middle.
		const FVector2D Card = bPortraitLayout ? FVector2D(672.f, 1000.f) : FVector2D(800.f, 664.f);
		FrameSlot->SetPosition((Design - Card) * .5f);
		FrameSlot->SetSize(Card);
	}
}

void UDominonlineRewardWidget::Build()
{
	const FLinearColor Gold = DominoPresentationStyle::AntiqueGold;
	const FLinearColor Ivory = DominoPresentationStyle::Ivory;
	auto* Canvas = DominoPresentationStyle::LandscapeCanvas(WidgetTree);
	DesignSize = Cast<USizeBox>(Canvas->GetParent());
	auto* Shade = WidgetTree->ConstructWidget<UBorder>();
	Shade->SetBrushColor(DominoPresentationStyle::BgDeep.CopyWithNewOpacity(0.88f));
	Shade->SetVisibility(ESlateVisibility::HitTestInvisible);
	auto* ShadeSlot = Canvas->AddChildToCanvas(Shade);
	ShadeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	ShadeSlot->SetOffsets(FMargin(0.f));
    ResultFrame=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Strong,TEXT("MatchRewardFrame"));
    Cast<UDominoGlassBorder>(ResultFrame)->SetAccentRim(DominoPresentationStyle::GoldGlow,1.5f);
	ResultFrame->SetPadding(FMargin(24.f, 18.f));
	auto* CardSlot = Canvas->AddChildToCanvas(ResultFrame);
	CardSlot->SetPosition(FVector2D(240.f, 28.f));
	CardSlot->SetSize(FVector2D(800.f, 664.f));
	auto* Root = WidgetTree->ConstructWidget<UVerticalBox>(); ResultFrame->SetContent(Root);
	auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("ResultScroll"));
	Scroll->SetAllowOverscroll(false);
	Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	DominoPresentationStyle::ScrollContent(Scroll);Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	Root->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	auto* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	Cast<UScrollBoxSlot>(Scroll->AddChild(Content))->SetPadding(FMargin(8));
	auto* Footer = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RewardFooter"));
	Root->AddChildToVerticalBox(Footer)->SetPadding(FMargin(0,8,0,0));
	auto Label = [this, Content, Ivory](const TCHAR* TextValue, int32 Size)
	{
		auto* LabelWidget = WidgetTree->ConstructWidget<UTextBlock>();
		LabelWidget->SetText(DominoText::Text(TextValue));
		DominoPresentationStyle::BrandText(LabelWidget, Size);
		LabelWidget->SetColorAndOpacity(Ivory);
		LabelWidget->SetAutoWrapText(true);
		LabelWidget->SetJustification(ETextJustify::Center);LabelWidget->SetAutoWrapText(true);
		Content->AddChildToVerticalBox(LabelWidget)->SetPadding(FMargin(0.f, 4.f));
		return LabelWidget;
	};
    UTextBlock* Title=nullptr;
    Content->AddChildToVerticalBox(DominoUi::MakeScreenHeader(*WidgetTree,DominoText::Text(TEXT("Matç nəticəsi")),false,false,nullptr,nullptr,&Title));
    ResultHeading=Title;
	auto* Trophy = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>(); Trophy->Configure(EDominoPresentationGlyph::Trophy, 28.f);
	TrophyMotif = Trophy; Trophy->SetVisibility(ESlateVisibility::Collapsed);
	Content->AddChildToVerticalBox(Trophy)->SetHorizontalAlignment(HAlign_Center);
	PreviewMarker = Label(TEXT("GAME-001 · TEST DATA ONLY · NO REWARD IS GRANTED"), 15);
	PreviewMarker->SetColorAndOpacity(Gold);
	PreviewMarker->SetVisibility(ESlateVisibility::Collapsed);
	PreviewOutcome = Label(TEXT("QƏLƏBƏ"), 28);
	PreviewOutcome->SetVisibility(ESlateVisibility::Collapsed);
	PreviewScore = Label(TEXT("107 : 88"), 36);
	PreviewScore->SetVisibility(ESlateVisibility::Collapsed);
	PreviewRewardCards = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RewardCards"));
	Content->AddChildToVerticalBox(PreviewRewardCards)->SetPadding(FMargin(0.f, 8.f));
	auto MakeRewardCard = [this, Gold](const TCHAR* Heading, const FName CardName, TObjectPtr<UTextBlock>& OutValue)
	{
		auto* Card=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Strong,CardName);
        Card->SetAccentRim(DominoPresentationStyle::GoldGlow,1.5f);Card->SetPadding(FMargin(12));
		UVerticalBox* CardContent = WidgetTree->ConstructWidget<UVerticalBox>();
		Card->SetContent(CardContent);
		UTextBlock* Caption = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::BrandText(Caption, 15);
		Caption->SetColorAndOpacity(DominoPresentationStyle::Muted);
		Caption->SetJustification(ETextJustify::Center);
		Caption->SetText(DominoText::Text(Heading));
		CardContent->AddChildToVerticalBox(Caption)->SetPadding(FMargin(0.f, 2.f));
		OutValue = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::BrandText(OutValue, 32);
		OutValue->SetColorAndOpacity(Gold);
		OutValue->SetJustification(ETextJustify::Center);
		OutValue->SetAutoWrapText(true);
		CardContent->AddChildToVerticalBox(OutValue)->SetPadding(FMargin(0.f, 2.f));
		UHorizontalBoxSlot* Slot = PreviewRewardCards->AddChildToHorizontalBox(Card);
		Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Slot->SetPadding(FMargin(4.f, 0.f));
		return OutValue.Get();
	};
	PreviewXPReward = MakeRewardCard(TEXT("XP REWARD"), TEXT("XPRewardCard"), PreviewXPReward);
	PreviewCoinReward = MakeRewardCard(TEXT("COIN REWARD"), TEXT("CoinRewardCard"), PreviewCoinReward);
	Summary = Label(TEXT("Mükafat yoxlanılır…"), 24);
	LevelUp = Label(TEXT(""), 20);
	LevelUp->SetColorAndOpacity(Gold);
	Message = Label(TEXT(""), 15);
	Message->SetColorAndOpacity(DominoPresentationStyle::Muted);
	PreviewProgressText = Label(TEXT(""), 16);
	PreviewProgressText->RemoveFromParent(); Footer->AddChildToVerticalBox(PreviewProgressText)->SetPadding(FMargin(2,3));
	PreviewProgressText->SetVisibility(ESlateVisibility::Collapsed);
	PreviewProgressSize = WidgetTree->ConstructWidget<USizeBox>();
	PreviewProgressSize->SetHeightOverride(17.f);
	PreviewProgressBar = WidgetTree->ConstructWidget<UProgressBar>();
	PreviewProgressBar->SetFillColorAndOpacity(Gold);
	PreviewProgressBar->SetPercent(0.f);
	PreviewProgressSize->SetContent(PreviewProgressBar);
	Footer->AddChildToVerticalBox(PreviewProgressSize)->SetPadding(FMargin(4.f, 3.f, 4.f, 8.f));
	PreviewProgressSize->SetVisibility(ESlateVisibility::Collapsed);
	auto* FooterActions=WidgetTree->ConstructWidget<UHorizontalBox>();Footer->AddChildToVerticalBox(FooterActions);

	auto Button = [this, Content, FooterActions](const TCHAR* Caption, bool bFooter = false)
	{
		auto* Widget = WidgetTree->ConstructWidget<UButton>();
		DominoUi::StyleButton(Widget,DominoUi::EButtonKind::Secondary);DominoUiMotion::AttachPress(Widget);
		auto Style = Widget->GetStyle();
		Style.SetNormalPadding(FMargin(12.f,20.f)).SetPressedPadding(FMargin(12.f,20.f));
		Widget->SetStyle(Style);
		auto* LabelWidget = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::Text(LabelWidget, 17);
		LabelWidget->SetColorAndOpacity(FSlateColor::UseForeground());
		LabelWidget->SetText(DominoText::Text(Caption));
		LabelWidget->SetJustification(ETextJustify::Center);LabelWidget->SetAutoWrapText(true);
		Widget->SetContent(LabelWidget);
		if(bFooter){auto* ActionSlot=FooterActions->AddChildToHorizontalBox(Widget);ActionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));ActionSlot->SetPadding(FMargin(4,3));}
		else Content->AddChildToVerticalBox(Widget)->SetPadding(FMargin(0.f, 3.f));
		return Widget;
	};
	Normal = Button(TEXT("NORMAL MÜKAFATI AL"));
	Normal->OnClicked.AddDynamic(this, &UDominonlineRewardWidget::ClaimNormal);
	DominoUi::StyleButton(Normal,DominoUi::EButtonKind::Primary);
	{auto Style=Normal->GetStyle();Style.SetNormalPadding(FMargin(12,20)).SetPressedPadding(FMargin(12,20));Normal->SetStyle(Style);}
	Ad = Button(TEXT("REKLAM — 10 COIN CƏMİ · ƏLÇATAN DEYİL"));
	Ad->OnClicked.AddDynamic(this, &UDominonlineRewardWidget::ClaimAd);
	Retry = Button(TEXT("YENİDƏN CƏHD ET"));
	Retry->OnClicked.AddDynamic(this, &UDominonlineRewardWidget::RetryRequest);
	Back = Button(TEXT("BAĞLA"), true);
	// Close is the quiet way out; the gold claim stays the one obvious action.
	DominoUi::StyleButton(Back, DominoUi::EButtonKind::Ghost);
	{auto Style=Back->GetStyle();Style.SetNormalPadding(FMargin(12,20)).SetPressedPadding(FMargin(12,20));Back->SetStyle(Style);}
	Back->OnClicked.AddDynamic(this, &UDominonlineRewardWidget::Close);
	PreviewReplay = Button(TEXT("ANİMASİYANI TƏKRARLA"), true);
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	PreviewReplay->OnClicked.AddDynamic(this, &UDominonlineRewardWidget::ReplayPreviewAnimation);
#endif
	PreviewReplay->SetVisibility(ESlateVisibility::Collapsed);
	PreviewReset = Button(TEXT("ANA MENYU / RESET PREVIEW"), true);
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	PreviewReset->OnClicked.AddDynamic(this, &UDominonlineRewardWidget::ResetPreview);
#endif
	PreviewReset->SetVisibility(ESlateVisibility::Collapsed);
	PreviewReplay->SetVisibility(ESlateVisibility::Collapsed);
	TrophyMotif->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominonlineRewardWidget::Refresh(EDominonlineRewardState State)
{
	if (!Rewards || !Summary) return;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (bPreviewMode) return;
#endif
	ResultHeading->SetVisibility(ESlateVisibility::Visible);
	const auto Event = Rewards->GetRewardEvent();
	const auto Result = Rewards->GetRewardResult();
	const bool Claimed = State == EDominonlineRewardState::Claimed;
	const int64 DisplayXP = Claimed ? Result.XPGained : Event.XPAmount;
	const int64 DisplayCoins = Claimed ? Result.CoinsGained : Event.NormalCoins;
	PreviewXPReward->SetText(DominoText::Text(DominoText::Format(TEXT("+%lld XP"), static_cast<long long>(DisplayXP))));
    if(AnimatedEvent!=Event.EventId||AnimatedCoins!=DisplayCoins)
    {
        // The shared counter is int32. Larger server receipts retain their exact int64 text.
        if(DisplayCoins>=0&&DisplayCoins<=MAX_int32)
            DominoUiMotion::CountUp(PreviewCoinReward,DisplayCoins>0?1:0,static_cast<int32>(DisplayCoins),DominoText::Text(TEXT("+{0} Coins")));
        else PreviewCoinReward->SetText(DominoText::Text(DominoText::Format(TEXT("+%lld Coins"),static_cast<long long>(DisplayCoins))));
        AnimatedEvent=Event.EventId;AnimatedCoins=DisplayCoins;
    }
	PreviewRewardCards->SetVisibility(Event.EventId.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	Summary->SetText(DominoText::Text(Claimed
		? DominoText::Format(TEXT("+%lld Coin  ·  +%lld XP\nBalans: %lld Coin  ·  XP: %lld"), static_cast<long long>(Result.CoinsGained), static_cast<long long>(Result.XPGained), static_cast<long long>(Result.CoinBalance), static_cast<long long>(Result.TotalXP))
		: Event.EventId.IsEmpty() ? TEXT("Mükafat yoxlanılır…")
		: DominoText::Format(TEXT("Normal: +%lld Coin  ·  +%lld XP"), static_cast<long long>(Event.NormalCoins), static_cast<long long>(Event.XPAmount))));
	Summary->SetVisibility(Claimed || Event.EventId.IsEmpty() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	LevelUp->SetText(DominoText::Text(Claimed && Result.bLevelUp && !Result.bDuplicate ? DominoText::Format(TEXT("SƏVİYYƏ ARTDI!\nSəviyyə %d"), Result.Level) : FString()));
	LevelUp->SetVisibility(LevelUp->GetText().IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
	FString TextValue = Rewards->GetRewardMessage();
	if (Claimed && Result.bDuplicate) TextValue = TEXT("Bu mükafat artıq alınıb. Əlavə məbləğ yazılmadı.");
	Message->SetText(DominoText::Text(TextValue));
	Message->SetVisibility(TextValue.IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
	Message->SetColorAndOpacity(State == EDominonlineRewardState::Error ? DominoPresentationStyle::DangerText : DominoPresentationStyle::Muted);
	Normal->SetVisibility(Claimed ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	Normal->SetIsEnabled(!Rewards->IsBusy() && Event.bEnabled && !Event.EventId.IsEmpty());
	Ad->SetIsEnabled(!Rewards->IsBusy() && !Claimed && Rewards->IsAdOptionAvailable());
	// An option the player cannot take is not shown at all.
	Ad->SetVisibility(!Claimed && Rewards->IsAdOptionAvailable() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (auto* AdText = Cast<UTextBlock>(Ad->GetContent()))
		AdText->SetText(DominoText::Text(DominoText::Format(TEXT("REKLAM — %lld COIN CƏMİ · %s"), static_cast<long long>(Event.RewardedTotalCoins), Rewards->IsAdOptionAvailable() ? *DominoText::String(TEXT("SEÇ")) : *DominoText::String(TEXT("ƏLÇATAN DEYİL")))));
	Retry->SetVisibility(State == EDominonlineRewardState::Error ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	PreviewMarker->SetVisibility(ESlateVisibility::Collapsed);
	PreviewRewardCards->SetVisibility(Event.EventId.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	PreviewOutcome->SetVisibility(ESlateVisibility::Collapsed);
	PreviewScore->SetVisibility(ESlateVisibility::Collapsed);
	PreviewProgressText->SetVisibility(ESlateVisibility::Collapsed);
	PreviewProgressSize->SetVisibility(ESlateVisibility::Collapsed);
	PreviewReset->SetVisibility(ESlateVisibility::Collapsed);
	Back->SetVisibility(ESlateVisibility::Visible);
}

#if WITH_EDITOR && !UE_BUILD_SHIPPING
void UDominonlineRewardWidget::PresentPreview(const FDominonlineRewardPreviewData& Data)
{
	PreviewData = Data;
	bPreviewMode = true;
	PreviewElapsed = 0.f;
	UpdatePreviewAnimation();
}

void UDominonlineRewardWidget::UpdatePreviewAnimation()
{
	if (!bPreviewMode || !Summary || !PreviewOutcome || !PreviewProgressBar || !PreviewXPReward || !PreviewCoinReward) return;
	const float Duration = 2.4f;
	const float Reveal = FMath::SmoothStep(0.f, 0.55f, PreviewElapsed);
	const float RewardProgress = FMath::SmoothStep(0.f, Duration, PreviewElapsed);
	ResultHeading->SetVisibility(ESlateVisibility::Collapsed);
	PreviewMarker->SetVisibility(ESlateVisibility::Visible);
	PreviewOutcome->SetVisibility(ESlateVisibility::Visible);
	PreviewScore->SetVisibility(ESlateVisibility::Visible);
	PreviewProgressText->SetVisibility(ESlateVisibility::Visible);
	PreviewProgressSize->SetVisibility(ESlateVisibility::Visible);
	PreviewReset->SetVisibility(ESlateVisibility::Visible);
	PreviewReplay->SetVisibility(ESlateVisibility::Visible);
	TrophyMotif->SetVisibility(PreviewData.bVictory ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Back->SetVisibility(ESlateVisibility::Collapsed);
	Normal->SetVisibility(ESlateVisibility::Collapsed);
	Ad->SetVisibility(ESlateVisibility::Collapsed);
	Retry->SetVisibility(ESlateVisibility::Collapsed);

	PreviewMarker->SetText(DominoText::Text(TEXT("GAME-001 · TEST DATA ONLY · NO REWARD IS GRANTED")));
	PreviewOutcome->SetText(DominoText::Text(PreviewData.bLevelUp ? TEXT("SƏVİYYƏ ARTIMI") : PreviewData.bVictory ? TEXT("QƏLƏBƏ") : TEXT("MƏĞLUBİYYƏT")));
	PreviewOutcome->SetColorAndOpacity(PreviewData.bVictory ? DominoPresentationStyle::AntiqueGold : DominoPresentationStyle::DangerText);
	if (PreviewData.bLevelUp) PreviewOutcome->SetColorAndOpacity(DominoPresentationStyle::AntiqueGold);
	PreviewOutcome->SetRenderOpacity(Reveal);
	PreviewOutcome->SetRenderTranslation(FVector2D(0.f, -18.f * (1.f - Reveal)));
	PreviewOutcome->SetRenderScale(FVector2D(.92f + .08f * Reveal));
	PreviewScore->SetText(DominoText::Text(DominoText::Format(TEXT("%d : %d"), PreviewData.PlayerScore, PreviewData.OpponentScore)));
	PreviewScore->SetColorAndOpacity(PreviewData.bVictory ? DominoPresentationStyle::Ivory : DominoPresentationStyle::Muted);
	PreviewScore->SetRenderOpacity(Reveal);
	PreviewScore->SetRenderScale(FVector2D(.9f + .1f * Reveal));
	const int32 ShownXP = FMath::RoundToInt(static_cast<float>(PreviewData.XPGained) * RewardProgress);
	const int32 ShownCoins = FMath::RoundToInt(static_cast<float>(PreviewData.CoinsGained) * RewardProgress);
	PreviewXPReward->SetText(DominoText::Text(DominoText::Format(TEXT("+%d XP"), ShownXP)));
	PreviewCoinReward->SetText(DominoText::Text(DominoText::Format(TEXT("+%d Coins"), ShownCoins)));
	PreviewRewardCards->SetVisibility(ESlateVisibility::Visible);
	Summary->SetVisibility(ESlateVisibility::Collapsed);
	Message->SetText(DominoText::Text(TEXT("Test məlumatı · Profilə və balanslara yazılmır")));
	Message->SetColorAndOpacity(DominoPresentationStyle::Muted);
	Message->SetVisibility(ESlateVisibility::Visible);

	int32 DisplayLevel = PreviewData.LevelBefore;
	float Progress = 0.f;
	int32 DisplayedLevelXP = 0;
	int32 DisplayedRemaining = 0;
	if (PreviewData.bLevelUp)
	{
		constexpr float LevelTransitionTime = 1.2f;
		if (PreviewElapsed < LevelTransitionTime)
		{
			const float Fill = FMath::SmoothStep(0.f, LevelTransitionTime, PreviewElapsed);
			DisplayLevel = PreviewData.LevelBefore;
			const int64 BeforeSpan = FMath::Max<int64>(1, PreviewData.NextLevelXPBefore - PreviewData.LevelStartXPBefore);
			const int64 BeforeLevelXP = FMath::Max<int64>(0, PreviewData.XPBefore - PreviewData.LevelStartXPBefore);
			Progress = FMath::Lerp(static_cast<float>(BeforeLevelXP) / static_cast<float>(BeforeSpan), 1.f, Fill);
			DisplayedLevelXP = FMath::RoundToInt(Progress * static_cast<float>(BeforeSpan));
			DisplayedRemaining = static_cast<int32>(BeforeSpan) - DisplayedLevelXP;
			LevelUp->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			const float Fill = FMath::SmoothStep(LevelTransitionTime, Duration, PreviewElapsed);
			DisplayLevel = PreviewData.LevelAfter;
			DisplayedLevelXP = FMath::RoundToInt(static_cast<float>(PreviewData.TotalXPAfter - PreviewData.LevelStartXPAfter) * Fill);
			Progress = static_cast<float>(DisplayedLevelXP) / static_cast<float>(PreviewData.NextLevelXP - PreviewData.LevelStartXPAfter);
			DisplayedRemaining = static_cast<int32>(PreviewData.NextLevelXP - PreviewData.LevelStartXPAfter) - DisplayedLevelXP;
			LevelUp->SetVisibility(ESlateVisibility::Visible);
			LevelUp->SetText(DominoText::Text(DominoText::Format(TEXT("LEVEL UP! · LEVEL %d"), PreviewData.LevelAfter)));
			const float Pulse = 1.f + .13f * (1.f - FMath::Abs(FMath::Sin((PreviewElapsed - LevelTransitionTime) * 4.f)));
			LevelUp->SetRenderScale(FVector2D(Pulse));
		}
	}
	else
	{
		DisplayLevel = PreviewData.LevelAfter;
		const int64 CurrentXP = PreviewData.XPBefore + ShownXP;
		const int64 CurrentLevelStart = PreviewData.bLevelUp ? PreviewData.LevelStartXPAfter : PreviewData.LevelStartXPBefore;
		const int64 CurrentLevelEnd = PreviewData.bLevelUp ? PreviewData.NextLevelXP : PreviewData.NextLevelXPBefore;
		const int64 CurrentLevelSpan = FMath::Max<int64>(1, CurrentLevelEnd - CurrentLevelStart);
		Progress = static_cast<float>(CurrentXP - CurrentLevelStart) / static_cast<float>(CurrentLevelSpan);
		DisplayedLevelXP = static_cast<int32>(CurrentXP - CurrentLevelStart);
		DisplayedRemaining = static_cast<int32>(FMath::Max<int64>(0, CurrentLevelEnd - CurrentXP));
		LevelUp->SetVisibility(ESlateVisibility::Collapsed);
	}
	PreviewProgressBar->SetPercent(FMath::Clamp(Progress, 0.f, 1.f));
	const int64 DisplayedThreshold = PreviewData.bLevelUp && DisplayLevel == PreviewData.LevelBefore
		? PreviewData.NextLevelXPBefore - PreviewData.LevelStartXPBefore
		: PreviewData.NextLevelXP - PreviewData.LevelStartXPAfter;
	PreviewProgressText->SetText(DominoText::Text(DominoText::Format(TEXT("Səviyyə %d · %d / %lld XP · növbəti səviyyəyə %d XP qalıb"),
		DisplayLevel, DisplayedLevelXP, static_cast<long long>(DisplayedThreshold), DisplayedRemaining)));
	PreviewProgressText->SetRenderOpacity(Reveal);
}

void UDominonlineRewardWidget::ResetPreview()
{
	if (Rewards && Rewards->IsDeveloperPreviewActive()) Rewards->ResetDeveloperPreview();
	else RemoveFromParent();
}
void UDominonlineRewardWidget::ReplayPreviewAnimation()
{
	if (!bPreviewMode) return;
	PreviewElapsed = 0.f;
	UpdatePreviewAnimation();
}
#endif

void UDominonlineRewardWidget::ClaimNormal()
{
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (bPreviewMode) return;
#endif
	if (Rewards) Rewards->ClaimNormalReward();
}

void UDominonlineRewardWidget::ClaimAd()
{
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (bPreviewMode) return;
#endif
	if (Rewards) Rewards->ClaimRewardedAlternative();
}

void UDominonlineRewardWidget::RetryRequest()
{
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (bPreviewMode) return;
#endif
	if (Rewards) Rewards->RetryRewardRequest();
}

void UDominonlineRewardWidget::Close()
{
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (bPreviewMode)
	{
		ResetPreview();
		return;
	}
#endif
	if (Rewards) Rewards->HideRewardPresentation();
}

#if WITH_DEV_AUTOMATION_TESTS
FString UDominonlineRewardWidget::SummaryForTest() const { return Summary ? Summary->GetText().ToString() : FString(); }
FString UDominonlineRewardWidget::LevelUpForTest() const { return LevelUp ? LevelUp->GetText().ToString() : FString(); }
bool UDominonlineRewardWidget::AdEnabledForTest() const { return Ad && Ad->GetIsEnabled(); }
FString UDominonlineRewardWidget::PreviewProgressForTest() const { return PreviewProgressText ? PreviewProgressText->GetText().ToString() : FString(); }
FString UDominonlineRewardWidget::XPRewardCardForTest() const { return PreviewXPReward ? PreviewXPReward->GetText().ToString() : FString(); }
FString UDominonlineRewardWidget::CoinRewardCardForTest() const { return PreviewCoinReward ? PreviewCoinReward->GetText().ToString() : FString(); }
bool UDominonlineRewardWidget::RewardCardsVisibleForTest() const { return PreviewRewardCards && PreviewRewardCards->GetVisibility() == ESlateVisibility::Visible; }
#endif
