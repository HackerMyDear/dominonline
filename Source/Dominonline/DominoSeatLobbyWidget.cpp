#include "DominoPrototypeHUDWidget.h"
#include "DominoText.h"
#include "DominoPresentationStyle.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoTransportSubsystem.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformTime.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBoxSlot.h"

void UDominoPrototypeHUDWidget::BuildSeatSelectionLobby(UCanvasPanel* Canvas)
{
    using namespace DominoPresentationStyle;
    SeatLobbyBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SeatSelectionLobby"));
    GlassPanel(SeatLobbyBorder); SeatLobbyBorder->SetPadding(FMargin(16));
    auto* LobbySlot = Canvas->AddChildToCanvas(SeatLobbyBorder);
    LobbySlot->SetPosition(FVector2D(300,106)); LobbySlot->SetSize(FVector2D(680,590)); LobbySlot->SetZOrder(50);
    auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(),TEXT("SeatLobbyScroll")); SeatLobbyBorder->SetContent(Scroll);
    ScrollContent(Scroll); Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
    auto* Content = WidgetTree->ConstructWidget<UVerticalBox>(); Scroll->AddChild(Content);
    auto Label = [&](const TCHAR* Value, int32 FontSize)
    {
        auto* T = WidgetTree->ConstructWidget<UTextBlock>(); Text(T, FontSize); T->SetAutoWrapText(true);
        T->SetText(DominoText::Text(Value)); Content->AddChildToVerticalBox(T)->SetPadding(FMargin(0,4)); return T;
    };
    auto* Heading = Label(TEXT("CHOOSE YOUR SEAT"), 30); BrandText(Heading, 30);
    SeatLobbyStatus = Label(TEXT("Four players, four seats. Partners sit opposite each other."),22);
    SeatLobbyStatus->SetColorAndOpacity(Muted);
    SeatLobbyInvite = Label(TEXT(""),22);
    SeatLobbyInvite->SetColorAndOpacity(AntiqueGold);
    auto* TableSize = WidgetTree->ConstructWidget<USizeBox>(); TableSize->SetHeightOverride(620);
    auto* Table = WidgetTree->ConstructWidget<UCanvasPanel>(); TableSize->SetContent(Table);
    Content->AddChildToVerticalBox(TableSize);
    auto* Felt = WidgetTree->ConstructWidget<UBorder>();
    Felt->SetBrush(FSlateRoundedBoxBrush(GlassSheet,72.f,GoldContainer.CopyWithNewOpacity(.72f),2.f));
    Felt->SetPadding(FMargin(0)); Felt->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* FeltSlot = Table->AddChildToCanvas(Felt); FeltSlot->SetAnchors(FAnchors(.5f,.5f));
    FeltSlot->SetAlignment(FVector2D(.5f)); FeltSlot->SetPosition(FVector2D::ZeroVector); FeltSlot->SetSize(FVector2D(608,448));
    auto* TableText = WidgetTree->ConstructWidget<UTextBlock>(); Text(TableText,16,AntiqueGold);
    TableText->SetAutoWrapText(true); TableText->SetVisibility(ESlateVisibility::HitTestInvisible);
    TableText->SetJustification(ETextJustify::Center);
    TableText->SetText(DominoText::Text(TEXT("TEAM 0: 0 + 2\nTEAM 1: 1 + 3")));
    auto* CenterSlot = Table->AddChildToCanvas(TableText); CenterSlot->SetAnchors(FAnchors(.5f,.5f));
    CenterSlot->SetAlignment(FVector2D(.5f)); CenterSlot->SetSize(FVector2D(184,136));
    const FAnchors Anchors[] = {FAnchors(.5f,1),FAnchors(0,.5f),FAnchors(.5f,0),FAnchors(1,.5f)};
    const FVector2D Align[] = {FVector2D(.5f,1),FVector2D(0,.5f),FVector2D(.5f,0),FVector2D(1,.5f)};
    for(int32 Seat=0; Seat<4; ++Seat)
    {
        auto* B=WidgetTree->ConstructWidget<UButton>(); Button(B);
        B->SetClipping(EWidgetClipping::ClipToBounds);
        auto* T=WidgetTree->ConstructWidget<UTextBlock>(); Text(T,20); T->SetColorAndOpacity(FSlateColor::UseForeground()); T->SetAutoWrapText(true); T->SetJustification(ETextJustify::Center); B->SetContent(T);
        auto* S=Table->AddChildToCanvas(B); S->SetAnchors(Anchors[Seat]); S->SetAlignment(Align[Seat]);
        S->SetPosition(FVector2D::ZeroVector); S->SetSize(FVector2D(212,192)); LobbySeatButtons.Add(B); LobbySeatLabels.Add(T);
    }
    LobbySeatButtons[0]->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleSeat0);
    LobbySeatButtons[1]->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleSeat1);
    LobbySeatButtons[2]->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleSeat2);
    LobbySeatButtons[3]->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleSeat3);
    auto Action = [&](const TCHAR* Caption, FName Name = NAME_None)
    {
        auto* B=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),Name); Button(B);
        auto* T=WidgetTree->ConstructWidget<UTextBlock>(); Text(T,24); T->SetColorAndOpacity(FSlateColor::UseForeground());
        T->SetAutoWrapText(true); T->SetText(DominoText::Text(Caption)); T->SetJustification(ETextJustify::Center); B->SetContent(T);
        auto* Touch = WidgetTree->ConstructWidget<USizeBox>(); Touch->SetMinDesiredHeight(MobileControlHeight); Touch->SetContent(B);
        Content->AddChildToVerticalBox(Touch)->SetPadding(FMargin(0,6)); return B;
    };
    LobbyStandButton=Action(TEXT("STAND UP / LEAVE SEAT"));LobbyStandButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleStandUp);
    LobbyLeaveButton=Action(TEXT("LEAVE ONLINE ROOM"));LobbyLeaveButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleLeaveOnlineLobby);
    LobbyReadyButton=Action(TEXT("READY")); LobbyReadyButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleLobbyReady);
    LobbyStartButton=Action(TEXT("START MATCH")); LobbyStartButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleStartMatchClicked);
    LobbyFillBotsButton=Action(TEXT("START WITH COMPUTERS"),TEXT("LobbyFillBots"));
    LobbyFillBotsButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleLobbyFillBotsClicked);
    LobbyFillBotsButton->GetParent()->SetVisibility(ESlateVisibility::Collapsed);
    Button(LobbyReadyButton,true); Button(LobbyStartButton,true);
    LobbyInviteButton = Action(TEXT("COPY INVITATION"));
    LobbyInviteButton->OnClicked.AddDynamic(this,&UDominoPrototypeHUDWidget::HandleCopyRoomInviteCodeClicked);
    SeatLobbyConnectionHint=Label(TEXT("LAN: use the same Wi-Fi. Internet: the host needs a reachable public address and UDP port 7777. Supabase finds rooms; it does not relay game traffic."),22);
    SeatLobbyConnectionHint->SetColorAndOpacity(Muted);
    SeatLobbyBorder->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoPrototypeHUDWidget::UpdateSeatSelectionLobby()
{
    if(!SeatLobbyBorder || !DominoGameState) return;
    const bool bLobby=DominoGameState->bSeatSelectionLobby && DominoGameState->GameplayPhase==EDominoGameplayPhase::WaitingForPlayers;
    SeatLobbyBorder->SetVisibility(bLobby?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    if(!bLobby)
    {
        if(auto* Hand=GetWidgetFromName(TEXT("CafeHand"))) Hand->SetVisibility(ESlateVisibility::Visible);
        return;
    }
    for(const auto& Border:SeatPanelBorders) if(Border) Border->SetVisibility(ESlateVisibility::Collapsed);
    if(ScorePanelTextBlock)ScorePanelTextBlock->SetText(DominoText::Text(TEXT("FOUR PLAYER LOBBY")));
    if(PhaseTextBlock)PhaseTextBlock->SetText(DominoText::Text(TEXT("TEAM 0: 0 + 2 · TEAM 1: 1 + 3")));
    for(const TCHAR* Name : {TEXT("CafeHand"),TEXT("CafeActions"),TEXT("CafeLook"),TEXT("CafeTurn"),TEXT("CafeRoomInvite")})
        if(auto* W=GetWidgetFromName(Name)) W->SetVisibility(ESlateVisibility::Collapsed);
    if(SeatLobbyConnectionHint)SeatLobbyConnectionHint->SetText(DominoText::Text(DominoGameState->bCloudflare
        ?TEXT("Friends can join from the online room list. Four players are required.")
        :TEXT("LAN: use the same Wi-Fi. Internet: the host needs a reachable public address and UDP port 7777. Supabase finds rooms; it does not relay game traffic.")));
    const int32 Local=DominoPlayerState?DominoPlayerState->SeatIndex:INDEX_NONE;
    if(LobbyStandButton)LobbyStandButton->SetVisibility(DominoGameState->bCloudflare?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    if(LobbyLeaveButton)
    {
        LobbyLeaveButton->SetVisibility(DominoGameState->bCloudflare?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
        LobbyLeaveButton->SetIsEnabled(DominoGameState->bCloudflare&&DominoGameState->bInputSynchronized);
    }
    int32 Seated=0,Ready=0;
    for(int32 Seat=0;Seat<4;++Seat)
    {
        const bool Occupied=DominoGameState->PublicSeatOccupied.IsValidIndex(Seat)&&DominoGameState->PublicSeatOccupied[Seat];
        const bool IsReady=DominoGameState->LobbySeatReady.IsValidIndex(Seat)&&DominoGameState->LobbySeatReady[Seat];
        Seated+=Occupied; Ready+=IsReady;
        const FString Name=Occupied&&DominoGameState->LobbySeatNames.IsValidIndex(Seat)?DominoGameState->LobbySeatNames[Seat]:DominoText::String(TEXT("Empty seat"));
        LobbySeatLabels[Seat]->SetText(DominoText::Text(DominoText::Format(TEXT("Seat %d\n%s\n%s"),Seat,*Name,Occupied?(IsReady?*DominoText::String(TEXT("Ready")):*DominoText::String(TEXT("Not ready"))):*DominoText::String(TEXT("Tap to join")))));
        LobbySeatButtons[Seat]->SetIsEnabled(DominoGameState->bInputSynchronized&&(!Occupied||Seat==Local));
        DominoPresentationStyle::Button(LobbySeatButtons[Seat],Seat==Local);
    }
    const TCHAR* StartHint=DominoGameState->bCanStartMatch?TEXT("All ready. The host can start."):
        (DominoGameState->bCloudflare?TEXT("Choose an empty seat and press Ready. Four humans are required."):
            (DominoGameState->bCanStartVsComputer?TEXT("The host can fill empty seats with level 4 computers."):
                TEXT("Each player must choose a seat. Ready up for a four-human match.")));
    FString Status=DominoText::Format(TEXT("Connected %d/4 · Seated %d/4 · Ready %d/4\n%s"),DominoGameState->LobbyPlayerCount,Seated,Ready,*DominoText::String(StartHint));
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
        if (SeatLobbyConnectionHint) SeatLobbyConnectionHint->SetText(DominoText::Text(TEXT("Dostun dəvət kodu ilə qoşula bilər.")));
        SeatLobbyStatus->SetText(DominoText::Text(DominoText::Format(TEXT("Oyunçular %d/2"), DominoGameState->LobbyPlayerCount)));
        if (ScorePanelTextBlock) ScorePanelTextBlock->SetText(DominoText::Text(TEXT("Dostla botlara qarşı")));
        for (const int32 BotSeat : {1, 3}) LobbySeatLabels[BotSeat]->SetText(DominoText::Text(TEXT("Bot")));
        if (bHost && DominoGameState->LobbyPlayerCount < 2)
        {
            RoomInvitation = FPlatformTime::Seconds() - FriendsVsBotsWaitStarted >= 60.
                ? DominoText::String(TEXT("Dost gəlmədi"))
                : DominoText::String(TEXT("Dostunu dəvət et və qoşulmasını gözlə."));
        }
        else RoomInvitation = DominoText::String(TEXT("İki dost eyni komandada oynayır."));
    }
    else if (DominoGameState->bCloudflare)
        RoomInvitation = DominoText::String(TEXT("Your room is open. Friends can join from Online > Refresh Rooms."));
    if (LobbyInviteButton)
    {
        LobbyInviteButton->SetIsEnabled(!bFriendsVsBots || bHost);
        Cast<UTextBlock>(LobbyInviteButton->GetContent())->SetText(
            DominoText::Text(bFriendsVsBots ? TEXT("Dostu dəvət et") : TEXT("COPY INVITATION")));
    }
    Cast<UTextBlock>(LobbyStartButton->GetContent())->SetText(
        DominoText::Text(bFriendsVsBots ? TEXT("Başla (botlarla)") : TEXT("START MATCH")));
    SeatLobbyInvite->SetText(FText::FromString(RoomInvitation));
    LobbyReadyButton->SetIsEnabled(!bFriendsVsBots && DominoGameState->bInputSynchronized && Local != INDEX_NONE);
    if (bFriendsVsBots)
    {
        if (LobbyStandButton) LobbyStandButton->SetIsEnabled(false);
        for (const auto& SeatButton : LobbySeatButtons) SeatButton->SetIsEnabled(false);
    }
    Cast<UTextBlock>(LobbyReadyButton->GetContent())->SetText(DominoText::Text(DominoPlayerState&&DominoPlayerState->bLobbyReady?TEXT("NOT READY"):TEXT("READY")));
    LobbyStartButton->SetVisibility(DominoPlayerState&&DominoPlayerState->bLobbyHost?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
    LobbyStartButton->SetIsEnabled(DominoGameState->bCanStartMatch);
    if(LobbyFillBotsButton)
    {
        const bool bLanHost=DominoPlayerState&&DominoPlayerState->bLobbyHost&&!DominoGameState->bCloudflare;
        LobbyFillBotsButton->GetParent()->SetVisibility(bLanHost?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
        LobbyFillBotsButton->SetIsEnabled(bLanHost&&DominoGameState->bInputSynchronized&&DominoGameState->bCanStartVsComputer);
    }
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
