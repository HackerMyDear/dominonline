#include "DominoHandEndWidget.h"
#include "DominoText.h"
#include "DominoPlayerController.h"
#include "DominoPresentationStyle.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.h"
#include "DominoMobilePresentation.h"
#include "DominoPresentationAudio.h"
#include "Components/ScrollBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "HAL/PlatformTime.h"

void UDominoHandEndWidget::Present(const FDominoPublicHandResult& Result, int32 LocalSeat, float ServerNow, ADominoPlayerController* Controller)
{
    Displayed = Result; Seat = LocalSeat; Now = ServerNow; OwnerController = Controller;
    bReviewVisible = Result.Serial > 0 && Result.Summary.bValid && Result.bAwaitingContinue;
    SetVisibility(bReviewVisible && !(Controller && Controller->IsHandReplaying()) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Refresh();
}

TSharedRef<SWidget> UDominoHandEndWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) BuildTree();
    Refresh();
    return Super::RebuildWidget();
}

void UDominoHandEndWidget::BuildTree()
{
    using namespace DominoPresentationStyle;
    UCanvasPanel* Canvas = LandscapeCanvas(WidgetTree);
    DesignSize = Cast<USizeBox>(Canvas->GetParent());
    UBorder* Shade = WidgetTree->ConstructWidget<UBorder>();
    // Dark enough that the table HUD behind the summary stops competing with it.
    Shade->SetBrushColor(BgDeep.CopyWithNewOpacity(.80f));
    auto* ShadeSlot = Canvas->AddChildToCanvas(Shade);
    ShadeSlot->SetAnchors(FAnchors(0, 0, 1, 1)); ShadeSlot->SetOffsets(FMargin(0));
    Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HandEndFrame"));
    Frame->SetBrush(FSlateRoundedBoxBrush(Surface, RadiusModal, HairlineStrong, 1.f));
    Frame->SetBrushColor(FLinearColor::White); Frame->SetPadding(FMargin(28.f, 20.f));
    Frame->SetRenderTransformPivot(FVector2D(.5f, .5f));
    auto* FrameSlot = Canvas->AddChildToCanvas(Frame);
    FrameSlot->SetPosition(FVector2D(240, 56)); FrameSlot->SetSize(FVector2D(800, 608));
    UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(); Frame->SetContent(Root);
    auto Label = [&](UVerticalBox* Parent, FName Name, int32 FontSize, FLinearColor Color, bool bCentered)
    {
        auto* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        Text(T, FontSize, Color); T->SetAutoWrapText(true);
        if (bCentered) T->SetJustification(ETextJustify::Center);
        Parent->AddChildToVerticalBox(T)->SetPadding(FMargin(0, 2)); return T;
    };
    // The headline view: who won, the award, and both teams' march to 101.
    Kicker = Label(Root, TEXT("HandEndKicker"), 13, TextDim, true);
    Kicker->SetText(DominoText::Text(TEXT("HAND COMPLETE")));
    Heading = Label(Root, TEXT("HandEndHeading"), 30, TextMain, true);
    BrandText(Heading, 30);
    Reason = Label(Root, TEXT("HandEndReason"), 16, TextDim, true);
    Award = Label(Root, TEXT("HandEndAward"), 64, Gold, true);
    BrandText(Award, 64);
    Totals = Label(Root, TEXT("HandEndTotals"), 15, TextDim, true);
    UHorizontalBox* Teams = WidgetTree->ConstructWidget<UHorizontalBox>();
    Root->AddChildToVerticalBox(Teams)->SetPadding(FMargin(0, 14, 0, 6));
    TeamNames.Reset(); TeamScores.Reset(); TeamBars.Reset();
    for (int32 Column = 0; Column < 2; ++Column)
    {
        UVerticalBox* Team = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* TeamSlot = Teams->AddChildToHorizontalBox(Team);
        TeamSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); TeamSlot->SetPadding(Column == 0 ? FMargin(0, 0, 14, 0) : FMargin(14, 0, 0, 0));
        UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(); Team->AddChildToVerticalBox(Line);
        auto* Name = WidgetTree->ConstructWidget<UTextBlock>(); Text(Name, 16, Ivory);
        auto* NameSlot = Line->AddChildToHorizontalBox(Name); NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); NameSlot->SetVerticalAlignment(VAlign_Bottom);
        auto* Points = WidgetTree->ConstructWidget<UTextBlock>(); BrandText(Points, 26);
        Line->AddChildToHorizontalBox(Points)->SetVerticalAlignment(VAlign_Bottom);
        UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>();
        FProgressBarStyle BarStyle;
        BarStyle.SetBackgroundImage(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, .10f), 6.f));
        BarStyle.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 6.f));
        BarStyle.SetMarqueeImage(FSlateRoundedBoxBrush(FLinearColor::White, 6.f));
        Bar->SetWidgetStyle(BarStyle); Bar->SetPercent(0.f);
        auto* BarSize = WidgetTree->ConstructWidget<USizeBox>(); BarSize->SetHeightOverride(12.f); BarSize->SetContent(Bar);
        Team->AddChildToVerticalBox(BarSize)->SetPadding(FMargin(0, 6, 0, 0));
        TeamNames.Add(Name); TeamScores.Add(Points); TeamBars.Add(Bar);
    }
    Starter = Label(Root, TEXT("HandEndStarter"), 15, Muted, true);
    // Seat-by-seat tiles and the scoring arithmetic stay one tap away.
    DetailScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("HandEndScroll")); ScrollContent(DetailScroll);
    Root->AddChildToVerticalBox(DetailScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(); DetailScroll->AddChild(Content);
    PlayerColumns = WidgetTree->ConstructWidget<UHorizontalBox>();
    Content->AddChildToVerticalBox(PlayerColumns)->SetPadding(FMargin(0, 8, 0, 6));
    Explanation = Label(Content, TEXT("HandEndExplanation"), 15, Ivory, false);
    Carry = Label(Content, TEXT("HandEndCarry"), 15, AmberHighlight, false);
    Special = Label(Content, TEXT("HandEndSpecial"), 14, AmberHighlight, false);
    UVerticalBox* Spacer = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("HandEndSpacer"));
    Root->AddChildToVerticalBox(Spacer)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    // Match score gets its own line: squeezed beside three buttons it wrapped word by word and pushed the footer out of the frame.
    Score = Label(Root, TEXT("HandEndScore"), 15, Ivory, true);
    Deadline = Label(Root, TEXT("HandEndDeadline"), 13, Muted, true);
    // Footer: the one thing to do next is a full-width gold action; details and replay sit quietly below it.
    USizeBox* ActionSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HandEndContinueSize"));
    ActionSize->SetHeightOverride(64);
    Root->AddChildToVerticalBox(ActionSize)->SetPadding(FMargin(0, 10, 0, 0));
    ContinueButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HandEndContinue")); Button(ContinueButton, true); ActionSize->SetContent(ContinueButton);
    ContinueCaption = WidgetTree->ConstructWidget<UTextBlock>(); Text(ContinueCaption, 20, Ivory); ContinueCaption->SetJustification(ETextJustify::Center);
    ContinueCaption->SetColorAndOpacity(FSlateColor::UseForeground());
    ContinueCaption->SetAutoWrapText(false);
    ContinueButton->SetContent(ContinueCaption);
    ContinueButton->OnClicked.AddDynamic(this, &UDominoHandEndWidget::HandleContinue);
    UHorizontalBox* Footer = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HandEndSecondaryRow"));
    Root->AddChildToVerticalBox(Footer)->SetPadding(FMargin(0, 8, 0, 0));
    auto AddFooterButton = [&](USizeBox* Size, bool bFirst)
    {
        auto* FooterSlot = Footer->AddChildToHorizontalBox(Size);
        FooterSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); FooterSlot->SetPadding(FMargin(bFirst ? 0 : 5, 0, bFirst ? 5 : 0, 0)); FooterSlot->SetVerticalAlignment(VAlign_Center);
    };
    USizeBox* DetailsSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HandEndDetailsSize")); DetailsSize->SetHeightOverride(52);
    AddFooterButton(DetailsSize, true);
    DetailsButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HandEndDetails")); DominoUi::StyleButton(DetailsButton, DominoUi::EButtonKind::Secondary); DetailsSize->SetContent(DetailsButton);
    DetailsCaption = WidgetTree->ConstructWidget<UTextBlock>(); Text(DetailsCaption, 16, Ivory); DetailsCaption->SetColorAndOpacity(FSlateColor::UseForeground());
    DetailsCaption->SetAutoWrapText(true); DetailsCaption->SetJustification(ETextJustify::Center); DetailsButton->SetContent(DetailsCaption);
    DetailsButton->OnClicked.AddDynamic(this, &UDominoHandEndWidget::HandleDetails);
    USizeBox* ReplaySize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HandEndReplaySize")); ReplaySize->SetHeightOverride(52);
    AddFooterButton(ReplaySize, false);
    ReplayButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HandEndReplay")); DominoUi::StyleButton(ReplayButton, DominoUi::EButtonKind::Secondary); ReplaySize->SetContent(ReplayButton);
    ReplayCaption = WidgetTree->ConstructWidget<UTextBlock>(); Text(ReplayCaption, 16, Ivory); ReplayCaption->SetColorAndOpacity(FSlateColor::UseForeground());
    ReplayCaption->SetAutoWrapText(true); ReplayCaption->SetJustification(ETextJustify::Center); ReplayButton->SetContent(ReplayCaption);
    ReplayButton->OnClicked.AddDynamic(this, &UDominoHandEndWidget::HandleReplay);
    if (OwnerController) UpdateResponsiveLayout(OwnerController->GetPresentationViewport());
}

void UDominoHandEndWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    const FVector2D Size = MyGeometry.GetLocalSize();
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y)));
    TickReveal();
}

void UDominoHandEndWidget::TickReveal()
{
    if (!Frame || !Award) return;
    const auto& S = Displayed.Summary;
    if (!bReviewVisible) { RevealSerial = INDEX_NONE; return; }
    if (RevealSerial != Displayed.Serial) { RevealSerial = Displayed.Serial; RevealStart = FPlatformTime::Seconds(); bDetailsOpen = false; Refresh(); }
    const float Age = static_cast<float>(FPlatformTime::Seconds() - RevealStart);
    auto Phase = [Age](float Start, float Length) { return FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((Age - Start) / Length, 0.f, 1.f), 3.f); };
    const float Rise = Phase(0.f, .35f);
    Frame->SetRenderOpacity(Rise);
    Frame->SetRenderTranslation(FVector2D(0.f, (1.f - Rise) * 28.f));
    const int32 Points = S.bInitial13RuleApplied ? S.OfficialAwardedPoints : S.AwardedPoints;
    const float Count = Phase(.30f, .80f);
    Award->SetText(FText::FromString(S.WinningTeam == INDEX_NONE
        ? DominoText::String(TEXT("TIE"))
        : DominoText::Format(TEXT("+%d points"), FMath::RoundToInt(Points * Count))));
    // A short swell as the count lands.
    const float Land = FMath::Clamp((Age - 1.10f) / .30f, 0.f, 1.f);
    Award->SetRenderTransformPivot(FVector2D(.5f, .5f));
    Award->SetRenderScale(FVector2D(1.f + .12f * FMath::Sin(Land * PI)));
    const float Fill = Phase(.60f, .90f);
    const int32 LocalTeam = Seat >= 0 && Seat < 4 ? Seat % 2 : 0;
    for (int32 Column = 0; Column < TeamBars.Num(); ++Column)
    {
        const int32 Team = Column == 0 ? LocalTeam : 1 - LocalTeam;
        const int32 After = Team == 0 ? S.Team0SetScore : S.Team1SetScore;
        const int32 Before = FMath::Max(0, After - (Team == S.WinningTeam ? Points : 0));
        const float Shown = FMath::Lerp(static_cast<float>(Before), static_cast<float>(After), Fill);
        TeamBars[Column]->SetPercent(FMath::Clamp(Shown / 101.f, 0.f, 1.f));
        TeamScores[Column]->SetText(FText::AsNumber(FMath::RoundToInt(Shown)));
    }
}

