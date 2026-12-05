#pragma once
#include "CoreMinimal.h"
#include "DominonlineTournamentWeeklyCup.generated.h"
class FJsonObject;

/** One weekly tea cup as the server summarises it (public.get_weekly_cup / get_tournaments.weekly_cup). */
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineWeeklyCupCard
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FString TournamentId;
 UPROPERTY(BlueprintReadOnly) FString Key;
 UPROPERTY(BlueprintReadOnly) FString Name;
 UPROPERTY(BlueprintReadOnly) FString Status;
 UPROPERTY(BlueprintReadOnly) FString RegistrationEnd;
 UPROPERTY(BlueprintReadOnly) FString StartAt;
 /** none, team_forming, registered_solo, registered_team, carried_over, waitlisted, active, eliminated, finalist, champion */
 UPROPERTY(BlueprintReadOnly) FString MyState;
 UPROPERTY(BlueprintReadOnly) FString MyTeamName;
 UPROPERTY(BlueprintReadOnly) FString MyNextMatchAt;
 UPROPERTY(BlueprintReadOnly) FString CancelReason;
 UPROPERTY(BlueprintReadOnly) FString ChampionTeamName;
 UPROPERTY(BlueprintReadOnly) TArray<FString> ChampionNames;
 UPROPERTY(BlueprintReadOnly) int32 ParticipantCount=0;
 UPROPERTY(BlueprintReadOnly) int32 MaxParticipants=0;
 UPROPERTY(BlueprintReadOnly) int32 TeamCount=0;
 bool IsValid() const{return !TournamentId.IsEmpty();}
 bool IsEntered() const;
};

USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineWeeklyCup
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) bool bEnabled=false;
 UPROPERTY(BlueprintReadOnly) int32 StartWeekday=6;
 UPROPERTY(BlueprintReadOnly) FString StartTime;
 UPROPERTY(BlueprintReadOnly) FDominonlineWeeklyCupCard Next;
 UPROPERTY(BlueprintReadOnly) FDominonlineWeeklyCupCard Current;
 UPROPERTY(BlueprintReadOnly) FDominonlineWeeklyCupCard Last;
};

/** Pure rules and texts for the "Həftəsonu Çay Kuboku" highlight; no UI, no network. */
namespace DominonlineWeeklyCupProtocol
{
 /** Parses a summary object. False on a malformed reply (the caller keeps the previous state). */
 DOMINONLINE_API bool Parse(const TSharedPtr<FJsonObject>& Summary,FDominonlineWeeklyCup& Out);
 /** Reads the optional "weekly_cup" key of a get_tournaments reply. Absent key: disabled, true. */
 DOMINONLINE_API bool ParseFromList(const FString& Json,FDominonlineWeeklyCup& Out);
 DOMINONLINE_API bool IsWeeklyCupKey(const FString& TournamentKey);
 /** The card to show: a running cup I am in (or any running cup), else the open one, else the last result. */
 DOMINONLINE_API const FDominonlineWeeklyCupCard* Featured(const FDominonlineWeeklyCup& Cup);
 DOMINONLINE_API bool CanJoin(const FDominonlineWeeklyCup& Cup,const FDateTime& Now);
 DOMINONLINE_API bool CanLeave(const FDominonlineWeeklyCup& Cup,const FDateTime& Now);
 /** Worth a home/tournament-screen highlight: running, entered, starting within 3 days, or I just won. */
 DOMINONLINE_API bool ShouldHighlight(const FDominonlineWeeklyCup& Cup,const FDateTime& Now);
 /** "Şənbə 20:00" in Baku time (UTC+4, no DST). */
 DOMINONLINE_API FString BakuTime(const FString& Utc);
 /** "2 gün 3 saat", "3 saat 10 dəq", "45 dəq"; empty when the moment has passed. */
 DOMINONLINE_API FString Countdown(const FString& Utc,const FDateTime& Now);
 /** One short line for a banner. */
 DOMINONLINE_API FString Headline(const FDominonlineWeeklyCup& Cup,const FDateTime& Now);
 /** The player's own situation, kind and specific. */
 DOMINONLINE_API FString StateLine(const FDominonlineWeeklyCupCard& Card,const FDateTime& Now);
}
