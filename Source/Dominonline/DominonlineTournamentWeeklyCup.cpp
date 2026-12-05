#include "DominonlineTournamentWeeklyCup.h"
#include "DominoText.h"
#include "DominonlineRewardTypes.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace DominonlineWeeklyCupInternal
{
const FTimespan BakuOffset = FTimespan::FromHours(4);
bool Str(const TSharedPtr<FJsonObject>& O,const TCHAR* K,FString& V,int32 Max=128)
{
 V.Empty();
 if(!O->HasField(K)||O->HasTypedField<EJson::Null>(K))return true;
 return O->TryGetStringField(K,V)&&V.Len()<=Max;
}
bool Count(const TSharedPtr<FJsonObject>& O,const TCHAR* K,int32& V)
{
 double D=0;V=0;
 if(!O->TryGetNumberField(K,D)||D<0||D>100000)return false;
 V=static_cast<int32>(D);return true;
}
bool Time(const FString& Utc,FDateTime& Out){return !Utc.IsEmpty()&&FDateTime::ParseIso8601(*Utc,Out);}
bool Card(const TSharedPtr<FJsonObject>& Root,const TCHAR* Key,FDominonlineWeeklyCupCard& C)
{
 C={};
 const TSharedPtr<FJsonObject>* O=nullptr;
 if(!Root->HasField(Key)||Root->HasTypedField<EJson::Null>(Key))return true;
 if(!Root->TryGetObjectField(Key,O)||!O||!O->IsValid())return false;
 const auto& J=*O;
 FDateTime Ignored;
 if(!Str(J,TEXT("tournament_id"),C.TournamentId,36)||!DominonlineRewardProtocol::ValidId(C.TournamentId)||
    !Str(J,TEXT("tournament_key"),C.Key,64)||!DominonlineWeeklyCupProtocol::IsWeeklyCupKey(C.Key)||
    !Str(J,TEXT("name"),C.Name,100)||!Str(J,TEXT("status"),C.Status,24)||
    !Str(J,TEXT("registration_end"),C.RegistrationEnd,64)||!Time(C.RegistrationEnd,Ignored)||
    !Str(J,TEXT("start_at"),C.StartAt,64)||!Time(C.StartAt,Ignored)||
    !Str(J,TEXT("my_state"),C.MyState,24)||!Str(J,TEXT("my_team_name"),C.MyTeamName,80)||
    !Str(J,TEXT("my_next_match_at"),C.MyNextMatchAt,64)||!Str(J,TEXT("cancel_reason"),C.CancelReason,40)||
    !Str(J,TEXT("champion_team_name"),C.ChampionTeamName,80)||
    !Count(J,TEXT("participant_count"),C.ParticipantCount)||!Count(J,TEXT("max_participants"),C.MaxParticipants)||
    !Count(J,TEXT("team_count"),C.TeamCount))
  {C={};return false;}
 static const TArray<FString> States={TEXT("none"),TEXT("team_forming"),TEXT("registered_solo"),TEXT("registered_team"),
  TEXT("carried_over"),TEXT("waitlisted"),TEXT("active"),TEXT("eliminated"),TEXT("finalist"),TEXT("champion")};
 static const TArray<FString> Statuses={TEXT("registration_open"),TEXT("registration_closed"),TEXT("in_progress"),
  TEXT("completed"),TEXT("cancelled")};
 if(!States.Contains(C.MyState)||!Statuses.Contains(C.Status)){C={};return false;}
 const TArray<TSharedPtr<FJsonValue>>* Names=nullptr;
 if(J->TryGetArrayField(TEXT("champion_names"),Names))
  for(const auto& V:*Names){FString S;if(V->TryGetString(S)&&!S.IsEmpty()&&C.ChampionNames.Num()<4)C.ChampionNames.Add(S.Left(80));}
 return true;
}
FString Day(int32 Index)
{
 static const TCHAR* Days[]={TEXT("Tea cup Monday"),TEXT("Tea cup Tuesday"),TEXT("Tea cup Wednesday"),TEXT("Tea cup Thursday"),
  TEXT("Tea cup Friday"),TEXT("Tea cup Saturday"),TEXT("Tea cup Sunday")};
 return DominoText::String(Days[FMath::Clamp(Index,0,6)]);
}
}

