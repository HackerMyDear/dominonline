#include "DominoMatchEndWidget.h"
#include "DominonlineAdsSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardSubsystem.h"
#include "DominonlineSecureGameInstance.h"
#include "DominoPushSubsystem.h"
#include "DominoQuickPlaySubsystem.h"
#include "DominoRematchSubsystem.h"
#include "DominoShare.h"
#include "DominoTransportSubsystem.h"
#include "Engine/GameInstance.h"
#include "DominoText.h"
#include "DominoPlayerController.h"
#include "DominoPresentationStyle.h"
#include "DominoTileFaceWidget.h"
#include "DominoMobilePresentation.h"
#include "DominoComputerLevels.h"
#include "DominoSeason.h"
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
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

class SDominoConfetti final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoConfetti) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) {}
    void Burst(bool bInFireworks = false) { Start = FPlatformTime::Seconds(); bFireworks = bInFireworks; }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(8.f, 8.f); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
        int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        const float Age = static_cast<float>(FPlatformTime::Seconds() - Start);
        if (bFireworks) return PaintFireworks(Age, Geometry, Elements, Layer, Style);
        constexpr float Life = 1.8f;
        if (Start < 0.0 || Age > Life) return Layer;
        const FVector2D Size = Geometry.GetLocalSize();
        const FLinearColor Colors[] = { DominoPresentationStyle::Gold, DominoPresentationStyle::GoldGlow,
            DominoPresentationStyle::TeamBColor, DominoPresentationStyle::TextMain };
        // Deterministic pieces: each index has its own launch point, drift, spin and colour.
        for (int32 Piece = 0; Piece < 70; ++Piece)
        {
            const float A = FMath::Frac(FMath::Sin(Piece * 12.9898f) * 43758.5453f);
            const float B = FMath::Frac(FMath::Sin(Piece * 78.233f) * 12345.678f);
            const float X = Size.X * (.15f + .7f * A) + FMath::Sin(Age * (2.f + 3.f * B) + Piece) * 18.f;
            const float Y = -20.f + Age * (Size.Y * (.45f + .35f * B)) + 140.f * Age * Age;
            const float Fade = FMath::Clamp((Life - Age) / .5f, 0.f, 1.f);
            const FVector2D Piece2D(6.f + 5.f * B, 10.f + 6.f * A);
            const FSlateRoundedBoxBrush Paper(Colors[Piece % 4].CopyWithNewOpacity(.9f * Fade), 2.f);
            FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Piece2D,
                FSlateLayoutTransform(FVector2D(X, Y))), &Paper, ESlateDrawEffect::None, Paper.GetTint(Style));
        }
        return Layer + 1;
    }
private:
    // Three shells rise and open into rings of sparks that fall and fade (about 2.4 s in all).
    int32 PaintFireworks(float Age, const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style) const
    {
        constexpr float Life = 2.4f;
        if (Start < 0.0 || Age > Life) return Layer;
        const FVector2D Size = Geometry.GetLocalSize();
        const FLinearColor Colors[] = { DominoPresentationStyle::Gold, FLinearColor(0.93f, 0.25f, 0.22f),
            FLinearColor(0.92f, 0.96f, 1.f), DominoPresentationStyle::GoldGlow };
        const FVector2D Centres[] = { {.28f, .26f}, {.72f, .22f}, {.50f, .38f} };
        const float Delays[] = { 0.f, .35f, .7f };
        for (int32 Shell = 0; Shell < 3; ++Shell)
        {
            const float T = Age - Delays[Shell];
            if (T < 0.f) continue;
            const FVector2D Centre(Size.X * Centres[Shell].X, Size.Y * Centres[Shell].Y);
            constexpr float Rise = .35f;
            if (T < Rise)
            {
                // The rising shell: a small bright dot climbing from the bottom edge.
                const FVector2D P(Centre.X, FMath::Lerp(Size.Y, Centre.Y, T / Rise));
                const FSlateRoundedBoxBrush Dot(Colors[Shell % 4], 3.f);
                FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(FVector2D(5.f, 9.f),
                    FSlateLayoutTransform(P)), &Dot, ESlateDrawEffect::None, Dot.GetTint(Style));
                continue;
            }
            const float E = T - Rise;
            const float Fade = FMath::Clamp((1.5f - E) / .6f, 0.f, 1.f);
            if (Fade <= 0.f) continue;
            constexpr int32 Sparks = 28;
            for (int32 Spark = 0; Spark < Sparks; ++Spark)
            {
                const float Angle = 2.f * PI * Spark / Sparks + Shell * .37f;
                const float Speed = Size.Y * (.30f + .06f * FMath::Frac(FMath::Sin((Spark + Shell * 31) * 12.9898f) * 43758.5453f));
                const float Dist = Speed * .55f * (1.f - FMath::Exp(-2.6f * E));
                const FVector2D P = Centre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Dist + FVector2D(0.f, 60.f * E * E);
                const float S = 5.f * (0.6f + 0.4f * Fade);
                const FSlateRoundedBoxBrush Spark2D(Colors[(Spark + Shell) % 4].CopyWithNewOpacity(.95f * Fade), S * .5f);
                FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(FVector2D(S, S),
                    FSlateLayoutTransform(P)), &Spark2D, ESlateDrawEffect::None, Spark2D.GetTint(Style));
            }
        }
        return Layer + 1;
    }
    double Start = -1.0;
    bool bFireworks = false;
};

