#include "DominoPrototypeHUDWidget.h"
#include "DominoText.h"
#include "DominoShare.h"
#include "HAL/PlatformTime.h"
#include "DominoPresentationStyle.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.h"
#include "DominoPresentationAudio.h"
#include "DominoShufflePresentation.h"
#include "DominoPlacementWidget.h"
#include "DominoHandGestureWidget.h"
#include "Domino3DPrototype.h"
#include "DominoMobilePresentation.h"
#include "DominoTransportSubsystem.h"
#include "Engine/GameInstance.h"
#include "DominoQuickReactionWidget.h"
#include "DominoMatchEndWidget.h"
#include "Components/Button.h"
#include "DominoComputerLevels.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ButtonSlot.h"

namespace
{
    constexpr float LandscapeHandTopInset = 184.f;
    constexpr float CoachHandGap = 16.f;
    // Narrower than the 584 hand so it clears the 56 px quick-reaction button above the hand's right edge.
    constexpr float CoachLandscapeWidth = 440.f;
}

void UDominoPrototypeHUDWidget::BuildCafeWidgetTree()
{
    using namespace DominoPresentationStyle;
    bCafeLayout = true;
    UCanvasPanel* Canvas = LandscapeCanvas(WidgetTree);
    CafeDesignSize = Cast<USizeBox>(Canvas->GetParent());
    PlacementTargets = WidgetTree->ConstructWidget<UDominoPlacementWidget>(UDominoPlacementWidget::StaticClass(), TEXT("TablePlacementTargets"));
    PlacementTargets->Configure(this);
    UCanvasPanelSlot* TargetSlot = Canvas->AddChildToCanvas(PlacementTargets);
    TargetSlot->SetAnchors(FAnchors(0.f,0.f,1.f,1.f)); TargetSlot->SetOffsets(FMargin(0.f));
    // Table input lies behind every HUD panel; the hand and menu keep their own touch handling.
    TargetSlot->SetZOrder(-1);
    PlacementTargets->SetTargets({});
    auto PanelAt = [&](const FName Name, FVector2D Position, FVector2D Size)
    {
        UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
        HudPanel(Border);
        UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Border);
        Slot->SetPosition(Position); Slot->SetSize(Size);
        UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
        Border->SetContent(Content);
        return Content;
    };
    auto Label = [&](UVerticalBox* Parent, FName Name, int32 Size, FLinearColor Color = Ivory)
    {
        UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        Text(Block, Size, Color);
        Parent->AddChildToVerticalBox(Block)->SetPadding(FMargin(0.f, 1.f));
        return Block;
    };
    auto Action = [&](UHorizontalBox* Row, FName Name, const TCHAR* Caption, bool bPrimary = false)
    {
        UButton* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
        Button(Control, bPrimary);
        UTextBlock* CaptionWidget = WidgetTree->ConstructWidget<UTextBlock>();
        Text(CaptionWidget, 16, Ivory);
        CaptionWidget->SetColorAndOpacity(FSlateColor::UseForeground());
        CaptionWidget->SetText(DominoText::Text(Caption));
        CaptionWidget->SetJustification(ETextJustify::Center);
        Control->SetContent(CaptionWidget);
        UHorizontalBoxSlot* Slot = Row->AddChildToHorizontalBox(Control);
        Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Slot->SetPadding(FMargin(3.f));
        return Control;
    };

    UVerticalBox* Brand = PanelAt(TEXT("CafeBrand"), FVector2D(20, 18), FVector2D(216, 58));
    // 22 keeps the wordmark inside the 216-unit landscape badge.
    UTextBlock* BrandLabel = Label(Brand, TEXT("DominonlineBrand"), 22, AntiqueGold);
    BrandText(BrandLabel, 22); BrandLabel->SetText(DominoText::Text(TEXT("Dominonline")));
    Label(Brand, TEXT("DominonlineSubBrand"), 11, Muted)->SetVisibility(ESlateVisibility::Collapsed);
    // The wordmark belongs to the menus; at the table its corner goes to the turn panel.
    Brand->GetParent()->SetVisibility(ESlateVisibility::Collapsed);

    UVerticalBox* Score = PanelAt(TEXT("CafeScore"), FVector2D(388, 18), FVector2D(504, 70));
    // Score pill: the one number everyone looks for, with the target underneath.
    Cast<UBorder>(Score->GetParent())->SetBrush(FSlateRoundedBoxBrush(BgDeep.CopyWithNewOpacity(.86f), 35.f, HairlineStrong, 1.f));
    Cast<UBorder>(Score->GetParent())->SetPadding(FMargin(20.f, 6.f));
    ScorePanelTextBlock = Label(Score, TEXT("ScorePanel"), 24);
    BrandText(ScorePanelTextBlock, 24); ScorePanelTextBlock->SetColorAndOpacity(FSlateColor(TextMain));
    ScorePanelTextBlock->SetJustification(ETextJustify::Center);
    PhaseTextBlock = Label(Score, TEXT("PhaseStatus"), 12, TextDim);
    PhaseTextBlock->SetJustification(ETextJustify::Center);

    UVerticalBox* View = PanelAt(TEXT("CafeView"), FVector2D(1076, 18), FVector2D(184, 64));
    // Three round icons instead of three text buttons: view, sound and the game menu.
    Cast<UBorder>(View->GetParent())->SetBrush(FSlateNoResource());
    Cast<UBorder>(View->GetParent())->SetPadding(FMargin(0.f));
    UHorizontalBox* ViewRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    View->AddChildToVerticalBox(ViewRow)->SetHorizontalAlignment(HAlign_Right);
    auto IconAction = [&](FName Name, EDominoPresentationGlyph Glyph, const TCHAR* Tip)
    {
        UButton* Control = DominoUi::MakeIconButton(*WidgetTree, Glyph, 56.f, DominoText::Text(Tip), Name);
        UHorizontalBoxSlot* IconSlot = ViewRow->AddChildToHorizontalBox(Control);
        IconSlot->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f)); IconSlot->SetVerticalAlignment(VAlign_Center);
        return Control;
    };
    ViewModeButton = IconAction(TEXT("ViewMode"), EDominoPresentationGlyph::Center, TEXT("Seated"));
    ViewModeButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleViewModeClicked);
    UButton* Sound = IconAction(TEXT("SoundToggle"), EDominoPresentationGlyph::Sound, TEXT("Sound"));
    SoundToggleText = nullptr;
    UButton* Menu = IconAction(TEXT("ReturnToMenu"), EDominoPresentationGlyph::Menu, TEXT("Menu"));
    Menu->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleMenuClicked);
    Sound->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSoundToggleClicked);

    UVerticalBox* Turn = PanelAt(TEXT("CafeTurn"), FVector2D(20, 18), FVector2D(280, 132));
    TurnIndicatorTextBlock = Label(Turn, TEXT("TurnIndicator"), 18);
    BrandText(TurnIndicatorTextBlock, 18);
    TurnIndicatorTextBlock->SetAutoWrapText(true);
    TimerTextBlock = Label(Turn, TEXT("TimerStatus"), 17, AntiqueGold);
    BoardTextBlock = Label(Turn, TEXT("BoardState"), 13, Muted);
    ConnectionStatusTextBlock = Label(Turn, TEXT("ConnectionStatus"), 10, Muted);
    ConnectionStatusTextBlock->SetVisibility(ESlateVisibility::Collapsed);

    SeatPanelBorders.Reset(); SeatPanelTextBlocks.Reset(); SeatBadges.Reset();
    const FVector2D Positions[] = { FVector2D(0, 0), FVector2D(20, 426), FVector2D(550, 254), FVector2D(1080, 426) };
    for (int32 Seat = 0; Seat < 4; ++Seat)
    {
        UVerticalBox* SeatContent = PanelAt(*FString::Printf(TEXT("SeatPanel%d"), Seat), Positions[Seat], FVector2D(184, 66));
        UBorder* Border = Cast<UBorder>(SeatContent->GetParent());
        // The panel itself is invisible; the badge carries avatar, team ring, name and the turn timer.
        Border->SetBrush(FSlateNoResource()); Border->SetPadding(FMargin(0.f));
        UOverlay* Identity = WidgetTree->ConstructWidget<UOverlay>();
        Border->SetContent(Identity);
        UDominoPlayerBadge* Badge = WidgetTree->ConstructWidget<UDominoPlayerBadge>(UDominoPlayerBadge::StaticClass(), *FString::Printf(TEXT("SeatBadge%d"), Seat));
        Badge->Configure(Seat, 52.f);
        Badge->SetTeam(Seat % 2 == 0 ? EDominoBadgeTeam::TeamA : EDominoBadgeTeam::TeamB);
        Badge->SetVisibility(ESlateVisibility::HitTestInvisible);
        UOverlaySlot* BadgeSlot = Identity->AddChildToOverlay(Badge);
        BadgeSlot->SetVerticalAlignment(VAlign_Center); BadgeSlot->SetHorizontalAlignment(HAlign_Left);
        // The legacy caption stays for tests and accessibility; the badge shows the same facts.
        UTextBlock* SeatLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("SeatPanelText%d"), Seat));
        Text(SeatLabel, 13);
        Identity->AddChildToOverlay(SeatLabel);
        SeatLabel->SetVisibility(ESlateVisibility::Collapsed);
        SeatPanelBorders.Add(Border); SeatPanelTextBlocks.Add(SeatLabel); SeatBadges.Add(Badge);
        Border->SetVisibility(ESlateVisibility::Collapsed);
    }

    // The touch rack is the large, readable representation of the owner's hand.
    // The physical 5 cm tiles remain at real scale on the table.
    UVerticalBox* Hand = PanelAt(TEXT("CafeHand"), FVector2D(348, 720.f - LandscapeHandTopInset), FVector2D(584, 168));
    Cast<UBorder>(Hand->GetParent())->SetPadding(FMargin(8.f,4.f));
    // A thin rail rather than a heavy box: the tiles are the content.
    Cast<UBorder>(Hand->GetParent())->SetBrush(FSlateRoundedBoxBrush(BgDeep.CopyWithNewOpacity(.55f), 20.f, Hairline, 1.f));
    HandTextBlock = Label(Hand, TEXT("HandStatus"), 12, Muted);
    HandTextBlock->SetJustification(ETextJustify::Center);
    // The tiles already show how many there are; the caption stays for screen readers and tests.
    HandTextBlock->SetVisibility(ESlateVisibility::Collapsed);
    HandButtonBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HandButtons"));
    UOverlay* HandInput = WidgetTree->ConstructWidget<UOverlay>();
    Hand->AddChildToVerticalBox(HandInput)->SetHorizontalAlignment(HAlign_Center);
    HandInput->AddChildToOverlay(HandButtonBox)->SetHorizontalAlignment(HAlign_Center);
    UDominoHandGestureWidget* GestureSurface = WidgetTree->ConstructWidget<UDominoHandGestureWidget>();
    GestureSurface->Configure(this);
    UOverlaySlot* GestureSlot = HandInput->AddChildToOverlay(GestureSurface);
    GestureSlot->SetHorizontalAlignment(HAlign_Fill);
    GestureSlot->SetVerticalAlignment(VAlign_Fill);
    LegalMoveTextBlock = Label(Hand, TEXT("LegalMoveHint"), 12, Ivory);
    LegalMoveTextBlock->SetAutoWrapText(true);
    LegalMoveTextBlock->SetJustification(ETextJustify::Center);
    PassStateTextBlock = Label(Hand, TEXT("PassState"), 13, AmberHighlight);
    PassStateTextBlock->SetAutoWrapText(true);
    PassStateTextBlock->SetJustification(ETextJustify::Center);

    UVerticalBox* Actions = PanelAt(TEXT("CafeActions"), FVector2D(948, 602), FVector2D(312, 102));
    // The action buttons carry their own surface; a second panel behind them only added weight.
    Cast<UBorder>(Actions->GetParent())->SetBrush(FSlateNoResource());
    UHorizontalBox* ActionRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    Actions->AddChildToVerticalBox(ActionRow);
    PlayLeftButton = Action(ActionRow, TEXT("PlayLeft"), TEXT("Play left"), true);
    PlayRightButton = Action(ActionRow, TEXT("PlayRight"), TEXT("Play right"), true);
    PlayLeftButton->SetVisibility(ESlateVisibility::Collapsed);
    PlayRightButton->SetVisibility(ESlateVisibility::Collapsed);
    // Pass only appears when it is the one move left, so it is the primary action.
    PassButton = Action(ActionRow, TEXT("Pass"), TEXT("Pass"), true);
    StartMatchButton = Action(ActionRow, TEXT("StartMatch"), TEXT("Start"));
    VsComputerButton = Action(ActionRow, TEXT("VsComputer"), TEXT("Play"));
    PlayLeftButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandlePlayLeftClicked);
    PlayRightButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandlePlayRightClicked);
    PassButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandlePassClicked);
    StartMatchButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleStartMatchClicked);
    VsComputerButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleVsComputerClicked);
    FeedbackTextBlock = Label(Hand, TEXT("Feedback"), 12, Muted);
    FeedbackTextBlock->SetAutoWrapText(true);

    UVerticalBox* Look = PanelAt(TEXT("CafeLook"), FVector2D(20, 602), FVector2D(216, 102));
    UTextBlock* LookHeading = Label(Look, TEXT("LookControlsHeading"), 11, Muted);
    LookHeading->SetText(DominoText::Text(TEXT("LOOK AROUND")));
    LookHeading->SetJustification(ETextJustify::Center);
    LookHeading->SetVisibility(ESlateVisibility::Collapsed);
    Cast<UBorder>(Look->GetParent())->SetPadding(FMargin(4.f, 3.f));
    LookControls = WidgetTree->ConstructWidget<UHorizontalBox>();
    Look->AddChildToVerticalBox(LookControls);
    auto LookAction = [&](FName Name, EDominoPresentationGlyph Kind)
    {
        UButton* Control = Action(LookControls, Name, TEXT(""));
        UDominoPresentationGlyphWidget* Symbol = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
        Symbol->Configure(Kind, 24.f); Symbol->SetVisibility(ESlateVisibility::HitTestInvisible); Control->SetContent(Symbol);
        FButtonStyle Style = Control->GetStyle();
        Style.SetNormalPadding(FMargin(10.f, 20.f)); Style.SetPressedPadding(FMargin(10.f, 21.f, 10.f, 19.f));
        Control->SetStyle(Style);
        Control->SetToolTipText(DominoText::Text(Name==TEXT("LookLeft") ? TEXT("Look left") : Name==TEXT("LookRight") ? TEXT("Look right") : TEXT("Center view")));
        return Control;
    };
    LookAction(TEXT("LookLeft"), EDominoPresentationGlyph::LeftArrow)->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleLookLeftClicked);
    LookAction(TEXT("LookCenter"), EDominoPresentationGlyph::Center)->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleLookCenterClicked);
    LookAction(TEXT("LookRight"), EDominoPresentationGlyph::RightArrow)->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleLookRightClicked);

    UVerticalBox* Result = PanelAt(TEXT("CafeResult"), FVector2D(435, 98), FVector2D(410, 54));
    ResultBorder = Cast<UBorder>(Result->GetParent());
    // Hand results are the celebratory beat: a solid gold banner rather than another glass panel.
    ResultBorder->SetBrush(FSlateRoundedBoxBrush(Gold, 27.f, GoldGlow, 2.f));
    ResultBorder->SetRenderTransformPivot(FVector2D(.5f, .5f));
    ResultText = Label(Result, TEXT("ResultMessage"), 16, OnGold);
    BrandText(ResultText, 17); ResultText->SetColorAndOpacity(FSlateColor(OnGold));
    ResultText->SetJustification(ETextJustify::Center);
    ResultBorder->SetVisibility(ESlateVisibility::Collapsed);

    // Commentator caption: a quiet pill under the result banner, never in the way of input.
    UVerticalBox* Commentary = PanelAt(TEXT("CafeCommentary"), FVector2D(380, 158), FVector2D(520, 40));
    CommentaryBorder = Cast<UBorder>(Commentary->GetParent());
    CommentaryBorder->SetBrush(FSlateRoundedBoxBrush(BgDeep.CopyWithNewOpacity(.72f), 20.f, Hairline, 1.f));
    CommentaryBorder->SetPadding(FMargin(16.f, 6.f));
    CommentaryText = Label(Commentary, TEXT("CommentaryLine"), 15, Ivory);
    CommentaryText->SetJustification(ETextJustify::Center);
    CommentaryText->SetAutoWrapText(true);
    CommentaryBorder->SetVisibility(ESlateVisibility::Collapsed);
    CommentarySeed = FMath::Rand();

    UVerticalBox* RoomInvite = PanelAt(TEXT("CafeRoomInvite"), FVector2D(300, 110), FVector2D(680, 112));
    RoomInviteBorder = Cast<UBorder>(RoomInvite->GetParent());
    RoomInviteBorder->SetPadding(FMargin(10.f, 5.f));
    RoomInviteCodeText = Label(RoomInvite, TEXT("RoomInviteCode"), 16, Ivory);
    RoomInviteCodeText->SetAutoWrapText(true);
    RoomInviteCodeText->SetText(DominoText::Text(TEXT("Dostlarınla qoşulma kodunu paylaş.")));
    UHorizontalBox* InviteActions = WidgetTree->ConstructWidget<UHorizontalBox>();
    RoomInvite->AddChildToVerticalBox(InviteActions);
    UButton* CopyInvite = Action(InviteActions, TEXT("CopyRoomInvite"), TEXT("Dostunu dəvət et"), true);
    CopyInvite->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleCopyRoomInviteCodeClicked);
    RoomInviteBorder->SetVisibility(ESlateVisibility::Collapsed);

    UVerticalBox* Vote = PanelAt(TEXT("VoteContainer"), FVector2D(380, 254), FVector2D(520, 106));
    VoteContainerBorder = Cast<UBorder>(Vote->GetParent());
    VotePromptTextBlock = Label(Vote, TEXT("VotePrompt"), 18);
    VotePanel = WidgetTree->ConstructWidget<UHorizontalBox>();
    Vote->AddChildToVerticalBox(VotePanel);
    Action(VotePanel, TEXT("VoteYes"), TEXT("Continue"), true)->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleVoteYesClicked);
    Action(VotePanel, TEXT("VoteNo"), TEXT("Finish"))->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleVoteNoClicked);
    VoteContainerBorder->SetVisibility(ESlateVisibility::Collapsed);
    CoachButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("CafeCoach"));
    // The solid gold action surface keeps the caption readable over the board.
    Button(CoachButton, true);
    CoachText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CafeCoachText"));
    Text(CoachText, 17, OnGold);
    CoachText->SetJustification(ETextJustify::Center);
    CoachText->SetColorAndOpacity(FSlateColor::UseForeground());
    const float TextWidth = CoachLandscapeWidth - CoachButton->GetStyle().NormalPadding.GetTotalSpaceAlong<Orient_Horizontal>();
    CoachText->SetWrapTextAt(TextWidth);
    CoachText->SetMinDesiredWidth(TextWidth);
    CoachButton->SetContent(CoachText);
    CastChecked<UButtonSlot>(CoachText->Slot)->SetPadding(FMargin(0.f));
    UCanvasPanelSlot* CoachSlot = Canvas->AddChildToCanvas(CoachButton);
    CoachSlot->SetAutoSize(true);
    CoachSlot->SetAlignment(FVector2D(.5f, 1.f));
    CoachSlot->SetPosition(FVector2D(640.f, 720.f - LandscapeHandTopInset - CoachHandGap));
    CoachButton->SetVisibility(ESlateVisibility::Collapsed);
    CoachButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleCoachClicked);
    // Quick reactions and gifts sit above the table and seat panels, below the game menu and seat lobby.
    QuickReactions = WidgetTree->ConstructWidget<UDominoQuickReactionWidget>(UDominoQuickReactionWidget::StaticClass(), TEXT("QuickReactions"));
    UCanvasPanelSlot* ReactionSlot = Canvas->AddChildToCanvas(QuickReactions);
    ReactionSlot->SetAnchors(FAnchors(0.f,0.f,1.f,1.f)); ReactionSlot->SetOffsets(FMargin(0.f));
    QuickReactions->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    QuickReactions->ConfigureForHud(this);
    BuildInGameSettings(Canvas);
    BuildSeatSelectionLobby(Canvas);
    if (OwningDominoController) UpdateResponsiveLayout(OwningDominoController->GetPresentationViewport());
    RebuildHandButtons();
    RefreshFromReplicatedState();
    UpdateTransportStatus();
}

