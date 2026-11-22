#include "DominonlineMatchRoutingSubsystem.h"
#include "DominonlineSecureGameInstance.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountServices.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineTournamentTypes.h"
#include "DominoTransportSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interfaces/IHttpRequest.h"
#include "Misc/CommandLine.h"
#include "TimerManager.h"
#include "DominoPlayerState.h"
#include "DominoGameState.h"
#include "HAL/PlatformTime.h"
#include "Containers/Ticker.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Engine/NetDriver.h"
#include "Engine/NetConnection.h"
#include "PacketHandler.h"
#include "EncryptionComponent.h"
void UDominonlineMatchRoutingSubsystem::Initialize(FSubsystemCollectionBase& C)
{Super::Initialize(C);C.InitializeDependency<UDominonlineAccountSubsystem>();C.InitializeDependency<UDominonlineTournamentSubsystem>();Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineMatchRoutingSubsystem::AccountChanged);Tournaments=GetGameInstance()->GetSubsystem<UDominonlineTournamentSubsystem>();if(Tournaments)Tournaments->OnTournamentMatchLaunchRequested.AddUniqueDynamic(this,&UDominonlineMatchRoutingSubsystem::HandleTournamentMatchLaunch);if(GEngine){FailureHandle=GEngine->OnNetworkFailure().AddUObject(this,&UDominonlineMatchRoutingSubsystem::Failure);TravelHandle=GEngine->OnTravelFailure().AddUObject(this,&UDominonlineMatchRoutingSubsystem::TravelFailure);}
if(!IsRunningDedicatedServer())StateTicker=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,[this](float){TrackConnection();return true;}),1.f);
#if WITH_DEV_AUTOMATION_TESTS
 FGuid Slot;if(!IsRunningDedicatedServer()&&FParse::Param(FCommandLine::Get(),TEXT("DominonlineRoutingHarness"))&&FGuid::Parse(FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_SLOT")),Slot)){
  DomSessionProtocol::ProtectTravelLogs();HarnessTicker=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,[this](float){auto* PC=GetGameInstance()->GetFirstLocalPlayerController();if(!PC)return true;
   if(!HarnessTravelled){FString Json=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_DEV_JOIN"));auto O=DominonlineTournamentProtocol::Object(Json);FDomJoinAuthorization Auth;
    if(!O||!O->TryGetStringField(TEXT("session_id"),HarnessSession)||!O->TryGetStringField(TEXT("user_id"),HarnessUser)||!DomSessionProtocol::Join(Json,HarnessSession,HarnessUser,Auth)){HarnessReport(TEXT("invalid_fixture"),INDEX_NONE);return false;}
    HarnessSeat=Auth.Seat;HarnessTravelled=true;Travel(Auth);Json.Empty();FPlatformMisc::SetEnvironmentVar(TEXT("DOMINONLINE_DEV_JOIN"),TEXT(""));return true;}
   auto* PS=PC->GetPlayerState<ADominoPlayerState>();auto* Driver=GetWorld()->GetNetDriver();auto* Conn=Driver?Driver->ServerConnection.Get():nullptr;const bool Encrypted=Conn&&Conn->Handler&&Conn->Handler->GetEncryptionComponent().IsValid()&&Conn->Handler->GetEncryptionComponent()->IsEncryptionEnabled();if(GetWorld()->GetNetMode()==NM_Client&&Encrypted&&PS&&PS->SeatIndex==HarnessSeat&&PS->DominoTeamIndex==HarnessSeat%2){HarnessReport(TEXT("connected"),PS->SeatIndex);return false;}return true;
  }),1.f);
 }
#endif
}
void UDominonlineMatchRoutingSubsystem::Deinitialize(){FTSTicker::GetCoreTicker().RemoveTicker(StateTicker);Reset();
#if WITH_DEV_AUTOMATION_TESTS
 FTSTicker::GetCoreTicker().RemoveTicker(HarnessTicker);
#endif
 if(Tournaments)Tournaments->OnTournamentMatchLaunchRequested.RemoveDynamic(this,&UDominonlineMatchRoutingSubsystem::HandleTournamentMatchLaunch);Tournaments=nullptr;
 if(Account)Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineMatchRoutingSubsystem::AccountChanged);if(GEngine){GEngine->OnNetworkFailure().Remove(FailureHandle);GEngine->OnTravelFailure().Remove(TravelHandle);}Account=nullptr;Super::Deinitialize();}
