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
struct DOMINONLINE_API FDominonlineOfflineMatchFinish
{
    bool bFinished = false;
    bool bDuplicate = false;
    FString MatchId;
    bool bWon = false;
    bool bRewarded = false;
    FString RewardEventId;
    int32 PaidToday = 0;
    int32 DailyPaidLimit = 15;
};

namespace DominonlineRewardProtocol
{
 DOMINONLINE_API bool ValidId(const FString& Id);
 DOMINONLINE_API FString LookupBody(const FString& MatchId);
 DOMINONLINE_API FString ClaimBody(const FString& EventId,bool bRewarded);
 DOMINONLINE_API FString OfflineFinishBody(const FString& MatchId,bool bWon);
 DOMINONLINE_API bool ParseEvent(const FString& Json,const FString& OwnUser,const FString& MatchId,FDominonlineRewardEvent& Event);
 DOMINONLINE_API bool ParseResult(const FString& Json,const FString& OwnUser,const FDominonlineRewardEvent& Event,FDominonlineRewardResult& Result);
 DOMINONLINE_API bool ParseOfflineBegin(const FString& Json,FString& OutMatchId);
 DOMINONLINE_API bool ParseOfflineFinish(const FString& Json,FDominonlineOfflineMatchFinish& Out);
 DOMINONLINE_API FString SafeError(int32 Status,const FString& Json);
}

#if WITH_EDITOR && !UE_BUILD_SHIPPING
/** Editor-only result fixtures. These are presentation inputs, never economy events. */
enum class EDominonlineRewardPreviewKind : uint8
{
	Victory,
	Defeat,
	LevelUp
};

struct FDominonlineRewardPreviewData
{
	bool bVictory = true;
	bool bLevelUp = false;
	int32 PlayerScore = 107;
	int32 OpponentScore = 88;
	int32 LevelBefore = 1;
	int32 LevelAfter = 1;
	int64 LevelStartXPBefore = 0;
	int64 XPBefore = 0;
	int64 NextLevelXPBefore = 100;
	int64 XPGained = 50;
	int64 TotalXPAfter = 50;
	int64 LevelStartXPAfter = 0;
	int64 NextLevelXP = 100;
	int64 CoinsGained = 20;
	int64 XPRemainingToNextLevel = 50;
	float ProgressToNextLevel = 0.5f;
};

namespace DominonlineRewardPreview
{
	DOMINONLINE_API FDominonlineRewardPreviewData Build(EDominonlineRewardPreviewKind Kind);
}
#endif
