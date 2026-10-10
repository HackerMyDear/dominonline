#include "DominoHandEndWidget.h"
#include "DominoPlayerController.h"
#include "DominoPresentationStyle.h"
#include "DominoTileFaceWidget.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UDominoHandEndWidget::Present(const FDominoPublicHandResult& Result, int32 LocalSeat, float ServerNow, ADominoPlayerController* Controller)
{
    Displayed = Result; Seat = LocalSeat; Now = ServerNow; OwnerController = Controller;
    bReviewVisible = Result.Serial > 0 && Result.Summary.bValid && Result.bAwaitingContinue;
    SetVisibility(bReviewVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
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
    UBorder* Shade = WidgetTree->ConstructWidget<UBorder>();
    Shade->SetBrushColor(Charcoal.CopyWithNewOpacity(.82f));
    auto* ShadeSlot = Canvas->AddChildToCanvas(Shade);
    ShadeSlot->SetAnchors(FAnchors(0, 0, 1, 1)); ShadeSlot->SetOffsets(FMargin(0));
    UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HandEndFrame"));
    Panel(Frame, Walnut); Frame->SetPadding(FMargin(22.f, 14.f));
    auto* FrameSlot = Canvas->AddChildToCanvas(Frame);
    FrameSlot->SetPosition(FVector2D(72, 24)); FrameSlot->SetSize(FVector2D(1136, 672));
    UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(); Frame->SetContent(Content);
    auto Label = [&](UVerticalBox* Parent, FName Name, int32 FontSize, FLinearColor Color)
    {
        auto* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        Text(T, FontSize, Color); T->SetAutoWrapText(true);
        Parent->AddChildToVerticalBox(T)->SetPadding(FMargin(0, 2)); return T;
    };
    auto* Kicker = Label(Content, TEXT("HandEndKicker"), 13, AntiqueGold);
    Kicker->SetText(FText::FromString(TEXT("HAND COMPLETE   /   SCORE BREAKDOWN")));
    Heading = Label(Content, TEXT("HandEndHeading"), 28, Ivory);
    Reason = Label(Content, TEXT("HandEndReason"), 17, Muted);
    PlayerColumns = WidgetTree->ConstructWidget<UHorizontalBox>();
    Content->AddChildToVerticalBox(PlayerColumns)->SetPadding(FMargin(0, 8, 0, 6));
    UHorizontalBox* TotalRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    Content->AddChildToVerticalBox(TotalRow)->SetPadding(FMargin(0, 3));
    Totals = WidgetTree->ConstructWidget<UTextBlock>(); Text(Totals, 19, Ivory);
    auto* TotalSlot = TotalRow->AddChildToHorizontalBox(Totals); TotalSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); TotalSlot->SetVerticalAlignment(VAlign_Center);
    Award = WidgetTree->ConstructWidget<UTextBlock>(); Text(Award, 25, AntiqueGold);
    TotalRow->AddChildToHorizontalBox(Award)->SetVerticalAlignment(VAlign_Center);
    Explanation = Label(Content, TEXT("HandEndExplanation"), 16, Ivory);
    Carry = Label(Content, TEXT("HandEndCarry"), 17, AmberHighlight);
    Special = Label(Content, TEXT("HandEndSpecial"), 15, AmberHighlight);
    Starter = Label(Content, TEXT("HandEndStarter"), 17, Ivory);
    UHorizontalBox* Footer = WidgetTree->ConstructWidget<UHorizontalBox>();
    Content->AddChildToVerticalBox(Footer)->SetPadding(FMargin(0, 8, 0, 0));
    UVerticalBox* ScoreColumn = WidgetTree->ConstructWidget<UVerticalBox>();
    auto* ScoreSlot = Footer->AddChildToHorizontalBox(ScoreColumn); ScoreSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); ScoreSlot->SetVerticalAlignment(VAlign_Center);
    Score = Label(ScoreColumn, TEXT("HandEndScore"), 18, Ivory);
    Deadline = Label(ScoreColumn, TEXT("HandEndDeadline"), 13, Muted);
    USizeBox* ActionSize = WidgetTree->ConstructWidget<USizeBox>(); ActionSize->SetWidthOverride(264); ActionSize->SetHeightOverride(76);
    Footer->AddChildToHorizontalBox(ActionSize)->SetVerticalAlignment(VAlign_Center);
    ContinueButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HandEndContinue")); Button(ContinueButton, true); ActionSize->SetContent(ContinueButton);
    ContinueCaption = WidgetTree->ConstructWidget<UTextBlock>(); Text(ContinueCaption, 20, Ivory); ContinueCaption->SetJustification(ETextJustify::Center);
    ContinueButton->SetContent(ContinueCaption);
    ContinueButton->OnClicked.AddDynamic(this, &UDominoHandEndWidget::HandleContinue);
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
        TeamTitle->SetText(FText::FromString(FString::Printf(TEXT("TEAM %d   /   %s"), Team, Seat >= 0 && Seat < 4 ? (Seat % 2 == Team ? TEXT("YOUR TEAM") : TEXT("OPPONENTS")) : TEXT("PLAYERS"))));
        Column->AddChildToVerticalBox(TeamTitle)->SetPadding(FMargin(0, 0, 0, 5));
        for (const auto& P : Displayed.Summary.Players)
        {
            if (P.Team != Team) continue;
            ++RenderedPlayerCount;
            auto* Card = WidgetTree->ConstructWidget<UBorder>(); Panel(Card, Charcoal); Card->SetPadding(FMargin(12, 5));
            auto* CardSize = WidgetTree->ConstructWidget<USizeBox>(); CardSize->SetHeightOverride(110); CardSize->SetContent(Card);
            Column->AddChildToVerticalBox(CardSize)->SetPadding(FMargin(0, 0, 0, 5));
            auto* Body = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Body);
            auto* Name = WidgetTree->ConstructWidget<UTextBlock>(); Text(Name, 16, Ivory);
            const int32 Relative = Seat >= 0 && Seat < 4 ? (P.Seat - Seat + 4) % 4 : INDEX_NONE;
            const TCHAR* Names[] = {TEXT("You"), TEXT("Left player"), TEXT("Partner"), TEXT("Right player")};
            Name->SetText(FText::FromString(FString::Printf(TEXT("%s  /  Seat %d     %d points%s"),
                Relative >= 0 ? Names[Relative] : TEXT("Player"), P.Seat, P.HandPoints, P.bLoneDoubleBlank ? TEXT(" *") : TEXT(""))));
            Body->AddChildToVerticalBox(Name)->SetPadding(FMargin(0, 0, 0, 3));
            auto* Tiles = WidgetTree->ConstructWidget<UHorizontalBox>(); Body->AddChildToVerticalBox(Tiles);
            if (P.RemainingTiles.IsEmpty())
            {
                auto* Empty = WidgetTree->ConstructWidget<UTextBlock>(); Text(Empty, 17, Muted);
                Empty->SetText(FText::FromString(TEXT("Finished - no tiles remaining")));
                Tiles->AddChildToHorizontalBox(Empty)->SetPadding(FMargin(0, 20));
            }
            for (const auto& Tile : P.RemainingTiles)
            {
                ++RenderedTileCount;
                auto* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetWidthOverride(38); Size->SetHeightOverride(67);
                auto* Face = WidgetTree->ConstructWidget<UDominoTileFaceWidget>(); Face->Configure(Tile.Left, Tile.Right, false);
                Face->SetVisibility(ESlateVisibility::HitTestInvisible);
                Face->SetToolTipText(FText::FromString(FString::Printf(TEXT("[%d|%d]"), Tile.Left, Tile.Right)));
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
        FString::Printf(TEXT("Team %d Won The Hand!"), S.WinningTeam);
    ExplanationText = S.ScoringExplanation;
    if (!Heading) return;
    if (BuiltSerial != Displayed.Serial || BuiltSeat != Seat)
    {
        BuildPlayers(); BuiltSerial = Displayed.Serial; BuiltSeat = Seat;
    }
    Heading->SetText(FText::FromString(HeaderText)); Reason->SetText(FText::FromString(S.ReasonText));
    Text(Heading, 28, S.WinningTeam == INDEX_NONE ? AmberHighlight :
        Seat >= 0 && Seat < 4 && S.WinningTeam != Seat % 2 ? DangerText : AntiqueGold);
    Totals->SetText(FText::FromString(FString::Printf(TEXT("TEAM 0   %d points        TEAM 1   %d points"), S.Team0Subtotal, S.Team1Subtotal)));
    Award->SetText(FText::FromString(FString::Printf(TEXT("AWARDED   +%d"), S.AwardedPoints)));
    Explanation->SetText(FText::FromString(S.ScoringExplanation));
    Carry->SetText(FText::FromString(S.CarryOut > 0 ? FString::Printf(TEXT("Carry-in %d   /   Award now %d   /   Carry-out %d - goes to a later winner"), S.CarryIn, S.AwardedPoints, S.CarryOut) :
        FString::Printf(TEXT("Carry-in %d   /   New hand %d   /   Final award %d   /   Carry-out 0"), S.CarryIn, S.BaseAward, S.AwardedPoints)));
    Special->SetText(FText::FromString(S.SpecialRuleNotes)); Special->SetVisibility(S.SpecialRuleNotes.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    Starter->SetText(FText::FromString(S.NextStarterText));
    Score->SetText(FText::FromString(FString::Printf(TEXT("101 score   %d : %d     /     Match wins   %d : %d  (first to %d)"),
        S.Team0SetScore, S.Team1SetScore, S.Team0MatchWins, S.Team1MatchWins, S.MatchTarget)));
    const bool bReady = Displayed.ContinuedSeats.Contains(Seat);
    const bool bCanContinue = bReviewVisible && Seat >= 0 && Seat < 4 && !bReady;
    ContinueButton->SetIsEnabled(bCanContinue);
    // Slate fades disabled child text; white keeps the waiting label readable after that fade.
    Text(ContinueCaption, 20, bCanContinue ? Ivory : FLinearColor::White);
    ContinueCaption->SetText(FText::FromString(bReady ? TEXT("Waiting for players...") : S.bMatchComplete ? TEXT("Close summary") : S.bSetComplete ? TEXT("Continue to next set") : TEXT("Continue to next hand")));
    Deadline->SetText(FText::FromString(FString::Printf(TEXT("%d player%s confirmed   /   Auto continue in %ds"),
        Displayed.ContinuedSeats.Num(), Displayed.ContinuedSeats.Num() == 1 ? TEXT("") : TEXT("s"), FMath::Max(0, FMath::CeilToInt(Displayed.ReviewDeadline - Now)))));
}

void UDominoHandEndWidget::HandleContinue()
{
    if (OwnerController && bReviewVisible && Seat >= 0 && Seat < 4 && !Displayed.ContinuedSeats.Contains(Seat))
        OwnerController->RequestContinueHandFromHUD(Displayed.Serial);
}
