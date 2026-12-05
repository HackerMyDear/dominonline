#include "DominoPrototypeHUDWidget.h"
#include "DominoText.h"
#include "DominoPresentationStyle.h"
#include "DominoUiKit.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoTransportSubsystem.h"
#include "DominonlineSocialSubsystem.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformTime.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"

namespace
{
    // Seat s sits at table side s: 0 bottom, 1 left, 2 top, 3 right. Partners face each other,
    // so seats 0 and 2 are Team A and seats 1 and 3 Team B. Players see seat numbers from 1.
    EDominoBadgeTeam LobbyTeam(int32 Seat) { return Seat % 2 == 0 ? EDominoBadgeTeam::TeamA : EDominoBadgeTeam::TeamB; }
}

void UDominoPrototypeHUDWidget::BuildSeatSelectionLobby(UCanvasPanel* Canvas)
{
    using namespace DominoPresentationStyle;
    SeatLobbyBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SeatSelectionLobby"));
    SeatLobbyBorder->SetBrush(FSlateRoundedBoxBrush(Surface.CopyWithNewOpacity(.96f), RadiusModal, HairlineStrong, 1.f));
    SeatLobbyBorder->SetBrushColor(FLinearColor::White);
    SeatLobbyBorder->SetPadding(FMargin(Space24, Space16));
    auto* LobbySlot = Canvas->AddChildToCanvas(SeatLobbyBorder);
    LobbySlot->SetPosition(FVector2D(300,106)); LobbySlot->SetSize(FVector2D(680,590)); LobbySlot->SetZOrder(50);
    auto* Root = WidgetTree->ConstructWidget<UVerticalBox>(); SeatLobbyBorder->SetContent(Root);

    // Header: title on the left, live counts as a chip on the right.
    auto* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    Root->AddChildToVerticalBox(HeaderRow)->SetPadding(FMargin(0, 0, 0, Space8));
    auto* Heading = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SeatLobbyHeading"));
    BrandText(Heading, 28); Heading->SetColorAndOpacity(FSlateColor(TextMain));
    Heading->SetText(DominoText::Text(TEXT("Four-player room")));
    auto* HeadingSlot = HeaderRow->AddChildToHorizontalBox(Heading);
    HeadingSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); HeadingSlot->SetVerticalAlignment(VAlign_Center);
    UTextBlock* CountsText = nullptr;
    UBorder* Counts = DominoUi::MakeChip(*WidgetTree, FText::GetEmpty(), DominoUi::EChipTone::Felt, 16, TEXT("SeatLobbyCounts"), &CountsText);
    LobbyCountsText = CountsText;
    HeaderRow->AddChildToHorizontalBox(Counts)->SetVerticalAlignment(VAlign_Center);

    auto Caption = [&](FName Name, int32 FontSize, const FLinearColor& TextColor)
    {
        auto* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        Text(T, FontSize, TextColor); T->SetAutoWrapText(true);
        Root->AddChildToVerticalBox(T)->SetPadding(FMargin(0, 2)); return T;
    };
    SeatLobbyStatus = Caption(TEXT("SeatLobbyStatusText"), 16, TextDim);
    SeatLobbyInvite = Caption(TEXT("SeatLobbyInviteText"), 16, Gold);

    // The table: a felt oval with the two team names in the middle and a seat at each side.
    auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(),TEXT("SeatLobbyScroll"));
    ScrollContent(Scroll);
    Root->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* TableSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SeatLobbyTableSize"));
    TableSize->SetHeightOverride(360);
    auto* Table = WidgetTree->ConstructWidget<UCanvasPanel>(); TableSize->SetContent(Table);
    Scroll->AddChild(TableSize);
    auto* TableFelt = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SeatLobbyFelt"));
    TableFelt->SetBrush(FSlateRoundedBoxBrush(Felt, 80.f, Gold.CopyWithNewOpacity(.35f), 2.f));
    TableFelt->SetBrushColor(FLinearColor::White);
    TableFelt->SetPadding(FMargin(0)); TableFelt->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* FeltSlot = Table->AddChildToCanvas(TableFelt); FeltSlot->SetAnchors(FAnchors(.5f,.5f));
    FeltSlot->SetAlignment(FVector2D(.5f)); FeltSlot->SetPosition(FVector2D::ZeroVector); FeltSlot->SetSize(FVector2D(380,84));
    auto* Teams = WidgetTree->ConstructWidget<UVerticalBox>();
    Teams->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* TeamsSlot = Table->AddChildToCanvas(Teams); TeamsSlot->SetAnchors(FAnchors(.5f,.5f));
    TeamsSlot->SetAlignment(FVector2D(.5f)); TeamsSlot->SetAutoSize(true);
    Teams->AddChildToVerticalBox(DominoUi::MakeChip(*WidgetTree, DominoText::Text(TEXT("Team A · seats 1 + 3")), DominoUi::EChipTone::TeamA, 14))
        ->SetPadding(FMargin(0, 0, 0, 6));
    Teams->AddChildToVerticalBox(DominoUi::MakeChip(*WidgetTree, DominoText::Text(TEXT("Team B · seats 2 + 4")), DominoUi::EChipTone::TeamB, 14));
    const FAnchors Anchors[] = {FAnchors(.5f,1),FAnchors(0,.5f),FAnchors(.5f,0),FAnchors(1,.5f)};
    const FVector2D Align[] = {FVector2D(.5f,1),FVector2D(0,.5f),FVector2D(.5f,0),FVector2D(1,.5f)};
    LobbySeatBadges.Reset();
    for(int32 Seat=0; Seat<4; ++Seat)
    {
        auto* B=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("LobbySeat%d"), Seat));
        DominoUi::StyleButton(B, DominoUi::EButtonKind::Ghost);
        auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* Badge = WidgetTree->ConstructWidget<UDominoPlayerBadge>(UDominoPlayerBadge::StaticClass(), *FString::Printf(TEXT("LobbySeatBadge%d"), Seat));
        Badge->Configure(Seat, 64.f, true); Badge->SetTeam(LobbyTeam(Seat)); Badge->SetVisibility(ESlateVisibility::HitTestInvisible);
        Column->AddChildToVerticalBox(Badge)->SetHorizontalAlignment(HAlign_Center);
        auto* T=WidgetTree->ConstructWidget<UTextBlock>(); Text(T,14,TextDim); T->SetColorAndOpacity(FSlateColor(TextDim));
        T->SetAutoWrapText(true); T->SetJustification(ETextJustify::Center); T->SetVisibility(ESlateVisibility::HitTestInvisible);
        Column->AddChildToVerticalBox(T)->SetHorizontalAlignment(HAlign_Center);
        B->SetContent(Column);
        auto* S=Table->AddChildToCanvas(B); S->SetAnchors(Anchors[Seat]); S->SetAlignment(Align[Seat]);
        S->SetPosition(FVector2D::ZeroVector); S->SetSize(FVector2D(240,136));
        LobbySeatButtons.Add(B); LobbySeatLabels.Add(T); LobbySeatBadges.Add(Badge);
    }
    LobbySeatButtons[0]->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleSeat0);
    LobbySeatButtons[1]->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleSeat1);
    LobbySeatButtons[2]->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleSeat2);
    LobbySeatButtons[3]->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleSeat3);

    SeatLobbyConnectionHint = Caption(TEXT("SeatLobbyHint"), 14, TextOff);

    // Fixed footer, outside the scroll: the main action first, quieter actions below it.
    auto* PrimaryRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SeatLobbyPrimaryRow"));
    Root->AddChildToVerticalBox(PrimaryRow)->SetPadding(FMargin(0, Space8, 0, 0));
    auto* SecondaryRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SeatLobbySecondaryRow"));
    Root->AddChildToVerticalBox(SecondaryRow)->SetPadding(FMargin(0, 4, 0, 0));
    auto Action = [&](UHorizontalBox* Row, DominoUi::EButtonKind Kind, const TCHAR* CaptionText, FName Name = NAME_None)
    {
        auto* B = DominoUi::MakeButton(*WidgetTree, Kind, DominoText::Text(CaptionText), false, Name);
        auto* Touch = WidgetTree->ConstructWidget<USizeBox>(); Touch->SetMinDesiredHeight(Row == PrimaryRow ? 60.f : 48.f); Touch->SetContent(B);
        auto* RowSlot = Row->AddChildToHorizontalBox(Touch);
        RowSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); RowSlot->SetPadding(FMargin(3, 0));
        return B;
    };
    LobbyReadyButton=Action(PrimaryRow, DominoUi::EButtonKind::Primary, TEXT("READY"), TEXT("LobbyReady"));
    LobbyReadyButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleLobbyReady);
    LobbyStartButton=Action(PrimaryRow, DominoUi::EButtonKind::Primary, TEXT("START MATCH"), TEXT("LobbyStart"));
    LobbyStartButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleStartMatchClicked);
    LobbyFillBotsButton=Action(PrimaryRow, DominoUi::EButtonKind::Secondary, TEXT("START WITH COMPUTERS"),TEXT("LobbyFillBots"));
    LobbyFillBotsButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleLobbyFillBotsClicked);
    LobbyFillBotsButton->GetParent()->SetVisibility(ESlateVisibility::Collapsed);
    LobbyInviteButton = Action(SecondaryRow, DominoUi::EButtonKind::Secondary, TEXT("COPY INVITATION"), TEXT("LobbyInvite"));
    LobbyInviteButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleSeatLobbyInviteClicked);
    LobbyStandButton=Action(SecondaryRow, DominoUi::EButtonKind::Ghost, TEXT("STAND UP / LEAVE SEAT"), TEXT("LobbyStand"));
    LobbyStandButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleStandUp);
    LobbyLeaveButton=Action(SecondaryRow, DominoUi::EButtonKind::Ghost, TEXT("LEAVE ONLINE ROOM"), TEXT("LobbyLeave"));
    LobbyLeaveButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleLeaveOnlineLobby);
    LobbyReadyReason = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SeatLobbyReadyReason"));
    Text(LobbyReadyReason, 13, TextDim); LobbyReadyReason->SetJustification(ETextJustify::Center); LobbyReadyReason->SetAutoWrapText(true);
    Root->AddChildToVerticalBox(LobbyReadyReason)->SetPadding(FMargin(0, 4, 0, 0));
    SeatLobbyBorder->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoPrototypeHUDWidget::UpdateSeatSelectionLobby()
{
    if(!SeatLobbyBorder || !DominoGameState) return;
    const bool bLobby=DominoGameState->bSeatSelectionLobby && DominoGameState->GameplayPhase==EDominoGameplayPhase::WaitingForPlayers;
    SeatLobbyBorder->SetVisibility(bLobby?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    // While the room is open the table HUD steps aside entirely; nothing shows through the lobby.
    for(const TCHAR* Name : {TEXT("CafeScore"),TEXT("CafeView")})
        if(auto* W=GetWidgetFromName(Name)) W->SetVisibility(bLobby?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    if(!bLobby)
    {
        if(auto* Hand=GetWidgetFromName(TEXT("CafeHand"))) Hand->SetVisibility(ESlateVisibility::Visible);
        return;
    }
    for(const auto& Border:SeatPanelBorders) if(Border) Border->SetVisibility(ESlateVisibility::Collapsed);
    if(ScorePanelTextBlock)ScorePanelTextBlock->SetText(DominoText::Text(TEXT("FOUR PLAYER LOBBY")));
    if(PhaseTextBlock)PhaseTextBlock->SetText(DominoText::Text(TEXT("Team A: seats 1 + 3 · Team B: seats 2 + 4")));
    for(const TCHAR* Name : {TEXT("CafeHand"),TEXT("CafeActions"),TEXT("CafeLook"),TEXT("CafeTurn"),TEXT("CafeRoomInvite")})
        if(auto* W=GetWidgetFromName(Name)) W->SetVisibility(ESlateVisibility::Collapsed);
    if(SeatLobbyConnectionHint)SeatLobbyConnectionHint->SetText(DominoText::Text(DominoGameState->bCloudflare
        ?TEXT("Friends can join from the online room list. Four players are required.")
        :TEXT("LAN: use the same Wi-Fi. Internet: the host needs a reachable public address and UDP port 7777. Supabase finds rooms; it does not relay game traffic.")));
    const int32 Local=DominoPlayerState?DominoPlayerState->SeatIndex:INDEX_NONE;
    const bool bStandVisible = !DominoGameState->bCloudflare;
    if(LobbyStandButton) LobbyStandButton->GetParent()->SetVisibility(bStandVisible?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    if(LobbyStandButton) LobbyStandButton->SetVisibility(bStandVisible?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    if(LobbyLeaveButton)
    {
        LobbyLeaveButton->GetParent()->SetVisibility(DominoGameState->bCloudflare?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
        LobbyLeaveButton->SetVisibility(DominoGameState->bCloudflare?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
        const auto* LeaveTransport=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>():nullptr;
        const bool bRoomLost=LeaveTransport&&LeaveTransport->GetTransportState()==EDominoTransportState::ConnectionFailed
            &&!LeaveTransport->CanRetryOnlineConnection();
        LobbyLeaveButton->SetIsEnabled(DominoGameState->bCloudflare&&(DominoGameState->bInputSynchronized||bRoomLost));
    }
    int32 Seated=0,Ready=0;
    for(int32 Seat=0;Seat<4;++Seat)
    {
        const bool Occupied=DominoGameState->PublicSeatOccupied.IsValidIndex(Seat)&&DominoGameState->PublicSeatOccupied[Seat];
        const bool IsReady=DominoGameState->LobbySeatReady.IsValidIndex(Seat)&&DominoGameState->LobbySeatReady[Seat];
        Seated+=Occupied; Ready+=IsReady;
        const FString Name=Occupied&&DominoGameState->LobbySeatNames.IsValidIndex(Seat)&&!DominoGameState->LobbySeatNames[Seat].IsEmpty()
            ?DominoGameState->LobbySeatNames[Seat]:DominoText::String(Occupied?TEXT("Player"):TEXT("Empty seat"));
        // Empty seats only need their number: the "+" already says "sit here".
        LobbySeatLabels[Seat]->SetText(FText::FromString(Occupied
            ? DominoText::Format(TEXT("Seat %d · %s"),Seat+1,IsReady?*DominoText::String(TEXT("Ready")):*DominoText::String(TEXT("Not ready")))
            : DominoText::Format(TEXT("Seat %d · %s"),Seat+1,*DominoText::String(TEXT("Tap to sit")))));
        if(UDominoPlayerBadge* Badge=LobbySeatBadges.IsValidIndex(Seat)?LobbySeatBadges[Seat].Get():nullptr)
        {
            Badge->SetIdentity(FText::FromString(Name), Seat==Local?DominoText::Text(TEXT("You")):FText::GetEmpty());
            Badge->SetEmpty(!Occupied); Badge->SetReady(Occupied&&IsReady); Badge->SetHighlighted(Seat==Local);
        }
        LobbySeatButtons[Seat]->SetIsEnabled(DominoGameState->bInputSynchronized&&(!Occupied||Seat==Local));
    }
    const TCHAR* StartHint=DominoGameState->bCanStartMatch?TEXT("All ready. The host can start."):
        (DominoGameState->bCloudflare?TEXT("Choose an empty seat and press Ready. Four humans are required."):
            (DominoGameState->bCanStartVsComputer?TEXT("The host can fill empty seats with level 4 computers."):
                TEXT("Each player must choose a seat. Ready up for a four-human match.")));
    if(LobbyCountsText) LobbyCountsText->SetText(FText::FromString(DominoText::Format(TEXT("%d/4 seated · %d/4 ready"),Seated,Ready)));
    FString Status=DominoText::String(StartHint);
    if(!bFeedbackWasSuccessful && GetWorld() && GetWorld()->GetTimeSeconds()<FeedbackUntil) Status+=TEXT("\n")+DominoText::String(FeedbackSource);
    SeatLobbyStatus->SetText(FText::FromString(Status));
    RoomInvitation=RoomInviteCode.IsEmpty()?FString():DominoText::Format(TEXT("Room name: %s\nInvite code: %s\nOpen Join Friend and enter the code and password."),*RoomInviteName,*RoomInviteCode);
    const auto* GI = OwningDominoController ? OwningDominoController->GetGameInstance() : nullptr;
    const auto* Transport = GI ? GI->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
    const auto* View = DominoGameState->bCloudflare && Transport ? &Transport->GetRemoteMatchView() : nullptr;
    const bool bFriendsVsBots = View && View->bFriendsVsBots;
    const bool bHost = View && View->bLocalOwner;
    if (bFriendsVsBots)
    {
        if (FriendsVsBotsLobbyId != View->MatchId)
        {
            FriendsVsBotsLobbyId = View->MatchId;
            FriendsVsBotsWaitStarted = FPlatformTime::Seconds();
        }
        if (SeatLobbyConnectionHint) SeatLobbyConnectionHint->SetText(DominoText::Text(TEXT("Dostun dəvəti qəbul edən kimi burada görünəcək.")));
        SeatLobbyStatus->SetText(DominoText::Text(DominoText::Format(TEXT("Oyunçular %d/2"), DominoGameState->LobbyPlayerCount)));
        if (LobbyCountsText) LobbyCountsText->SetText(FText::FromString(DominoText::Format(TEXT("%d/2"), DominoGameState->LobbyPlayerCount)));
        if (ScorePanelTextBlock) ScorePanelTextBlock->SetText(DominoText::Text(TEXT("Dostla botlara qarşı")));
        for (const int32 BotSeat : {1, 3})
        {
            LobbySeatLabels[BotSeat]->SetText(DominoText::Text(TEXT("Bot")));
            if (LobbySeatBadges.IsValidIndex(BotSeat)) { LobbySeatBadges[BotSeat]->SetEmpty(false); LobbySeatBadges[BotSeat]->SetIdentity(DominoText::Text(TEXT("Computer")), FText::GetEmpty()); }
        }
        if (bHost && DominoGameState->LobbyPlayerCount < 2)
        {
            RoomInvitation = FPlatformTime::Seconds() - FriendsVsBotsWaitStarted >= 60.
                ? DominoText::String(TEXT("Dost gəlmədi"))
                : DominoText::String(TEXT("Dostunu dəvət et və qoşulmasını gözlə."));
            // The automatic invite from "Oyna" reports here (sent, or why it failed).
            if (const auto* InviteSocial = GI ? GI->GetSubsystem<UDominonlineSocialSubsystem>() : nullptr;
                InviteSocial && !InviteSocial->GetMessage().IsEmpty())
                RoomInvitation += TEXT("\n") + DominoText::String(InviteSocial->GetMessage());
        }
        else RoomInvitation = DominoText::String(TEXT("İki dost eyni komandada oynayır."));
    }
    else if (DominoGameState->bCloudflare)
        RoomInvitation = DominoText::String(TEXT("Your room is open. Friends can join from Online > Refresh Rooms."));
    if (LobbyInviteButton)
    {
        const auto* Social = GI ? GI->GetSubsystem<UDominonlineSocialSubsystem>() : nullptr;
        // Friends-vs-bots seats two humans: once the friend is in, there is nobody left to invite.
        LobbyInviteButton->SetIsEnabled(!bFriendsVsBots || (bHost && DominoGameState->LobbyPlayerCount < 2));
        Cast<UTextBlock>(LobbyInviteButton->GetContent())->SetText(
            DominoText::Text(bFriendsVsBots && bHost && Social && Social->IsAvailable()
                ? TEXT("Dostu dəvət et") : bFriendsVsBots ? TEXT("COPY INVITATION") : TEXT("SHARE INVITE LINK")));
    }
    Cast<UTextBlock>(LobbyStartButton->GetContent())->SetText(
        DominoText::Text(bFriendsVsBots ? TEXT("Başla (botlarla)") : TEXT("START MATCH")));
    SeatLobbyInvite->SetText(FText::FromString(RoomInvitation));
    SeatLobbyInvite->SetVisibility(RoomInvitation.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    const bool bCanReady = !bFriendsVsBots && DominoGameState->bInputSynchronized && Local != INDEX_NONE;
    LobbyReadyButton->SetIsEnabled(bCanReady);
    LobbyReadyButton->GetParent()->SetVisibility(bFriendsVsBots ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (LobbyReadyReason)
    {
        // A disabled main action always says why.
        const TCHAR* Reason = bFriendsVsBots ? TEXT("") : !DominoGameState->bInputSynchronized ? TEXT("Connecting to the room…")
            : Local == INDEX_NONE ? TEXT("Choose a seat first.") : TEXT("");
        const auto* ReasonTransport=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>():nullptr;
        if (ReasonTransport && ReasonTransport->GetTransportState()==EDominoTransportState::ConnectionFailed
            && !ReasonTransport->CanRetryOnlineConnection() && !ReasonTransport->GetTransportStatusText().IsEmpty())
        {
            // Room closed under us: show why instead of "Connecting…" forever.
            LobbyReadyReason->SetText(ReasonTransport->GetTransportStatusText());
            LobbyReadyReason->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else
        {
            LobbyReadyReason->SetText(DominoText::Text(Reason));
            LobbyReadyReason->SetVisibility(*Reason ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }
    if (bFriendsVsBots)
    {
        if (LobbyStandButton) LobbyStandButton->SetIsEnabled(false);
        for (const auto& SeatButton : LobbySeatButtons) SeatButton->SetIsEnabled(false);
    }
    Cast<UTextBlock>(LobbyReadyButton->GetContent())->SetText(DominoText::Text(DominoPlayerState&&DominoPlayerState->bLobbyReady?TEXT("NOT READY"):TEXT("READY")));
    const bool bHostStart = DominoPlayerState&&DominoPlayerState->bLobbyHost;
    LobbyStartButton->SetVisibility(bHostStart?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    LobbyStartButton->GetParent()->SetVisibility(bHostStart?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    LobbyStartButton->SetIsEnabled(DominoGameState->bCanStartMatch);
    if(LobbyFillBotsButton)
    {
        const bool bLanHost=DominoPlayerState&&DominoPlayerState->bLobbyHost&&!DominoGameState->bCloudflare;
        LobbyFillBotsButton->GetParent()->SetVisibility(bLanHost?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
        LobbyFillBotsButton->SetIsEnabled(bLanHost&&DominoGameState->bInputSynchronized&&DominoGameState->bCanStartVsComputer);
    }
}

void UDominoPrototypeHUDWidget::HandleSeatLobbyInviteClicked()
{
    auto* GI = OwningDominoController ? OwningDominoController->GetGameInstance() : nullptr;
    const auto* Transport = GI ? GI->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
    if (DominoGameState && DominoGameState->bCloudflare && Transport && Transport->GetRemoteMatchView().bFriendsVsBots)
    {
        if (!Transport->GetRemoteMatchView().bLocalOwner) return;
        if (auto* Social = GI->GetSubsystem<UDominonlineSocialSubsystem>(); Social && Social->IsAvailable())
        {
            Social->ShowFriends();
            return;
        }
    }
    HandleCopyRoomInviteCodeClicked();
}
void UDominoPrototypeHUDWidget::HandleSeat0(){if(OwningDominoController)OwningDominoController->ServerRequestLobbySeat(0);}
void UDominoPrototypeHUDWidget::HandleSeat1(){if(OwningDominoController)OwningDominoController->ServerRequestLobbySeat(1);}
void UDominoPrototypeHUDWidget::HandleSeat2(){if(OwningDominoController)OwningDominoController->ServerRequestLobbySeat(2);}
void UDominoPrototypeHUDWidget::HandleSeat3(){if(OwningDominoController)OwningDominoController->ServerRequestLobbySeat(3);}
void UDominoPrototypeHUDWidget::HandleStandUp(){if(OwningDominoController)OwningDominoController->ServerRequestLobbySeat(INDEX_NONE);}
void UDominoPrototypeHUDWidget::HandleLobbyReady(){if(OwningDominoController)OwningDominoController->ServerSetLobbyReady(!(DominoPlayerState&&DominoPlayerState->bLobbyReady));}
void UDominoPrototypeHUDWidget::HandleLeaveOnlineLobby(){if(OwningDominoController)OwningDominoController->RequestLeaveCloudLobbyFromHUD();}
void UDominoPrototypeHUDWidget::HandleLobbyFillBotsClicked()
{
    if(DominoPlayerState&&DominoPlayerState->bLobbyHost&&DominoGameState&&DominoGameState->bSeatSelectionLobby
        &&!DominoGameState->bCloudflare&&DominoGameState->bCanStartVsComputer
        &&DominoGameState->GameplayPhase==EDominoGameplayPhase::WaitingForPlayers)
        if(auto* PS=OwningDominoController?OwningDominoController->GetPlayerState<ADominoPlayerState>():nullptr) PS->ServerFillLobbyBots();
}