bool UDominoPrototypeHUDWidget::IsWaitingForRoomPlayers(const FDominoPresentationState& State)
{
    return State.GameplayPhase == EDominoGameplayPhase::WaitingForPlayers && (State.bSeatSelectionLobby || State.bCloudflare);
}

UWidget* UDominoPrototypeHUDWidget::GetSeatPanelForSocial(int32 Seat) const
{
    return bCafeLayout && SeatPanelBorders.IsValidIndex(Seat) ? SeatPanelBorders[Seat].Get() : nullptr;
}

void UDominoPrototypeHUDWidget::UpdateCafePresentation()
{
    using namespace DominoPresentationStyle;
    if (!DominoGameState) return;
    if(bSettingsVisible && SettingsLanguage!=DominoText::GetLanguage())RefreshGameMenuSettings();
    const FDominoPresentationState& State = *DominoGameState;
    if (RoomInviteBorder)
    {
        RoomInviteBorder->SetVisibility(!RoomInviteCode.IsEmpty() && State.GameplayPhase == EDominoGameplayPhase::WaitingForPlayers
            ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
    const int32 LocalSeat = DominoPlayerState ? DominoPlayerState->SeatIndex : 0;
    const bool bTeamA = LocalSeat % 2 == 0;
    const int32 OurScore = bTeamA ? State.TeamASetScore : State.TeamBSetScore;
    const int32 TheirScore = bTeamA ? State.TeamBSetScore : State.TeamASetScore;
    ScorePanelTextBlock->SetText(FText::FromString(DominoText::Format(TEXT("Us   %d  :  %d   Them"), OurScore, TheirScore)));
    if (LastShownScore != FIntPoint(OurScore, TheirScore))
    {
        // The first reading only records the score; later changes pop.
        if (LastShownScore.X != INDEX_NONE) ScorePopStart = FPlatformTime::Seconds();
        LastShownScore = FIntPoint(OurScore, TheirScore);
    }
    const int32 ComputerLevel = OwningDominoController ? OwningDominoController->GetComputerMatchLevel() : 0;
    const int32 OurSets = bTeamA ? State.TeamAMatchWins : State.TeamBMatchWins, TheirSets = bTeamA ? State.TeamBMatchWins : State.TeamAMatchWins;
    // One short line: sets and target. The venue name belongs to the menu, not the table.
    (void)ComputerLevel;
    PhaseTextBlock->SetText(FText::FromString(DominoText::Format(TEXT("Sets %d : %d  ·  first to %d  ·  101 points"), OurSets, TheirSets, State.MatchTarget)));
    const float Remaining = FMath::Max(0.f, State.ServerTimerEndTime - State.GetServerWorldTimeSeconds());
    TimerTextBlock->SetText(DominoText::Text(State.CurrentTimerMode == EDominoPublicTimerMode::None ? (State.bHandActive ? TEXT("Choosing a tile") : TEXT("Ready to play"))
        : DominoText::Format(bPassRequired ? TEXT("Passing: %d s") : TEXT("Time left: %d s"), FMath::CeilToInt(Remaining))));
    Text(TimerTextBlock, 17, State.CurrentTimerMode != EDominoPublicTimerMode::None && Remaining < 5.f && bLocalPlayerTurn ? DangerText : AntiqueGold);
    const auto* ActiveShuffle = OwningDominoController ? OwningDominoController->GetShufflePresentation() : nullptr;
    const bool bBusyPresentation = ActiveShuffle && ActiveShuffle->IsPresenting();
    const bool bHoldingResult = ActiveShuffle && ActiveShuffle->GetStage() == EDominoShuffleStage::ResultHold;
    const bool bPlaying = State.bHandActive && !State.bMatchComplete && !bBusyPresentation;
    UpdateTurnFeedback(Remaining, bPlaying);
    UpdateCoach(bPlaying);
    if (auto* Actions = GetWidgetFromName(TEXT("CafeActions")))
        Actions->SetVisibility(!bBusyPresentation && (bPlaying || State.GameplayPhase == EDominoGameplayPhase::WaitingForPlayers)
            ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (bBusyPresentation && !State.bHandActive && State.LastHandResult.Serial == 0)
        PhaseTextBlock->SetText(DominoText::Text(TEXT("Preparing match   /   First to 3   /   101 points")));
    if (State.GameplayPhase == EDominoGameplayPhase::WaitingForPlayers && !IsWaitingForRoomPlayers(State))
    {
        TurnIndicatorTextBlock->SetText(DominoText::Text(TEXT("PREPARING MATCH")));
        TimerTextBlock->SetText(DominoText::Text(TEXT("Shuffling the tiles")));
        PhaseTextBlock->SetText(DominoText::Text(TEXT("Preparing match   /   First to 3   /   101 points")));
        Text(TimerTextBlock, 12, Muted);
    }
    else if (State.GameplayPhase == EDominoGameplayPhase::WaitingForPlayers)
    {
        TurnIndicatorTextBlock->SetText(DominoText::Text(TEXT("OYUNÇULAR GÖZLƏNİLİR")));
        TimerTextBlock->SetText(DominoText::Text(DominoText::Format(TEXT("%d / 4 oyunçu qoşulub"), State.LobbyPlayerCount)));
        PhaseTextBlock->SetText(DominoText::Text(State.bCanStartMatch
            ? TEXT("Otaq hazırdır. Host Start düyməsi ilə matçı başlada bilər.")
            : State.bCloudflare ? TEXT("Friends can join from the online room list. Four players are required.") : TEXT("Dəvət kodunu dostlarına göndər. Dörd oyunçu lazımdır.")));
        Text(TimerTextBlock, 12, Muted);
    }
    else if (!bPlaying)
    {
        TurnIndicatorTextBlock->SetText(DominoText::Text(State.bMatchComplete ? TEXT("MATCH FINISHED") : TEXT("HAND COMPLETE")));
        TimerTextBlock->SetText(DominoText::Text(State.bMatchComplete ? TEXT("Menu to play again") : TEXT("Next hand is preparing")));
        Text(TimerTextBlock, 12, Muted);
    }
    else if (bLocalPlayerTurn) TurnIndicatorTextBlock->SetText(DominoText::Text(bPassRequired ? TEXT("NO MATCHING TILE") : TEXT("YOUR TURN")));
    else if (State.CurrentPlayerIndex >= 0 && State.CurrentPlayerIndex < 4)
    {
        const int32 Relative = (State.CurrentPlayerIndex - LocalSeat + 4) % 4;
        const TCHAR* Names[] = { TEXT("YOUR TURN"), TEXT("LEFT IS PLAYING"), TEXT("PARTNER IS PLAYING"), TEXT("RIGHT IS PLAYING") };
        TurnIndicatorTextBlock->SetText(DominoText::Text(Names[Relative]));
    }
    const UDominoTransportSubsystem* WatchTransport = OwningDominoController && OwningDominoController->GetGameInstance()
        ? OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
    if (WatchTransport && WatchTransport->IsSpectating())
    {
        // "İzlə": the table is full or already playing, so this player only watches.
        TurnIndicatorTextBlock->SetText(DominoText::Text(TEXT("WATCHING")));
        TimerTextBlock->SetText(DominoText::Text(TEXT("When the match ends you can join the next table")));
        Text(TurnIndicatorTextBlock, 15, Ivory);
    }
    else
    Text(TurnIndicatorTextBlock, 15, bLocalPlayerTurn ? AmberHighlight : Ivory);
    const FString BoardHint = State.GameplayPhase == EDominoGameplayPhase::WaitingForPlayers ? TEXT("Private room") : State.bMatchComplete ? TEXT("Final result") : State.PlayedTileCount > 0
        ? DominoText::Format(TEXT("Open ends  %d  /  %d"), State.LeftOpenPip, State.RightOpenPip)
        : State.RequiredStartingDoublePip >= 0
            ? DominoText::Format(TEXT("Opening double  %d | %d"), State.RequiredStartingDoublePip, State.RequiredStartingDoublePip)
            : TEXT("Open with any tile");
    FString BoardDisplay = DominoText::String(BoardHint);
    if (State.Initial13.bAvailable && State.Initial13.bActive)
    {
        // Only name the phantom score once a team holds it; before that the rule is simply active.
        const FString Separator = bPortraitLayout ? TEXT(" · ") : TEXT("\n");
        if (State.Initial13.PhantomTeam == INDEX_NONE) BoardDisplay += Separator + DominoText::String(TEXT("13-point rule active"));
        else BoardDisplay += Separator + DominoText::Format(TEXT("Phantom points: %s %d (%d/3)"),
            *DominoText::String(State.Initial13.PhantomTeam == (bTeamA ? 0 : 1) ? TEXT("Your team") : TEXT("Opponents")),
            State.Initial13.PhantomPoints, State.Initial13.ConsecutiveHands);
    }
    BoardTextBlock->SetAutoWrapText(true);
    BoardTextBlock->SetText(FText::FromString(BoardDisplay));
    // Look-around buttons duplicated the drag gesture and crowded phones; A/D and arrows still turn on desktop.
    if (LookControls && LookControls->GetParent()) LookControls->GetParent()->GetParent()->SetVisibility(ESlateVisibility::Collapsed);
    for (int32 Seat = 0; Seat < SeatPanelBorders.Num(); ++Seat)
    {
        const int32 Relative = (Seat - LocalSeat + 4) % 4;
        const TCHAR* Names[] = { TEXT("You"), TEXT("Left"), TEXT("Partner"), TEXT("Right") };
        const auto& Counts = bHoldingResult ? ActiveShuffle->GetResult().RemainingCounts : State.PublicSeatHandCounts;
        const int32 Count = Counts.IsValidIndex(Seat) ? Counts[Seat] : 0;
        const bool bBot = State.PublicSeatBotControlled.IsValidIndex(Seat) && State.PublicSeatBotControlled[Seat];
        SeatPanelTextBlocks[Seat]->SetText(DominoText::Text(FString::Printf(TEXT("%s  /  %d\n%s"), *DominoText::String(Names[Relative]),
            Count, bPlaying && Seat == State.CurrentPlayerIndex ? *DominoText::String(TEXT("Playing")) : bBot ? *DominoText::String(TEXT("Computer")) : *DominoText::String(TEXT("Waiting")))));
        if (ActiveShuffle && ActiveShuffle->GetStage() == EDominoShuffleStage::Mixing)
            SeatPanelTextBlocks[Seat]->SetText(DominoText::Text(FString::Printf(TEXT("%s\n%s"), *DominoText::String(Names[Relative]),
                Seat == ActiveShuffle->GetShuffleSeat() ? *DominoText::String(TEXT("Mixing")) : *DominoText::String(TEXT("Next hand")))));
        const bool bSeatActive = bPlaying && Seat == State.CurrentPlayerIndex;
        if (bSeatActive) PulsingSeat = Seat;
        else if (PulsingSeat == Seat) PulsingSeat = INDEX_NONE;
        Text(SeatPanelTextBlocks[Seat], 13, bSeatActive ? OnGold : Ivory);
        if (UDominoPlayerBadge* Badge = SeatBadges.IsValidIndex(Seat) ? SeatBadges[Seat].Get() : nullptr)
        {
            const TCHAR* BadgeNames[] = { TEXT("You"), TEXT("Left"), TEXT("Partner"), TEXT("Right") };
            // Online tables show who sits where: the player's name (or "Computer" for a bot seat),
            // with the seat role kept in the detail line.
            const FString SeatName = State.LobbySeatNames.IsValidIndex(Seat) ? State.LobbySeatNames[Seat].TrimStartAndEnd() : FString();
            FText Title = DominoText::Text(BadgeNames[Relative]);
            FString Detail = DominoText::Format(TEXT("%d tiles"), Count);
            const bool bOnlineBot = bBot && State.bCloudflare;
            if (Relative != 0 && (bOnlineBot || (!bBot && !SeatName.IsEmpty())))
            {
                Title = bOnlineBot ? DominoText::Text(TEXT("Computer")) : FText::AsCultureInvariant(SeatName);
                Detail = DominoText::String(BadgeNames[Relative]) + TEXT(" · ") + Detail;
            }
            else if ((Relative == 1 || Relative == 3) && bBot && !State.bCloudflare && ComputerLevel >= 1
                && OwningDominoController->GetNetMode() == NM_Standalone)
            {
                // Offline ladder: the two opponents carry the level's names (left first, then right).
                Title = FText::AsCultureInvariant(DominoComputerLevels::OpponentName(ComputerLevel, Relative == 1 ? 0 : 1));
                Detail = DominoText::String(BadgeNames[Relative]) + TEXT(" · ") + Detail;
            }
            Badge->SetIdentity(Title, FText::FromString(Detail));
            Badge->SetTeam(Seat % 2 == 0 ? EDominoBadgeTeam::TeamA : EDominoBadgeTeam::TeamB);
            // The active seat's ring counts down the move timer and turns red in the last five seconds.
            const float Duration = static_cast<float>(FMath::Max(1, State.CurrentTimerDurationSeconds));
            const bool bTimed = bSeatActive && State.CurrentTimerMode != EDominoPublicTimerMode::None;
            Badge->SetTurnProgress(bTimed ? FMath::Clamp(Remaining / Duration, 0.f, 1.f) : bSeatActive ? 1.f : -1.f, bTimed && Remaining < 5.f);
        }
        SeatPanelBorders[Seat]->SetVisibility(Relative == 0 || (Relative == 2 && (bHoldingResult || State.bMatchComplete))
            ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
        if (UCanvasPanelSlot* SeatSlot = Cast<UCanvasPanelSlot>(SeatPanelBorders[Seat]->Slot))
        {
            const FVector2D Design = DominoMobilePresentation::HudDesignSize(LastLayoutViewport);
            const FVector2D Positions[] = { FVector2D(0, 0), FVector2D(20, Design.Y * .57f), FVector2D((Design.X - 184.f) * .5f, 100), FVector2D(Design.X - 204.f, Design.Y * .57f) };
            // Portrait side seats sit under the turn row: lower down they covered the chain.
            const FVector2D PortraitPositions[] = { FVector2D::ZeroVector, FVector2D(24, 192), FVector2D(266, 192), FVector2D(512, 192) };
            SeatSlot->SetPosition(bPortraitLayout ? PortraitPositions[Relative] : Positions[Relative]);
        }
    }
    // Legacy test summaries remain available, but live controls use the cafe style.
    for (UButton* Control : { PlayLeftButton.Get(), PlayRightButton.Get() })
    {
        Button(Control, Control->GetIsEnabled());
        FButtonStyle Style = Control->GetStyle();
        Style.SetNormalPadding(FMargin(12.f, 22.f)); Style.SetPressedPadding(FMargin(12.f, 23.f, 12.f, 21.f));
        Control->SetStyle(Style);
        if (UTextBlock* Caption = Cast<UTextBlock>(Control->GetContent())) { Text(Caption,16); Caption->SetColorAndOpacity(FSlateColor::UseForeground()); }
    }
    HandTextBlock->SetText(DominoText::Text(DominoText::Format(TEXT("YOUR HAND  /  %d %s"), DisplayedPrivateHand.Num(), DisplayedPrivateHand.Num() == 1 ? *DominoText::String(TEXT("TILE")) : *DominoText::String(TEXT("TILES")))));
    LegalMoveTextBlock->SetText(DominoText::Text(!bPlaying ? TEXT("") : !bLocalPlayerTurn ? TEXT("Select your next tile while you wait") : bPassRequired ? TEXT("")
        : SelectedHandIndex == INDEX_NONE ? TEXT("Tap a tile, then its place on the table") : TEXT("Tap a highlighted place on the table")));
    LegalMoveTextBlock->SetVisibility(CoachButton->IsVisible() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    PassStateTextBlock->SetText(DominoText::Text(bPassRequired && bLocalPlayerTurn ? TEXT("No legal move. Passing automatically.") : TEXT("")));
    PassStateTextBlock->SetVisibility(bPassRequired && bLocalPlayerTurn ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
    FeedbackTextBlock->SetText(DominoText::Text(Now < FeedbackUntil && !bFeedbackWasSuccessful && !ShouldSuppressCoachFeedback(FeedbackSource)
        ? FeedbackSource : TEXT("")));
    FeedbackTextBlock->SetVisibility(FeedbackTextBlock->GetText().IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    if (bHasScoreSnapshot && (State.TeamASetScore > PreviousAScore || State.TeamBSetScore > PreviousBScore))
    {
        const bool bAWon = State.TeamASetScore > PreviousAScore;
        const int32 Points = bAWon ? State.TeamASetScore - PreviousAScore : State.TeamBSetScore - PreviousBScore;
        ResultText->SetText(DominoText::Text(DominoText::Format(TEXT("%s  +%d points\nNext hand"), bAWon == bTeamA ? *DominoText::String(TEXT("Your team")) : *DominoText::String(TEXT("Opponents")), Points)));
        ResultUntil = Now + 3.f;
    }
    PreviousAScore = State.TeamASetScore; PreviousBScore = State.TeamBSetScore; bHasScoreSnapshot = true;
    if (State.GameplayPhase == EDominoGameplayPhase::MatchComplete)
    {
        ResultText->SetText(DominoText::Text(State.WinningTeamIndex == (bTeamA ? 0 : 1) ? TEXT("YOUR TEAM WINS") : TEXT("OPPONENTS WIN")));
        ResultUntil = Now + 1.f;
    }
    ResultBorder->SetVisibility(Now < ResultUntil ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    UpdateCommentary(State, bTeamA ? 0 : 1, Now);
    {
        // The banner pops in slightly oversized and settles over its first half second.
        if (ResultBorder->GetVisibility() == ESlateVisibility::Collapsed) ResultShownAt = -1.f;
        else if (ResultShownAt < 0.f) ResultShownAt = Now;
        const float Age = ResultShownAt < 0.f ? 1.f : FMath::Clamp((Now - ResultShownAt) / .5f, 0.f, 1.f);
        ResultBorder->SetRenderScale(FVector2D(FMath::Lerp(1.18f, 1.f, FMath::InterpEaseOut(0.f, 1.f, Age, 3.f))));
    }
    if (auto* Shuffle = OwningDominoController ? OwningDominoController->GetShufflePresentation() : nullptr)
    {
        const bool bBusy = Shuffle->IsPresenting();
        if (auto* Hand = GetWidgetFromName(TEXT("CafeHand"))) Hand->SetVisibility(bBusy ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
        if (bBusy)
        {
            const bool bMix = Shuffle->GetStage() == EDominoShuffleStage::Mixing;
            const bool bWaiting = Shuffle->GetStage() == EDominoShuffleStage::AwaitingDeal;
            TurnIndicatorTextBlock->SetText(DominoText::Text(bMix ? TEXT("MIXING DOMINOES") : bWaiting ? TEXT("DEALING") : TEXT("HAND FINISHED")));
            TimerTextBlock->SetText(DominoText::Text(DominoText::Format(TEXT("Seat %d prepares the table"), Shuffle->GetShuffleSeat())));
            BoardTextBlock->SetText(DominoText::Text(bMix ? TEXT("28 stones / face down") : TEXT("Completed board")));
            ResultBorder->SetVisibility((bMix || bWaiting) ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
            if (!bMix) ResultText->SetText(DominoText::Text(DominoText::Format(TEXT("%s  +%d points"),
                Shuffle->GetResult().WinningTeam == INDEX_NONE ? *DominoText::String(TEXT("Tied hand")) :
                Shuffle->GetResult().WinningTeam == (bTeamA ? 0 : 1) ? *DominoText::String(TEXT("Your team")) : *DominoText::String(TEXT("Opponents")), Shuffle->GetResult().Points)));
        }
    }
    if (UWidget* SoundIcon = GetWidgetFromName(TEXT("SoundToggle")))
    {
        const bool bSound = UDominoPresentationAudio::IsSoundEnabled(this);
        SoundIcon->SetRenderOpacity(bSound ? 1.f : .45f);
        SoundIcon->SetToolTipText(DominoText::Text(bSound ? TEXT("Sound") : TEXT("Muted")));
    }
    // On the local turn, tiles that cannot join either open end step back so the playable ones stand out.
    if (HandButtonBox && HandGesture == EHandGesture::Idle)
    {
        const bool bGuide = bPlaying && bLocalPlayerTurn && !bPassRequired;
        for (int32 SlotIndex = 0; SlotIndex < HandButtonBox->GetChildrenCount(); ++SlotIndex)
        {
            const int32 HandIndex = HandPresentationOrder.IsValidIndex(SlotIndex) ? HandPresentationOrder[SlotIndex] : INDEX_NONE;
            const bool bPlayable = !bGuide || IsHandTilePlayable(HandIndex);
            if (UWidget* TileWidget = HandButtonBox->GetChildAt(SlotIndex)) TileWidget->SetRenderOpacity(bPlayable ? 1.f : .42f);
        }
    }
    UpdateTablePlacementTargets();
    UpdateSeatSelectionLobby();
}

bool UDominoPrototypeHUDWidget::IsHandTilePlayable(int32 HandIndex) const
{
    if (!DominoGameState || !DisplayedPrivateHand.IsValidIndex(HandIndex)) return true;
    const FDominoPresentationState& State = *DominoGameState;
    const FDominoTile& Tile = DisplayedPrivateHand[HandIndex];
    return State.PlayedTileCount > 0
        ? Tile.Left == State.LeftOpenPip || Tile.Right == State.LeftOpenPip || Tile.Left == State.RightOpenPip || Tile.Right == State.RightOpenPip
        : State.RequiredStartingDoublePip < 0 || (Tile.Left == State.RequiredStartingDoublePip && Tile.Right == State.RequiredStartingDoublePip);
}

void UDominoPrototypeHUDWidget::UpdateTurnFeedback(float Remaining, bool bPlaying)
{
    const FDominoPresentationState& State = *DominoGameState;
    const bool bMyMove = bPlaying && bLocalPlayerTurn && !bPassRequired;
    // A tile landing while it was our move is our own placement: give it a small tap.
    if (LastObservedPlayedCount != INDEX_NONE && State.PlayedTileCount > LastObservedPlayedCount && bLastTurnWasLocal)
        UDominoPresentationAudio::PlayHaptic(this, EDominoHaptic::Tap);
    LastObservedPlayedCount = State.PlayedTileCount;
    bLastTurnWasLocal = bMyMove;
    if (bMyMove && !bTurnSignalled)
    {
        UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::YourTurn);
        UDominoPresentationAudio::PlayHaptic(this, EDominoHaptic::Turn);
        TurnPopStart = FPlatformTime::Seconds();
    }
    bTurnSignalled = bMyMove;
    // The last five seconds tick once per second so a player looking away hears the clock.
    const int32 Second = bMyMove && State.CurrentTimerMode != EDominoPublicTimerMode::None && Remaining > 0.f && Remaining < 5.f
        ? FMath::CeilToInt(Remaining) : INDEX_NONE;
    if (Second != INDEX_NONE && Second != LastTickSecond)
    {
        UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::TimerTick);
        TimerPopStart = FPlatformTime::Seconds();
    }
    LastTickSecond = Second;
}

void UDominoPrototypeHUDWidget::UpdateCoach(bool bPlaying)
{
    if (!CoachButton || !DominoGameState) return;
    const FDominoPresentationState& State = *DominoGameState;
    if (CoachStep == EDominoCoachStep::None && DominoOnboarding::IsDone(GGameUserSettingsIni)) CoachStep = EDominoCoachStep::Finished;
    FDominoCoachInput Input;
    Input.bEligible = CoachStep != EDominoCoachStep::Finished && OwningDominoController && OwningDominoController->GetComputerMatchLevel() > 0;
    Input.bMyMove = bPlaying && bLocalPlayerTurn && !bPassRequired && IsGameplayInputEnabled();
    Input.bTileSelected = SelectedHandIndex != INDEX_NONE;
    Input.bPlacedOwnTile = CoachPlayedCount != INDEX_NONE && State.PlayedTileCount > CoachPlayedCount;
    const double Now = FPlatformTime::Seconds();
    Input.SecondsInStep = Now - CoachStepStart;
    const EDominoCoachStep NextStep = DominoOnboarding::Next(CoachStep, Input);
    if (NextStep != CoachStep)
    {
        CoachStep = NextStep;
        CoachStepStart = Now;
        CoachPlayedCount = CoachStep == EDominoCoachStep::PlaceTile ? State.PlayedTileCount : INDEX_NONE;
        if (CoachStep == EDominoCoachStep::Finished) DominoOnboarding::MarkDone(GGameUserSettingsIni);
    }
    const bool bVisible = DominoOnboarding::IsVisible(CoachStep, Input);
    // The coach belongs to the first game only: once a hint has been shown it is remembered,
    // so later games never repeat it even if this one was left half-way.
    if (bVisible && !DominoOnboarding::IsDone(GGameUserSettingsIni)) DominoOnboarding::MarkDone(GGameUserSettingsIni);
    if (bVisible)
    {
        const FText Message = DominoText::Text(DominoOnboarding::Message(CoachStep));
        if (!CoachText->GetText().IdenticalTo(Message)) CoachText->SetText(Message);
    }
    CoachButton->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

bool UDominoPrototypeHUDWidget::ShouldSuppressCoachFeedback(const FString& Message) const
{
    return CoachButton && CoachButton->IsVisible() && (
        Message == TEXT("Select a tile") || Message == TEXT("Select a valid tile") ||
        Message == TEXT("This tile does not match either end"));
}

void UDominoPrototypeHUDWidget::HandleCoachClicked()
{
    UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    CoachStep = EDominoCoachStep::Finished;
    DominoOnboarding::MarkDone(GGameUserSettingsIni);
    if (CoachButton) CoachButton->SetVisibility(ESlateVisibility::Collapsed);
    UpdateCafePresentation();
}

void UDominoPrototypeHUDWidget::UpdateTablePlacementTargets()
{
    if (!PlacementTargets) return;
    TArray<FDominoPlacementTarget> Targets;
    if (OwningDominoController && DominoGameState && bGameplayInputEnabled &&
        DisplayedPrivateHand.IsValidIndex(SelectedHandIndex) && !OwningDominoController->IsGameplayPresentationBusy())
    {
        const auto* Board = OwningDominoController->GetBoardVisualizer();
        const FGeometry Viewport = UWidgetLayoutLibrary::GetViewportWidgetGeometry(this);
        const FGeometry Canvas = PlacementTargets->GetParent()->GetCachedGeometry();
        for (int32 Side=0;Side<2;++Side)
        {
            // An empty board has one opening destination, not two overlapping choices.
            if ((Side==0 ? !bPlayLeftLegal : !bPlayRightLegal) || (Side==1 && DominoGameState->PublicPlayedTiles.IsEmpty())) continue;
            FTransform Transform; int32 Negative,Positive;
            if (!Board || !Board->GetPlacementPreview(DominoGameState->PublicPlayedTiles,
                DisplayedPrivateHand[SelectedHandIndex],Side,Transform,Negative,Positive)) continue;
            FDominoPlacementTarget Target; Target.Side=Side; Target.NegativePip=Negative; Target.PositivePip=Positive;
            Target.SelectedTile=DisplayedPrivateHand[SelectedHandIndex]; Target.WorldTransform=Transform;
            Target.InputRevision=HashCombine(GetTypeHash(SelectedHandIndex),GetTypeHash(DominoGameState->LastHandResult.Serial));
            for (const auto& Tile : DominoGameState->PublicPlayedTiles)
                Target.InputRevision=HashCombine(Target.InputRevision,GetTypeHash(Tile.PlacementSequence*49+Tile.OrientedLeft*7+Tile.OrientedRight));
            Target.InputRevision=HashCombine(Target.InputRevision,GetTypeHash(DisplayedPrivateHand[SelectedHandIndex].Left*7+DisplayedPrivateHand[SelectedHandIndex].Right));
            Target.InputRevision=HashCombine(Target.InputRevision,GetTypeHash(static_cast<int32>(OwningDominoController->GetViewMode())));
            const FVector Corners[]={{-2.5f,-1.25f,.47f},{2.5f,-1.25f,.47f},{2.5f,1.25f,.47f},{-2.5f,1.25f,.47f}};
            bool bProjected=true;
            for (FVector Corner:Corners)
            {
                FVector2D Screen;
                if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(OwningDominoController,
                    Transform.TransformPosition(Corner),Screen,true)) { bProjected=false; break; }
                Target.Corners.Add(Canvas.AbsoluteToLocal(Viewport.LocalToAbsolute(Screen)));
            }
            if (!bProjected) continue;
            Target.Center=FVector2D::ZeroVector;
            for (FVector2D Corner:Target.Corners) Target.Center+=Corner*.25f;
            const FVector2D Size=Canvas.GetLocalSize();
            if (Target.Center.X<0 || Target.Center.Y<0 || Target.Center.X>Size.X || Target.Center.Y>Size.Y) continue;
            Targets.Add(MoveTemp(Target));
        }
    }
    PlacementTargets->SetTargets(MoveTemp(Targets));
    UpdateHandDragVisual();
}

void UDominoPrototypeHUDWidget::HandleLookLeftClicked() { UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick); if (OwningDominoController) OwningDominoController->AddImmersiveLookInput(-12.f); }
void UDominoPrototypeHUDWidget::HandleLookRightClicked() { UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick); if (OwningDominoController) OwningDominoController->AddImmersiveLookInput(12.f); }
void UDominoPrototypeHUDWidget::HandleLookCenterClicked() { UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick); if (OwningDominoController) OwningDominoController->ResetImmersiveLook(); }
void UDominoPrototypeHUDWidget::HandleMenuClicked() { UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick); SetSettingsVisible(true); }
void UDominoPrototypeHUDWidget::HandleCopyRoomInviteCodeClicked()
{
    if(DominoGameState&&DominoGameState->bCloudflare)
    {
        auto* GI = OwningDominoController ? OwningDominoController->GetGameInstance() : nullptr;
        const auto* T = GI ? GI->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
        if (T && T->GetRemoteMatchView().bFriendsVsBots && T->GetRemoteMatchView().bLocalOwner)
        {
            FPlatformApplicationMisc::ClipboardCopy(*T->GetRemoteMatchView().MatchId);
            const double Now = FPlatformTime::Seconds();
            if (Now - FriendsVsBotsWaitStarted >= 60.) FriendsVsBotsWaitStarted = Now;
            SetFeedbackText(TEXT("Dəvət kodu kopyalandı. Dostuna göndər."), true);
            return;
        }
        // Normal online rooms share a link that opens the app at this table (WhatsApp, Telegram...).
        const FString Link = T ? DominoShare::TableLink(T->GetConfiguredOnlineBaseUrl(), T->GetRemoteMatchView().MatchId) : FString();
        if (!Link.IsEmpty() && !T->GetRemoteMatchView().bFriendsVsBots)
        {
            const FString Text = DominoText::Format(TEXT("Let's play dominoes! Join my table: %s"), *Link);
            if (!DominoShare::ShareText(Text)) SetFeedbackText(TEXT("Invite link copied. Send it to your friends."), true);
            return;
        }
        FPlatformApplicationMisc::ClipboardCopy(*DominoText::String(TEXT("Join my room from Online > Refresh Rooms.")));
        SetFeedbackText(TEXT("Room invitation copied. Friends can join from the room list."),true);return;
    }
    if (RoomInviteCode.IsEmpty()) return;
    FPlatformApplicationMisc::ClipboardCopy(*RoomInvitation);
    SetFeedbackText(TEXT("Dəvət kopyalandı. Dostuna göndər və otaq parolunu da de."), true);
}
void UDominoPrototypeHUDWidget::HandleSoundToggleClicked()
{
    const bool bEnabled = UDominoPresentationAudio::IsSoundEnabled(this);
    if (bEnabled) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    UDominoPresentationAudio::SetSoundEnabled(this, !bEnabled);
    if (!bEnabled) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    UpdateCafePresentation();
    RefreshGameMenuSettings();
}

FReply UDominoPrototypeHUDWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if ((Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back) && HandleBackRequest()) return FReply::Handled();
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UDominoPrototypeHUDWidget::UpdateResponsiveLayout(FIntPoint Viewport)
{
    if (!bCafeLayout || Viewport.X <= 0 || Viewport.Y <= 0 || Viewport == LastLayoutViewport) return;
    LastLayoutViewport = Viewport;
    bPortraitLayout = DominoMobilePresentation::IsPortrait(Viewport);
    const FVector2D Design = DominoMobilePresentation::HudDesignSize(Viewport);
    if (CafeDesignSize) { CafeDesignSize->SetWidthOverride(Design.X); CafeDesignSize->SetHeightOverride(Design.Y); }
    // Landscape panels hug the left and right edges of the widened canvas; the rest stay centred.
    const float W = Design.X, H = Design.Y;
    auto Place = [&](const TCHAR* Name, FVector2D PortraitPosition, FVector2D PortraitSize, FVector2D LandscapePosition, FVector2D LandscapeSize)
    {
        if (UWidget* Widget = GetWidgetFromName(Name)) if (auto* Slot = Cast<UCanvasPanelSlot>(Widget->Slot))
        { Slot->SetPosition(bPortraitLayout ? PortraitPosition : LandscapePosition); Slot->SetSize(bPortraitLayout ? PortraitSize : LandscapeSize); }
    };
    // Portrait keeps everything above the partner's face in two short rows; the pass action rides in the
    // right of the turn row, next to the timer it answers and clear of the player's own tiles.
    Place(TEXT("CafeBrand"), FVector2D(24, 16), FVector2D(324, 60), FVector2D(20, 18), FVector2D(216, 58));
    Place(TEXT("CafeView"), FVector2D(512, 12), FVector2D(184, 64), FVector2D(W - 204, 18), FVector2D(184, 64));
    Place(TEXT("CafeScore"), FVector2D(24, 12), FVector2D(472, 64), FVector2D((W - 480) * .5f, 16), FVector2D(480, 74));
    // Portrait: the turn card stops short of the pass action so the two never overlap.
    Place(TEXT("CafeTurn"), FVector2D(24, 84), FVector2D(432, 96), FVector2D(20, 18), FVector2D(280, 132));
    Place(TEXT("CafeHand"), FVector2D(24, H - 200), FVector2D(672, 184), FVector2D((W - 584) * .5f, H - LandscapeHandTopInset), FVector2D(584, 168));
    Place(TEXT("CafeLook"), FVector2D(24, H - 338), FVector2D(324, 102), FVector2D(20, H - 118), FVector2D(216, 102));
    Place(TEXT("CafeActions"), FVector2D(468, 88), FVector2D(224, 64), FVector2D(W - 332, H - 118), FVector2D(312, 102));
    if (CoachButton)
    {
        auto* CoachSlot = CastChecked<UCanvasPanelSlot>(CoachButton->Slot);
        CoachSlot->SetPosition(bPortraitLayout ? FVector2D(484, H - 236)
            : FVector2D(W * .5f, H - LandscapeHandTopInset - CoachHandGap));
        const float Width = bPortraitLayout ? 248.f : CoachLandscapeWidth;
        const float TextWidth = Width - CoachButton->GetStyle().NormalPadding.GetTotalSpaceAlong<Orient_Horizontal>();
        CoachText->SetWrapTextAt(TextWidth);
        CoachText->SetMinDesiredWidth(TextWidth);
    }
    Place(TEXT("CafeResult"), FVector2D(160, 414), FVector2D(400, 54), FVector2D((W - 410) * .5f, 98), FVector2D(410, 54));
    Place(TEXT("CafeCommentary"), FVector2D(100, 476), FVector2D(520, 40), FVector2D((W - 520) * .5f, 158), FVector2D(520, 40));
    Place(TEXT("CafeRoomInvite"), FVector2D(24, 310), FVector2D(672, 126), FVector2D((W - 680) * .5f, 110), FVector2D(680, 112));
    Place(TEXT("VoteContainer"), FVector2D(60, H * .5f - 65), FVector2D(600, 130), FVector2D((W - 520) * .5f, H * .5f - 106), FVector2D(520, 106));
    for (const TCHAR* Name : { TEXT("InGameSettings"), TEXT("InGameGlassBlur") })
        Place(Name, FVector2D(24, 48), FVector2D(672, H - 96),
            FVector2D((W - 1080) * .5f, (H - 640) * .5f), FVector2D(1080, 640));
    Place(TEXT("SeatSelectionLobby"), FVector2D(24, 24), FVector2D(672, H - 48), FVector2D((W - 900) * .5f, 20), FVector2D(900, H - 40));
    for (UBorder* Border : SeatPanelBorders)
        if (auto* LayoutSlot = Cast<UCanvasPanelSlot>(Border->Slot)) LayoutSlot->SetSize(bPortraitLayout ? FVector2D(188, 54) : FVector2D(184, 66));
    if (auto* Turn = Cast<UBorder>(GetWidgetFromName(TEXT("CafeTurn")))) Turn->SetPadding(bPortraitLayout ? FMargin(8,4) : FMargin(12,7));
    // Open ends and the 13-point note stay readable in both orientations (portrait joins them on one line).
    if (BoardTextBlock) BoardTextBlock->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    RefreshGameMenuSettings();
}

bool UDominoPrototypeHUDWidget::HandleBackRequest()
{
    if (!bCafeLayout) return false;
    UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    // Android Back closes what is in front first, then acts like that screen's own way out.
    if (!bSettingsVisible)
    {
        if (MatchEndPanel && MatchEndPanel->IsVisible())
        {
            if (auto* Menu = MatchEndPanel->FindFunction(TEXT("HandleMenu"))) { MatchEndPanel->ProcessEvent(Menu, nullptr); return true; }
        }
        if (const auto* Lobby = GetWidgetFromName(TEXT("SeatSelectionLobby")); Lobby && Lobby->IsVisible()
            && LobbyLeaveButton && LobbyLeaveButton->IsVisible() && LobbyLeaveButton->GetIsEnabled())
        {
            HandleLeaveOnlineLobby();
            return true;
        }
    }
    SetSettingsVisible(!bSettingsVisible);
    return true;
}

void UDominoPrototypeHUDWidget::BuildInGameSettings(UCanvasPanel* Canvas)
{
    using namespace DominoPresentationStyle;

    SettingsShade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InGameSettingsShade"));
    SettingsShade->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, .25f));
    auto* ShadeSlot = Canvas->AddChildToCanvas(SettingsShade);
    ShadeSlot->SetAnchors(FAnchors(0, 0, 1, 1));
    ShadeSlot->SetOffsets(FMargin(0));
    ShadeSlot->SetZOrder(100);

    auto* Glass = FrostedGlass(WidgetTree, TEXT("InGameGlassBlur"));
    auto* BlurSlot = Canvas->AddChildToCanvas(Glass);
    BlurSlot->SetPosition(FVector2D(180, 56));
    BlurSlot->SetSize(FVector2D(920, 608));
    BlurSlot->SetZOrder(101);

    SettingsBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InGameSettings"));
    FrostedPanel(SettingsBorder);
    SettingsBorder->SetPadding(FMargin(24.f, 18.f));
    auto* LayoutSlot = Canvas->AddChildToCanvas(SettingsBorder);
    LayoutSlot->SetPosition(BlurSlot->GetPosition());
    LayoutSlot->SetSize(BlurSlot->GetSize());
    LayoutSlot->SetZOrder(102);
    auto* Root = WidgetTree->ConstructWidget<UVerticalBox>();
    SettingsBorder->SetContent(Root);

    auto* Heading = WidgetTree->ConstructWidget<UTextBlock>();
    BrandText(Heading, 26);
    Heading->SetColorAndOpacity(AntiqueGold);
    Heading->SetText(DominoText::Text(TEXT("OYUN MENYUSU")));
    Root->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0, 0, 0, 2));
    SettingsTimerNote = WidgetTree->ConstructWidget<UTextBlock>();
    Text(SettingsTimerNote, 16, Muted);
    SettingsTimerNote->SetAutoWrapText(true);
    Root->AddChildToVerticalBox(SettingsTimerNote)->SetPadding(FMargin(0, 0, 0, 12));

    auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("SettingsScroll"));
    ScrollContent(Scroll);
    Root->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("GameMenuColumns"));
    Scroll->AddChild(Columns);
    auto Group = [&](const TCHAR* Caption)
    {
        auto* GroupPanel = WidgetTree->ConstructWidget<UBorder>();
        GroupPanel->SetBrush(FSlateRoundedBoxBrush(Color(TEXT("102723"), .44f), 12.f,
            Secondary.CopyWithNewOpacity(.26f), 1.f));
        GroupPanel->SetPadding(FMargin(12.f, 8.f));
        auto* GroupSlot = Columns->AddChildToHorizontalBox(GroupPanel);
        GroupSlot->SetPadding(FMargin(4.f, 0.f));
        GroupSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* GroupContent = WidgetTree->ConstructWidget<UVerticalBox>();
        GroupPanel->SetContent(GroupContent);
        auto* GroupTitle = WidgetTree->ConstructWidget<UTextBlock>();
        Text(GroupTitle, 17, Secondary);
        GroupTitle->SetText(DominoText::Text(Caption));
        GroupTitle->SetAutoWrapText(true);
        GroupContent->AddChildToVerticalBox(GroupTitle)->SetPadding(FMargin(2.f, 0.f, 2.f, 5.f));
        return GroupContent;
    };
    auto Action = [&](UPanelWidget* Parent, FName Name, const TCHAR* Caption, bool bPrimary = false)
    {
        auto* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
        RaisedGlassButton(Control, Secondary, bPrimary);
        auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
        Text(Label, 17);
        Label->SetColorAndOpacity(FSlateColor::UseForeground());
        Label->SetText(DominoText::Text(Caption));
        Label->SetAutoWrapText(true);
        Label->SetJustification(ETextJustify::Center);
        Control->SetContent(Label);
        CastChecked<UButtonSlot>(Label->Slot)->SetHorizontalAlignment(HAlign_Fill);
        auto* Height = WidgetTree->ConstructWidget<USizeBox>();
        Height->SetHeightOverride(68.f);
        Height->SetContent(Control);
        if (auto* Horizontal = Cast<UHorizontalBox>(Parent))
        {
            auto* Slot = Horizontal->AddChildToHorizontalBox(Height);
            Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            Slot->SetPadding(FMargin(4.f, 0.f));
        }
        else
            CastChecked<UVerticalBox>(Parent)->AddChildToVerticalBox(Height)->SetPadding(FMargin(0.f, 2.f));
        return Control;
    };

    auto* Camera = Group(TEXT("KAMERA VƏ İDARƏETMƏ"));
    Action(Camera, TEXT("InGameFitTable"), TEXT("Show full table"))->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsFitTableClicked);
    Action(Camera, TEXT("InGameResetCamera"), TEXT("RESET CAMERA"))->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsResetCameraClicked);
