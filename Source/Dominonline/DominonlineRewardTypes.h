#pragma once
#include "CoreMinimal.h"
#include "DominonlineRewardTypes.generated.h"

UENUM(BlueprintType)
enum class EDominonlineRewardState : uint8 { Idle, LoadingEvent, Pending, Claiming, Claimed, Error };
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineRewardEvent
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString EventId;
    UPROPERTY(BlueprintReadOnly) FString MatchId;
    UPROPERTY(BlueprintReadOnly) FString UserId;
    UPROPERTY(BlueprintReadOnly) FString Outcome;
    UPROPERTY(BlueprintReadOnly) int64 XPAmount=0;
    UPROPERTY(BlueprintReadOnly) int64 NormalCoins=0;
    UPROPERTY(BlueprintReadOnly) int64 RewardedTotalCoins=0;
    UPROPERTY(BlueprintReadOnly) bool bEnabled=false;
    UPROPERTY(BlueprintReadOnly) bool bAdAvailable=false;
};
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineRewardResult
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString EventId;
    UPROPERTY(BlueprintReadOnly) FString MatchId;
    UPROPERTY(BlueprintReadOnly) FString Outcome;
    UPROPERTY(BlueprintReadOnly) int64 XPGained=0;
    UPROPERTY(BlueprintReadOnly) int64 CoinsGained=0;
    UPROPERTY(BlueprintReadOnly) int64 TotalXP=0;
    UPROPERTY(BlueprintReadOnly) int64 CoinBalance=0;
    UPROPERTY(BlueprintReadOnly) int32 LevelBefore=1;
    UPROPERTY(BlueprintReadOnly) int32 Level=1;
    UPROPERTY(BlueprintReadOnly) bool bLevelUp=false;
    UPROPERTY(BlueprintReadOnly) bool bDuplicate=false;
};
namespace DominonlineRewardProtocol
{
 DOMINONLINE_API bool ValidId(const FString& Id);
 DOMINONLINE_API FString LookupBody(const FString& MatchId);
 DOMINONLINE_API FString ClaimBody(const FString& EventId,bool bRewarded);
 DOMINONLINE_API bool ParseEvent(const FString& Json,const FString& OwnUser,const FString& MatchId,FDominonlineRewardEvent& Event);
 DOMINONLINE_API bool ParseResult(const FString& Json,const FString& OwnUser,const FDominonlineRewardEvent& Event,FDominonlineRewardResult& Result);
 DOMINONLINE_API FString SafeError(int32 Status,const FString& Json);
}
