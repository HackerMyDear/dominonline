#include "DominonlineSecureGameInstance.h"
#include "DominoReconnect.h"
#include "DominoGameMode.h"
#include "DominoPlayerController.h"
#include "DominoGameState.h"
#include "DominoPlayerState.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoReconnectStatusWidget.h"
#include "DominoBranding.h"
#include "DominonlineAccountSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

FString UDominonlineSecureGameInstance::GetUdpPublicKey()
{
    if(UdpPrivateKey.IsEmpty())DominoReconnect::NewKey(UdpPrivateKey,UdpPublicKey);
    return UdpPublicKey;
}
FString UDominonlineSecureGameInstance::SignUdpChallenge(const FString& Challenge)const
{
    // Sign only the precise session/room/match/epoch that this process retained.
    TArray<FString> Fields;Challenge.ParseIntoArrayLines(Fields,false);
    if(Fields.Num()!=8||Fields[0]!=TEXT("DOMINONLINE-UDP-RECONNECT/1")||Fields[1]!=UdpSession||Fields[2]!=UdpRoom||Fields[3]!=UdpMatch||
        Fields[5]!=FString::Printf(TEXT("%lld"),UdpEpoch)||!DominoReconnect::Hex(Fields[6],32)||!DominoReconnect::Hex(Fields[7],64))return FString();
    return DominoReconnect::Sign(UdpPrivateKey,Challenge);
}
void UDominonlineSecureGameInstance::AcceptUdpEnrollment(const FString& Session,const FString& Room,const FString& Match,int64 Epoch,const FString& Connection)
{
    if(!DominoReconnect::Hex(Session,32)||!DominoReconnect::Hex(Room,32)||!DominoReconnect::Hex(Match,32)||Epoch<1)return;
    if(HasUdpBinding()&&(UdpSession!=Session||UdpRoom!=Room||UdpMatch!=Match||Epoch<UdpEpoch))return;
    UdpSession=Session;UdpRoom=Room;UdpMatch=Match;UdpEpoch=Epoch;UdpConnection=Connection;
    if(const auto* Account=GetSubsystem<UDominonlineAccountSubsystem>();Account&&Account->IsReady())UdpAccountOwner=Account->GetProfile().UserId;
    UdpStatus=bUdpRecovering?TEXT("Bağlantı bərpa olunur. Matçın vəziyyəti yoxlanılır..."):FString();
}
void UDominonlineSecureGameInstance::ForgetUdpReconnect()
{
    if(!UdpPrivateKey.IsEmpty())FMemory::Memzero(UdpPrivateKey.GetData(),UdpPrivateKey.Num());
    UdpPrivateKey.Empty();UdpPublicKey.Empty();UdpSession.Empty();UdpRoom.Empty();UdpMatch.Empty();UdpConnection.Empty();UdpEndpoint.Empty();UdpAccountOwner.Empty();
    UdpEpoch=0;UdpRevision=0;UdpRecoveryEpoch=0;bUdpRecovering=false;bUdpAttemptInFlight=false;UdpStatus.Empty();
}
double UDominonlineSecureGameInstance::GetUdpRecoveryRemaining()const
{return bUdpRecovering?FMath::Max(0.,UdpRecoveryDeadline-FPlatformTime::Seconds()):0.;}
bool UDominonlineSecureGameInstance::BeginUdpRecovery(UWorld* World,ENetworkFailure::Type Type,const FString& Error)
{
    if(!World)World=GetWorld(); // Engine pending-connection failures use a null world.
    if(!World||World->GetGameInstance()!=this||bHostingPlayerRoom||!HasUdpBinding()||UdpEndpoint.IsEmpty())return false;
    if(Error.Contains(TEXT("RECONNECT_"))&&!Error.Contains(TEXT("RECONNECT_BUSY")))
    {FailUdpRecovery(TEXT("RECONNECT_UNAVAILABLE"));return false;}
    if(Type!=ENetworkFailure::ConnectionLost&&Type!=ENetworkFailure::ConnectionTimeout&&Type!=ENetworkFailure::PendingConnectionFailure&&Type!=ENetworkFailure::FailureReceived)return false;
    const double Now=FPlatformTime::Seconds();
    UdpError=FString::Printf(TEXT("network_failure_%d"),int32(Type));
    if(!bUdpRecovering){UdpRecoveryDeadline=Now+DominoReconnect::ReservationSeconds;UdpAttempts=0;UdpRevision=0;UdpRecoveryEpoch=UdpEpoch;}
    bUdpRecovering=true;bUdpAttemptInFlight=false;UdpNextAttempt=Now+(UdpAttempts>0?6.:2.);
    UdpStatus=TEXT("Bağlantı kəsildi. Matça yenidən qoşulmağa cəhd edilir...");
    UE_LOG(LogTemp,Display,TEXT("DOMINO_UDP event=connection_lost utc=%s pid=%u connection=%s epoch=%lld code=%s"),
        *FDateTime::UtcNow().ToIso8601(),FPlatformProcess::GetCurrentProcessId(),*UdpConnection,UdpEpoch,*UdpError);
    return true;
}
void UDominonlineSecureGameInstance::FailUdpRecovery(const FString& Code)
{
    UdpError=Code;ClearPlayerHostedRoom();
    UdpStatus=Code==TEXT("SESSION_EXPIRED")?TEXT("Sessiyanın müddəti bitdi. Əsas menyuya qayıdılır."):
        TEXT("Matç artıq əlçatan deyil və ya host ayrılıb. Əsas menyuya qayıdılır.");
    UdpNextAttempt=FPlatformTime::Seconds()+12.;
    if(auto* Brand=GetSubsystem<UDominoBrandTransitionSubsystem>())Brand->Cancel();
    if(auto* W=GetWorld();W&&W->GetNetMode()!=NM_ListenServer&&W->GetNetMode()!=NM_DedicatedServer)
    {
        if(GEngine)GEngine->CancelPending(W);
        UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/CafeGameplay_V2"));
    }
}
void UDominonlineSecureGameInstance::UdpSnapshotApplied(int64 Revision)
{
    if(Revision<UdpRevision||!CanConfirmUdpSnapshot())return;UdpRevision=Revision;
    if(bUdpRecovering){bUdpRecovering=false;bUdpAttemptInFlight=false;UdpStatus=TEXT("Bağlantı bərpa olundu.");UdpNextAttempt=FPlatformTime::Seconds()+8.;}
}
bool UDominonlineSecureGameInstance::TickUdpRecovery(float)
{
    if(!UdpAccountOwner.IsEmpty())
    {
        const auto* A=GetSubsystem<UDominonlineAccountSubsystem>();
        if(!A||!A->HasSession()||(A->IsReady()&&A->GetProfile().UserId!=UdpAccountOwner)){FailUdpRecovery(TEXT("SESSION_EXPIRED"));return true;}
    }
    if(!bUdpRecovering){if(!UdpStatus.IsEmpty()&&FPlatformTime::Seconds()>=UdpNextAttempt)UdpStatus.Empty();return true;}
    const double Now=FPlatformTime::Seconds();auto* W=GetWorld();
    if(Now>=UdpRecoveryDeadline||(!bUdpAttemptInFlight&&UdpAttempts>=6)){FailUdpRecovery(TEXT("RECONNECT_TIMEOUT"));return true;}
    if(bUdpAttemptInFlight)
    {
        if(Now>=UdpAttemptDeadline)
        {
            auto* Context=W&&GEngine?GEngine->GetWorldContextFromWorld(W):nullptr;
            auto* Pending=Context?Context->PendingNetGame.Get():nullptr;
            if(Pending&&Pending->NetDriver)GEngine->BroadcastNetworkFailure(nullptr,Pending->NetDriver,ENetworkFailure::ConnectionTimeout,TEXT("UDP reconnect attempt timed out"));
            else if(W&&W->GetNetDriver()&&GEngine)GEngine->BroadcastNetworkFailure(W,W->GetNetDriver(),ENetworkFailure::ConnectionTimeout,TEXT("UDP reconnect attempt timed out"));
            else {bUdpAttemptInFlight=false;UdpNextAttempt=Now+2.;}
        }
        return true;
    }
    if(Now<UdpNextAttempt||!W||W->GetNetMode()!=NM_Standalone)return true;
    auto* PC=W->GetFirstPlayerController();if(!PC)return true;
    ++UdpAttempts;bUdpAttemptInFlight=true;UdpAttemptDeadline=Now+15.;
    UdpStatus=FString::Printf(TEXT("Matça yenidən qoşulur... (%d/6)"),UdpAttempts);
    // Public identifiers only. Proof and private key never appear in a travel URL.
    const FString Url=FString::Printf(TEXT("%s?EncryptionToken=%s?DominoReconnectProtocol=1?DominoResume=%s?DominoRoom=%s?DominoMatch=%s"),
        *UdpEndpoint,*Reference,*UdpSession,*UdpRoom,*UdpMatch);
    PC->ClientTravel(Url,TRAVEL_Absolute);return true;
}

