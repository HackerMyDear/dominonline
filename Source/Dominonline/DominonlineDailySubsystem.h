#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineAccountServices.h"
#include "DominonlineDailySubsystem.generated.h"

class UDominonlineAccountSubsystem;
class IHttpRequest;

struct FDominonlineDailyTask
{
	FString Key;
	int32 Target = 0;
	int64 Coins = 0;
	bool bClaimed = false;
};

/** Today's daily bonus, tasks and claimed achievement coins, as the server reports them. */
struct FDominonlineDailyStatus
{
	bool bValid = false;
	FString Day;
	bool bClaimedToday = false;
	/** Ladder day (1-7) claimed today, or the one the next claim pays. */
	int32 StreakDay = 1;
	TArray<int64> Ladder;
	TArray<FDominonlineDailyTask> Tasks;
	TSet<FString> AchievementsClaimed;
};

/** Online team rating; only matches between four signed-in players count. */
struct FDominonlineRating
{
	bool bValid = false;
	int32 Rating = 1000;
	int32 Matches = 0;
	int32 Wins = 0;
	/** bronze, silver, gold, platinum or master. */
	FString League;
	/** Place among rated players, or 0 before the first rated match. */
	int32 Rank = 0;
};

namespace DominonlineDailyProtocol
{
	DOMINONLINE_API bool ParseRating(const FString& Json, FDominonlineRating& Out);
	/** Authored English league name for DominoText. */
	DOMINONLINE_API const TCHAR* LeagueName(const FString& League);
	DOMINONLINE_API bool ParseStatus(const FString& Json, FDominonlineDailyStatus& Out);
	/** Reads a claim receipt; true for a new claim or a replay of one already made. */
	DOMINONLINE_API bool ParseClaim(const FString& Json, int64& OutCoins, bool& bOutAlreadyClaimed, FString& OutError, bool* OutGraceUsed = nullptr);
	/** Formats a safe user-facing message for a failed claim response (achievement_not_earned, daily_task_not_earned, etc.). */
	DOMINONLINE_API FString FormatClaimError(const FString& Json);
}

/** Daily bonus (seven-day ladder), three daily tasks and achievement coins. Signed-in accounts only. */
UCLASS()
class DOMINONLINE_API UDominonlineDailySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	void Refresh(bool bPreserveMessage = false);
	void ClaimDailyReward();
	void ClaimTask(const FString& Key);
	void ClaimAchievement(const FString& Key);
	bool IsBusy() const { return Request.IsValid(); }
	bool IsAvailable() const;
	const FDominonlineDailyStatus& GetStatus() const { return Status; }
	const FDominonlineRating& GetRating() const { return Rating; }
	/** Authored English for DominoText, or empty. */
	const FString& GetMessage() const { return Message; }
	/** Bumps on every change so panels can repaint. */
	int32 GetRevision() const { return Revision; }
	/** Today's progress for a task key, counted from the play record since the tasks were first seen today. */
	int32 GetTaskProgress(const FString& Key) const;

private:
	UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
	FDominonlineDailyStatus Status;
	FDominonlineRating Rating;
	FString Message;
	void RefreshRating();
	int32 Revision = 0;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request;
	void Changed(const FString& NewMessage = FString());
	void SendClaim(EDominonlineAccountRequest Kind, const FString& Body, const FString& SuccessMessage);
	UFUNCTION() void HandleAccountState(EDominonlineAuthState State);
};
