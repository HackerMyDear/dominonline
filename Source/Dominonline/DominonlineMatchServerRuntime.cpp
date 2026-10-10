#include "DominonlineMatchServerRuntime.h"
#include "DominonlineTournamentServerBridge.h"
#include "DominoGameMode.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformProcess.h"
#include "TimerManager.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "DominonlineTournamentCompletionTestSupport.h"
#include "Misc/Parse.h"
#endif
void UDominonlineMatchServerRuntime::BeginPlay()
{
 Super::BeginPlay();if(!GetOwner()||GetOwner()->GetNetMode()!=NM_DedicatedServer)return;
 DomSessionProtocol::ProtectTravelLogs();const bool Valid=DomSessionProtocol::Startup(FCommandLine::Get(),Startup);
 bManaged=Startup.Requested||!Valid;if(!bManaged)return;Began=FPlatformTime::Seconds();
#if WITH_SERVER_CODE
 Proof=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_MATCH_SERVER_PROOF"));
 FPlatformMisc::SetEnvironmentVar(TEXT("DOMINONLINE_MATCH_SERVER_PROOF"),TEXT(""));
#endif
 if(!Valid||!DomSessionProtocol::Token(Proof)||GetWorld()->GetOutermost()->GetName()!=TEXT("/Game/Maps/CafeGameplay_V2")){bFailed=true;return;}
 Register();GetWorld()->GetTimerManager().SetTimer(Timer,this,&UDominonlineMatchServerRuntime::Pulse,20.f,true);
}
void UDominonlineMatchServerRuntime::EndPlay(const EEndPlayReason::Type R)
{bReady=false;if(GetWorld())GetWorld()->GetTimerManager().ClearTimer(Timer);for(auto& H:Requests)if(H){H->OnProcessRequestComplete().Unbind();H->CancelRequest();}Requests.Empty();Proof.Empty();Pending.Empty();EncryptionAdmissions.Empty();Controllers.Empty();Super::EndPlay(R);}
void UDominonlineMatchServerRuntime::Send(const FString& Action,const TSharedPtr<FJsonObject>& Payload,FDominonlineHttpCompletion Complete)
{
#if WITH_SERVER_CODE
 if(!GetOwner()||GetOwner()->GetNetMode()!=NM_DedicatedServer||!DomSessionProtocol::Token(Proof)){Complete({false,0,FString()});return;}
 auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("session_id"),Startup.SessionId);O->SetStringField(TEXT("instance_id"),Startup.InstanceId);O->SetStringField(TEXT("server_proof"),Proof);O->SetStringField(TEXT("action"),Action);O->SetObjectField(TEXT("payload"),Payload);
 const auto& Settings=UDominonlineAccountSettings::Get();auto H=FHttpModule::Get().CreateRequest();Requests.Add(H);H->SetURL(Settings.SupabaseUrl+TEXT("/rest/v1/rpc/match_server_command"));H->SetVerb(TEXT("POST"));H->SetHeader(TEXT("apikey"),Settings.PublishableKey);H->SetHeader(TEXT("Content-Type"),TEXT("application/json"));H->SetTimeout(10.f);H->SetContentAsString(DominonlineTournamentProtocol::Write(O));
 TWeakObjectPtr<UDominonlineMatchServerRuntime> Weak(this);H->OnProcessRequestComplete().BindLambda([Weak,Complete=MoveTemp(Complete)](FHttpRequestPtr Request,FHttpResponsePtr Response,bool Connected){if(!Weak.IsValid())return;Weak->Requests.Remove(Request);Complete({Connected,Response?Response->GetResponseCode():0,Response?Response->GetContentAsString():FString()});});if(!H->ProcessRequest())H->OnProcessRequestComplete().ExecuteIfBound(H,nullptr,false);
#else
 Complete({false,0,FString()});