void UDominonlineMatchRoutingSubsystem::InvalidateRequest(){++Generation;if(Request){Request->OnProcessRequestComplete().Unbind();Request->CancelRequest();Request.Reset();}bBusy=false;}
void UDominonlineMatchRoutingSubsystem::Reset(){InvalidateRequest();Session={};Player={};Owner.Empty();Match.Empty();State.Empty();bRevalidating=false;bAutoJoinAfterFetch=false;}
void UDominonlineMatchRoutingSubsystem::HandleTournamentMatchLaunch(const FDominonlineTournamentGameContext& Context)
{
 if(!Context.IsValid()||Context.TournamentMatchId.IsEmpty()||!Account||!Account->IsReady())return;
 if(Session.MatchId==Context.TournamentMatchId&&CanJoin()){JoinMatch();return;}
 Fetch(Context.TournamentMatchId);
 if(bBusy)bAutoJoinAfterFetch=true;
}
void UDominonlineMatchRoutingSubsystem::ClearLocalRouting(){Reset();OnRoutingChanged.Broadcast();}
void UDominonlineMatchRoutingSubsystem::AccountChanged(EDominonlineAuthState Value){if(Value==EDominonlineAuthState::RefreshingSession){bRevalidating=true;++Generation;if(Request){Request->OnProcessRequestComplete().Unbind();Request->CancelRequest();Request.Reset();}bBusy=false;return;}if(bRevalidating&&(Value==EDominonlineAuthState::Authenticated||Value==EDominonlineAuthState::LoadingProfile))return;if(Value==EDominonlineAuthState::Ready)bRevalidating=false;if(!Account->IsReady()||(!Owner.IsEmpty()&&Owner!=Account->GetProfile().UserId)){Reset();OnRoutingChanged.Broadcast();}}
bool UDominonlineMatchRoutingSubsystem::CanJoin() const{return !bBusy&&Account&&Account->IsReady()&&Owner==Account->GetProfile().UserId&&Session.Joinable()&&Session.Build==DomSessionProtocol::Build&&Session.Protocol==DomSessionProtocol::Version&&(Player.Status==TEXT("assigned")||Player.Status==TEXT("disconnected"))&&State!=TEXT("connecting");}
FString UDominonlineMatchRoutingSubsystem::Label() const{return Player.Status==TEXT("disconnected")&&Session.Joinable()?FString(TEXT("Yenidən qoşul")):DomSessionProtocol::StateLabel(State.IsEmpty()?Session.Status:State);}
FString UDominonlineMatchRoutingSubsystem::Summary() const{FDateTime H;const FString Health=Session.Heartbeat.IsEmpty()?FString(TEXT("Gözlənilir")):(FDateTime::ParseIso8601(*Session.Heartbeat,H)&&FDateTime::UtcNow()-H<FTimespan::FromSeconds(90)?FString(TEXT("Aktiv")):FString(TEXT("Gecikir")));return Session.Id.IsEmpty()?FString():FString::Printf(TEXT("Session: %s\nQoşulan: %d / %d\nHeartbeat: %s · %s"),*Session.Id,Session.Connected,Session.Expected,*Health,*DominonlineTournamentProtocol::Date(Session.Heartbeat));}
void UDominonlineMatchRoutingSubsystem::Fetch(const FString& Id)
{
 if(bBusy||!Account||!Account->IsReady()||State==TEXT("connecting"))return;
 if(Match!=Id||Owner!=Account->GetProfile().UserId){Reset();Match=Id;Owner=Account->GetProfile().UserId;}
 auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_match_id"),Id);bBusy=true;const uint64 Stamp=Generation;TWeakObjectPtr<UDominonlineMatchRoutingSubsystem> Weak(this);
 Request=Account->SendTournamentRequest(EDominonlineAccountRequest::MatchRouting,DominonlineTournamentProtocol::Write(O),[Weak,Stamp](const auto& R){if(!Weak.IsValid()||Weak->Generation!=Stamp)return;Weak->bBusy=false;Weak->Request.Reset();auto O=DominonlineTournamentProtocol::Object(R.Json);const TSharedPtr<FJsonObject>* S=nullptr,*P=nullptr;FDomMatchSession Parsed;FDomSessionPlayer Player;
  if(!R.bConnected||R.Status!=200||!O){Weak->State=TEXT("failed");Weak->Session={};Weak->Player={};}
  else if(O->TryGetObjectField(TEXT("session"),S)&&DomSessionProtocol::Session(*S,Parsed)&&Parsed.MatchId==Weak->Match){Weak->Session=MoveTemp(Parsed);Weak->State=(Weak->Session.Build==DomSessionProtocol::Build&&Weak->Session.Protocol==DomSessionProtocol::Version)?Weak->Session.Status:FString(TEXT("version_mismatch"));Weak->Player={};if(O->TryGetObjectField(TEXT("player"),P)&&DomSessionProtocol::Player(*P,Player)&&Player.UserId==Weak->Owner)Weak->Player=MoveTemp(Player);}
  else{Weak->Session={};Weak->Player={};Weak->State=TEXT("awaiting_allocation");}
  Weak->OnRoutingChanged.Broadcast();
  const bool bShouldAutoJoin=Weak->bAutoJoinAfterFetch;Weak->bAutoJoinAfterFetch=false;
  if(bShouldAutoJoin&&Weak->CanJoin())Weak->JoinMatch();});
}
void UDominonlineMatchRoutingSubsystem::JoinMatch()
{
 if(!CanJoin())return;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("match_session_id"),Session.Id);bBusy=true;const uint64 Stamp=Generation;TWeakObjectPtr<UDominonlineMatchRoutingSubsystem> Weak(this);
 Request=Account->SendTournamentRequest(EDominonlineAccountRequest::MatchJoin,DominonlineTournamentProtocol::Write(O),[Weak,Stamp](const auto& R){if(!Weak.IsValid()||Weak->Generation!=Stamp)return;Weak->bBusy=false;Weak->Request.Reset();FDomJoinAuthorization Auth;
  if(R.bConnected&&R.Status==200&&DomSessionProtocol::Join(R.Json,Weak->Session.Id,Weak->Owner,Auth))Weak->Travel(Auth);else Weak->State=TEXT("failed");
  Auth.Token.Empty();Auth.EncryptionKey.Empty();Weak->OnRoutingChanged.Broadcast();});
}
void UDominonlineMatchRoutingSubsystem::Travel(FDomJoinAuthorization& Auth)
{
 FString WorkerUrl;
 if(UDominoTransportSubsystem::ResolveTournamentWorkerUrl(Auth.Host,Auth.Port,WorkerUrl))
 {
  // Codex O5 Worker transport: never pass UE AES key or connect to :8443 / UDP.
  Auth.EncryptionKey.Empty();
  auto* Transport=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>():nullptr;
  const bool bStarted=Transport&&Account&&Account->IsReady()&&Transport->BeginTournamentSession(
   WorkerUrl,Auth.SessionId,Auth.Token,Auth.EncryptionReference);
  Auth.Token.Empty();Auth.EncryptionReference.Empty();
  State=bStarted?TEXT("connecting"):TEXT("failed");
  return;
 }
 auto* PC=GetGameInstance()->GetFirstLocalPlayerController();auto* Secure=Cast<UDominonlineSecureGameInstance>(GetGameInstance());if(!PC||!Secure||!Secure->PrepareEncryptedTravel(Auth)){State=TEXT("failed");Auth.Token.Empty();Auth.EncryptionKey.Empty();return;}DomSessionProtocol::ProtectTravelLogs();State=TEXT("connecting");FString Url=Auth.TravelUrl();
#if WITH_DEV_AUTOMATION_TESTS
 if(HarnessTravelled&&FParse::Param(FCommandLine::Get(),TEXT("DominonlineUnencryptedHarness")))Url=Url.Replace(*(TEXT("?EncryptionToken=")+Auth.EncryptionReference),TEXT(""));
 if(HarnessTravelled&&FParse::Param(FCommandLine::Get(),TEXT("DominonlineWrongKeyHarness"))){FDomJoinAuthorization Wrong=Auth;Wrong.EncryptionKey=FString::ChrN(64,'0');Secure->PrepareEncryptedTravel(Wrong);Wrong.EncryptionKey.Empty();}
#endif
 PC->ClientTravel(Url,TRAVEL_Absolute);Auth.Token.Empty();Auth.EncryptionKey.Empty();}