bool FDominonlineWeeklyCupCard::IsEntered() const
{
 return MyState==TEXT("registered_solo")||MyState==TEXT("registered_team")||MyState==TEXT("carried_over")||
  MyState==TEXT("active")||MyState==TEXT("eliminated")||MyState==TEXT("finalist")||MyState==TEXT("champion");
}

bool DominonlineWeeklyCupProtocol::IsWeeklyCupKey(const FString& Key)
{
 if(!Key.StartsWith(TEXT("weekly_cup_"))||Key.Len()>64)return false;
 for(TCHAR C:Key)if(!(FChar::IsDigit(C)||(C>='a'&&C<='z')||C=='_'))return false;
 return true;
}

bool DominonlineWeeklyCupProtocol::Parse(const TSharedPtr<FJsonObject>& O,FDominonlineWeeklyCup& Out)
{
 using namespace DominonlineWeeklyCupInternal;
 FDominonlineWeeklyCup Cup;
 if(!O.IsValid()||!O->TryGetBoolField(TEXT("enabled"),Cup.bEnabled))return false;
 double Weekday=6;O->TryGetNumberField(TEXT("start_weekday"),Weekday);Cup.StartWeekday=FMath::Clamp(static_cast<int32>(Weekday),0,6);
 if(!Str(O,TEXT("start_time"),Cup.StartTime,8)||!Card(O,TEXT("next"),Cup.Next)||!Card(O,TEXT("current"),Cup.Current)||
    !Card(O,TEXT("last"),Cup.Last))return false;
 Out=MoveTemp(Cup);return true;
}

bool DominonlineWeeklyCupProtocol::ParseFromList(const FString& Json,FDominonlineWeeklyCup& Out)
{
 TSharedPtr<FJsonObject> Root;
 const auto Reader=TJsonReaderFactory<>::Create(Json);
 if(Json.Len()>1024*1024||!FJsonSerializer::Deserialize(Reader,Root)||!Root.IsValid())return false;
 const TSharedPtr<FJsonObject>* Summary=nullptr;
 if(!Root->TryGetObjectField(TEXT("weekly_cup"),Summary)||!Summary){Out={};return true;}
 return Parse(*Summary,Out);
}

const FDominonlineWeeklyCupCard* DominonlineWeeklyCupProtocol::Featured(const FDominonlineWeeklyCup& Cup)
{
 if(!Cup.bEnabled&&!Cup.Last.IsValid())return nullptr;
 if(Cup.Current.IsValid()&&(Cup.Current.IsEntered()||!Cup.Next.IsEntered()))return &Cup.Current;
 if(Cup.Next.IsValid())return &Cup.Next;
 if(Cup.Current.IsValid())return &Cup.Current;
 return Cup.Last.IsValid()?&Cup.Last:nullptr;
}

bool DominonlineWeeklyCupProtocol::CanJoin(const FDominonlineWeeklyCup& Cup,const FDateTime& Now)
{
 FDateTime End;
 const auto& N=Cup.Next;
 return Cup.bEnabled&&N.IsValid()&&N.Status==TEXT("registration_open")&&N.MyState==TEXT("none")&&
  N.ParticipantCount<N.MaxParticipants&&DominonlineWeeklyCupInternal::Time(N.RegistrationEnd,End)&&Now<End;
}

bool DominonlineWeeklyCupProtocol::CanLeave(const FDominonlineWeeklyCup& Cup,const FDateTime& Now)
{
 FDateTime End;
 const auto& N=Cup.Next;
 return N.IsValid()&&N.Status==TEXT("registration_open")&&(N.MyState==TEXT("registered_solo")||N.MyState==TEXT("carried_over"))&&
  DominonlineWeeklyCupInternal::Time(N.RegistrationEnd,End)&&Now<End;
}

bool DominonlineWeeklyCupProtocol::ShouldHighlight(const FDominonlineWeeklyCup& Cup,const FDateTime& Now)
{
 using namespace DominonlineWeeklyCupInternal;
 FDateTime At;
 if(Cup.Current.IsValid())return true;
 if(Cup.Next.IsValid()&&(Cup.Next.IsEntered()||(Time(Cup.Next.StartAt,At)&&At-Now<=FTimespan::FromDays(3))))return true;
 return Cup.Last.IsValid()&&(Cup.Last.MyState==TEXT("champion")||Cup.Last.MyState==TEXT("finalist")||Cup.Last.MyState==TEXT("carried_over"))&&
  Time(Cup.Last.StartAt,At)&&Now-At<=FTimespan::FromHours(36);
}