#endif
}
bool UDominonlineMatchServerRuntime::ParseContext(const FString& Json)
{
 auto O=DominonlineTournamentProtocol::Object(Json);const TSharedPtr<FJsonObject>* S=nullptr,*M=nullptr;const TArray<TSharedPtr<FJsonValue>>* P=nullptr;FString Mode;
 #if WITH_DEV_AUTOMATION_TESTS
 if(FParse::Param(FCommandLine::Get(),TEXT("DominonlineDedicatedTest"))&&O){auto Debug=MakeShared<FJsonObject>();const TSharedPtr<FJsonObject>* SafeSession=nullptr;if(O->TryGetObjectField(TEXT("session"),SafeSession))Debug->SetObjectField(TEXT("session"),*SafeSession);Debug->SetStringField(TEXT("expected_session"),Startup.SessionId);Debug->SetStringField(TEXT("expected_match"),Startup.MatchId);Debug->SetStringField(TEXT("expected_tournament"),Startup.TournamentId);const TArray<TSharedPtr<FJsonValue>>* SafePlayers=nullptr;Debug->SetNumberField(TEXT("roster_count"),O->TryGetArrayField(TEXT("players"),SafePlayers)?SafePlayers->Num():-1);FString ModeDebug;O->TryGetStringField(TEXT("team_mode"),ModeDebug);Debug->SetStringField(TEXT("team_mode"),ModeDebug);FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Debug),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("DedicatedServerValidation/Live/ServerContext.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);}
#endif
 if(!O||!O->TryGetObjectField(TEXT("session"),S)||!DomSessionProtocol::Session(*S,Session)||Session.Id!=Startup.SessionId||Session.MatchId!=Startup.MatchId||Session.TournamentId!=Startup.TournamentId||!O->TryGetObjectField(TEXT("match"),M)||!O->TryGetStringField(TEXT("team_mode"),Mode)||!O->TryGetArrayField(TEXT("players"),P)||P->Num()!=Session.Expected){UE_LOG(LogTemp,Warning,TEXT("Dedicated context: session/roster envelope invalid"));return false;}
 TArray<FDomSessionPlayer> Parsed;TSet<int32> Seats;TSet<FString> Users;for(const auto& V:*P){FDomSessionPlayer A;if(!DomSessionProtocol::Player(V->AsObject(),A)||Seats.Contains(A.Seat)||Users.Contains(A.UserId)){UE_LOG(LogTemp,Warning,TEXT("Dedicated context: assignment invalid"));return false;}Seats.Add(A.Seat);Users.Add(A.UserId);Parsed.Add(A);}
 FDominonlineTournamentMatch Match;if(!DominonlineTournamentMatchProtocol::ParseMatch(*M,Match)||Match.Id!=Startup.MatchId||Match.GameSession!=Startup.SessionId||Match.Instance!=Startup.InstanceId){UE_LOG(LogTemp,Warning,TEXT("Dedicated context: immutable match invalid"));return false;}
 FDominonlineTournament T;T.Id=Startup.TournamentId;T.TeamMode=Mode;T.BracketVersion=2;
 auto* Game=Cast<ADominoGameMode>(GetOwner());if(!Game||!Game->GetTournamentServerBridge()->BindAssignedContext(DominonlineTournamentMatchProtocol::Context(T,Match))){UE_LOG(LogTemp,Warning,TEXT("Dedicated context: bridge bind invalid"));return false;}
 Players=MoveTemp(Parsed);return true;
}
void UDominonlineMatchServerRuntime::Register()
{
 auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("startup_nonce"),Startup.Nonce);O->SetStringField(TEXT("host"),Startup.Host);O->SetNumberField(TEXT("port"),Startup.Port);O->SetStringField(TEXT("map"),TEXT("/Game/Maps/CafeGameplay_V2"));O->SetStringField(TEXT("build_version"),DomSessionProtocol::Build);O->SetNumberField(TEXT("protocol_version"),DomSessionProtocol::Version);O->SetStringField(TEXT("encryption"),TEXT("aes-256-gcm"));
 Send(TEXT("register"),O,[this](const FDominonlineHttpResult& R){if(R.bConnected&&R.Status==200){bReady=ParseContext(R.Json);if(!bReady){bFailed=true;UE_LOG(LogTemp,Warning,TEXT("Dedicated context validation failed for session %s"),*Startup.SessionId);}}else if(R.bConnected&&R.Status>=400&&R.Status<500)bFailed=true;});
}
void UDominonlineMatchServerRuntime::Fail(){bReady=false;if(bFailed)return;bFailed=true;Send(TEXT("failure"),MakeShared<FJsonObject>(),[](const auto&){});}
void UDominonlineMatchServerRuntime::Pulse()
{
 if(bFailed)return;if(!bReady){if(FPlatformTime::Seconds()-Began>180)Fail();else Register();return;}
 for(auto It=Pending.CreateIterator();It;++It)if(It.Value().Expiry<=FDateTime::UtcNow())It.RemoveCurrent();
 auto* Game=Cast<ADominoGameMode>(GetOwner());if(!Game)return;
 if(Game->GetTournamentServerBridge()->Receipt().Accepted){
  if(!bSendingHeartbeat&&!bShutdownScheduled){bSendingHeartbeat=true;Send(TEXT("completion_ack"),MakeShared<FJsonObject>(),[this](const auto& R){bSendingHeartbeat=false;auto O=DominonlineTournamentProtocol::Object(R.Json);bool Completed=false;FString Id;
   if(R.bConnected&&R.Status==200&&O&&O->TryGetBoolField(TEXT("session_completed"),Completed)&&Completed&&O->TryGetStringField(TEXT("session_id"),Id)&&Id==Startup.SessionId){bShutdownScheduled=true;GetWorld()->GetTimerManager().SetTimer(Timer,[](){FPlatformMisc::RequestExit(false);},10.f,false);}
  });}return;}
 if(!bStarting&&FPlatformTime::Seconds()-Began>180&&Game->GetGameplayPhase()==EDominoGameplayPhase::WaitingForPlayers){Fail();return;}
 if(bSendingHeartbeat||ConnectionChanges>0)return;auto O=MakeShared<FJsonObject>();O->SetNumberField(TEXT("connected_player_count"),Controllers.Num());
 if(Session.Expected!=4){Fail();return;}
 const bool Start=Session.Status==TEXT("players_connecting")&&Controllers.Num()==Session.Expected;
 O->SetStringField(TEXT("state"),Start?TEXT("in_progress"):Session.Status);bSendingHeartbeat=true;
 Send(TEXT("heartbeat"),O,[this,Start,Game](const auto& R){bSendingHeartbeat=false;if(R.bConnected&&R.Status==200){auto O=DominonlineTournamentProtocol::Object(R.Json);const TSharedPtr<FJsonObject>* S=nullptr;if(!O||!O->TryGetObjectField(TEXT("session"),S)||!DomSessionProtocol::Session(*S,Session)){Fail();return;}if(Start&&!bStarting){bStarting=true;
 // Current native Domino engine requires four gameplay seats. Solo session routing fails closed instead of inventing two bots/rules.
 if(Session.Expected!=4||!Game->TryStartMatchFromLobby(FDominoMatchState::DefaultTarget,FRandomStream(FMath::Rand())).IsSuccess())Fail();
#if WITH_DEV_AUTOMATION_TESTS
 if(!bFailed&&FParse::Param(FCommandLine::Get(),TEXT("DominonlineDedicatedTest"))&&FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_TOURNAMENT_ID"))==Startup.TournamentId){int32 Delay=0;FParse::Value(FCommandLine::Get(),TEXT("DominonlineDedicatedTestDelay="),Delay);if(Delay>0&&Delay<=300){FTimerHandle CompletionTimer;GetWorld()->GetTimerManager().SetTimer(CompletionTimer,[Game](){FDominonlineTournamentCompletionTestAccessor::Complete(*Game,EDominoTeam::TeamA);},static_cast<float>(Delay),false);}else GetWorld()->GetTimerManager().SetTimerForNextTick([Game](){FDominonlineTournamentCompletionTestAccessor::Complete(*Game,EDominoTeam::TeamA);});}
#endif
 }}
 else if(R.bConnected&&R.Status>=400&&R.Status<500){auto Error=DominonlineTournamentProtocol::Object(R.Json);FString Code;if(Error&&Error->TryGetStringField(TEXT("message"),Code)&&(Code==TEXT("match_transition_invalid")||Code==TEXT("match_heartbeat_count_mismatch")))return;Fail();}});
}
void UDominonlineMatchServerRuntime::Validate(const FString& Options,TFunction<void(const FString&)> Complete)
{
 if(!IsReady()){Complete(TEXT("MATCH_SERVER_UNAVAILABLE"));return;}const FString Token=UGameplayStatics::ParseOption(Options,TEXT("JoinToken"));
 if(UGameplayStatics::ParseOption(Options,TEXT("Protocol"))!=FString::FromInt(DomSessionProtocol::Version)||UGameplayStatics::ParseOption(Options,TEXT("Build"))!=DomSessionProtocol::Build){Complete(TEXT("MATCH_VERSION_MISMATCH"));return;}
 const FString Ref=UGameplayStatics::ParseOption(Options,TEXT("EncryptionToken"));
 if(!DomSessionProtocol::Token(Token)||UGameplayStatics::ParseOption(Options,TEXT("MatchSession"))!=Startup.SessionId||!EncryptionAdmissions.Contains(Ref)){Complete(TEXT("MATCH_JOIN_DENIED"));return;}
 auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("join_token"),Token);O->SetStringField(TEXT("encryption_token"),Ref);O->SetStringField(TEXT("build_version"),DomSessionProtocol::Build);O->SetNumberField(TEXT("protocol_version"),DomSessionProtocol::Version);O->SetStringField(TEXT("user_id"),UGameplayStatics::ParseOption(Options,TEXT("UserId")));O->SetStringField(TEXT("seat_index"),UGameplayStatics::ParseOption(Options,TEXT("Seat")));O->SetStringField(TEXT("team_index"),UGameplayStatics::ParseOption(Options,TEXT("Team")));
 Send(TEXT("validate_join"),O,[this,Token,Complete=MoveTemp(Complete)](const auto& R){auto O=DominonlineTournamentProtocol::Object(R.Json);FAdmission A;FString Date,ReturnedSession;double Seat,Team;
  if(!R.bConnected||R.Status!=200||!O||!O->TryGetStringField(TEXT("session_id"),ReturnedSession)||ReturnedSession!=Startup.SessionId||!O->TryGetStringField(TEXT("admission_id"),A.Id)||!O->TryGetStringField(TEXT("user_id"),A.User)||!O->TryGetNumberField(TEXT("seat_index"),Seat)||!O->TryGetNumberField(TEXT("team_index"),Team)||Seat<0||Seat>3||Seat!=FMath::FloorToDouble(Seat)||Team!=static_cast<int32>(Seat)%2||!O->TryGetStringField(TEXT("expires_at"),Date)||!FDateTime::ParseIso8601(*Date,A.Expiry)||A.Expiry<=FDateTime::UtcNow()){Complete(TEXT("MATCH_JOIN_DENIED"));return;}
  A.Seat=static_cast<int32>(Seat);A.Team=static_cast<int32>(Team);if(!Players.ContainsByPredicate([&](const auto& P){return P.UserId==A.User&&P.Seat==A.Seat&&P.Team==A.Team;})){Complete(TEXT("MATCH_JOIN_DENIED"));return;}for(const auto& C:Controllers)if(C.Value.Seat==A.Seat){Complete(TEXT("MATCH_SEAT_OCCUPIED"));return;}
  Pending.Add(Token,A);Complete(FString());});
}
bool UDominonlineMatchServerRuntime::Reserve(const FString& Options,APlayerController* C)
{const FString T=UGameplayStatics::ParseOption(Options,TEXT("JoinToken"));auto* A=Pending.Find(T);if(!IsReady()||!C||!A||A->Expiry<=FDateTime::UtcNow()||UGameplayStatics::ParseOption(Options,TEXT("MatchSession"))!=Startup.SessionId||UGameplayStatics::ParseOption(Options,TEXT("UserId"))!=A->User||UGameplayStatics::ParseOption(Options,TEXT("Seat"))!=FString::FromInt(A->Seat)||UGameplayStatics::ParseOption(Options,TEXT("Team"))!=FString::FromInt(A->Team))return false;for(const auto& V:Controllers)if(V.Value.Seat==A->Seat)return false;Controllers.Add(C,*A);Pending.Remove(T);EncryptionAdmissions.Remove(UGameplayStatics::ParseOption(Options,TEXT("EncryptionToken")));return true;}
FString UDominonlineMatchServerRuntime::User(APlayerController* C) const{auto* A=Controllers.Find(C);return A?A->User:FString();}
int32 UDominonlineMatchServerRuntime::Seat(APlayerController* C) const{auto* A=Controllers.Find(C);return A?A->Seat:INDEX_NONE;}
void UDominonlineMatchServerRuntime::Connected(APlayerController* C)
{auto* A=Controllers.Find(C);if(!A){Fail();return;}auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("admission_id"),A->Id);++ConnectionChanges;Send(TEXT("connected"),O,[this](const auto& R){--ConnectionChanges;auto O=DominonlineTournamentProtocol::Object(R.Json);const TSharedPtr<FJsonObject>* S=nullptr;if(!R.bConnected||R.Status!=200||!O||!O->TryGetObjectField(TEXT("session"),S)||!DomSessionProtocol::Session(*S,Session)){Fail();return;}Pulse();});}
void UDominonlineMatchServerRuntime::Disconnected(APlayerController* C)
{auto* A=Controllers.Find(C);if(!A)return;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("user_id"),A->User);Controllers.Remove(C);++ConnectionChanges;Send(TEXT("disconnected"),O,[this](const auto&){--ConnectionChanges;});}
void UDominonlineMatchServerRuntime::SendResult(const FString& Body,FDominonlineHttpCompletion Complete)
{auto O=DominonlineTournamentProtocol::Object(Body);if(!IsReady()||!O){Complete({false,0,FString()});return;}Send(TEXT("result"),O,MoveTemp(Complete));}