#if PLATFORM_ANDROID
    SettingsTouchSensitivity = Action(Camera, TEXT("InGameTouchSensitivity"), TEXT("Toxunma həssaslığı"));
    SettingsGyroscope = Action(Camera, TEXT("InGameGyroscope"), TEXT("GİROSKOP"));
    SettingsGyroscopeSensitivity = Action(Camera, TEXT("InGameGyroscopeSensitivity"), TEXT("Giro həssaslığı"));
    SettingsGyroscopeText = Cast<UTextBlock>(SettingsGyroscope->GetContent());
    SettingsGyroscopeSensitivityText = Cast<UTextBlock>(SettingsGyroscopeSensitivity->GetContent());
    SettingsTouchSensitivityText = Cast<UTextBlock>(SettingsTouchSensitivity->GetContent());
    SettingsGyroscope->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsGyroscopeClicked);
    SettingsGyroscopeSensitivity->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsGyroscopeSensitivityClicked);
    SettingsTouchSensitivity->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsTouchSensitivityClicked);
#endif


    auto* Audio = Group(TEXT("SƏS"));
    auto* Sound = Action(Audio, TEXT("InGameSound"), TEXT("Sound"));
    SettingsSoundText = Cast<UTextBlock>(Sound->GetContent());
    Sound->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSoundToggleClicked);
    auto* VolumeRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("InGameVolumeRow"));
    Audio->AddChildToVerticalBox(VolumeRow)->SetPadding(FMargin(0.f, 2.f));
    auto VolumeStep = [&](FName Name, const TCHAR* Caption)
    {
        auto* Control = Action(VolumeRow, Name, Caption);
        auto* Size = CastChecked<USizeBox>(Control->GetParent());
        Size->SetWidthOverride(68.f);
        CastChecked<UHorizontalBoxSlot>(Size->Slot)->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
        return Control;
    };
    VolumeStep(TEXT("InGameVolumeDown"), TEXT("−"))->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsVolumeDownClicked);
    SettingsVolumeText = WidgetTree->ConstructWidget<UTextBlock>();
    Text(SettingsVolumeText, 17);
    SettingsVolumeText->SetJustification(ETextJustify::Center);
    SettingsVolumeText->SetAutoWrapText(true);
    auto* VolumeLabelSlot = VolumeRow->AddChildToHorizontalBox(SettingsVolumeText);
    VolumeLabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    VolumeLabelSlot->SetVerticalAlignment(VAlign_Center);
    VolumeStep(TEXT("InGameVolumeUp"), TEXT("+"))->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsVolumeUpClicked);
    auto* Ambience = Action(Audio, TEXT("InGameAmbience"), TEXT("Cafe ambience"));
    SettingsAmbienceText = Cast<UTextBlock>(Ambience->GetContent());
    Ambience->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsAmbienceClicked);
    auto* CommentaryToggle = Action(Audio, TEXT("InGameCommentary"), TEXT("Commentator"));
    SettingsCommentaryText = Cast<UTextBlock>(CommentaryToggle->GetContent());
    CommentaryToggle->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsCommentaryClicked);
