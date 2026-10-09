#include "DominonlineTournamentMatchTypes.h"
#include "DominonlineRewardTypes.h"
#include "Dom/JsonObject.h"
namespace DominonlineTournamentMatchInternal
{
 bool Id(const FString& S){return DominonlineRewardProtocol::ValidId(S)&&S!=TEXT("00000000-0000-0000-0000-000000000000");}
 bool ReadId(const TSharedPtr<FJsonObject>& O,const TCHAR* Key,FString& S,bool Optional=true){if(!O->TryGetStringField(Key,S)){S.Empty();return Optional&&(!O->HasField(Key)||O->HasTypedField<EJson::Null>(Key));}return Id(S);}
 bool Number(const TSharedPtr<FJsonObject>& O,const TCHAR* Key,int32& N){FString S;int64 Value=0;if(!O->TryGetStringField(Key,S)||S.IsEmpty()||S.Len()>4)return false;for(TCHAR C:S){if(C<'0'||C>'9')return false;Value=Value*10+C-'0';}N=static_cast<int32>(Value);return N>0;}
 bool OptionalText(const TSharedPtr<FJsonObject>& O,const TCHAR* Key,FString& S,int32 Max){if(!O->TryGetStringField(Key,S)){S.Empty();return !O->HasField(Key)||O->HasTypedField<EJson::Null>(Key);}return S.Len()<=Max;}
 bool Member(const FDominonlineTournamentMatch& M,const FDominonlineTournamentParticipant& P){return (!P.Id.IsEmpty()&&(M.ParticipantA==P.Id||M.ParticipantB==P.Id))||(!P.TeamId.IsEmpty()&&(M.TeamA==P.TeamId||M.TeamB==P.TeamId));}
}
bool FDominonlineTournamentGameContext::IsValid() const
{
 using namespace DominonlineTournamentMatchInternal;
 if(!IsTournamentMatch||!Id(TournamentId)||!Id(TournamentMatchId)||!Id(AuthoritativeSessionReference)||!Id(MatchInstanceId)||!Id(ServerResultReference)||RoundNumber<1||RoundNumber>10||MatchNumber<1||MatchNumber>512)return false;
 return TeamMode==TEXT("solo_1v1")?(Id(ParticipantA)&&Id(ParticipantB)&&ParticipantA!=ParticipantB&&TeamA.IsEmpty()&&TeamB.IsEmpty()):TeamMode==TEXT("team_2v2")&&(Id(TeamA)&&Id(TeamB)&&TeamA!=TeamB&&ParticipantA.IsEmpty()&&ParticipantB.IsEmpty());
}
bool DominonlineTournamentMatchProtocol::ParseMatch(const TSharedPtr<FJsonObject>& O,FDominonlineTournamentMatch& Out)
{
 using namespace DominonlineTournamentMatchInternal;FDominonlineTournamentMatch M;
 if(!O||!ReadId(O,TEXT("id"),M.Id,false)||!O->TryGetStringField(TEXT("status"),M.Status)||!TArray<FString>{TEXT("pending"),TEXT("ready"),TEXT("in_progress"),TEXT("completed"),TEXT("forfeit"),TEXT("cancelled")}.Contains(M.Status)
 ||!Number(O,TEXT("round_number"),M.Round)||M.Round>10||!Number(O,TEXT("match_number"),M.Number)||M.Number>512
 ||!ReadId(O,TEXT("participant_a_id"),M.ParticipantA)||!ReadId(O,TEXT("participant_b_id"),M.ParticipantB)||!ReadId(O,TEXT("team_a_id"),M.TeamA)||!ReadId(O,TEXT("team_b_id"),M.TeamB)
 ||!ReadId(O,TEXT("winner_participant_id"),M.WinnerParticipant)||!ReadId(O,TEXT("winner_team_id"),M.WinnerTeam)||!ReadId(O,TEXT("game_session_id"),M.GameSession)||!ReadId(O,TEXT("match_instance_id"),M.Instance)||!ReadId(O,TEXT("server_result_reference"),M.ResultReference)
 ||!OptionalText(O,TEXT("completion_reason"),M.Reason,32)||!OptionalText(O,TEXT("scheduled_at"),M.ScheduledAt,64))return false;
 if(O->HasField(TEXT("is_bye"))&&!O->TryGetBoolField(TEXT("is_bye"),M.bBye))return false;
 if(!M.Reason.IsEmpty()&&!TArray<FString>{TEXT("normal"),TEXT("forfeit"),TEXT("disconnect_forfeit"),TEXT("bye"),TEXT("admin_resolution")}.Contains(M.Reason))return false;
 if((!M.ParticipantA.IsEmpty()||!M.ParticipantB.IsEmpty())&&(!M.TeamA.IsEmpty()||!M.TeamB.IsEmpty()))return false;
 if(!M.WinnerParticipant.IsEmpty()&&M.WinnerParticipant!=M.ParticipantA&&M.WinnerParticipant!=M.ParticipantB)return false;
 if(!M.WinnerTeam.IsEmpty()&&M.WinnerTeam!=M.TeamA&&M.WinnerTeam!=M.TeamB)return false;
 if(M.bBye&&(M.Reason!=TEXT("bye")||M.Status!=TEXT("completed")||!M.GameSession.IsEmpty()))return false;
 Out=MoveTemp(M);return true;
}
bool DominonlineTournamentMatchProtocol::ParseResult(const FString& Json,const FDominonlineTournamentGameContext& E,FDominonlineTournamentResultReceipt& Out)
{
 using namespace DominonlineTournamentMatchInternal;auto O=DominonlineTournamentProtocol::Object(Json);FDominonlineTournamentResultReceipt R;
 if(!E.IsValid()||!O||!O->TryGetBoolField(TEXT("accepted"),R.Accepted)||!O->TryGetBoolField(TEXT("conflict"),R.Conflict)||!ReadId(O,TEXT("match_id"),R.MatchId,false)||R.MatchId!=E.TournamentMatchId)return false;
 if(R.Conflict){FString Code;if(R.Accepted||!O->TryGetStringField(TEXT("code"),Code)||Code!=TEXT("tournament_result_conflict"))return false;Out=MoveTemp(R);return true;}
 if(!R.Accepted||!O->TryGetBoolField(TEXT("duplicate"),R.Duplicate)||!ReadId(O,TEXT("tournament_id"),R.TournamentId,false)||R.TournamentId!=E.TournamentId
 ||!ReadId(O,TEXT("game_session_id"),R.Session,false)||R.Session!=E.AuthoritativeSessionReference||!ReadId(O,TEXT("server_result_reference"),R.Reference,false)||R.Reference!=E.ServerResultReference
 ||!ReadId(O,TEXT("winner_participant_id"),R.WinnerParticipant)||!ReadId(O,TEXT("winner_team_id"),R.WinnerTeam)||!OptionalText(O,TEXT("reason"),R.Reason,32)||!O->TryGetStringField(TEXT("tournament_status"),R.TournamentStatus)||!DominonlineTournamentProtocol::Status(R.TournamentStatus))return false;
 if(!TArray<FString>{TEXT("normal"),TEXT("forfeit"),TEXT("disconnect_forfeit")}.Contains(R.Reason))return false;
 if(E.TeamMode==TEXT("solo_1v1")?(!R.WinnerTeam.IsEmpty()||(R.WinnerParticipant!=E.ParticipantA&&R.WinnerParticipant!=E.ParticipantB)):(!R.WinnerParticipant.IsEmpty()||(R.WinnerTeam!=E.TeamA&&R.WinnerTeam!=E.TeamB)))return false;
 Out=MoveTemp(R);return true;
}
FDominonlineTournamentGameContext DominonlineTournamentMatchProtocol::Context(const FDominonlineTournament& T,const FDominonlineTournamentMatch& M)
{FDominonlineTournamentGameContext C;C.IsTournamentMatch=T.BracketVersion==2;C.TournamentId=T.Id;C.TournamentMatchId=M.Id;C.TeamMode=T.TeamMode;C.ParticipantA=M.ParticipantA;C.ParticipantB=M.ParticipantB;C.TeamA=M.TeamA;C.TeamB=M.TeamB;C.RoundNumber=M.Round;C.MatchNumber=M.Number;C.AuthoritativeSessionReference=M.GameSession;C.MatchInstanceId=M.Instance;C.ServerResultReference=M.ResultReference;return C;}
const FDominonlineTournamentMatch* DominonlineTournamentMatchProtocol::NextMatch(const FDominonlineTournamentDetails& D)
{const FDominonlineTournamentMatch* Next=nullptr;if(!D.bRegistered)return nullptr;for(const auto& M:D.Matches){if(M.bBye||M.Status==TEXT("completed")||M.Status==TEXT("forfeit")||M.Status==TEXT("cancelled")||!DominonlineTournamentMatchInternal::Member(M,D.OwnRegistration))continue;if(!Next||M.Round<Next->Round||(M.Round==Next->Round&&M.Number<Next->Number))Next=&M;}return Next;}
TArray<int32> DominonlineTournamentMatchProtocol::Rounds(const FDominonlineTournamentDetails& D){TArray<int32> R;for(const auto& M:D.Matches)R.AddUnique(M.Round);R.Sort();return R;}
FString DominonlineTournamentMatchProtocol::OwnState(const FDominonlineTournamentDetails& D)
{if(!D.bRegistered)return TEXT("not_registered");const auto& P=D.OwnRegistration;if((!D.Tournament.ChampionParticipant.IsEmpty()&&D.Tournament.ChampionParticipant==P.Id)||(!D.Tournament.ChampionTeam.IsEmpty()&&D.Tournament.ChampionTeam==P.TeamId))return TEXT("champion");if(P.Status==TEXT("eliminated"))return TEXT("eliminated");if(const auto* M=NextMatch(D))return M->Status==TEXT("pending")?FString(TEXT("waiting")):M->Status;if(D.Tournament.Status==TEXT("completed"))return TEXT("completed");return TEXT("waiting");}
FString DominonlineTournamentMatchProtocol::MatchState(const FDominonlineTournamentMatch& M)
{if(M.bBye)return TEXT("BYE · Oyunsuz keçid");if(M.Status==TEXT("ready"))return TEXT("Hazır");if(M.Status==TEXT("in_progress"))return TEXT("Oyun gedir");if(M.Status==TEXT("completed"))return TEXT("Tamamlanıb");if(M.Status==TEXT("forfeit"))return TEXT("Təslim nəticəsi");if(M.Status==TEXT("cancelled"))return TEXT("Ləğv edilib");return TEXT("Rəqib gözlənilir");}
FString DominonlineTournamentMatchProtocol::SideLabel(const FDominonlineTournamentDetails& D,const FString& P,const FString& T)
{if(!T.IsEmpty()){if(const auto* V=D.TeamNames.Find(T))return *V;return TEXT("Komanda");}if(!P.IsEmpty()){if(const auto* V=D.ParticipantLabels.Find(P))return *V;for(const auto& V:D.Standings)if(V.Id==P)return V.DisplayName+TEXT(" (@")+V.Username+TEXT(")");return TEXT("İştirakçı");}return TEXT("Rəqib gözlənilir");}
