#include "DominonlineRewardTypes.h"
#include "DominonlineAccountTypes.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
namespace
{
 bool RewardObject(const FString& Json,TSharedPtr<FJsonObject>& Out)
 { return Json.Len()<=65536 && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Out,FJsonSerializer::EFlags::StoreNumbersAsStrings) && Out.IsValid(); }
 bool RewardInteger(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Field,int64& Out)
 {
  FString Text; if (!Obj->TryGetStringField(Field,Text) || Text.IsEmpty() || Text.Len()>19) return false;
  Out=0; for (TCHAR C:Text) { if(C<'0'||C>'9'||Out>(MAX_int64-(C-'0'))/10) return false; Out=Out*10+C-'0'; } return true;
 }
 bool Identity(const TSharedPtr<FJsonObject>& Obj,const FString& User,const FString& Match,FString& Event)
 {
  FString Id,MatchId;
  return Obj->TryGetStringField(TEXT("event_id"),Event) && DominonlineRewardProtocol::ValidId(Event)
   && Obj->TryGetStringField(TEXT("user_id"),Id) && Id.Equals(User,ESearchCase::IgnoreCase)
   && Obj->TryGetStringField(TEXT("match_id"),MatchId) && MatchId.Equals(Match,ESearchCase::IgnoreCase);
 }
 FString RewardWrite(const TSharedRef<FJsonObject>& Obj)
 { FString Json; FJsonSerializer::Serialize(Obj,TJsonWriterFactory<>::Create(&Json)); return Json; }
 bool Outcome(const FString& Value,bool bPending)
 { return (bPending && Value.Equals(TEXT("pending"),ESearchCase::CaseSensitive)) || Value.Equals(TEXT("normal_claimed"),ESearchCase::CaseSensitive) || Value.Equals(TEXT("rewarded_claimed"),ESearchCase::CaseSensitive); }
}
bool DominonlineRewardProtocol::ValidId(const FString& Id)
{ FGuid Guid; return FGuid::ParseExact(Id,EGuidFormats::DigitsWithHyphens,Guid) && Guid.IsValid(); }
FString DominonlineRewardProtocol::LookupBody(const FString& MatchId)
{ auto Obj=MakeShared<FJsonObject>(); Obj->SetStringField(TEXT("completed_match"),MatchId); return RewardWrite(Obj); }
FString DominonlineRewardProtocol::ClaimBody(const FString& EventId,bool bRewarded)
{ auto Obj=MakeShared<FJsonObject>(); Obj->SetStringField(TEXT("reward_event"),EventId); Obj->SetStringField(TEXT("reward_choice"),bRewarded?TEXT("rewarded"):TEXT("normal")); return RewardWrite(Obj); }
FString DominonlineRewardProtocol::OfflineFinishBody(const FString& MatchId,bool bWon)
{ auto Obj=MakeShared<FJsonObject>(); Obj->SetStringField(TEXT("p_match"),MatchId); Obj->SetBoolField(TEXT("p_won"),bWon); return RewardWrite(Obj); }
bool DominonlineRewardProtocol::ParseOfflineBegin(const FString& Json,FString& OutMatchId)
{
 OutMatchId.Empty(); TSharedPtr<FJsonObject> Obj; FString MatchId;
 if (!RewardObject(Json,Obj) || Obj->HasField(TEXT("error")) || !Obj->TryGetStringField(TEXT("match_id"),MatchId) || !ValidId(MatchId)) return false;
 OutMatchId = MatchId;
 return true;
}
bool DominonlineRewardProtocol::ParseOfflineFinish(const FString& Json,FDominonlineOfflineMatchFinish& Out)
{
 Out={}; TSharedPtr<FJsonObject> Obj;
 if (!RewardObject(Json,Obj) || Obj->HasField(TEXT("error"))) return false;
 FDominonlineOfflineMatchFinish Parsed;
 int64 PaidToday = 0, DailyLimit = 15;
 if (!Obj->TryGetBoolField(TEXT("finished"),Parsed.bFinished) || !Parsed.bFinished
  || !Obj->TryGetStringField(TEXT("match_id"),Parsed.MatchId) || !ValidId(Parsed.MatchId)
  || !Obj->TryGetBoolField(TEXT("rewarded"),Parsed.bRewarded)) return false;
 Obj->TryGetBoolField(TEXT("duplicate"),Parsed.bDuplicate);
 Obj->TryGetBoolField(TEXT("won"),Parsed.bWon);
 Obj->TryGetStringField(TEXT("reward_event_id"),Parsed.RewardEventId);
 if (RewardInteger(Obj,TEXT("paid_today"),PaidToday)) Parsed.PaidToday = FMath::Clamp(static_cast<int32>(PaidToday), 0, 10000);
 if (RewardInteger(Obj,TEXT("daily_paid_limit"),DailyLimit)) Parsed.DailyPaidLimit = FMath::Clamp(static_cast<int32>(DailyLimit), 1, 10000);
 Out = MoveTemp(Parsed);
 return true;
}
bool DominonlineRewardProtocol::ParseEvent(const FString& Json,const FString& OwnUser,const FString& MatchId,FDominonlineRewardEvent& Event)
{
 Event={}; TSharedPtr<FJsonObject> Obj; FDominonlineRewardEvent Parsed;
 if (!RewardObject(Json,Obj) || !Identity(Obj,OwnUser,MatchId,Parsed.EventId)
  || !Obj->TryGetStringField(TEXT("reward_state"),Parsed.Outcome) || !Outcome(Parsed.Outcome,true)
  || !RewardInteger(Obj,TEXT("xp_amount"),Parsed.XPAmount) || !RewardInteger(Obj,TEXT("normal_coins"),Parsed.NormalCoins)
  || !RewardInteger(Obj,TEXT("rewarded_total_coins"),Parsed.RewardedTotalCoins) || Parsed.RewardedTotalCoins<Parsed.NormalCoins
  || !Obj->TryGetBoolField(TEXT("enabled"),Parsed.bEnabled) || !Obj->TryGetBoolField(TEXT("ad_available"),Parsed.bAdAvailable)) return false;
 Parsed.UserId=OwnUser; Parsed.MatchId=MatchId; Event=Parsed; return true;
}
bool DominonlineRewardProtocol::ParseResult(const FString& Json,const FString& OwnUser,const FDominonlineRewardEvent& Event,FDominonlineRewardResult& Result)
{
 Result={}; TSharedPtr<FJsonObject> Obj; FDominonlineRewardResult Parsed; int64 Before=0,Level=0;
 if (!RewardObject(Json,Obj) || !Identity(Obj,OwnUser,Event.MatchId,Parsed.EventId) || !Parsed.EventId.Equals(Event.EventId,ESearchCase::IgnoreCase)
  || !Obj->TryGetStringField(TEXT("reward_state"),Parsed.Outcome) || !Outcome(Parsed.Outcome,false)
  || !RewardInteger(Obj,TEXT("xp_gained"),Parsed.XPGained) || !RewardInteger(Obj,TEXT("coins_gained"),Parsed.CoinsGained) || Parsed.CoinsGained<1
  || !RewardInteger(Obj,TEXT("total_xp"),Parsed.TotalXP) || Parsed.TotalXP<Parsed.XPGained
  || !RewardInteger(Obj,TEXT("coin_balance"),Parsed.CoinBalance) || Parsed.CoinBalance<Parsed.CoinsGained
  || !RewardInteger(Obj,TEXT("level_before"),Before) || Before<1 || Before>MAX_int32
  || !RewardInteger(Obj,TEXT("level"),Level) || Level<Before || Level>MAX_int32
  || !Obj->TryGetBoolField(TEXT("level_up"),Parsed.bLevelUp) || Parsed.bLevelUp!=(Level>Before)
  || !Obj->TryGetBoolField(TEXT("duplicate"),Parsed.bDuplicate)) return false;
 Parsed.LevelBefore=static_cast<int32>(Before); Parsed.Level=static_cast<int32>(Level); Parsed.MatchId=Event.MatchId; Result=Parsed; return true;
}
FString DominonlineRewardProtocol::SafeError(int32 Status,const FString& Json)
{
 TSharedPtr<FJsonObject> Obj; FString Message;
 if(RewardObject(Json,Obj) && !Obj->TryGetStringField(TEXT("message"),Message)) Obj->TryGetStringField(TEXT("error"),Message);
 if(Message.Equals(TEXT("reward_outcome_conflict"),ESearchCase::CaseSensitive)) return TEXT("Bu nəticə üçün digər mükafat artıq seçilib.");
 if(Message.Equals(TEXT("reward_completion_unverified"),ESearchCase::CaseSensitive)) return TEXT("Matç nəticəsi server tərəfindən təsdiqlənməyib. Mükafat hələ əlçatan deyil.");
 if(Message.Equals(TEXT("reward_ad_unavailable"),ESearchCase::CaseSensitive) || Message.Equals(TEXT("reward_ad_unverified"),ESearchCase::CaseSensitive)) return TEXT("Reklam mükafatı hazırda əlçatan deyil.");
 if(Message.Equals(TEXT("reward_rule_disabled"),ESearchCase::CaseSensitive)) return TEXT("Bu mükafat hazırda aktiv deyil.");
 if(Message.Equals(TEXT("offline_auth_required"),ESearchCase::CaseSensitive)) return TEXT("Offline matç mükafatı üçün hesabınıza daxil olun.");
 if(Message.Equals(TEXT("offline_match_invalid"),ESearchCase::CaseSensitive)) return TEXT("Offline matç məlumatı etibarlı deyil.");
 if(Message.Equals(TEXT("offline_match_not_found"),ESearchCase::CaseSensitive)) return TEXT("Offline matç serverdə tapılmadı.");
 if(Message.Equals(TEXT("offline_match_cancelled"),ESearchCase::CaseSensitive)) return TEXT("Bu offline matç ləğv edilib, mükafat verilmir.");
 if(Message.Equals(TEXT("offline_match_expired"),ESearchCase::CaseSensitive)) return TEXT("Offline matçın müddəti bitib, mükafat verilmir.");
 if(Message.Equals(TEXT("offline_match_too_short"),ESearchCase::CaseSensitive))
 {
  int64 SecondsLeft = 0;
  if (Obj.IsValid() && RewardInteger(Obj, TEXT("seconds_left"), SecondsLeft) && SecondsLeft > 0)
   return FString::Printf(TEXT("Matç coin qazanmaq üçün çox qısa oldu (daha %lld saniyə lazımdır)."), SecondsLeft);
  return TEXT("Matç coin qazanmaq üçün çox qısa oldu (minimum 3 dəqiqə).");
 }
 return DominonlineAccountProtocol::SafeError(Status,Json);
}