void UDominoConfettiWidget::Burst(bool bFireworks) { BurstAt = FPlatformTime::Seconds(); bFireworksMode = bFireworks; if (Slate) Slate->Burst(bFireworks); }
TSharedRef<SWidget> UDominoConfettiWidget::RebuildWidget()
{
    Slate = SNew(SDominoConfetti);
    if (FPlatformTime::Seconds() - BurstAt < 2.0) Slate->Burst(bFireworksMode);
    return Slate.ToSharedRef();
}
void UDominoConfettiWidget::ReleaseSlateResources(bool bReleaseChildren) { Super::ReleaseSlateResources(bReleaseChildren); Slate.Reset(); }

void UDominoMatchEndWidget::Present(bool bShow, bool bLocalTeamWon, int32 OurSets, int32 TheirSets, int32 OurScore, int32 TheirScore,
    bool bCanRematch, int32 ComputerLevel, int32 UnlockedLevel, ADominoPlayerController* Controller)
{
    using namespace DominoPresentationStyle;
    OwnerController = Controller;
    const auto* Runtime = Controller ? Cast<UDominonlineSecureGameInstance>(Controller->GetGameInstance()) : nullptr;
    // Cloudflare matches also run as NM_Standalone: "play again" would silently start an
    // offline computer game, so online and hosted matches never offer it.
    if (Controller && (Controller->IsCloudOnline() || (Runtime && Runtime->IsPlayerHostedRoom()))) bCanRematch = false;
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
    SharedOurSets = OurSets; SharedTheirSets = TheirSets;
    SetVisibility(bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (!bShown || !Outcome) return;
    const UDominoTransportSubsystem* SpectatorTransport = Controller && Controller->GetGameInstance()
        ? Controller->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
    const bool bSpectator = SpectatorTransport && SpectatorTransport->IsSpectating();
    if (bSpectator) bWon = false;
    Outcome->SetText(DominoText::Text(bSpectator ? TEXT("TABLE FINISHED") : bWon ? TEXT("VICTORY!") : TEXT("DEFEAT")));
    Outcome->SetColorAndOpacity(bWon ? Gold : DangerText);
    // A win gets a gold rim and a burst of confetti; a loss stays quiet and dark.
    Frame->SetBrush(FSlateRoundedBoxBrush(Surface, RadiusModal, bWon ? Gold.CopyWithNewOpacity(.75f) : HairlineStrong, bWon ? 2.f : 1.f));
    if (bWon && Confetti && FPlatformTime::Seconds() - ShownAt < .1)
    {
        // Seasons may swap the paper for fireworks (Yeni il); the helper is empty once the season stops earning.
        const UGameInstance* GI = GetGameInstance();
        const UDominoSeasonSubsystem* Season = GI ? GI->GetSubsystem<UDominoSeasonSubsystem>() : nullptr;
        Confetti->Burst(Season && DominoSeason::WinFlourish(Season->GetStatus()) == TEXT("fireworks"));
    }
    Trophy->SetVisibility(bWon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    Sets->SetText(FText::FromString(FString::Printf(TEXT("%d : %d"), OurSets, TheirSets)));
    Sets->SetColorAndOpacity(bWon ? TextMain : TextDim);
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
    bOnlineRewardExpected = false;
    OnlineRewardMatchId.Empty();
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
            if (!bGuest && !bBotNoReward && !bSpectator && View.bValid && View.Status == TEXT("completed"))
            {
                bOnlineRewardExpected = true;
                OnlineRewardMatchId = View.MatchId;
                if (auto* Reward = GI->GetSubsystem<UDominonlineRewardSubsystem>())
                {
                    Reward->RequestOnlineMatchReward(View.MatchId, View.bFriendsVsBots);
                    const FString Notice = Reward->GetOnlineRewardNotice(View.MatchId);
                    if (!Notice.IsEmpty()) ProgressLine += TEXT("\n") + DominoText::String(Notice);
                }
            }
        }
    }
    if (bGuest)
        ProgressLine = DominoText::String(TEXT("Qonaq rejimində coin verilmir. Hesab yarat və qazan"));
    ProgressBase = ProgressLine;
    Progress->SetText(FText::FromString(ProgressLine));
    Progress->SetColorAndOpacity(bWon ? OnGold : TextMain);
    if (ProgressChip)
    {
        ProgressChip->SetBrush(FSlateRoundedBoxBrush(bWon ? Gold : SurfaceRaised, 24.f, bWon ? GoldGlow : HairlineStrong, 1.f));
        ProgressChip->SetVisibility(ProgressLine.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }
    Progress->SetVisibility(ProgressLine.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    RematchButton->SetVisibility(bCanRematch ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    UpdateActionAvailability();
    UpdateRewardStatus();
    RematchCaption->SetText(DominoText::Text(NextLevel != INDEX_NONE ? TEXT("NEXT LEVEL") : TEXT("PLAY AGAIN")));
    MenuCaption->SetText(DominoText::Text(TEXT("MAIN MENU")));
    if (ShareCaption) ShareCaption->SetText(DominoText::Text(TEXT("SHARE")));
    bOnlineRematch = Controller && Controller->IsCloudOnline();
    UpdateOnlineRematch();
}

void UDominoMatchEndWidget::UpdateOnlineRematch()
{
    if (!bShown || !bOnlineRematch || !RematchButton || !Progress) return;
    const UGameInstance* GI = OwnerController ? OwnerController->GetGameInstance() : nullptr;
    const auto* Rematch = GI ? GI->GetSubsystem<UDominoRematchSubsystem>() : nullptr;
    const bool bAvailable = Rematch && Rematch->CanRematch();
    RematchButton->SetVisibility(bAvailable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (!bAvailable) return;
    const bool bOffer = Rematch->HasIncomingOffer();
    RematchCaption->SetText(DominoText::Text(bOffer ? TEXT("JOIN THE NEW TABLE") : TEXT("ONE MORE GAME")));
    RematchButton->SetIsEnabled(!bLeaving && !Rematch->IsBusy());
    // An offer or a creation status replaces the reward note only while it matters.
    FString Line = ProgressBase;
    if (bOffer)
    {
        const FString Name = Rematch->GetOfferName();
        const FString Note = Name.IsEmpty() ? DominoText::String(TEXT("A player opened a new table"))
            : DominoText::Format(TEXT("%s opened a new table"), *Name);
        Line = Line.IsEmpty() ? Note : Line + TEXT("\n") + Note;
    }
    else if (!Rematch->GetStatus().IsEmpty())
        Line = Line.IsEmpty() ? Rematch->GetStatus() : Line + TEXT("\n") + Rematch->GetStatus();
    if (Progress->GetText().ToString() != Line) Progress->SetText(FText::FromString(Line));
    const ESlateVisibility Shown = Line.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible;
    Progress->SetVisibility(Shown);
    if (ProgressChip) ProgressChip->SetVisibility(Shown);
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
    // Near-opaque so the finished table HUD does not read through the result.
    Shade->SetBrushColor(BgDeep.CopyWithNewOpacity(.88f));
    auto* ShadeSlot = Canvas->AddChildToCanvas(Shade);
    ShadeSlot->SetAnchors(FAnchors(0, 0, 1, 1)); ShadeSlot->SetOffsets(FMargin(0));
    Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MatchEndFrame"));
    Frame->SetBrush(FSlateRoundedBoxBrush(Surface, RadiusModal, HairlineStrong, 1.f));
    Frame->SetBrushColor(FLinearColor::White); Frame->SetPadding(FMargin(32.f, 24.f));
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
    Kicker = Label(TEXT("MatchEndKicker"), 13, TextDim);
    Kicker->SetText(DominoText::Text(TEXT("MATCH FINISHED")));
    auto* Glyph = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>(); Glyph->Configure(EDominoPresentationGlyph::Trophy, 56.f, Gold);
    Trophy = Glyph;
    Root->AddChildToVerticalBox(Glyph)->SetHorizontalAlignment(HAlign_Center);
    Outcome = Label(TEXT("MatchEndOutcome"), 52, AntiqueGold); BrandText(Outcome, 52);
    Sets = Label(TEXT("MatchEndSets"), 72, Ivory); BrandText(Sets, 72);
    Subline = Label(TEXT("MatchEndSubline"), 16, TextDim);
    // Unlocks and reward notes sit in a chip so they read as a prize, not as another sentence.
    ProgressChip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MatchEndProgressChip"));
    ProgressChip->SetBrushColor(FLinearColor::White); ProgressChip->SetPadding(FMargin(18.f, 6.f));
    Root->AddChildToVerticalBox(ProgressChip)->SetPadding(FMargin(0, 10, 0, 0));
    Cast<UVerticalBoxSlot>(ProgressChip->Slot)->SetHorizontalAlignment(HAlign_Center);
    Progress = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MatchEndProgress"));
    Text(Progress, 18, OnGold); Progress->SetAutoWrapText(true); Progress->SetJustification(ETextJustify::Center);
    Progress->SetRenderTransformPivot(FVector2D(.5f, .5f));
    ProgressChip->SetContent(Progress);
    ProgressChip->SetVisibility(ESlateVisibility::Collapsed);
    Progress->SetVisibility(ESlateVisibility::Collapsed);
    RewardLoadingText = Label(TEXT("MatchEndRewardLoading"), 14, TextDim);
    RewardLoadingText->SetText(DominoText::Text(TEXT("Loading reward…")));
    RewardLoadingText->SetVisibility(ESlateVisibility::Collapsed);
    UVerticalBox* Spacer = WidgetTree->ConstructWidget<UVerticalBox>();
    Root->AddChildToVerticalBox(Spacer)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    UHorizontalBox* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
    Root->AddChildToVerticalBox(Actions);
    auto Action = [&](FName Name, bool bPrimary, TObjectPtr<UTextBlock>& OutCaption)
    {
        auto* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), *(Name.ToString() + TEXT("Size"))); Size->SetHeightOverride(64);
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
    ShareButton = Action(TEXT("MatchEndShare"), false, ShareCaption);
    ShareButton->OnClicked.AddDynamic(this, &UDominoMatchEndWidget::HandleShare);
    RematchButton = Action(TEXT("MatchEndRematch"), true, RematchCaption);
    RematchButton->OnClicked.AddDynamic(this, &UDominoMatchEndWidget::HandleRematch);
    Confetti = WidgetTree->ConstructWidget<UDominoConfettiWidget>(UDominoConfettiWidget::StaticClass(), TEXT("MatchEndConfetti"));
    Confetti->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* ConfettiSlot = Canvas->AddChildToCanvas(Confetti);
    ConfettiSlot->SetAnchors(FAnchors(0, 0, 1, 1)); ConfettiSlot->SetOffsets(FMargin(0)); ConfettiSlot->SetZOrder(10);
    SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoMatchEndWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    const FVector2D Size = MyGeometry.GetLocalSize();
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y)));
    if (!bShown || !Frame) return;
    UpdateActionAvailability();
    UpdateRewardStatus();
    UpdateOnlineRematch();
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
    // The trophy lands once with a small overshoot and then holds still.
    const float TrophyIn = Phase(.40f, .50f);
    Trophy->SetRenderTransformAngle(0.f);
    Trophy->SetRenderScale(FVector2D(TrophyIn * (1.f + .15f * FMath::Sin(FMath::Clamp((Age - .9f) / .35f, 0.f, 1.f) * PI))));
    // The unlock line lands last, with a small overshoot so it reads as a reward.
    const float Reward = Phase(.85f, .45f);
    if (ProgressChip)
    {
        ProgressChip->SetRenderOpacity(Reward);
        ProgressChip->SetRenderTransformPivot(FVector2D(.5f, .5f));
        ProgressChip->SetRenderScale(FVector2D(1.f + .12f * FMath::Sin(Reward * PI)));
    }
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
    for (const TCHAR* Name : { TEXT("MatchEndMenuSize"), TEXT("MatchEndShareSize"), TEXT("MatchEndRematchSize") })
        if (auto* Height = Cast<USizeBox>(WidgetTree->FindWidget(Name))) Height->SetHeightOverride(bPortraitLayout ? 96.f : 64.f);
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

void UDominoMatchEndWidget::UpdateRewardStatus()
{
    if (!RewardLoadingText) return;
    if (!bShown || !bOnlineRewardExpected || OnlineRewardMatchId.IsEmpty())
    {
        RewardLoadingText->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }
    const UDominonlineRewardSubsystem* Reward = nullptr;
#if WITH_DEV_AUTOMATION_TESTS
    Reward = RewardOverrideForTest.Get();
#endif
    if (!Reward)
    {
        const UGameInstance* GI = OwnerController ? OwnerController->GetGameInstance() : nullptr;
        Reward = GI ? GI->GetSubsystem<UDominonlineRewardSubsystem>() : nullptr;
    }
    const bool bLoading = Reward && Reward->IsOnlineRewardLookupInProgress(OnlineRewardMatchId);
    if (bLoading)
    {
        RewardLoadingText->SetText(DominoText::Text(TEXT("Loading reward…")));
        RewardLoadingText->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    else
    {
        RewardLoadingText->SetVisibility(ESlateVisibility::Collapsed);
    }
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
    if (bOnlineRematch)
    {
        UGameInstance* GI = OwnerController ? OwnerController->GetGameInstance() : nullptr;
        auto* Rematch = GI ? GI->GetSubsystem<UDominoRematchSubsystem>() : nullptr;
        if (!Rematch || bLeaving) return;
        // The rematch join runs after the shell reload, so leaving works exactly like MAIN MENU.
        Rematch->Request([WeakWidget = TWeakObjectPtr<UDominoMatchEndWidget>(this)]
        {
            if (auto* Widget = WeakWidget.Get()) Widget->HandleMenu();
        });
        return;
    }
    LeaveMatch([Level = NextLevel](ADominoPlayerController& Controller)
    {
        if (Level != INDEX_NONE) Controller.PlayComputerLevel(Level);
        else Controller.RematchVsComputer();
    });
}

void UDominoMatchEndWidget::HandleShare()
{
    // "Paylaşılan matç kartı" (text version): the result plus a store link, to WhatsApp, Telegram...
    if (!bShown) return;
    static const TCHAR* StoreLink = TEXT("https://play.google.com/store/apps/details?id=com.poslandika.dominonline");
    const FString Text = bWon
        ? DominoText::Format(TEXT("I won %d : %d at domino in Dominonline! Can you beat me? %s"), SharedOurSets, SharedTheirSets, StoreLink)
        : DominoText::Format(TEXT("A tough domino match in Dominonline (%d : %d). Come play with me: %s"), SharedOurSets, SharedTheirSets, StoreLink);
    DominoShare::ShareText(Text);
}

void UDominoMatchEndWidget::HandleMenu()
{
    const bool bExpected = bOnlineRewardExpected;
    const FString MatchIdCopy = OnlineRewardMatchId;
    LeaveMatch([bExpected, MatchIdCopy](ADominoPlayerController& Controller)
    {
        if (bExpected && !MatchIdCopy.IsEmpty())
            if (UGameInstance* GI = Controller.GetGameInstance())
                if (auto* Reward = GI->GetSubsystem<UDominonlineRewardSubsystem>())
                    Reward->NotifyLeftOnlineMatchEnd(MatchIdCopy);
        Controller.ReturnToMainMenu();
    });
}

#if WITH_DEV_AUTOMATION_TESTS
bool UDominoMatchEndWidget::IsRewardLoadingVisibleForTest() const
{
    return RewardLoadingText && RewardLoadingText->GetVisibility() != ESlateVisibility::Collapsed;
}

FString UDominoMatchEndWidget::GetRewardLoadingTextForTest() const
{
    return RewardLoadingText ? RewardLoadingText->GetText().ToString() : FString();
}

bool UDominoMatchEndWidget::IsMenuButtonEnabledForTest() const
{
    return MenuButton && MenuButton->GetIsEnabled();
}

void UDominoMatchEndWidget::SetOnlineRewardStateForTest(bool bExpected, const FString& InMatchId, UDominonlineRewardSubsystem* InReward)
{
    if (!WidgetTree) Initialize();
    if (WidgetTree && !WidgetTree->RootWidget) BuildTree();
    bShown = true;
    bLeaving = false;
    bOnlineRewardExpected = bExpected;
    OnlineRewardMatchId = InMatchId;
    RewardOverrideForTest = InReward;
    UpdateActionAvailability();
    UpdateRewardStatus();
}
#endif
