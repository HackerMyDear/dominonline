#include "DominoMatchEndWidget.h"
#include "DominonlineAdsSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardSubsystem.h"
#include "DominonlineSecureGameInstance.h"
#include "DominoPushSubsystem.h"
#include "DominoQuickPlaySubsystem.h"
#include "DominoTransportSubsystem.h"
#include "Engine/GameInstance.h"
#include "DominoText.h"
#include "DominoPlayerController.h"
#include "DominoPresentationStyle.h"
#include "DominoTileFaceWidget.h"
#include "DominoMobilePresentation.h"
#include "DominoComputerLevels.h"
#include "CoreGlobals.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "HAL/PlatformTime.h"

void UDominoMatchEndWidget::Present(bool bShow, bool bLocalTeamWon, int32 OurSets, int32 TheirSets, int32 OurScore, int32 TheirScore,
    bool bCanRematch, int32 ComputerLevel, int32 UnlockedLevel, ADominoPlayerController* Controller)
{
    using namespace DominoPresentationStyle;
    OwnerController = Controller;
    const auto* Runtime = Controller ? Cast<UDominonlineSecureGameInstance>(Controller->GetGameInstance()) : nullptr;
    // A ladder level is assigned by the local computer entry point. Hosted
    // rooms and tournament clients use network play even when their seats have bots.
    bComputerMatch = bShow && Controller && IsOfflineComputerMatch(bCanRematch, ComputerLevel,
        Controller->GetNetMode() == NM_Standalone, Controller->IsCloudOnline() || (Runtime && Runtime->IsPlayerHostedRoom()));
    if (bShow && !bShown)
    {
        ShownAt = FPlatformTime::Seconds();
        bLeaving = false;
        if (UGameInstance* GI = Controller ? Controller->GetGameInstance() : nullptr)
        {
            if (UDominoPushSubsystem* Push = GI->GetSubsystem<UDominoPushSubsystem>())
            {
                Push->NotifyMatchCompleted();
            }
        }
    }
    bShown = bShow; bWon = bLocalTeamWon;
    SetVisibility(bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (!bShown || !Outcome) return;
    Outcome->SetText(DominoText::Text(bWon ? TEXT("VICTORY!") : TEXT("DEFEAT")));
    Outcome->SetColorAndOpacity(bWon ? AntiqueGold : DangerText);
    Trophy->SetVisibility(bWon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    Sets->SetText(FText::FromString(FString::Printf(TEXT("%d : %d"), OurSets, TheirSets)));
    Sets->SetColorAndOpacity(bWon ? Ivory : Muted);
    Subline->SetText(FText::FromString(DominoText::Format(bWon ? TEXT("Your team took the match · last set %d : %d") : TEXT("The opponents took the match · last set %d : %d"),
        OurScore, TheirScore)));
    const bool bLadder = bCanRematch && ComputerLevel >= 1;
    Kicker->SetText(bLadder
        ? FText::FromString(DominoText::Format(TEXT("LEVEL %d · %s"), ComputerLevel, *DominoText::String(DominoComputerLevels::Name(ComputerLevel))))
        : DominoText::Text(TEXT("MATCH FINISHED")));
    // A win offers the next rung whenever it is open, including on a replayed level.
    NextLevel = bLadder && bWon && ComputerLevel < DominoComputerLevels::Count
        && ComputerLevel + 1 <= DominoComputerLevels::LoadUnlocked(GGameUserSettingsIni) ? ComputerLevel + 1 : INDEX_NONE;
    FString ProgressLine;
    if (bLadder && UnlockedLevel != INDEX_NONE)
        ProgressLine = DominoText::Format(TEXT("New level unlocked: %d · %s"), UnlockedLevel, *DominoText::String(DominoComputerLevels::Name(UnlockedLevel)));
    else if (bLadder && bWon && ComputerLevel == DominoComputerLevels::Count)
        ProgressLine = DominoText::String(TEXT("You beat the strongest computer!"));
    else if (bLadder && !bWon && NextLevel == INDEX_NONE && ComputerLevel < DominoComputerLevels::Count
        && ComputerLevel >= DominoComputerLevels::LoadUnlocked(GGameUserSettingsIni))
        ProgressLine = DominoText::Format(TEXT("Win this level to unlock level %d"), ComputerLevel + 1);
    const UGameInstance* GI = Controller ? Controller->GetGameInstance() : nullptr;
    const auto* Account = GI ? GI->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
    const bool bGuest = Account && Account->IsOfflineGuest();
    if (Controller && Controller->IsCloudOnline())
    {
        const UDominoTransportSubsystem* OnlineTransport = GI ? GI->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
        const UDominoQuickPlaySubsystem* QuickPlay = GI ? GI->GetSubsystem<UDominoQuickPlaySubsystem>() : nullptr;
        if (OnlineTransport)
        {
            const auto& View = OnlineTransport->GetRemoteMatchView();
            const bool bBotNoReward = View.IsBotOnlyNoRewardMatch()
                || (QuickPlay && QuickPlay->GetMatchedRoomId() == View.MatchId && QuickPlay->IsBotOnlyNoRewardMatch());
            if (View.bFriendsVsBots) ProgressLine = DominoText::String(TEXT("Reytinq dəyişmir"));
            if (bBotNoReward) ProgressLine = DominoText::String(TEXT("Bot match — no rewards"));
            if (!bGuest && !bBotNoReward && View.bValid && View.Status == TEXT("completed"))
                if (auto* Reward = GI->GetSubsystem<UDominonlineRewardSubsystem>())
                {
                    Reward->RequestOnlineMatchReward(View.MatchId, View.bFriendsVsBots);
                    const FString Notice = Reward->GetOnlineRewardNotice(View.MatchId);
                    if (!Notice.IsEmpty()) ProgressLine += TEXT("\n") + DominoText::String(Notice);
                }
        }
    }
    if (bGuest)
        ProgressLine = DominoText::String(TEXT("Qonaq rejimində coin verilmir. Hesab yarat və qazan"));
    Progress->SetText(FText::FromString(ProgressLine));
    Progress->SetColorAndOpacity(bWon ? AntiqueGold : Muted);
    Progress->SetVisibility(ProgressLine.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    RematchButton->SetVisibility(bCanRematch ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    UpdateActionAvailability();
    RematchCaption->SetText(DominoText::Text(NextLevel != INDEX_NONE ? TEXT("NEXT LEVEL") : TEXT("PLAY AGAIN")));
    MenuCaption->SetText(DominoText::Text(TEXT("MAIN MENU")));
}

TSharedRef<SWidget> UDominoMatchEndWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) BuildTree();
    return Super::RebuildWidget();
}

void UDominoMatchEndWidget::BuildTree()
{
    using namespace DominoPresentationStyle;
    UCanvasPanel* Canvas = LandscapeCanvas(WidgetTree);
    DesignSize = Cast<USizeBox>(Canvas->GetParent());
    UBorder* Shade = WidgetTree->ConstructWidget<UBorder>();
    Shade->SetBrushColor(Charcoal.CopyWithNewOpacity(.70f));
    auto* ShadeSlot = Canvas->AddChildToCanvas(Shade);
    ShadeSlot->SetAnchors(FAnchors(0, 0, 1, 1)); ShadeSlot->SetOffsets(FMargin(0));
    Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MatchEndFrame"));
    HudPanel(Frame); Frame->SetPadding(FMargin(32.f, 24.f));
    Frame->SetRenderTransformPivot(FVector2D(.5f, .5f));
    auto* FrameSlot = Canvas->AddChildToCanvas(Frame);
    FrameSlot->SetPosition(FVector2D(330, 110)); FrameSlot->SetSize(FVector2D(620, 500));
    UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(); Frame->SetContent(Root);
    auto Label = [&](FName Name, int32 FontSize, FLinearColor Color)
    {
        auto* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        Text(T, FontSize, Color); T->SetAutoWrapText(true); T->SetJustification(ETextJustify::Center);
        T->SetRenderTransformPivot(FVector2D(.5f, .5f));
        Root->AddChildToVerticalBox(T)->SetPadding(FMargin(0, 2)); return T;
    };
    Kicker = Label(TEXT("MatchEndKicker"), 13, Secondary);
    Kicker->SetText(DominoText::Text(TEXT("MATCH FINISHED")));
    auto* Glyph = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>(); Glyph->Configure(EDominoPresentationGlyph::Trophy, 44.f, AntiqueGold);
    Trophy = Glyph;
    Root->AddChildToVerticalBox(Glyph)->SetHorizontalAlignment(HAlign_Center);
    Outcome = Label(TEXT("MatchEndOutcome"), 52, AntiqueGold); BrandText(Outcome, 52);
    Sets = Label(TEXT("MatchEndSets"), 72, Ivory); BrandText(Sets, 72);
    Subline = Label(TEXT("MatchEndSubline"), 16, Muted);
    Progress = Label(TEXT("MatchEndProgress"), 20, AntiqueGold);
    Progress->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* Spacer = WidgetTree->ConstructWidget<UVerticalBox>();
    Root->AddChildToVerticalBox(Spacer)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    UHorizontalBox* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
    Root->AddChildToVerticalBox(Actions);
    auto Action = [&](FName Name, bool bPrimary, TObjectPtr<UTextBlock>& OutCaption)
    {
        auto* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetHeightOverride(68);
        auto* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name); Button(B, bPrimary); Size->SetContent(B);
        OutCaption = WidgetTree->ConstructWidget<UTextBlock>(); Text(OutCaption, 19, bPrimary ? OnGold : Ivory);
        OutCaption->SetColorAndOpacity(FSlateColor::UseForeground()); OutCaption->SetJustification(ETextJustify::Center);
        B->SetContent(OutCaption);
        auto* ActionSlot = Actions->AddChildToHorizontalBox(Size);
        ActionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); ActionSlot->SetPadding(FMargin(6, 0));
        return B;
    };
    MenuButton = Action(TEXT("MatchEndMenu"), false, MenuCaption);
    MenuButton->OnClicked.AddDynamic(this, &UDominoMatchEndWidget::HandleMenu);
    RematchButton = Action(TEXT("MatchEndRematch"), true, RematchCaption);
    RematchButton->OnClicked.AddDynamic(this, &UDominoMatchEndWidget::HandleRematch);
    SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoMatchEndWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    const FVector2D Size = MyGeometry.GetLocalSize();
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y)));
    if (!bShown || !Frame) return;
    UpdateActionAvailability();
    // The card rises in, the outcome stamps down from oversize and the trophy keeps a slow sway.
    const float Age = static_cast<float>(FPlatformTime::Seconds() - ShownAt);
    auto Phase = [Age](float Start, float Length) { return FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((Age - Start) / Length, 0.f, 1.f), 3.f); };
    const float Rise = Phase(0.f, .40f);
    Frame->SetRenderOpacity(Rise);
    Frame->SetRenderTranslation(FVector2D(0.f, (1.f - Rise) * 36.f));
    const float Stamp = Phase(.25f, .45f);
    Outcome->SetRenderOpacity(Stamp);
    Outcome->SetRenderScale(FVector2D(FMath::Lerp(1.6f, 1.f, Stamp)));
    Sets->SetRenderOpacity(Phase(.55f, .40f));
    Trophy->SetRenderTransformPivot(FVector2D(.5f, .5f));
    Trophy->SetRenderTransformAngle(bWon ? 6.f * FMath::Sin(Age * 2.2f) * Phase(.5f, .5f) : 0.f);
    Trophy->SetRenderScale(FVector2D(Phase(.40f, .50f)));
    // The unlock line lands last, with a small overshoot so it reads as a reward.
    const float Reward = Phase(.85f, .45f);
    Progress->SetRenderOpacity(Reward);
    Progress->SetRenderScale(FVector2D(1.f + .18f * FMath::Sin(Reward * PI)));
}