FString DominonlineWeeklyCupProtocol::BakuTime(const FString& Utc)
{
 FDateTime D;
 if(!DominonlineWeeklyCupInternal::Time(Utc,D))return TEXT("—");
 const FDateTime Local=D+DominonlineWeeklyCupInternal::BakuOffset;
 return DominonlineWeeklyCupInternal::Day(static_cast<int32>(Local.GetDayOfWeek()))+Local.ToString(TEXT(" %H:%M"));
}

FString DominonlineWeeklyCupProtocol::Countdown(const FString& Utc,const FDateTime& Now)
{
 FDateTime D;
 if(!DominonlineWeeklyCupInternal::Time(Utc,D)||D<=Now)return FString();
 const FTimespan Left=D-Now;
 const int32 Days=Left.GetDays(),Hours=Left.GetHours(),Minutes=FMath::Max(1,Left.GetMinutes());
 if(Days>0)return DominoText::Format(TEXT("Tea cup countdown %d d %d h"),Days,Hours);
 if(Hours>0)return DominoText::Format(TEXT("Tea cup countdown %d h %d min"),Hours,Left.GetMinutes());
 return DominoText::Format(TEXT("Tea cup countdown %d min"),Minutes);
}

FString DominonlineWeeklyCupProtocol::Headline(const FDominonlineWeeklyCup& Cup,const FDateTime& Now)
{
 const auto* C=Featured(Cup);
 if(!C)return FString();
 if(C->Status==TEXT("in_progress"))return DominoText::Format(TEXT("Tea cup is on now: %d teams at the tables"),C->TeamCount);
 if(C->Status==TEXT("registration_closed"))return DominoText::Format(TEXT("Tea cup draw is done, starts in %s"),Countdown(C->StartAt,Now));
 if(C->Status==TEXT("registration_open"))
  return DominoText::Format(TEXT("Weekend Tea Cup · %s · %d joined"),BakuTime(C->StartAt),C->ParticipantCount);
 if(C->Status==TEXT("completed")&&!C->ChampionNames.IsEmpty())
  return DominoText::Format(TEXT("Tea cup champions: %s"),FString::Join(C->ChampionNames,TEXT(" & ")));
 return DominoText::String(TEXT("Weekend Tea Cup"));
}

FString DominonlineWeeklyCupProtocol::StateLine(const FDominonlineWeeklyCupCard& C,const FDateTime& Now)
{
 const FString& S=C.MyState;
 if(S==TEXT("champion"))return DominoText::String(TEXT("Champion! The gold armudu glass and the title are yours."));
 if(S==TEXT("finalist"))return DominoText::String(TEXT("Finalist! The finalist badge is in your collection."));
 if(S==TEXT("eliminated"))return DominoText::String(TEXT("Good game! The tea cup goes on without you this week."));
 if(S==TEXT("active"))
  return C.MyNextMatchAt.IsEmpty()?DominoText::Format(TEXT("You play for team %s. Wait for the next round."),C.MyTeamName)
   :DominoText::Format(TEXT("You play for team %s. Next match: %s."),C.MyTeamName,BakuTime(C.MyNextMatchAt));
 if(S==TEXT("waitlisted"))return DominoText::String(TEXT("The tables were short by one seat. Your place moved to next week's cup."));
 if(S==TEXT("carried_over"))
  return C.Status==TEXT("cancelled")?DominoText::String(TEXT("Too few players came this time. Everyone moved to next week's cup."))
   :DominoText::String(TEXT("Last time the table did not fill. Your seat in this cup is already saved."));
 if(S==TEXT("registered_solo"))return DominoText::Format(TEXT("You are in! Partners are drawn at %s."),BakuTime(C.RegistrationEnd));
 if(S==TEXT("registered_team"))return DominoText::Format(TEXT("Your pair is registered. See you at the table %s."),BakuTime(C.StartAt));
 if(S==TEXT("team_forming"))return DominoText::String(TEXT("Your pair is not complete yet: invite a partner or join alone."));
 if(C.Status==TEXT("cancelled"))return DominoText::String(TEXT("Too few players came this time. Everyone moved to next week's cup."));
 if(C.Status==TEXT("registration_open"))return DominoText::String(TEXT("Free entry. Come alone, we will find your partner."));
 return FString();
}
