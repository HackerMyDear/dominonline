#include "DominoGameMode.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominonlineSecureGameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformTime.h"
#include "Engine/World.h"

bool ADominoGameMode::UsesUdpReconnect() const
{
    const auto* GI=Cast<UDominonlineSecureGameInstance>(GetGameInstance());
    return GI&&GI->IsHostingPlayerRoom()&&GetNetMode()==NM_ListenServer;
}
FString ADominoGameMode::UdpAdmissionError(const FString& Options) const
{
    if(!UsesUdpReconnect())return FString();
    if(UGameplayStatics::ParseOption(Options,TEXT("DominoReconnectProtocol"))!=TEXT("1"))return TEXT("RECONNECT_PROTOCOL_REQUIRED");
    const auto* S=ResolvePublicGameState();
    const FString Id=UGameplayStatics::ParseOption(Options,TEXT("DominoResume"));
    if(!Id.IsEmpty())
    {
        if(const auto* Session=ReconnectRegistry.Find(Id);Session&&S&&Session->Room==S->ReconnectRoomId&&Session->Match==S->AuthoritativeMatchId&&!Session->ActiveConnection.IsEmpty())return TEXT("RECONNECT_BUSY");
        if(!S||!ReconnectRegistry.CanResume(Id,UGameplayStatics::ParseOption(Options,TEXT("DominoRoom")),
            UGameplayStatics::ParseOption(Options,TEXT("DominoMatch")),FPlatformTime::Seconds()))return TEXT("RECONNECT_UNAVAILABLE");
        // A candidate has no gameplay seat and never receives an owner's hand.
        int32 Candidates=0;for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)
            if(const auto* PC=Cast<ADominoPlayerController>(It->Get());PC&&PC->bUdpReconnectCandidate)++Candidates;
        return Candidates>=2?TEXT("RECONNECT_BUSY"):FString();
    }
    if(GameplayPhase!=EDominoGameplayPhase::WaitingForPlayers)return TEXT("FRIEND_ROOM_STARTED");
    return GetLobbyPlayerCount()>=4?TEXT("FRIEND_ROOM_FULL"):FString();
}
void ADominoGameMode::EnrollUdpController(ADominoPlayerController* PC,const FString& PublicKey)
{
    if(!UsesUdpReconnect()||!PC||PC->bUdpReconnectCandidate||GameplayPhase==EDominoGameplayPhase::WaitingForPlayers)return;
    const auto* S=ResolvePublicGameState();auto* P=ResolveDominoPlayerState(PC);if(!S||!P)return;
    if(PC->UdpConnectionId.IsEmpty())PC->UdpConnectionId=FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
    const FString Id=ReconnectRegistry.Enroll(ResolveSeatForController(PC),PC->UdpConnectionId,PublicKey,S->ReconnectRoomId,S->AuthoritativeMatchId,P->GetPlayerName());
    if(Id.IsEmpty())return;
    PC->UdpSessionId=Id;PC->UdpOwnershipEpoch=ReconnectRegistry.Find(Id)->Epoch;
    RefreshPublicGameState();PC->ClientUdpEnrolled(Id,S->ReconnectRoomId,S->AuthoritativeMatchId,PC->UdpOwnershipEpoch,PC->UdpConnectionId);
}
void ADominoGameMode::CompleteUdpReconnect(ADominoPlayerController* PC,const FString& Signature)
{
    if(!UsesUdpReconnect()||!PC||!PC->bUdpReconnectCandidate)return;
    const auto* Before=ReconnectRegistry.Find(PC->UdpSessionId);
    if(!Before||IsSeatOwnedByConnectedController(Before->Seat)||!ReconnectRegistry.Complete(PC->UdpSessionId,PC->UdpConnectionId,Signature,FPlatformTime::Seconds()))
    {PC->ClientUdpReconnectDenied(TEXT("RECONNECT_PROOF_INVALID"));return;}
    const auto* Session=ReconnectRegistry.Find(PC->UdpSessionId);
    PC->UdpOwnershipEpoch=Session->Epoch;
    if(!TryRestoreDisconnectedSeat(PC,Session->Seat))
    {ReconnectRegistry.Disconnect(PC->UdpConnectionId,FPlatformTime::Seconds());PC->ClientUdpReconnectDenied(TEXT("RECONNECT_UNAVAILABLE"));return;}
    ConnectedLobbyControllers.Add(PC);
    if(auto* P=ResolveDominoPlayerState(PC))P->SetPlayerName(Session->Name);
    PC->bUdpReconnectCandidate=false;RefreshPublicGameState();
    PC->ClientUdpEnrolled(Session->Id,Session->Room,Session->Match,Session->Epoch,PC->UdpConnectionId);
    UE_LOG(LogTemp,Display,TEXT("DOMINO_UDP event=ownership_restored utc=%s pid=%u connection=%s seat=%d epoch=%lld revision=%lld"),
        *FDateTime::UtcNow().ToIso8601(),FPlatformProcess::GetCurrentProcessId(),*PC->UdpConnectionId,Session->Seat,Session->Epoch,ResolvePublicGameState()->AuthoritativeRevision);
}