#if PLATFORM_ANDROID
    auto* Haptics = Action(Audio, TEXT("InGameHaptics"), TEXT("Vibration"));
    SettingsHapticsText = Cast<UTextBlock>(Haptics->GetContent());
    Haptics->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsHapticsClicked);
#endif
    // No-scroll pass: language sits under audio so neither column outgrows the panel.
    auto* LanguageHeading = WidgetTree->ConstructWidget<UTextBlock>();
    Text(LanguageHeading, 17, Secondary);
    LanguageHeading->SetText(DominoText::Text(TEXT("DİL")));
    Audio->AddChildToVerticalBox(LanguageHeading)->SetPadding(FMargin(2.f, 10.f, 2.f, 5.f));
    auto* Languages = WidgetTree->ConstructWidget<UHorizontalBox>();
    Audio->AddChildToVerticalBox(Languages);
    Action(Languages, TEXT("LanguageAz"), TEXT("Azərbaycanca"))->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleLanguageAz);
    Action(Languages, TEXT("LanguageEn"), TEXT("English"))->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleLanguageEn);

    auto* Footer = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("InGameSettingsFooter"));
    Root->AddChildToVerticalBox(Footer)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
    Action(Footer, TEXT("SettingsReturnToMainMenu"), TEXT("ANA MENYUYA QAYIT"))->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsMainMenuClicked);
    Action(Footer, TEXT("ResumeGame"), TEXT("OYUNA QAYIT"), true)->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSettingsResumeClicked);

    SettingsShade->SetVisibility(ESlateVisibility::Collapsed);
    SettingsBorder->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoPrototypeHUDWidget::SetSettingsVisible(bool bVisible)
{
    if (bVisible && !bSettingsVisible)
        if (auto* Scroll = Cast<UScrollBox>(GetWidgetFromName(TEXT("SettingsScroll")))) Scroll->SetScrollOffset(0.f);
    bSettingsVisible = bVisible;
    LeaveConfirmUntil = 0.0;
    SetLeaveCaption(false);
    if (SettingsShade) SettingsShade->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (auto* Glass = GetWidgetFromName(TEXT("InGameGlassBlur")))
        Glass->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (SettingsBorder) SettingsBorder->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    RefreshGameMenuSettings();
    if (bVisible) { if (auto* Resume = GetWidgetFromName(TEXT("ResumeGame"))) Resume->SetKeyboardFocus(); }
    else if (ViewModeButton) ViewModeButton->SetKeyboardFocus();
}

