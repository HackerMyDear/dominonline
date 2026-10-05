#include "DominoPrototypeHUDWidget.h"
#include "DominoPresentationStyle.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoTileFaceWidget.h"
#include "DominoPresentationAudio.h"
#include "DominoShufflePresentation.h"
#include "DominoPlacementWidget.h"
#include "Domino3DPrototype.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UDominoPrototypeHUDWidget::BuildCafeWidgetTree()
{
    using namespace DominoPresentationStyle;
    bCafeLayout = true;
    UCanvasPanel* Canvas = LandscapeCanvas(WidgetTree);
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
        Panel(Border);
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
        Text(CaptionWidget, 16, bPrimary ? Brass : Ivory);
        CaptionWidget->SetText(FText::FromString(Caption));
        CaptionWidget->SetJustification(ETextJustify::Center);
        Control->SetContent(CaptionWidget);
        UHorizontalBoxSlot* Slot = Row->AddChildToHorizontalBox(Control);
        Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Slot->SetPadding(FMargin(3.f));
        return Control;
    };

    UVerticalBox* Brand = PanelAt(TEXT("CafeBrand"), FVector2D(20, 18), FVector2D(216, 58));
    UTextBlock* BrandLabel = Label(Brand, TEXT("DominonlineBrand"), 26, Brass);
    BrandText(BrandLabel, 26); BrandLabel->SetText(FText::FromString(TEXT("Dominonline")));
    Label(Brand, TEXT("DominonlineSubBrand"), 11, Muted)->SetVisibility(ESlateVisibility::Collapsed);

    UVerticalBox* Score = PanelAt(TEXT("CafeScore"), FVector2D(388, 18), FVector2D(504, 70));
    ScorePanelTextBlock = Label(Score, TEXT("ScorePanel"), 19);
    ScorePanelTextBlock->SetJustification(ETextJustify::Center);
    PhaseTextBlock = Label(Score, TEXT("PhaseStatus"), 12, Muted);
    PhaseTextBlock->SetJustification(ETextJustify::Center);

    UVerticalBox* View = PanelAt(TEXT("CafeView"), FVector2D(1038, 18), FVector2D(222, 82));
    Cast<UBorder>(View->GetParent())->SetPadding(FMargin(4.f, 3.f));
    UHorizontalBox* ViewRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    View->AddChildToVerticalBox(ViewRow);
    ViewModeButton = Action(ViewRow, TEXT("ViewMode"), TEXT("Seated"));
    ViewModeButton->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleViewModeClicked);
    UButton* Menu = Action(ViewRow, TEXT("ReturnToMenu"), TEXT("Menu"));
    Menu->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleMenuClicked);
    UButton* Sound = Action(ViewRow, TEXT("SoundToggle"), TEXT("Sound"));
    SoundToggleText = Cast<UTextBlock>(Sound->GetContent());
    for (UButton* Control : { ViewModeButton.Get(), Menu, Sound })
    {
        if (UTextBlock* Caption = Cast<UTextBlock>(Control->GetContent())) Text(Caption, 13);
        FButtonStyle Style = Control->GetStyle();
        Style.SetNormalPadding(FMargin(8.f, 24.f)); Style.SetPressedPadding(FMargin(8.f, 25.f, 8.f, 23.f));
        Control->SetStyle(Style);
    }
    Sound->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleSoundToggleClicked);

    UVerticalBox* Turn = PanelAt(TEXT("CafeTurn"), FVector2D(20, 88), FVector2D(216, 88));
    TurnIndicatorTextBlock = Label(Turn, TEXT("TurnIndicator"), 18);
    TimerTextBlock = Label(Turn, TEXT("TimerStatus"), 17, Brass);
    BoardTextBlock = Label(Turn, TEXT("BoardState"), 13, Muted);

    SeatPanelBorders.Reset(); SeatPanelTextBlocks.Reset();
    const FVector2D Positions[] = { FVector2D(0, 0), FVector2D(20, 426), FVector2D(550, 254), FVector2D(1080, 426) };
    for (int32 Seat = 0; Seat < 4; ++Seat)
    {
        UVerticalBox* SeatContent = PanelAt(*FString::Printf(TEXT("SeatPanel%d"), Seat), Positions[Seat], FVector2D(184, 66));
        UBorder* Border = Cast<UBorder>(SeatContent->GetParent());
        UHorizontalBox* Identity = WidgetTree->ConstructWidget<UHorizontalBox>();
        Border->SetContent(Identity);
        const FString PortraitPath = FString::Printf(TEXT("/Game/UI/V2/Portraits/T_V2_Seat%d.T_V2_Seat%d"), Seat, Seat);
        UWidget* Avatar = nullptr;
        if (UTexture2D* Portrait = LoadObject<UTexture2D>(nullptr, *PortraitPath, nullptr, LOAD_NoWarn))
        {
            UImage* Image = WidgetTree->ConstructWidget<UImage>();
            Image->SetBrushFromTexture(Portrait); Image->SetDesiredSizeOverride(FVector2D(44, 44)); Avatar = Image;
        }
        else
        {
            UDominoPresentationGlyphWidget* Symbol = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
            Symbol->Configure(Seat == 3 ? EDominoPresentationGlyph::Elder : Seat == 2 ? EDominoPresentationGlyph::Mature : EDominoPresentationGlyph::Young, 44.f);
            Avatar = Symbol;
        }
        Avatar->SetVisibility(ESlateVisibility::HitTestInvisible);
        Identity->AddChildToHorizontalBox(Avatar)->SetVerticalAlignment(VAlign_Center);
        UTextBlock* SeatLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *FString::Printf(TEXT("SeatPanelText%d"), Seat));
        Text(SeatLabel, 13);
        UHorizontalBoxSlot* CaptionSlot = Identity->AddChildToHorizontalBox(SeatLabel);
        CaptionSlot->SetVerticalAlignment(VAlign_Center); CaptionSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
        CaptionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        SeatPanelBorders.Add(Border); SeatPanelTextBlocks.Add(SeatLabel);
        Border->SetVisibility(ESlateVisibility::Collapsed);
    }

    // The touch rack is the large, readable representation of the owner's hand.
    // The physical 5 cm tiles remain at real scale on the table.
    UVerticalBox* Hand = PanelAt(TEXT("CafeHand"), FVector2D(348, 536), FVector2D(584, 168));
    Panel(Cast<UBorder>(Hand->GetParent()), Walnut);
    HandTextBlock = Label(Hand, TEXT("HandStatus"), 12, Muted);
    HandTextBlock->SetJustification(ETextJustify::Center);
    HandButtonBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HandButtons"));
    Hand->AddChildToVerticalBox(HandButtonBox)->SetHorizontalAlignment(HAlign_Center);
    LegalMoveTextBlock = Label(Hand, TEXT("LegalMoveHint"), 12, Ivory);
    LegalMoveTextBlock->SetJustification(ETextJustify::Center);
    PassStateTextBlock = Label(Hand, TEXT("PassState"), 13, Brass);
    PassStateTextBlock->SetJustification(ETextJustify::Center);

    UVerticalBox* Actions = PanelAt(TEXT("CafeActions"), FVector2D(948, 602), FVector2D(312, 102));
    UHorizontalBox* ActionRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    Actions->AddChildToVerticalBox(ActionRow);
    PlayLeftButton = Action(ActionRow, TEXT("PlayLeft"), TEXT("Play left"), true);
    PlayRightButton = Action(ActionRow, TEXT("PlayRight"), TEXT("Play right"), true);
    PlayLeftButton->SetVisibility(ESlateVisibility::Collapsed);
    PlayRightButton->SetVisibility(ESlateVisibility::Collapsed);
    PassButton = Action(ActionRow, TEXT("Pass"), TEXT("Pass"));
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
    LookHeading->SetText(FText::FromString(TEXT("LOOK AROUND")));
    LookHeading->SetJustification(ETextJustify::Center);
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
        Control->SetToolTipText(FText::FromString(Name==TEXT("LookLeft") ? TEXT("Look left") : Name==TEXT("LookRight") ? TEXT("Look right") : TEXT("Center view")));
        return Control;
    };
    LookAction(TEXT("LookLeft"), EDominoPresentationGlyph::LeftArrow)->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleLookLeftClicked);
    LookAction(TEXT("LookCenter"), EDominoPresentationGlyph::Center)->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleLookCenterClicked);
    LookAction(TEXT("LookRight"), EDominoPresentationGlyph::RightArrow)->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleLookRightClicked);

    UVerticalBox* Result = PanelAt(TEXT("CafeResult"), FVector2D(435, 98), FVector2D(410, 54));
    ResultBorder = Cast<UBorder>(Result->GetParent());
    ResultText = Label(Result, TEXT("ResultMessage"), 16, Brass);
    ResultText->SetJustification(ETextJustify::Center);
    ResultBorder->SetVisibility(ESlateVisibility::Collapsed);

    UVerticalBox* Vote = PanelAt(TEXT("VoteContainer"), FVector2D(380, 254), FVector2D(520, 106));
    VoteContainerBorder = Cast<UBorder>(Vote->GetParent());
    VotePromptTextBlock = Label(Vote, TEXT("VotePrompt"), 18);
    VotePanel = WidgetTree->ConstructWidget<UHorizontalBox>();
    Vote->AddChildToVerticalBox(VotePanel);
    Action(VotePanel, TEXT("VoteYes"), TEXT("Continue"), true)->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleVoteYesClicked);
    Action(VotePanel, TEXT("VoteNo"), TEXT("Finish"))->OnClicked.AddDynamic(this, &UDominoPrototypeHUDWidget::HandleVoteNoClicked);
    VoteContainerBorder->SetVisibility(ESlateVisibility::Collapsed);
    RebuildHandButtons();
    RefreshFromReplicatedState();
}