void UDominoHandEndWidget::HandleDetails()
{
    bDetailsOpen = !bDetailsOpen;
    const FIntPoint Viewport = LastLayoutViewport;
    LastLayoutViewport = FIntPoint::ZeroValue;
    UpdateResponsiveLayout(Viewport);
    Refresh();
}

void UDominoHandEndWidget::UpdateResponsiveLayout(FIntPoint Viewport)
{
    if (!Frame || Viewport.X <= 0 || Viewport.Y <= 0 || Viewport == LastLayoutViewport) return;
    LastLayoutViewport = Viewport;
    const bool bWasPortrait = bPortraitLayout;
    bPortraitLayout = DominoMobilePresentation::IsPortrait(Viewport);
    // Same canvas as the HUD so the shade reaches the edges of wide phones.
    const FVector2D Size = DominoMobilePresentation::HudDesignSize(Viewport);
    if (DesignSize) { DesignSize->SetWidthOverride(Size.X); DesignSize->SetHeightOverride(Size.Y); }
    if (auto* LayoutSlot = Cast<UCanvasPanelSlot>(Frame->Slot))
    {
        // Landscape keeps the summary compact and only grows to full height while details are open.
        const float Height = bDetailsOpen ? 660.f : 560.f;
        LayoutSlot->SetPosition(bPortraitLayout ? FVector2D(24, 24) : FVector2D((Size.X - 800.f) * .5f, (Size.Y - Height) * .5f));
        LayoutSlot->SetSize(bPortraitLayout ? FVector2D(672, Size.Y - 48) : FVector2D(800, Height));
    }
    for (const TCHAR* Name : { TEXT("HandEndContinueSize"), TEXT("HandEndDetailsSize"), TEXT("HandEndReplaySize") })
        if (auto* Height = Cast<USizeBox>(GetWidgetFromName(Name)))
            Height->SetHeightOverride(bPortraitLayout ? 96.f : (FCString::Strcmp(Name, TEXT("HandEndContinueSize")) == 0 ? 64.f : 52.f));
    if (bWasPortrait != bPortraitLayout) { BuiltSerial = INDEX_NONE; Refresh(); }
}