void UDominoPrototypeHUDWidget::RefreshGameMenuSettings()
{
    SettingsLanguage=DominoText::GetLanguage();
    if (SettingsTimerNote) SettingsTimerNote->SetText(DominoText::Text(TEXT("The timer keeps running while this menu is open.")));
    if (SettingsSoundText) SettingsSoundText->SetText(DominoText::Text(UDominoPresentationAudio::IsSoundEnabled(this) ? TEXT("Sound on") : TEXT("Sound off")));
    if (SettingsAmbienceText) SettingsAmbienceText->SetText(DominoText::Text(DominoText::Format(TEXT("Cafe ambience: %s"),
        *DominoText::String(UDominoPresentationAudio::AmbienceLevelName(UDominoPresentationAudio::GetAmbienceVolume(this))))));
    if (SettingsVolumeText) SettingsVolumeText->SetText(DominoText::Text(DominoText::Format(TEXT("Volume  %d%%"),
        FMath::RoundToInt(UDominoPresentationAudio::GetMasterVolume(this) * 100.f))));
    if (SettingsCommentaryText) SettingsCommentaryText->SetText(DominoText::Text(DominoText::Format(TEXT("Commentator: %s"),
        *DominoText::String(FDominoCommentator::IsEnabled() ? TEXT("on") : TEXT("off")))));
    if (SettingsHapticsText) SettingsHapticsText->SetText(DominoText::Text(DominoText::Format(TEXT("Vibration: %s"),
        *DominoText::String(UDominoPresentationAudio::IsHapticsEnabled(this) ? TEXT("on") : TEXT("off")))));
    if (auto* AzBtn = Cast<UButton>(GetWidgetFromName(TEXT("LanguageAz")))) DominoPresentationStyle::RaisedGlassButton(AzBtn, DominoPresentationStyle::Secondary, SettingsLanguage == TEXT("az"));
    if (auto* EnBtn = Cast<UButton>(GetWidgetFromName(TEXT("LanguageEn")))) DominoPresentationStyle::RaisedGlassButton(EnBtn, DominoPresentationStyle::Secondary, SettingsLanguage != TEXT("az"));
    if (!OwningDominoController) return;
    if (SettingsGyroscope) DominoPresentationStyle::RaisedGlassButton(SettingsGyroscope, DominoPresentationStyle::Secondary, OwningDominoController->IsGyroscopeCameraEnabled());
    if (SettingsGyroscopeText) SettingsGyroscopeText->SetText(DominoText::Text(DominoText::Format(TEXT("GİROSKOP: %s"), OwningDominoController->IsGyroscopeCameraEnabled() ? *DominoText::String(TEXT("AÇIQ")) : *DominoText::String(TEXT("BAĞLI")))));
#if PLATFORM_ANDROID
    // Gyro sensitivity only matters once the player has switched the gyro on.
    if (SettingsGyroscopeSensitivity && SettingsGyroscopeSensitivity->GetParent())
        SettingsGyroscopeSensitivity->GetParent()->SetVisibility(OwningDominoController->IsGyroscopeCameraEnabled() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
#endif
    auto SensitivityName = [](float Value, float MediumCut, float HighCut)
    {
        return Value < MediumCut ? TEXT("zəif") : Value < HighCut ? TEXT("normal") : TEXT("yüksək");
    };
    if (SettingsGyroscopeSensitivityText) SettingsGyroscopeSensitivityText->SetText(DominoText::Text(DominoText::Format(TEXT("Giro həssaslığı: %s"), *DominoText::String(SensitivityName(OwningDominoController->GetGyroscopeCameraSensitivity(), .45f, .70f)))));
    if (SettingsTouchSensitivityText) SettingsTouchSensitivityText->SetText(DominoText::Text(DominoText::Format(TEXT("Toxunma həssaslığı: %s"), *DominoText::String(SensitivityName(OwningDominoController->GetTouchCameraSensitivity(), .72f, 1.f)))));
}

void UDominoPrototypeHUDWidget::HandleSettingsGyroscopeClicked()
{
    if (OwningDominoController) OwningDominoController->SetGyroscopeCameraEnabled(!OwningDominoController->IsGyroscopeCameraEnabled());
    RefreshGameMenuSettings();
}
void UDominoPrototypeHUDWidget::HandleSettingsGyroscopeSensitivityClicked()
{
    if (OwningDominoController) OwningDominoController->CycleGyroscopeCameraSensitivity();
    RefreshGameMenuSettings();
}
void UDominoPrototypeHUDWidget::HandleSettingsTouchSensitivityClicked()
{
    if (OwningDominoController) OwningDominoController->CycleTouchCameraSensitivity();
    RefreshGameMenuSettings();
}
void UDominoPrototypeHUDWidget::HandleSettingsResetCameraClicked()
{
    if (OwningDominoController) OwningDominoController->ResetCameraOrbit();
    SetSettingsVisible(false);
}
void UDominoPrototypeHUDWidget::HandleSettingsFitTableClicked()
{
    if(OwningDominoController) OwningDominoController->FitTableCamera();
    SetSettingsVisible(false);
}
void UDominoPrototypeHUDWidget::HandleSettingsAmbienceClicked()
{
    UDominoPresentationAudio::CycleAmbienceLevel(this);
    UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    RefreshGameMenuSettings();
}
void UDominoPrototypeHUDWidget::HandleSettingsVolumeDownClicked()
{
    UDominoPresentationAudio::SetMasterVolume(this, UDominoPresentationAudio::GetMasterVolume(this) - 0.1f);
    UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    RefreshGameMenuSettings();
}
void UDominoPrototypeHUDWidget::HandleSettingsVolumeUpClicked()
{
    UDominoPresentationAudio::SetMasterVolume(this, UDominoPresentationAudio::GetMasterVolume(this) + 0.1f);
    UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    RefreshGameMenuSettings();
}
void UDominoPrototypeHUDWidget::HandleSettingsHapticsClicked()
{
    UDominoPresentationAudio::SetHapticsEnabled(this, !UDominoPresentationAudio::IsHapticsEnabled(this));
    UDominoPresentationAudio::PlayHaptic(this, EDominoHaptic::Tap);
    RefreshGameMenuSettings();
}
void UDominoPrototypeHUDWidget::HandleSettingsResumeClicked() { SetSettingsVisible(false); }
void UDominoPrototypeHUDWidget::HandleSettingsCommentaryClicked()
{
    FDominoCommentator::SetEnabled(!FDominoCommentator::IsEnabled());
    UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    RefreshGameMenuSettings();
}

void UDominoPrototypeHUDWidget::ShowCommentary(const FString& Line, float Seconds)
{
    if (!CommentaryText) return;
    const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
    CommentaryText->SetText(FText::FromString(Line));
    CommentaryUntil = Now + Seconds;
    NextCommentaryAt = Now + 7.f;
}
FString UDominoPrototypeHUDWidget::GetCommentaryLine() const { return CommentaryText ? CommentaryText->GetText().ToString() : FString(); }
bool UDominoPrototypeHUDWidget::IsCommentaryVisible() const { return CommentaryBorder && CommentaryBorder->GetVisibility() != ESlateVisibility::Collapsed; }

void UDominoPrototypeHUDWidget::UpdateCommentary(const FDominoPresentationState& State, int32 LocalTeam, float Now)
{
    if (!CommentaryBorder) return;
    // Always observe, so turning the commentator back on never comments on stale moments.
    const EDominoCommentEvent Event = Commentator.Observe(State, LocalTeam);
    if (Event != EDominoCommentEvent::None && FDominoCommentator::IsEnabled())
    {
        const bool bMajor = FDominoCommentator::IsMajor(Event);
        // Table chatter is occasional: at most one line every few seconds, and only about half the moments.
        const bool bChatty = Now >= NextCommentaryAt && (CommentarySeed + State.PlayedTileCount + State.ConfirmedPassSerial) % 2 == 0;
        const FString Line = (bMajor || bChatty) ? FDominoCommentator::LineFor(Event, CommentarySeed++) : FString();
        if (!Line.IsEmpty()) ShowCommentary(Line, bMajor ? 4.f : 3.f);
    }
    if (!FDominoCommentator::IsEnabled()) CommentaryUntil = 0.f;
    CommentaryBorder->SetVisibility(Now < CommentaryUntil ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    // Fade the last half second instead of snapping away.
    CommentaryBorder->SetRenderOpacity(FMath::Clamp((CommentaryUntil - Now) / .5f, 0.f, 1.f));
}
void UDominoPrototypeHUDWidget::HandleLanguageAz(){DominoText::SetLanguage(TEXT("az"),GGameUserSettingsIni); RefreshFromReplicatedState(); RefreshGameMenuSettings();}
void UDominoPrototypeHUDWidget::HandleLanguageEn(){DominoText::SetLanguage(TEXT("en"),GGameUserSettingsIni); RefreshFromReplicatedState(); RefreshGameMenuSettings();}
void UDominoPrototypeHUDWidget::SetLeaveCaption(bool bArmed)
{
    if (auto* Leave = Cast<UButton>(GetWidgetFromName(TEXT("SettingsReturnToMainMenu"))))
        if (auto* Caption = Cast<UTextBlock>(Leave->GetContent()))
            Caption->SetText(DominoText::Text(bArmed ? TEXT("TAP AGAIN TO LEAVE THE MATCH") : TEXT("ANA MENYUYA QAYIT")));
}
void UDominoPrototypeHUDWidget::HandleSettingsMainMenuClicked()
{
    if (!OwningDominoController) return;
    // One stray tap must not drop a player out of a live online match (teammates are left
    // with a bot and there is no way back in): ask for a second tap first.
    const auto* State = OwningDominoController->GetPresentationState();
    const bool bLiveOnline = OwningDominoController->IsCloudOnline() && State && !State->bMatchComplete
        && State->GameplayPhase != EDominoGameplayPhase::WaitingForPlayers;
    const double Now = FPlatformTime::Seconds();
    if (bLiveOnline && Now > LeaveConfirmUntil)
    {
        LeaveConfirmUntil = Now + 4.0;
        SetLeaveCaption(true);
        return;
    }
    LeaveConfirmUntil = 0.0;
    SetLeaveCaption(false);
    OwningDominoController->ReturnToMainMenu();
}

bool UDominoPrototypeHUDWidget::IsCameraOrbitStartAllowed(const FVector2D& ScreenPosition, FIntPoint Viewport) const
{
    if (!bCafeLayout || bSettingsVisible || Viewport.X <= 0 || Viewport.Y <= 0) return false;
    const FVector2D Design = DominoMobilePresentation::HudDesignSize(Viewport);
    FVector2D Point(ScreenPosition.X * Design.X / Viewport.X, ScreenPosition.Y * Design.Y / Viewport.Y);
    if(const auto* Brand=GetWidgetFromName(TEXT("CafeBrand")))
        if(const auto* Canvas=Brand->GetParent())
            if(Canvas->GetCachedGeometry().GetLocalSize().X>0)
                Point=Canvas->GetCachedGeometry().AbsoluteToLocal(UWidgetLayoutLibrary::GetViewportWidgetGeometry(this).LocalToAbsolute(
                    ScreenPosition / FMath::Max(.01f,UWidgetLayoutLibrary::GetViewportScale(this))));
    if (Point.X < 0.f || Point.Y < 0.f || Point.X > Design.X || Point.Y > Design.Y) return false;
    const TCHAR* ProtectedWidgets[] = {
        TEXT("CafeBrand"), TEXT("CafeView"), TEXT("CafeScore"), TEXT("CafeTurn"), TEXT("CafeHand"),
        TEXT("CafeLook"), TEXT("CafeActions"), TEXT("CafeResult"), TEXT("CafeRoomInvite"), TEXT("VoteContainer"), TEXT("CafeCoach"),
        TEXT("SeatPanel0"), TEXT("SeatPanel1"), TEXT("SeatPanel2"), TEXT("SeatPanel3"), TEXT("SeatSelectionLobby")
    };
    for (const TCHAR* Name : ProtectedWidgets)
    {
        const UWidget* Widget = GetWidgetFromName(Name);
        if (!Widget || Widget->GetVisibility() == ESlateVisibility::Collapsed || Widget->GetVisibility() == ESlateVisibility::Hidden) continue;
        const UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Widget->Slot);
        if (!CanvasSlot) continue;
        const FVector2D Size = CanvasSlot->GetAutoSize() ? Widget->GetDesiredSize() : CanvasSlot->GetSize();
        const FVector2D Position = CanvasSlot->GetPosition() - CanvasSlot->GetAlignment() * Size;
        if (Point.X >= Position.X && Point.Y >= Position.Y && Point.X <= Position.X + Size.X && Point.Y <= Position.Y + Size.Y)
        {
            return false;
        }
    }
    if(PlacementTargets) for(const auto& Target:PlacementTargets->GetTargets())
        if(FVector2D::Distance(Point,Target.Center)<44.f) return false;
    return true;
}