void ADominoPlayerController::ServerEnrollUdpReconnect_Implementation(const FString& PublicKey)
{if(auto* M=GetWorld()->GetAuthGameMode<ADominoGameMode>())M->EnrollUdpController(this,PublicKey);}
void ADominoPlayerController::ClientUdpEnrolled_Implementation(const FString& Session,const FString& Room,const FString& Match,int64 Epoch,const FString& Connection)
{
    if(const auto* GI=Cast<UDominonlineSecureGameInstance>(GetGameInstance());GI&&GI->HasUdpBinding()&&GI->GetUdpEpoch()==Epoch&&UdpOwnershipEpoch==Epoch&&UdpConnectionId==Connection)return;
    UdpConnectionId=Connection;
    if(auto* GI=Cast<UDominonlineSecureGameInstance>(GetGameInstance()))GI->AcceptUdpEnrollment(Session,Room,Match,Epoch,Connection);
    UdpOwnershipEpoch=Epoch;bUdpActionPending=false;UdpActionSequence=0;bUdpSnapshotReady=false;
}
void ADominoPlayerController::ClientUdpChallenge_Implementation(const FString& Challenge)
{
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if(FParse::Param(FCommandLine::Get(),TEXT("DominoNetworkFixture"))&&FParse::Param(FCommandLine::Get(),TEXT("DominoMaster7BadProof")))
    {ServerCompleteUdpReconnect(FString::ChrN(128,'0'));return;}
#endif
    if(auto* GI=Cast<UDominonlineSecureGameInstance>(GetGameInstance()))ServerCompleteUdpReconnect(GI->SignUdpChallenge(Challenge));
}
void ADominoPlayerController::ServerCompleteUdpReconnect_Implementation(const FString& Signature)
{if(auto* M=GetWorld()->GetAuthGameMode<ADominoGameMode>())M->CompleteUdpReconnect(this,Signature);}
void ADominoPlayerController::ClientUdpReconnectDenied_Implementation(const FString& Code)
{if(auto* GI=Cast<UDominonlineSecureGameInstance>(GetGameInstance()))GI->FailUdpRecovery(Code);}
void ADominoPlayerController::TickUdpReconnect()
{
    auto* GI=Cast<UDominonlineSecureGameInstance>(GetGameInstance());const auto* S=GetWorld()->GetGameState<ADominoGameState>();
    const auto* P=GetPlayerState<ADominoPlayerState>();if(!GI)return;
    if(S&&P&&S->bSeatSelectionLobby&&GetNetMode()!=NM_Standalone&&S->GameplayPhase!=EDominoGameplayPhase::WaitingForPlayers&&P->HasValidSeat())
    {
        if(!GI->HasUdpBinding()&&!bUdpEnrollmentSent){const FString Key=GI->GetUdpPublicKey();if(!Key.IsEmpty()){bUdpEnrollmentSent=true;ServerEnrollUdpReconnect(Key);}}
        bUdpSnapshotReady=GI->HasUdpBinding()&&GI->CanConfirmUdpSnapshot()&&P->OwnerRevision.Schema==1&&P->OwnerRevision.Epoch==GI->GetUdpEpoch()&&
            P->OwnerRevision.Revision==S->AuthoritativeRevision&&S->AuthoritativeRevision>=LastAppliedUdpRevision&&
            S->ReconnectRoomId==GI->GetUdpRoomId()&&S->AuthoritativeMatchId==GI->GetUdpMatchId()&&
            P->OwnerRevision.Digest==DominoReconnect::Digest(*S,P->SeatIndex,P->PrivateHand);
        if(bUdpSnapshotReady){LastAppliedUdpRevision=S->AuthoritativeRevision;GI->UdpSnapshotApplied(LastAppliedUdpRevision);}
    }
    else bUdpSnapshotReady=false;
    if(LastUdpStatus!=GI->GetUdpStatus())
    {
        LastUdpStatus=GI->GetUdpStatus();
        if(!UdpStatusWidget&&!LastUdpStatus.IsEmpty())
        {
            UdpStatusWidget=CreateWidget<UDominoReconnectStatusWidget>(this,UDominoReconnectStatusWidget::StaticClass());
            if(UdpStatusWidget){UdpStatusWidget->AddToViewport(130);UdpStatusWidget->SetAnchorsInViewport(FAnchors(.5f,1.f));UdpStatusWidget->SetAlignmentInViewport(FVector2D(.5f,1.f));UdpStatusWidget->SetPositionInViewport(FVector2D(0,-24));}
        }
        if(UdpStatusWidget)UdpStatusWidget->SetStatus(LastUdpStatus);
        if(PrototypeHUDWidget&&!LastUdpStatus.IsEmpty())PrototypeHUDWidget->SetFeedbackText(LastUdpStatus,!GI->IsUdpRecovering());
    }
}
bool ADominoPlayerController::SubmitOwnedAction(int32 Kind,int32 Index,int32 Side)
{
    const auto* GI=Cast<UDominonlineSecureGameInstance>(GetGameInstance());
    if(!GI||!GI->IsPlayerHostedRoom()||GetNetMode()==NM_Standalone)return false;
    if(!bUdpSnapshotReady||bUdpActionPending||GI->IsUdpRecovering()){ClientReceiveDominoActionFeedback(TEXT("Matçın vəziyyəti yenilənir. Bir az gözləyin."),false);return true;}
    bUdpActionPending=true;ServerSubmitOwnedAction(GI->GetUdpEpoch(),++UdpActionSequence,LastAppliedUdpRevision,Kind,Index,Side);return true;
}
void ADominoPlayerController::ServerSubmitOwnedAction_Implementation(int64 Epoch,int64 Sequence,int64 Revision,int32 Kind,int32 Index,int32 Side)
{
    auto* M=GetWorld()->GetAuthGameMode<ADominoGameMode>();const auto* S=GetWorld()->GetGameState<ADominoGameState>();
    if(!M||!S||!M->UsesUdpReconnect()||bUdpReconnectCandidate||!M->ReconnectRegistry.AcceptAction(UdpSessionId,UdpConnectionId,Epoch,Sequence,Revision,S->AuthoritativeRevision))
    {ClientReceiveDominoActionFeedback(TEXT("Köhnə və ya təkrarlanan əmr rədd edildi."),false);return;}
    if(Kind==0)SendGameFlowFeedback(M->TryPlayTileForController(this,Index,Side),TEXT("Move accepted"));
    else if(Kind==1)SendGameFlowFeedback(M->TryPassForController(this),TEXT("Pass accepted"),true);
    else if(Kind==2)SendGameFlowFeedback(M->TryContinueHandForController(this,Index),TEXT("Hand review confirmed"));
    else if(Kind==3)SendGameFlowFeedback(M->SubmitExtensionVoteForController(this,static_cast<EDominoExtensionVote>(Index)),TEXT("Vote accepted"));
    else ClientReceiveDominoActionFeedback(TEXT("Əmr tanınmadı."),false);
}