#if WITH_EDITOR && !UE_BUILD_SHIPPING
FDominonlineRewardPreviewData DominonlineRewardPreview::Build(EDominonlineRewardPreviewKind Kind)
{
	FDominonlineRewardPreviewData Data;
	switch (Kind)
	{
	case EDominonlineRewardPreviewKind::Victory:
		Data.bVictory = true;
		Data.PlayerScore = 107;
		Data.OpponentScore = 88;
		Data.XPGained = 50;
		Data.CoinsGained = 20;
		Data.TotalXPAfter = Data.XPBefore + Data.XPGained;
		Data.ProgressToNextLevel = static_cast<float>(Data.TotalXPAfter) / static_cast<float>(Data.NextLevelXP);
		Data.XPRemainingToNextLevel = Data.NextLevelXP - Data.TotalXPAfter;
		break;
	case EDominonlineRewardPreviewKind::Defeat:
		Data.bVictory = false;
		Data.PlayerScore = 88;
		Data.OpponentScore = 107;
		Data.XPGained = 20;
		Data.CoinsGained = 5;
		Data.TotalXPAfter = Data.XPBefore + Data.XPGained;
		Data.ProgressToNextLevel = static_cast<float>(Data.TotalXPAfter) / static_cast<float>(Data.NextLevelXP);
		Data.XPRemainingToNextLevel = Data.NextLevelXP - Data.TotalXPAfter;
		break;
	case EDominonlineRewardPreviewKind::LevelUp:
		Data.bVictory = true;
		Data.bLevelUp = true;
		Data.PlayerScore = 107;
		Data.OpponentScore = 88;
		Data.XPBefore = 90;
		Data.XPGained = 50;
		Data.TotalXPAfter = Data.XPBefore + Data.XPGained;
		Data.LevelAfter = 2;
		Data.LevelStartXPAfter = 100;
		Data.NextLevelXP = 200;
		Data.CoinsGained = 20;
		Data.ProgressToNextLevel = static_cast<float>(Data.TotalXPAfter - Data.LevelStartXPAfter) /
			static_cast<float>(Data.NextLevelXP - Data.LevelStartXPAfter);
		Data.XPRemainingToNextLevel = Data.NextLevelXP - Data.TotalXPAfter;
		break;
	default:
		break;
	}
	return Data;
}
#endif