void UDominoMatchEndWidget::UpdateResponsiveLayout(FIntPoint Viewport)
{
    if (!Frame || Viewport.X <= 0 || Viewport.Y <= 0 || Viewport == LastLayoutViewport) return;
    LastLayoutViewport = Viewport;
    bPortraitLayout = DominoMobilePresentation::IsPortrait(Viewport);
    // Same canvas as the HUD so the shade reaches the edges of wide phones.
    const FVector2D Size = DominoMobilePresentation::HudDesignSize(Viewport);
    if (DesignSize) { DesignSize->SetWidthOverride(Size.X); DesignSize->SetHeightOverride(Size.Y); }
    if (auto* LayoutSlot = Cast<UCanvasPanelSlot>(Frame->Slot))
    {
        LayoutSlot->SetPosition(bPortraitLayout ? FVector2D(24, (Size.Y - 640.f) * .5f) : (Size - FVector2D(620, 500)) * .5f);
        LayoutSlot->SetSize(bPortraitLayout ? FVector2D(672, 640) : FVector2D(620, 500));
    }
}

bool UDominoMatchEndWidget::IsOfflineComputerMatch(bool bCanRematch, int32 ComputerLevel, bool bStandalone, bool bOnlineOrHosted)
{
    return bCanRematch && ComputerLevel > 0 && bStandalone && !bOnlineOrHosted;
}