void UDominoPrototypeHUDWidget::UpdateCafePresentation()
{
    using namespace DominoPresentationStyle;
    if (!DominoGameState) return;
    const ADominoGameState& State = *DominoGameState;
    const int32 LocalSeat = DominoPlayerState ? DominoPlayerState->SeatIndex : 0;
    const bool bTeamA = LocalSeat % 2 == 0;
    const int32 OurScore = bTeamA ? State.TeamASetScore : State.TeamBSetScore;
    const int32 TheirScore = bTeamA ? State.TeamBSetScore : State.TeamASetScore;
    ScorePanelTextBlock->SetText(FText::FromString(FString::Printf(TEXT("YOUR TEAM   %d     :     %d   OPPONENTS"), OurScore, TheirScore)));
    PhaseTextBlock->SetText(FText::FromString(FString::Printf(TEXT("Sets  %d : %d     /     First to %d     /     101 points"),
        bTeamA ? State.TeamAMatchWins : State.TeamBMatchWins, bTeamA ? State.TeamBMatchWins : State.TeamAMatchWins, State.MatchTarget)));
    const float Remaining = FMath::Max(0.f, State.ServerTimerEndTime - State.GetServerWorldTimeSeconds());
    TimerTextBlock->SetText(FText::FromString(State.CurrentTimerMode == EDominoPublicTimerMode::None ? (State.bHandActive ? TEXT("Choosing a tile") : TEXT("Ready to play"))
        : FString::Printf(TEXT("%s   %ds"), bPassRequired ? TEXT("Passing") : TEXT("Time left"), FMath::CeilToInt(Remaining))));
    Text(TimerTextBlock, 17, State.CurrentTimerMode != EDominoPublicTimerMode::None && Remaining < 5.f && bLocalPlayerTurn ? FLinearColor(0.95f, 0.55f, 0.31f) : Brass);
    const auto* ActiveShuffle = OwningDominoController ? OwningDominoController->GetShufflePresentation() : nullptr;
    const bool bBusyPresentation = ActiveShuffle && ActiveShuffle->IsPresenting();
    const bool bHoldingResult = ActiveShuffle && ActiveShuffle->GetStage() == EDominoShuffleStage::ResultHold;
    const bool bPlaying = State.bHandActive && !State.bMatchComplete && !bBusyPresentation;
    if (auto* Actions = GetWidgetFromName(TEXT("CafeActions")))
        Actions->SetVisibility(!bBusyPresentation && State.GameplayPhase == EDominoGameplayPhase::WaitingForPlayers
            ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (bBusyPresentation && !State.bHandActive && State.LastHandResult.Serial == 0)
        PhaseTextBlock->SetText(FText::FromString(TEXT("Preparing match   /   First to 3   /   101 points")));
    if (!bPlaying)
    {
        TurnIndicatorTextBlock->SetText(FText::FromString(State.bMatchComplete ? TEXT("MATCH FINISHED") : TEXT("HAND COMPLETE")));
        TimerTextBlock->SetText(FText::FromString(State.bMatchComplete ? TEXT("Menu to play again") : TEXT("Next hand is preparing")));
        Text(TimerTextBlock, 12, Muted);
    }
    else if (bLocalPlayerTurn) TurnIndicatorTextBlock->SetText(FText::FromString(bPassRequired ? TEXT("NO MATCHING TILE") : TEXT("YOUR TURN")));
    else if (State.CurrentPlayerIndex >= 0 && State.CurrentPlayerIndex < 4)
    {
        const int32 Relative = (State.CurrentPlayerIndex - LocalSeat + 4) % 4;
        const TCHAR* Names[] = { TEXT("YOUR TURN"), TEXT("LEFT IS PLAYING"), TEXT("PARTNER'S TURN"), TEXT("RIGHT IS PLAYING") };
        TurnIndicatorTextBlock->SetText(FText::FromString(Names[Relative]));
    }
    Text(TurnIndicatorTextBlock, !bPlaying || bPassRequired ? 16 : 18, bLocalPlayerTurn ? FLinearColor(0.48f, 0.90f, 0.67f) : Ivory);
    const FString BoardHint = State.bMatchComplete ? TEXT("Final result") : State.PlayedTileCount > 0
        ? FString::Printf(TEXT("Open ends  %d  /  %d"), State.LeftOpenPip, State.RightOpenPip)
        : State.RequiredStartingDoublePip >= 0
            ? FString::Printf(TEXT("Opening double  %d | %d"), State.RequiredStartingDoublePip, State.RequiredStartingDoublePip)
            : TEXT("Open with any tile");
    BoardTextBlock->SetText(FText::FromString(BoardHint));
    const bool bImmersive = OwningDominoController && OwningDominoController->GetViewMode() == EDominoViewMode::ImmersiveSeated;
    if (LookControls && LookControls->GetParent()) LookControls->GetParent()->GetParent()->SetVisibility(bImmersive ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    for (int32 Seat = 0; Seat < SeatPanelBorders.Num(); ++Seat)
    {
        const int32 Relative = (Seat - LocalSeat + 4) % 4;
        const TCHAR* Names[] = { TEXT("You"), TEXT("Left"), TEXT("Partner"), TEXT("Right") };
        const auto& Counts = bHoldingResult ? ActiveShuffle->GetResult().RemainingCounts : State.PublicSeatHandCounts;
        const int32 Count = Counts.IsValidIndex(Seat) ? Counts[Seat] : 0;
        const bool bBot = State.PublicSeatBotControlled.IsValidIndex(Seat) && State.PublicSeatBotControlled[Seat];
        SeatPanelTextBlocks[Seat]->SetText(FText::FromString(FString::Printf(TEXT("%s  /  %d\n%s"), Names[Relative],
            Count, bPlaying && Seat == State.CurrentPlayerIndex ? TEXT("Playing") : bBot ? TEXT("Computer") : TEXT("Player"))));
        if (ActiveShuffle && ActiveShuffle->GetStage() == EDominoShuffleStage::Mixing)
            SeatPanelTextBlocks[Seat]->SetText(FText::FromString(FString::Printf(TEXT("%s\n%s"), Names[Relative],
                Seat == ActiveShuffle->GetShuffleSeat() ? TEXT("Mixing") : TEXT("Next hand"))));
        Text(SeatPanelTextBlocks[Seat], 13, bPlaying && Seat == State.CurrentPlayerIndex ? Brass : Ivory);
        Panel(SeatPanelBorders[Seat], bPlaying && Seat == State.CurrentPlayerIndex ? Green : Ink);
        SeatPanelBorders[Seat]->SetPadding(FMargin(8.f, 4.f));
        SeatPanelBorders[Seat]->SetVisibility(Relative == 0 || (Relative == 2 && (bHoldingResult || State.bMatchComplete))
            ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
        if (UCanvasPanelSlot* SeatSlot = Cast<UCanvasPanelSlot>(SeatPanelBorders[Seat]->Slot))
        {
            const FVector2D Positions[] = { FVector2D(0, 0), FVector2D(20, 410), FVector2D(548, 100), FVector2D(1076, 410) };
            SeatSlot->SetPosition(Positions[Relative]);
        }
    }
    // Legacy test summaries remain available, but live controls use the cafe style.
    for (UButton* Control : { PlayLeftButton.Get(), PlayRightButton.Get() })
    {
        Button(Control, Control->GetIsEnabled());
        FButtonStyle Style = Control->GetStyle();
        Style.SetNormalPadding(FMargin(12.f, 22.f)); Style.SetPressedPadding(FMargin(12.f, 23.f, 12.f, 21.f));
        Control->SetStyle(Style);
        if (UTextBlock* Caption = Cast<UTextBlock>(Control->GetContent())) Text(Caption, 16, Control->GetIsEnabled() ? Brass : Muted.CopyWithNewOpacity(0.62f));
    }
    HandTextBlock->SetText(FText::FromString(FString::Printf(TEXT("YOUR HAND  /  %d %s"), DisplayedPrivateHand.Num(), DisplayedPrivateHand.Num() == 1 ? TEXT("TILE") : TEXT("TILES"))));
    LegalMoveTextBlock->SetText(FText::FromString(!bPlaying ? TEXT("") : !bLocalPlayerTurn ? TEXT("Select your next tile while you wait") : bPassRequired ? TEXT("")
        : SelectedHandIndex == INDEX_NONE ? TEXT("Tap a tile, then its place on the table") : TEXT("Tap a highlighted place on the table")));
    PassStateTextBlock->SetText(FText::FromString(bPassRequired && bLocalPlayerTurn ? TEXT("No legal move. Passing automatically.") : TEXT("")));
    PassStateTextBlock->SetVisibility(bPassRequired && bLocalPlayerTurn ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
    FeedbackTextBlock->SetText(FText::FromString(Now < FeedbackUntil && !bFeedbackWasSuccessful ? FeedbackText : TEXT("")));
    if (bHasScoreSnapshot && (State.TeamASetScore > PreviousAScore || State.TeamBSetScore > PreviousBScore))
    {
        const bool bAWon = State.TeamASetScore > PreviousAScore;
        const int32 Points = bAWon ? State.TeamASetScore - PreviousAScore : State.TeamBSetScore - PreviousBScore;
        ResultText->SetText(FText::FromString(FString::Printf(TEXT("%s  +%d points\nNext hand"), bAWon == bTeamA ? TEXT("Your team") : TEXT("Opponents"), Points)));
        ResultUntil = Now + 3.f;
    }
    PreviousAScore = State.TeamASetScore; PreviousBScore = State.TeamBSetScore; bHasScoreSnapshot = true;
    if (State.GameplayPhase == EDominoGameplayPhase::MatchComplete)
    {
        ResultText->SetText(FText::FromString(State.WinningTeamIndex == (bTeamA ? 0 : 1) ? TEXT("YOUR TEAM WINS") : TEXT("OPPONENTS WIN")));
        ResultUntil = Now + 1.f;
    }
    ResultBorder->SetVisibility(Now < ResultUntil ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (auto* Shuffle = OwningDominoController ? OwningDominoController->GetShufflePresentation() : nullptr)
    {
        const bool bBusy = Shuffle->IsPresenting();
        if (auto* Hand = GetWidgetFromName(TEXT("CafeHand"))) Hand->SetVisibility(bBusy ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
        if (bBusy)
        {
            const bool bMix = Shuffle->GetStage() == EDominoShuffleStage::Mixing;
            const bool bWaiting = Shuffle->GetStage() == EDominoShuffleStage::AwaitingDeal;
            TurnIndicatorTextBlock->SetText(FText::FromString(bMix ? TEXT("MIXING DOMINOES") : bWaiting ? TEXT("DEALING") : TEXT("HAND FINISHED")));
            TimerTextBlock->SetText(FText::FromString(FString::Printf(TEXT("Seat %d prepares the table"), Shuffle->GetShuffleSeat())));
            BoardTextBlock->SetText(FText::FromString(bMix ? TEXT("28 stones / face down") : TEXT("Completed board")));
            ResultBorder->SetVisibility((bMix || bWaiting) ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
            if (!bMix) ResultText->SetText(FText::FromString(FString::Printf(TEXT("%s  +%d points"),
                Shuffle->GetResult().WinningTeam == INDEX_NONE ? TEXT("Tied hand") :
                Shuffle->GetResult().WinningTeam == (bTeamA ? 0 : 1) ? TEXT("Your team") : TEXT("Opponents"), Shuffle->GetResult().Points)));
        }
    }
    if (SoundToggleText) SoundToggleText->SetText(FText::FromString(UDominoPresentationAudio::IsSoundEnabled(this) ? TEXT("Sound") : TEXT("Muted")));
    UpdateTablePlacementTargets();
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
}

void UDominoPrototypeHUDWidget::HandleLookLeftClicked() { UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick); if (OwningDominoController) OwningDominoController->AddImmersiveLookInput(-12.f); }
void UDominoPrototypeHUDWidget::HandleLookRightClicked() { UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick); if (OwningDominoController) OwningDominoController->AddImmersiveLookInput(12.f); }
void UDominoPrototypeHUDWidget::HandleLookCenterClicked() { UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick); if (OwningDominoController) OwningDominoController->ResetImmersiveLook(); }
void UDominoPrototypeHUDWidget::HandleMenuClicked() { UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick); if (OwningDominoController) OwningDominoController->ReturnToMainMenu(); }
void UDominoPrototypeHUDWidget::HandleSoundToggleClicked()
{
    const bool bEnabled = UDominoPresentationAudio::IsSoundEnabled(this);
    if (bEnabled) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    UDominoPresentationAudio::SetSoundEnabled(this, !bEnabled);
    if (!bEnabled) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
    UpdateCafePresentation();
}
