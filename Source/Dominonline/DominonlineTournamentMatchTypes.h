#pragma once
#include "CoreMinimal.h"
#include "DominonlineTournamentTypes.h"
#include "DominonlineTournamentMatchTypes.generated.h"

/** Read-only identifiers. Possessing these UUIDs never authorizes result writes. */
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineTournamentGameContext
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) bool IsTournamentMatch=false;
 UPROPERTY(BlueprintReadOnly) FString TournamentId;
 UPROPERTY(BlueprintReadOnly) FString TournamentMatchId;
 UPROPERTY(BlueprintReadOnly) FString TeamMode;
 UPROPERTY(BlueprintReadOnly) FString ParticipantA;
 UPROPERTY(BlueprintReadOnly) FString ParticipantB;
 UPROPERTY(BlueprintReadOnly) FString TeamA;
 UPROPERTY(BlueprintReadOnly) FString TeamB;
 UPROPERTY(BlueprintReadOnly) FString AuthoritativeSessionReference;
 UPROPERTY(BlueprintReadOnly) FString MatchInstanceId;
 UPROPERTY(BlueprintReadOnly) FString ServerResultReference;
 UPROPERTY(BlueprintReadOnly) int32 RoundNumber=0;
 UPROPERTY(BlueprintReadOnly) int32 MatchNumber=0;
 bool IsValid() const;
};
struct DOMINONLINE_API FDominonlineTournamentResultReceipt
{
 bool Accepted=false,Conflict=false,Duplicate=false;
 FString MatchId,TournamentId,Session,Reference,WinnerParticipant,WinnerTeam,Reason,TournamentStatus;
};
namespace DominonlineTournamentMatchProtocol
{
 DOMINONLINE_API bool ParseMatch(const TSharedPtr<class FJsonObject>& Object,FDominonlineTournamentMatch& Out);
 DOMINONLINE_API bool ParseResult(const FString& Json,const FDominonlineTournamentGameContext& Expected,FDominonlineTournamentResultReceipt& Out);
 DOMINONLINE_API FDominonlineTournamentGameContext Context(const FDominonlineTournament& Tournament,const FDominonlineTournamentMatch& Match);
 DOMINONLINE_API const FDominonlineTournamentMatch* NextMatch(const FDominonlineTournamentDetails& Details);
 DOMINONLINE_API TArray<int32> Rounds(const FDominonlineTournamentDetails& Details);
 DOMINONLINE_API FString OwnState(const FDominonlineTournamentDetails& Details);
 DOMINONLINE_API FString MatchState(const FDominonlineTournamentMatch& Match);
 DOMINONLINE_API FString SideLabel(const FDominonlineTournamentDetails& Details,const FString& Participant,const FString& Team);
}