void UDominonlineMatchRoutingSubsystem::Failure(UWorld* W,UNetDriver*,ENetworkFailure::Type FailureType,const FString& Error){if(W&&W->GetGameInstance()!=GetGameInstance())return;InvalidateRequest();State=TEXT("failed");OnRoutingChanged.Broadcast();if(!Match.IsEmpty()&&Account&&Account->IsReady())Fetch(Match);
#if WITH_DEV_AUTOMATION_TESTS
 if(HarnessTravelled){FString Reason=ENetworkFailure::ToString(FailureType);for(const TCHAR* Known:{TEXT("MATCH_JOIN_DENIED"),TEXT("MATCH_SERVER_UNAVAILABLE"),TEXT("MATCH_ASYNC_ADMISSION_REQUIRED"),TEXT("incompatible_unique_net_id"),TEXT("OutdatedClient"),TEXT("OutdatedServer"),TEXT("MATCH_VERSION_MISMATCH"),TEXT("Encryption token missing"),TEXT("Encryption failure"),TEXT("Encryption ack failure"),TEXT("Connection encryption state failure"),TEXT("Connection missing during encryption ack")})if(Error.Contains(Known))Reason=Known;UE_LOG(LogTemp,Warning,TEXT("Native fixture network failure: %s"),*Reason);HarnessReport((Reason==TEXT("MATCH_JOIN_DENIED")||Reason.StartsWith(TEXT("Encryption")))?TEXT("denied"):Reason,INDEX_NONE);FTSTicker::GetCoreTicker().RemoveTicker(HarnessTicker);}
#endif
}
void UDominonlineMatchRoutingSubsystem::TravelFailure(UWorld* W,ETravelFailure::Type,const FString&){Failure(W,nullptr,ENetworkFailure::ConnectionLost,FString());}
#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineMatchRoutingSubsystem::HarnessReport(const FString& Result,int32 Seat)
{if(HarnessUser.IsEmpty()||HarnessReported)return;HarnessReported=true;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("result"),Result);O->SetStringField(TEXT("session_id"),HarnessSession);O->SetStringField(TEXT("user_id"),HarnessUser);O->SetNumberField(TEXT("seat"),Seat);auto* Driver=GetWorld()?GetWorld()->GetNetDriver():nullptr;auto* Conn=Driver?Driver->ServerConnection.Get():nullptr;O->SetBoolField(TEXT("encrypted"),Conn&&Conn->Handler&&Conn->Handler->GetEncryptionComponent().IsValid()&&Conn->Handler->GetEncryptionComponent()->IsEncryptionEnabled());const FString Directory=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("DedicatedServerValidation/Live"));IFileManager::Get().MakeDirectory(*Directory,true);FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(O),*FPaths::Combine(Directory,HarnessUser+TEXT(".json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);}
#endif

void UDominonlineMatchRoutingSubsystem::TrackConnection()
{
 if(Session.Id.IsEmpty()||!Account||!Account->IsReady()||!GetWorld()||GetWorld()->GetNetMode()!=NM_Client)return;
 auto* PC=GetGameInstance()->GetFirstLocalPlayerController();auto* PS=PC?PC->GetPlayerState<ADominoPlayerState>():nullptr;
 auto* GS=GetWorld()->GetGameState<ADominoGameState>();
 if(PS&&GS&&PS->SeatIndex==Player.Seat&&PS->DominoTeamIndex==Player.Team){
  Player.Status=TEXT("connected");const FString NewState=Session.Status==TEXT("completed")?FString(TEXT("completed")):GS->bMatchComplete?FString(TEXT("waiting_result")):GS->GameplayPhase==EDominoGameplayPhase::WaitingForPlayers?FString(TEXT("players_connecting")):FString(TEXT("in_progress"));
  if(State!=NewState){State=NewState;OnRoutingChanged.Broadcast();}
  if(Session.Status!=TEXT("completed")&&FPlatformTime::Seconds()>=NextStateFetch&&!bBusy){NextStateFetch=FPlatformTime::Seconds()+5;Fetch(Match);}
 }
}