void UDominonlineMatchServerRuntime::ResolveEncryption(const FString& Reference,const FOnEncryptionKeyResponse& Delegate)
{
 if(!IsReady()||!DomSessionProtocol::EncryptionReference(Reference,Startup.SessionId)){
  Delegate.ExecuteIfBound(FEncryptionKeyResponse(EEncryptionResponse::InvalidToken,TEXT("MATCH_ENCRYPTION_DENIED")));return;
 }
 auto Payload=MakeShared<FJsonObject>();Payload->SetStringField(TEXT("encryption_token"),Reference);
 Send(TEXT("encryption_key"),Payload,[this,Reference,Delegate](const FDominonlineHttpResult& R){
  FEncryptionKeyResponse Response(EEncryptionResponse::Failure,TEXT("MATCH_ENCRYPTION_DENIED"));
  auto O=DominonlineTournamentProtocol::Object(R.Json);FString Key,SessionId;
  if(R.bConnected&&R.Status==200&&O&&O->TryGetStringField(TEXT("session_id"),SessionId)&&SessionId==Startup.SessionId&&O->TryGetStringField(TEXT("encryption_key"),Key)&&DomSessionProtocol::Token(Key)){
   Response.Response=EEncryptionResponse::Success;Response.ErrorMsg.Empty();Response.EncryptionData.Key.SetNumUninitialized(32);HexToBytes(Key,Response.EncryptionData.Key.GetData());EncryptionAdmissions.Add(Reference);
  }
#if WITH_DEV_AUTOMATION_TESTS
  else { UE_LOG(LogTemp,Warning,TEXT("Dedicated encryption resolution failed: HTTP %d, connected %d"),R.Status,R.bConnected); }
#endif
  Delegate.ExecuteIfBound(Response);
  if(!Response.EncryptionData.Key.IsEmpty())FMemory::Memzero(Response.EncryptionData.Key.GetData(),Response.EncryptionData.Key.Num());
 });
}
