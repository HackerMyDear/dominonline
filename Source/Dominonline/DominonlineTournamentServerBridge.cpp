#include "DominonlineTournamentServerBridge.h"
#include "DominoGameMode.h"
#include "DominonlineMatchServerRuntime.h"
#include "DominonlineRewardTypes.h"
#include "Dom/JsonObject.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Engine/World.h"
#include "TimerManager.h"
UDominonlineTournamentServerBridge::UDominonlineTournamentServerBridge(){PrimaryComponentTick.bCanEverTick=false;SetIsReplicatedByDefault(false);}
bool UDominonlineTournamentServerBridge::TrustedRuntime() const
{
#if WITH_SERVER_CODE
 if(GetOwner()&&GetOwner()->HasAuthority()&&GetOwner()->GetNetMode()==NM_DedicatedServer)return true;
#endif
#if WITH_DEV_AUTOMATION_TESTS
 return bTrustedFixture&&FixtureSender&&GetOwner()&&GetOwner()->HasAuthority();
#else
 return false;
#endif
}
void UDominonlineTournamentServerBridge::EndPlay(const EEndPlayReason::Type Reason)
{++Generation;if(auto* Mode=Cast<ADominoGameMode>(GetOwner()))Mode->OnAuthoritativeMatchCompleted.RemoveAll(this);if(GetWorld())GetWorld()->GetTimerManager().ClearTimer(RetryTimer);if(Request){Request->OnProcessRequestComplete().Unbind();Request->CancelRequest();Request.Reset();}ServerSecret.Empty();Super::EndPlay(Reason);}
FString UDominonlineTournamentServerBridge::OutboxPath() const
{return FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TournamentServer"),Context.MatchInstanceId+TEXT(".result.json"));}
bool UDominonlineTournamentServerBridge::SaveOutbox() const
{if(!TrustedRuntime()||!Context.IsValid())return false;const FString Path=OutboxPath(),Temp=Path+TEXT(".tmp");IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);return FFileHelper::SaveStringToFile(PendingPayload,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)&&IFileManager::Get().Move(*Path,*Temp,true,true,false,true);}
bool UDominonlineTournamentServerBridge::LoadOutbox()
{if(!TrustedRuntime()||!Context.IsValid())return false;const FString Path=OutboxPath();if(!IFileManager::Get().FileExists(*Path))return true;if(IFileManager::Get().FileSize(*Path)>8192)return false;FString Text;if(!FFileHelper::LoadFileToString(Text,*Path))return false;auto O=DominonlineTournamentProtocol::Object(Text);FString Match,Session,Instance,Reference,Winner,Other,Reason;
 if(!O||!O->TryGetStringField(TEXT("tournament_match_id"),Match)||Match!=Context.TournamentMatchId||!O->TryGetStringField(TEXT("authoritative_game_session_id"),Session)||Session!=Context.AuthoritativeSessionReference||!O->TryGetStringField(TEXT("match_instance_id"),Instance)||Instance!=Context.MatchInstanceId||!O->TryGetStringField(TEXT("server_result_reference"),Reference)||Reference!=Context.ServerResultReference||!O->TryGetStringField(TEXT("result_reason"),Reason)||!TArray<FString>{TEXT("normal"),TEXT("forfeit"),TEXT("disconnect_forfeit")}.Contains(Reason))return false;
 const bool Solo=Context.TeamMode==TEXT("solo_1v1");if(!O->TryGetStringField(Solo?TEXT("winner_participant_id"):TEXT("winner_team_id"),Winner)||(Solo?(Winner!=Context.ParticipantA&&Winner!=Context.ParticipantB):(Winner!=Context.TeamA&&Winner!=Context.TeamB)))return false;
 if(O->HasField(Solo?TEXT("winner_team_id"):TEXT("winner_participant_id"))&&!O->HasTypedField<EJson::Null>(Solo?TEXT("winner_team_id"):TEXT("winner_participant_id")))return false;
 PendingPayload=MoveTemp(Text);return true;
}
bool UDominonlineTournamentServerBridge::Bind(const FDominonlineTournamentGameContext& C)
{auto* Mode=Cast<ADominoGameMode>(GetOwner());if(!TrustedRuntime()||!Mode||!C.IsValid()||(!Context.TournamentMatchId.IsEmpty()&&Context.MatchInstanceId!=C.MatchInstanceId))return false;Context=C;bBlocked=!LoadOutbox();Mode->OnAuthoritativeMatchCompleted.RemoveAll(this);Mode->OnAuthoritativeMatchCompleted.AddUObject(this,&UDominonlineTournamentServerBridge::OnDominoComplete);if(!bBlocked&&!PendingPayload.IsEmpty())RetryPendingResult();return !bBlocked;}
bool UDominonlineTournamentServerBridge::BindAssignedContext(const FDominonlineTournamentGameContext& C){return Bind(C);}
bool UDominonlineTournamentServerBridge::AssignAndBind(const FString& Tour,const FString& Match,const FString& Mode)
{if(!TrustedRuntime()||bSending||!Context.TournamentMatchId.IsEmpty()||!DominonlineRewardProtocol::ValidId(Tour)||!DominonlineRewardProtocol::ValidId(Match)||(Mode!=TEXT("solo_1v1")&&Mode!=TEXT("team_2v2")))return false;
 const FString Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TournamentServer"),Match+TEXT(".assignment.json"));TSharedPtr<FJsonObject> O;
 if(IFileManager::Get().FileExists(*Path)){
  FString Text,StoredTour,StoredMode,StoredMatch,Session,Instance,Reference;const TSharedPtr<FJsonObject>* Body=nullptr;
  if(IFileManager::Get().FileSize(*Path)>4096||!FFileHelper::LoadFileToString(Text,*Path))return false;auto Saved=DominonlineTournamentProtocol::Object(Text);
  if(!Saved||!Saved->TryGetStringField(TEXT("tournament"),StoredTour)||StoredTour!=Tour||!Saved->TryGetStringField(TEXT("team_mode"),StoredMode)||StoredMode!=Mode||!Saved->TryGetObjectField(TEXT("body"),Body))return false;O=*Body;
  if(!O->TryGetStringField(TEXT("tournament_match_id"),StoredMatch)||StoredMatch!=Match||!O->TryGetStringField(TEXT("game_session_id"),Session)||!DominonlineRewardProtocol::ValidId(Session)||!O->TryGetStringField(TEXT("match_instance_id"),Instance)||!DominonlineRewardProtocol::ValidId(Instance)||!O->TryGetStringField(TEXT("server_result_reference"),Reference)||!DominonlineRewardProtocol::ValidId(Reference))return false;
 }else{
  O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_match_id"),Match);O->SetStringField(TEXT("game_session_id"),FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens));O->SetStringField(TEXT("match_instance_id"),FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens));O->SetStringField(TEXT("server_result_reference"),FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens));
  auto Saved=MakeShared<FJsonObject>();Saved->SetStringField(TEXT("tournament"),Tour);Saved->SetStringField(TEXT("team_mode"),Mode);Saved->SetObjectField(TEXT("body"),O.ToSharedRef());IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
  const FString Temp=Path+TEXT(".tmp");if(!FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(Saved),*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)||!IFileManager::Get().Move(*Path,*Temp,true,true,false,true))return false;
 }
 bSending=true;++AssignmentAttempts;
 Send(TEXT("assign_tournament_match"),DominonlineTournamentProtocol::Write(O.ToSharedRef()),[this,Tour,Match,Mode](const FDominonlineHttpResult& R){bSending=false;FDominonlineTournamentMatch M;auto Object=DominonlineTournamentProtocol::Object(R.Json);FString Id;
  if(!R.bConnected||R.Status<200||R.Status>=300){if(R.bConnected&&R.Status>=400&&R.Status<500&&R.Status!=408&&R.Status!=429){bBlocked=true;return;}if(AssignmentAttempts<4&&GetWorld()){const TWeakObjectPtr<UDominonlineTournamentServerBridge> Weak(this);GetWorld()->GetTimerManager().SetTimer(RetryTimer,[Weak,Tour,Match,Mode](){if(Weak.IsValid())Weak->AssignAndBind(Tour,Match,Mode);},static_cast<float>(AssignmentAttempts*2),false);}return;}
  if(!Object||!Object->TryGetStringField(TEXT("tournament_id"),Id)||Id!=Tour||!DominonlineTournamentMatchProtocol::ParseMatch(Object,M)||M.Id!=Match||!TArray<FString>{TEXT("in_progress"),TEXT("completed"),TEXT("forfeit")}.Contains(M.Status)){bBlocked=true;return;}
  bRemoteCompleted=M.Status!=TEXT("in_progress");if(GetWorld())GetWorld()->GetTimerManager().ClearTimer(RetryTimer);FDominonlineTournament T;T.Id=Tour;T.TeamMode=Mode;T.BracketVersion=2;Bind(DominonlineTournamentMatchProtocol::Context(T,M));
 });return true;
}
void UDominonlineTournamentServerBridge::OnDominoComplete(ADominoGameMode* Mode,const FDominoMatchState& State)
{
 if(!Context.IsTournamentMatch)return;
 if(!TrustedRuntime()||bBlocked||bRemoteCompleted||Mode!=GetOwner()||!Mode->HasAuthority()||&State!=&Mode->GetAuthoritativeMatchState()||!State.IsMatchComplete()||!State.GetWinningTeam().IsSet()||!Context.IsValid()||!PendingPayload.IsEmpty()||LastReceipt.Accepted||LastReceipt.Conflict)return;
 const auto Winner=State.GetWinningTeam().GetValue();if(Winner!=EDominoTeam::TeamA&&Winner!=EDominoTeam::TeamB)return;
 auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_match_id"),Context.TournamentMatchId);O->SetStringField(TEXT("authoritative_game_session_id"),Context.AuthoritativeSessionReference);O->SetStringField(TEXT("match_instance_id"),Context.MatchInstanceId);O->SetStringField(TEXT("server_result_reference"),Context.ServerResultReference);
 O->SetStringField(Context.TeamMode==TEXT("solo_1v1")?TEXT("winner_participant_id"):TEXT("winner_team_id"),Context.TeamMode==TEXT("solo_1v1")?(Winner==EDominoTeam::TeamA?Context.ParticipantA:Context.ParticipantB):(Winner==EDominoTeam::TeamA?Context.TeamA:Context.TeamB));O->SetStringField(TEXT("result_reason"),TEXT("normal"));
 auto Metadata=MakeShared<FJsonObject>();Metadata->SetNumberField(TEXT("team_a_match_wins"),State.GetTeamAMatchWins());Metadata->SetNumberField(TEXT("team_b_match_wins"),State.GetTeamBMatchWins());Metadata->SetNumberField(TEXT("target"),State.GetTargetMatchWins());O->SetObjectField(TEXT("result_metadata"),Metadata);
 PendingPayload=DominonlineTournamentProtocol::Write(O);if(!SaveOutbox()){bBlocked=true;return;}RetryPendingResult();
}
void UDominonlineTournamentServerBridge::RetryPendingResult()
{if(!TrustedRuntime()||bBlocked||bSending||PendingPayload.IsEmpty()||!Context.IsValid())return;bSending=true;++Attempts;
#if WITH_DEV_AUTOMATION_TESTS
 ++Forwarded;
#endif
 Send(TEXT("record_tournament_match_result"),PendingPayload,[this](const FDominonlineHttpResult& R){bSending=false;FDominonlineTournamentResultReceipt Parsed;
  if(R.bConnected&&R.Status>=200&&R.Status<300&&DominonlineTournamentMatchProtocol::ParseResult(R.Json,Context,Parsed)){
   auto Sent=DominonlineTournamentProtocol::Object(PendingPayload);FString Winner;if(!Parsed.Conflict&&(!Sent||!Sent->TryGetStringField(Context.TeamMode==TEXT("solo_1v1")?TEXT("winner_participant_id"):TEXT("winner_team_id"),Winner)||Winner!=(Context.TeamMode==TEXT("solo_1v1")?Parsed.WinnerParticipant:Parsed.WinnerTeam))) {bBlocked=true;return;}
   LastReceipt=MoveTemp(Parsed);if(LastReceipt.Conflict){bBlocked=true;return;}
   // A historical receipt's tournament status is never copied into a Player cache; clients fetch fresh details.
   if(IFileManager::Get().Delete(*OutboxPath(),false,true,true)){PendingPayload.Empty();IFileManager::Get().Delete(*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TournamentServer"),Context.TournamentMatchId+TEXT(".assignment.json")),false,true,true);}else bBlocked=true;return;
  }
  if(R.bConnected&&R.Status>=400&&R.Status<500&&R.Status!=408&&R.Status!=429){bBlocked=true;return;}
  if(GetWorld())GetWorld()->GetTimerManager().SetTimer(RetryTimer,this,&UDominonlineTournamentServerBridge::RetryPendingResult,static_cast<float>(FMath::Min(Attempts*2,30)),false);
 });
}
void UDominonlineTournamentServerBridge::Send(const FString& Endpoint,const FString& Body,FDominonlineHttpCompletion Completion)
{
 if(!TrustedRuntime()){Completion({false,0,FString()});return;}
 if(auto* Mode=Cast<ADominoGameMode>(GetOwner()))if(auto* Runtime=Mode->GetMatchServerRuntime())if(Runtime->IsManaged()){
  if(Endpoint==TEXT("record_tournament_match_result"))Runtime->SendResult(Body,MoveTemp(Completion));else Completion({false,0,FString()});return;
 }
#if WITH_DEV_AUTOMATION_TESTS
 if(bTrustedFixture&&FixtureSender){FixtureSender(Endpoint,Body,MoveTemp(Completion));return;}
#endif
#if WITH_SERVER_CODE
 // Loaded only in a dedicated server process, never from source/config or a Player session.
 if(ServerSecret.IsEmpty())ServerSecret=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_SERVER_SUPABASE_SECRET"));
 if(!ServerSecret.StartsWith(TEXT("sb_secret_"))){Completion({false,0,FString()});return;}
 const uint64 Stamp=Generation;const TWeakObjectPtr<UDominonlineTournamentServerBridge> Weak(this);auto Http=FHttpModule::Get().CreateRequest();Request=Http;Http->SetURL(TEXT("https://cgrwidizrbruqaturueb.supabase.co/rest/v1/rpc/")+Endpoint);Http->SetVerb(TEXT("POST"));Http->SetHeader(TEXT("apikey"),ServerSecret);Http->SetHeader(TEXT("Content-Type"),TEXT("application/json"));Http->SetTimeout(30);Http->SetContentAsString(Body);
 Http->OnProcessRequestComplete().BindLambda([Weak,Stamp,Completion=MoveTemp(Completion)](FHttpRequestPtr,FHttpResponsePtr Response,bool Connected){if(!Weak.IsValid()||Weak->Generation!=Stamp)return;Weak->Request.Reset();Completion({Connected,Response?Response->GetResponseCode():0,Response?Response->GetContentAsString():FString()});});if(!Http->ProcessRequest()){Http->OnProcessRequestComplete().ExecuteIfBound(Http,nullptr,false);}
#else
 Completion({false,0,FString()});
#endif
}
#if WITH_DEV_AUTOMATION_TESTS
bool UDominonlineTournamentServerBridge::InstallTrustedFixture(const FDominonlineTournamentGameContext& C,FTestSender Sender){if(!GetOwner()||!GetOwner()->HasAuthority()||!C.IsValid())return false;bTrustedFixture=true;FixtureSender=MoveTemp(Sender);return Bind(C);}
bool UDominonlineTournamentServerBridge::InstallFixtureTransport(FTestSender Sender){if(!GetOwner()||!GetOwner()->HasAuthority()||!Sender)return false;bTrustedFixture=true;FixtureSender=MoveTemp(Sender);return true;}
#endif