void UDominoHandEndWidget::BuildPlayers()
{
    using namespace DominoPresentationStyle;
    if (!PlayerColumns) return;
    PlayerColumns->ClearChildren(); RenderedTileCount = 0; RenderedPlayerCount = 0;
    for (int32 Team = 0; Team < 2; ++Team)
    {
        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* ColumnSlot = PlayerColumns->AddChildToHorizontalBox(Column);
        ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); ColumnSlot->SetPadding(Team == 0 ? FMargin(0, 0, 7, 0) : FMargin(7, 0, 0, 0));
        auto* TeamTitle = WidgetTree->ConstructWidget<UTextBlock>();
        Text(TeamTitle, 16, Displayed.Summary.WinningTeam == INDEX_NONE ? AmberHighlight :
            Displayed.Summary.WinningTeam == Team ? AntiqueGold : DangerText);
        TeamTitle->SetText(DominoText::Text(DominoText::Format(TEXT("TEAM %d   /   %s"), Team, Seat >= 0 && Seat < 4 ? (Seat % 2 == Team ? *DominoText::String(TEXT("YOUR TEAM")) : *DominoText::String(TEXT("OPPONENTS"))) : TEXT("PLAYERS"))));
        Column->AddChildToVerticalBox(TeamTitle)->SetPadding(FMargin(0, 0, 0, 5));
        for (const auto& P : Displayed.Summary.Players)
        {
            if (P.Team != Team) continue;
            ++RenderedPlayerCount;
            auto* Card = WidgetTree->ConstructWidget<UBorder>(); GlassPanel(Card, true); Card->SetPadding(FMargin(12, 5));
            auto* CardSize = WidgetTree->ConstructWidget<USizeBox>(); CardSize->SetHeightOverride(bPortraitLayout ? 144 : 94); CardSize->SetContent(Card);
            Column->AddChildToVerticalBox(CardSize)->SetPadding(FMargin(0, 0, 0, 5));
            auto* Body = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Body);
            auto* Name = WidgetTree->ConstructWidget<UTextBlock>(); Text(Name, 16, Ivory);
            Name->SetAutoWrapText(true);
            const int32 Relative = Seat >= 0 && Seat < 4 ? (P.Seat - Seat + 4) % 4 : INDEX_NONE;
            const TCHAR* Names[] = {TEXT("You"), TEXT("Left player"), TEXT("Partner"), TEXT("Right player")};
            Name->SetText(DominoText::Text(DominoText::Format(TEXT("%s  /  Seat %d     %d points%s"),
                Relative >= 0 ? *DominoText::String(Names[Relative]) : *DominoText::String(TEXT("Player")), P.Seat, P.HandPoints, P.bLoneDoubleBlank ? TEXT(" *") : TEXT(""))));
            Body->AddChildToVerticalBox(Name)->SetPadding(FMargin(0, 0, 0, 3));
            auto* Tiles = WidgetTree->ConstructWidget<UHorizontalBox>(); Body->AddChildToVerticalBox(Tiles);
            if (P.RemainingTiles.IsEmpty())
            {
                auto* Empty = WidgetTree->ConstructWidget<UTextBlock>(); Text(Empty, 17, Muted);
                Empty->SetText(DominoText::Text(TEXT("Finished - no tiles remaining")));
                Tiles->AddChildToHorizontalBox(Empty)->SetPadding(FMargin(0, 20));
            }
            for (const auto& Tile : P.RemainingTiles)
            {
                ++RenderedTileCount;
                auto* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetWidthOverride(bPortraitLayout ? 32 : 30); Size->SetHeightOverride(bPortraitLayout ? 57 : 53);
                auto* Face = WidgetTree->ConstructWidget<UDominoTileFaceWidget>(); Face->Configure(Tile.Left, Tile.Right, false);
                Face->SetVisibility(ESlateVisibility::HitTestInvisible);
                Face->SetToolTipText(DominoText::Text(FString::Printf(TEXT("[%d|%d]"), Tile.Left, Tile.Right)));
                Size->SetContent(Face); Tiles->AddChildToHorizontalBox(Size)->SetPadding(FMargin(0, 0, 5, 0));
            }
        }
    }
}