UDominonlineAdsSubsystem* UDominoMatchEndWidget::GetAds() const
{
    auto* Instance = OwnerController ? OwnerController->GetGameInstance() : nullptr;
    return Instance ? Instance->GetSubsystem<UDominonlineAdsSubsystem>() : nullptr;
}

void UDominoMatchEndWidget::UpdateActionAvailability()
{
    const auto* Ads = GetAds();
    const bool bEnabled = !bLeaving && !(Ads && Ads->IsFullscreenAdShowing());
    if (RematchButton) RematchButton->SetIsEnabled(bEnabled);
    if (MenuButton) MenuButton->SetIsEnabled(bEnabled);
}

void UDominoMatchEndWidget::LeaveMatch(TFunction<void(ADominoPlayerController&)> Action)
{
    auto* Ads = GetAds();
    if (!bShown || !OwnerController || bLeaving || (Ads && Ads->IsFullscreenAdShowing())) return;
    bLeaving = true;
    UpdateActionAvailability();

    auto Continue = [WeakWidget = TWeakObjectPtr<UDominoMatchEndWidget>(this),
        WeakController = TWeakObjectPtr<ADominoPlayerController>(OwnerController.Get()), Action = MoveTemp(Action)]
    {
        auto* Widget = WeakWidget.Get();
        auto* Controller = WeakController.Get();
        if (Widget && Controller && Widget->bShown && Widget->bLeaving && Widget->OwnerController == Controller)
            Action(*Controller);
    };
    if (Ads && bComputerMatch) Ads->RunAfterComputerMatch(MoveTemp(Continue));
    else Continue();
}

void UDominoMatchEndWidget::HandleRematch()
{
    LeaveMatch([Level = NextLevel](ADominoPlayerController& Controller)
    {
        if (Level != INDEX_NONE) Controller.PlayComputerLevel(Level);
        else Controller.RematchVsComputer();
    });
}

void UDominoMatchEndWidget::HandleMenu()
{
    LeaveMatch([](ADominoPlayerController& Controller) { Controller.ReturnToMainMenu(); });
}
