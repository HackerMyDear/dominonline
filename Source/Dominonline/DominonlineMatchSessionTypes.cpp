#include "DominonlineMatchSessionTypes.h"
#include "DominonlineRewardTypes.h"
#include "Dom/JsonObject.h"
#include "Misc/Parse.h"
#include "Engine/Engine.h"
#include "Misc/OutputDeviceNull.h"
namespace DomSessionProtocol
{
 bool EncryptionReference(const FString& Value,const FString& SessionId)
 {FGuid Id;return Value.Len()==73&&Value.Left(36)==SessionId&&Value[36]=='.'&&FGuid::ParseExact(Value.Right(36),EGuidFormats::DigitsWithHyphens,Id)&&Id.IsValid();}
 bool Token(const FString& S){if(S.Len()!=64)return false;for(TCHAR C:S)if(!((C>='0'&&C<='9')||(C>='a'&&C<='f')))return false;return true;}
 bool Host(const FString& S){if(S.IsEmpty()||S.Len()>253)return false;for(TCHAR C:S)if(!((C>='a'&&C<='z')||(C>='A'&&C<='Z')||(C>='0'&&C<='9')||C=='.'||C=='-'))return false;return true;}
 static bool Id(const TSharedPtr<FJsonObject>& O,const TCHAR* K,FString& V){return O&&O->TryGetStringField(K,V)&&DominonlineRewardProtocol::ValidId(V);}
 static bool Number(const TSharedPtr<FJsonObject>& O,const TCHAR* K,int32& V,int32 Min,int32 Max){double N;if(!O||!O->TryGetNumberField(K,N)||!FMath::IsFinite(N)||N!=FMath::FloorToDouble(N)||N<Min||N>Max)return false;V=static_cast<int32>(N);return true;}
 bool Startup(const TCHAR* Cmd,FDomServerStartup& Out)
 {
  FDomServerStartup S;S.Requested=FParse::Value(Cmd,TEXT("MatchSessionId="),S.SessionId);
  if(!S.Requested){Out=S;return !FParse::Param(Cmd,TEXT("TournamentMatchId"))&&!FString(Cmd).Contains(TEXT("TournamentMatchId="));}
  if(!FParse::Value(Cmd,TEXT("TournamentId="),S.TournamentId)||!FParse::Value(Cmd,TEXT("TournamentMatchId="),S.MatchId)||!FParse::Value(Cmd,TEXT("ServerInstanceId="),S.InstanceId)||!FParse::Value(Cmd,TEXT("StartupNonce="),S.Nonce)||!FParse::Value(Cmd,TEXT("ServerHost="),S.Host)||!FParse::Value(Cmd,TEXT("port="),S.Port))return false;
  for(const auto& V:{S.TournamentId,S.MatchId,S.SessionId,S.InstanceId,S.Nonce})if(!DominonlineRewardProtocol::ValidId(V))return false;
  if(!Host(S.Host)||S.Port<1024||S.Port>65535)return false;Out=MoveTemp(S);return true;
 }
 bool Session(const TSharedPtr<FJsonObject>& O,FDomMatchSession& Out)
 {
  FDomMatchSession S;if(!Id(O,TEXT("id"),S.Id)||!Id(O,TEXT("tournament_match_id"),S.MatchId)||!Id(O,TEXT("tournament_id"),S.TournamentId)||!O->TryGetStringField(TEXT("status"),S.Status)||!TArray<FString>{TEXT("requested"),TEXT("allocating"),TEXT("allocated"),TEXT("server_starting"),TEXT("ready"),TEXT("players_connecting"),TEXT("in_progress"),TEXT("completed"),TEXT("failed"),TEXT("expired"),TEXT("cancelled")}.Contains(S.Status)||!Number(O,TEXT("expected_player_count"),S.Expected,2,4)||(S.Expected!=2&&S.Expected!=4)||!Number(O,TEXT("connected_player_count"),S.Connected,0,S.Expected)||!O->TryGetStringField(TEXT("build_version"),S.Build)||!Number(O,TEXT("protocol_version"),S.Protocol,1,32767))return false;
  O->TryGetStringField(TEXT("host"),S.Host);O->TryGetStringField(TEXT("last_heartbeat_at"),S.Heartbeat);
  if(S.Joinable()&&(!Host(S.Host)||!Number(O,TEXT("port"),S.Port,1024,65535)))return false;Out=MoveTemp(S);return true;
 }
 bool Player(const TSharedPtr<FJsonObject>& O,FDomSessionPlayer& Out)
 {FDomSessionPlayer P;if(!Id(O,TEXT("user_id"),P.UserId)||!Number(O,TEXT("seat_index"),P.Seat,0,3)||!Number(O,TEXT("team_index"),P.Team,0,1)||P.Team!=P.Seat%2||!O->TryGetStringField(TEXT("assignment_status"),P.Status)||!TArray<FString>{TEXT("assigned"),TEXT("admitting"),TEXT("connected"),TEXT("disconnected"),TEXT("completed"),TEXT("revoked")}.Contains(P.Status))return false;O->TryGetStringField(TEXT("participant_id"),P.ParticipantId);O->TryGetStringField(TEXT("tournament_team_id"),P.TeamId);Out=MoveTemp(P);return true;}
 bool Join(const FString& Json,const FString& SessionId,const FString& UserId,FDomJoinAuthorization& Out)
 {
  auto O=DominonlineTournamentProtocol::Object(Json);FDomJoinAuthorization J;FString Date;
  if(!Id(O,TEXT("session_id"),J.SessionId)||J.SessionId!=SessionId||!Id(O,TEXT("user_id"),J.UserId)||J.UserId!=UserId||!O->TryGetStringField(TEXT("host"),J.Host)||!Host(J.Host)||!O->TryGetStringField(TEXT("join_token"),J.Token)||!Token(J.Token)||!Number(O,TEXT("port"),J.Port,1024,65535)||!Number(O,TEXT("seat_index"),J.Seat,0,3)||!Number(O,TEXT("team_index"),J.Team,0,1)||J.Team!=J.Seat%2||!Number(O,TEXT("protocol_version"),J.Protocol,Version,Version)||!O->TryGetStringField(TEXT("build_version"),J.Build)||J.Build!=Build||!O->TryGetStringField(TEXT("encryption_token"),J.EncryptionReference)||!EncryptionReference(J.EncryptionReference,SessionId)||!O->TryGetStringField(TEXT("encryption_key"),J.EncryptionKey)||!Token(J.EncryptionKey)||!O->TryGetStringField(TEXT("expires_at"),Date)||!FDateTime::ParseIso8601(*Date,J.Expiry)||J.Expiry<=FDateTime::UtcNow()||J.Expiry>FDateTime::UtcNow()+FTimespan::FromSeconds(120))return false;Out=MoveTemp(J);return true;
 }
 void ProtectTravelLogs(){for(const TCHAR* C:{TEXT("LogNet"),TEXT("LogEngine"),TEXT("LogLoad"),TEXT("LogWorld"),TEXT("LogGlobalStatus"),TEXT("LogGameMode"),TEXT("LogHandshake"),TEXT("LogNetVersion"),TEXT("LogHttp"),TEXT("LogWebSockets")}){FOutputDeviceNull Sink;if(GEngine)GEngine->Exec(nullptr,*FString::Printf(TEXT("log %s off"),C),Sink);}}
 FString StateLabel(const FString& S)
 {if(S==TEXT("version_mismatch"))return TEXT("Oyun versiyası uyğun deyil · tətbiqi yeniləyin");if(S==TEXT("requested")||S==TEXT("allocating")||S==TEXT("allocated")||S==TEXT("awaiting_allocation"))return TEXT("Server ayrılır");if(S==TEXT("server_starting"))return TEXT("Server başlayır");if(S==TEXT("ready")||S==TEXT("players_connecting"))return TEXT("Matça qoşul");if(S==TEXT("connecting"))return TEXT("Qoşulur…");if(S==TEXT("waiting_result"))return TEXT("Nəticə təsdiqlənir");if(S==TEXT("in_progress"))return TEXT("Oyun gedir · yenidən qoşulma mümkündür");if(S==TEXT("completed"))return TEXT("Matç tamamlandı");return TEXT("Server əlçatan deyil");}
}
bool FDomMatchSession::Joinable() const{return Status==TEXT("ready")||Status==TEXT("players_connecting")||Status==TEXT("in_progress");}
FString FDomJoinAuthorization::TravelUrl() const{return FString::Printf(TEXT("%s:%d?MatchSession=%s?JoinToken=%s?UserId=%s?Seat=%d?Team=%d?Protocol=%d?Build=%s?EncryptionToken=%s"),*Host,Port,*SessionId,*Token,*UserId,Seat,Team,DomSessionProtocol::Version,DomSessionProtocol::Build,*EncryptionReference);}