void UDominoHandEndWidget::Refresh()
{
    using namespace DominoPresentationStyle;
    const auto& S = Displayed.Summary;
    HeaderText = S.WinningTeam == INDEX_NONE ? TEXT("Hand Tied - Points Carried Forward") :
        Seat >= 0 && Seat < 4 ? (S.WinningTeam == Seat % 2 ? TEXT("Your Team Won The Hand!") : TEXT("Opponents Won The Hand!")) :
        DominoText::Format(TEXT("Team %d Won The Hand!"), S.WinningTeam);
    ExplanationText = S.Reason==EDominoHandEndReason::EqualityCarry
        ? DominoText::Format(TEXT("Equal totals: %d = %d. No points awarded. Carry keeps the larger of previous %d and this hand's combined %d: %d goes forward."),S.Team0Subtotal,S.Team1Subtotal,S.CarryIn,S.CarryCandidate,S.CarryOut)
        : DominoText::Format(TEXT("Team %d receives the losing team's %d points + %d carried points = %d awarded."),S.WinningTeam,S.BaseAward,S.CarryIn,S.AwardedPoints);
    if (!Heading) return;
    if (BuiltSerial != Displayed.Serial || BuiltSeat != Seat || BuiltLanguage != DominoText::GetLanguage())
    {
        BuildPlayers(); BuiltSerial = Displayed.Serial; BuiltSeat = Seat; BuiltLanguage=DominoText::GetLanguage();
    }
    Heading->SetText(DominoText::Text(HeaderText));
    const TCHAR* SeatNames[] = {TEXT("You"), TEXT("Left player"), TEXT("Partner"), TEXT("Right player")};
    const bool bKnownSeats = Seat >= 0 && Seat < 4 && S.ResolvingSeat >= 0 && S.ResolvingSeat < 4;
    Reason->SetText(S.Reason==EDominoHandEndReason::NormalFinish
        ? FText::FromString(bKnownSeats
            ? (S.ResolvingSeat == Seat ? DominoText::String(TEXT("You played the last tile"))
                : DominoText::Format(TEXT("%s played the last tile"), *DominoText::String(SeatNames[(S.ResolvingSeat - Seat + 4) % 4])))
            : DominoText::Format(TEXT("Normal finish - Seat %d played their last tile"),S.ResolvingSeat))
        : DominoText::Text(S.Reason==EDominoHandEndReason::BlockedWin?TEXT("Blocked hand - lower team total wins"):TEXT("Equality lock - points carried forward")));
    Text(Heading, 28, S.WinningTeam == INDEX_NONE ? AmberHighlight :
        Seat >= 0 && Seat < 4 && S.WinningTeam != Seat % 2 ? DangerText : AntiqueGold);
    const int32 LocalTeam = Seat >= 0 && Seat < 4 ? Seat % 2 : 0;
    const int32 OurSubtotal = LocalTeam == 0 ? S.Team0Subtotal : S.Team1Subtotal;
    const int32 TheirSubtotal = LocalTeam == 0 ? S.Team1Subtotal : S.Team0Subtotal;
    Totals->SetText(FText::FromString(DominoText::Format(TEXT("Left in hand: your team %d · opponents %d"), OurSubtotal, TheirSubtotal)));
    Award->SetText(FText::FromString(S.WinningTeam == INDEX_NONE ? DominoText::String(TEXT("TIE"))
        : DominoText::Format(TEXT("+%d points"), S.bInitial13RuleApplied ? S.OfficialAwardedPoints : S.AwardedPoints)));
    for (int32 Column = 0; Column < TeamNames.Num(); ++Column)
    {
        const int32 Team = Column == 0 ? LocalTeam : 1 - LocalTeam;
        const bool bWinner = Team == S.WinningTeam;
        TeamNames[Column]->SetText(DominoText::Text(Column == 0 ? TEXT("YOUR TEAM") : TEXT("OPPONENTS")));
        Text(TeamNames[Column], 16, bWinner ? Gold : TextMain);
        TeamScores[Column]->SetColorAndOpacity(bWinner ? AntiqueGold : Ivory);
        TeamBars[Column]->SetFillColorAndOpacity(Column == 0 ? TeamAColor : TeamBColor);
        if (RevealSerial != Displayed.Serial)
        {
            const int32 After = Team == 0 ? S.Team0SetScore : S.Team1SetScore;
            TeamBars[Column]->SetPercent(FMath::Clamp(After / 101.f, 0.f, 1.f));
            TeamScores[Column]->SetText(FText::AsNumber(After));
        }
    }
    DetailScroll->SetVisibility(bDetailsOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (UWidget* Spacer = GetWidgetFromName(TEXT("HandEndSpacer"))) Spacer->SetVisibility(bDetailsOpen ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    Award->SetVisibility(bDetailsOpen ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    DetailsCaption->SetText(DominoText::Text(bDetailsOpen ? TEXT("HIDE DETAILS") : TEXT("DETAILS")));
    if (ReplayCaption) ReplayCaption->SetText(DominoText::Text(TEXT("REPLAY")));
    Explanation->SetText(FText::FromString(ExplanationText));
    Carry->SetText(DominoText::Text(S.CarryOut > 0 ? DominoText::Format(TEXT("Carry-in %d   /   Award now %d   /   Carry-out %d - goes to a later winner"), S.CarryIn, S.AwardedPoints, S.CarryOut) :
        DominoText::Format(TEXT("Carry-in %d   /   New hand %d   /   Final award %d   /   Carry-out 0"), S.CarryIn, S.BaseAward, S.AwardedPoints)));
    FString Notes;
    if (S.bInitial13RuleApplied) Notes += DominoText::String(S.Initial13Explanation) + TEXT("  ");
    for(const auto& P:S.Players) if(P.bLoneDoubleBlank) Notes+=DominoText::Format(TEXT("Seat %d: lone [0|0] counts as 10 points, not 0 pips."),P.Seat)+TEXT("  ");
    Special->SetText(FText::FromString(Notes)); Special->SetVisibility(Notes.IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::HitTestInvisible);
    Starter->SetText(S.bInitial13PhaseStillActive ? DominoText::Text(TEXT("Növbəti əl: yeni paylamada [1|1] daşını alan oyunçu başlayır")) : S.NextStartingSeat!=INDEX_NONE
        ? FText::FromString(Seat >= 0 && Seat < 4 && S.NextStartingSeat >= 0 && S.NextStartingSeat < 4
            ? DominoText::Format(TEXT("Next hand starts with: %s"), *DominoText::String(SeatNames[(S.NextStartingSeat - Seat + 4) % 4]))
            : DominoText::Format(TEXT("Next hand: Seat %d / Team %d starts"),S.NextStartingSeat,S.NextStartingTeam))
        : DominoText::Text(TEXT("Next set starter is determined by the required double after dealing")));
    Score->SetText(FText::FromString(DominoText::Format(TEXT("Match wins   %d : %d   /   first to %d"),
        LocalTeam == 0 ? S.Team0MatchWins : S.Team1MatchWins, LocalTeam == 0 ? S.Team1MatchWins : S.Team0MatchWins, S.MatchTarget)));
    const bool bReady = Displayed.ContinuedSeats.Contains(Seat);
    const bool bCanContinue = bReviewVisible && Seat >= 0 && Seat < 4 && !bReady;
    ContinueButton->SetIsEnabled(bCanContinue);
    // Slate fades disabled child text; white keeps the waiting label readable after that fade.
    Text(ContinueCaption, 17, bCanContinue ? OnGold : FLinearColor::White);
    ContinueCaption->SetText(DominoText::Text(bReady ? TEXT("Waiting for players...") : S.bMatchComplete ? TEXT("Close summary") : S.bSetComplete ? TEXT("NEXT SET") : TEXT("NEXT HAND")));
    // Computers never press Ready, so a 0/4 count only means something when other humans sit at the table.
    const FDominoPresentationState* Table = OwnerController ? OwnerController->GetPresentationState() : nullptr;
    int32 Humans = 0;
    if (Table) for (const bool bBot : Table->PublicSeatBotControlled) Humans += bBot ? 0 : 1;
    const int32 SecondsLeft = FMath::Max(0, FMath::CeilToInt(Displayed.ReviewDeadline - Now));
    Deadline->SetText(FText::FromString(Humans > 1
        ? DominoText::Format(TEXT("Ready %d/4 · continues in %ds"), Displayed.ContinuedSeats.Num(), SecondsLeft)
        : DominoText::Format(TEXT("Continues in %ds"), SecondsLeft)));
}

void UDominoHandEndWidget::HandleReplay()
{
    if (!OwnerController || !bReviewVisible) return;
    UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    OwnerController->StartHandReplay();
    if (OwnerController->IsHandReplaying()) SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoHandEndWidget::HandleContinue()
{
    if (OwnerController && bReviewVisible && Seat >= 0 && Seat < 4 && !Displayed.ContinuedSeats.Contains(Seat))
        OwnerController->RequestContinueHandFromHUD(Displayed.Serial);
}
