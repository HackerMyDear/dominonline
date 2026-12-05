#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "DominonlineAccountServices.h"
#include "DominonlineAccountTypes.h"
#include "DominoSeason.generated.h"

class UDominonlineAccountSubsystem;
class UDominoSeasonWidget;
struct FDominonlineCosmeticItem;

/**
 * Data-driven cosmetic seasons (Novruz 2027 first). Server: supabase/migrations/20261202300000_novruz_season.sql
 * (get_season_status / claim_season_rewards). Cosmetics only: nothing here changes match rules or coins.
 *
 * Wiring the RPCs needs two request kinds the account layer owns. Once the main session adds
 * EDominonlineAccountRequest::SeasonStatus / SeasonClaim (endpoints /rest/v1/rpc/get_season_status and
 * /rest/v1/rpc/claim_season_rewards) and lets SendDailyRequest pass them, flip this to 1.
 */
#ifndef DOMINO_SEASON_ACCOUNT_KINDS
#define DOMINO_SEASON_ACCOUNT_KINDS 1
#endif

struct DOMINONLINE_API FDominoSeasonReward
{
	bool bPremium = false;
	int32 Tier = 0;
	FString ItemKey, DisplayName, Category, Rarity;
	bool bReached = false, bClaimed = false;
};

struct DOMINONLINE_API FDominoSeasonStage
{
	int32 Stage = 0;
	int64 Target = 0;
	FString Title, ItemKey, DisplayName;
	bool bReached = false, bClaimed = false;
};

struct DOMINONLINE_API FDominoSeasonChapter
{
	FString Key, Title;
	FDateTime StartsAt;
};

/** A main-menu cafe decoration ("snowfall", "yolka", "garland"...) that shows once Stage community stages are filled. */
struct DOMINONLINE_API FDominoSeasonCafeDecor
{
	FString Key;
	int32 Stage = 0;
};

struct DOMINONLINE_API FDominoSeasonStatus
{
	FDateTime ServerTime;
	/** Client UTC clock when the status was parsed: lets ServerNow() advance a stale ServerTime. */
	FDateTime ReceivedAtUtc;
	bool bHasSeason = false;
	FString SeasonKey, Title, Subtitle, PremiumItemKey, MusicCue;
	FDateTime StartsAt, EndsAt, ClaimUntil;
	bool bEarning = false, bBonusToday = false, bHasPremiumPrice = false;
	int32 TierXp = 0, MaxTier = 0, BonusWeekday = 0, BonusMultiplier = 1;
	int64 PremiumPrice = 0;
	FLinearColor Primary = FLinearColor::FromSRGBColor(FColor(127, 181, 72));
	FLinearColor Accent = FLinearColor::FromSRGBColor(FColor(200, 53, 43));
	TArray<FDominoSeasonChapter> Chapters;
	// Optional theme data (Yeni il 2027 first): a menu countdown, a win flourish, cafe decorations, community title.
	bool bHasCountdown = false;
	FDateTime CountdownAt;
	FString WinFlourishKey, CommunityTitle;
	TArray<FDominoSeasonCafeDecor> CafeDecor;
	// Player
	bool bGuest = false, bPremium = false, bPlayed = false;
	int32 Xp = 0, Tier = 0, Matches = 0, Wins = 0, TodayMatchXp = 0, DailyMatchXpCap = 0;
	TArray<FDominoSeasonReward> Rewards;
	// Community goal ("kafeni birlikdə bərpa edək")
	int64 CommunityProgress = 0;
	TArray<FDominoSeasonStage> Stages;
	// Shown off-season.
	FString NextSeasonKey, NextTitle;
	FDateTime NextStartsAt;
	bool bHasNext = false;
};

namespace DominoSeasonProtocol
{
	DOMINONLINE_API bool ParseStatus(const FString& Json, FDominoSeasonStatus& Out);
	/** claim_season_rewards: {"granted":[...],"status":{...}} or {"error":"..."}. */
	DOMINONLINE_API bool ParseClaim(const FString& Json, TArray<FString>& OutGranted, FDominoSeasonStatus& OutStatus, FString& OutError);
	/** Authored English message for a server error code (translated by DominoText). */
	DOMINONLINE_API FString ErrorText(const FString& Code);
}

namespace DominoSeason
{
	/** 0..1 progress inside the current tier; 1 at the last tier. */
	DOMINONLINE_API float TierFraction(const FDominoSeasonStatus& Status);
	DOMINONLINE_API int32 XpToNextTier(const FDominoSeasonStatus& Status);
	DOMINONLINE_API int32 ClaimableCount(const FDominoSeasonStatus& Status);
	/** Chapter whose start is the latest one at or before Now (the four çərşənbə weeks, then the holiday). */
	DOMINONLINE_API const FDominoSeasonChapter* CurrentChapter(const FDominoSeasonStatus& Status, const FDateTime& Now);
	/** Whole days until the season stops earning (0 on the last day, -1 when it already stopped). */
	DOMINONLINE_API int32 DaysLeft(const FDominoSeasonStatus& Status, const FDateTime& Now);
	/** How many community stages are filled: the main-menu cafe can hang one more decoration per stage. */
	DOMINONLINE_API int32 CafeDecorLevel(const FDominoSeasonStatus& Status);
	/** 0..1 toward the next unfilled community stage. */
	DOMINONLINE_API float CommunityFraction(const FDominoSeasonStatus& Status);
	/** Next reward on either track the player has not reached yet. */
	DOMINONLINE_API const FDominoSeasonReward* NextReward(const FDominoSeasonStatus& Status, bool bPremium);

	/** Server clock now: ServerTime advanced by the client time passed since the status arrived. */
	DOMINONLINE_API FDateTime ServerNow(const FDominoSeasonStatus& Status);
	/** Seconds until theme.countdown_at when it is at most WindowSeconds away; -1 otherwise. */
	DOMINONLINE_API int64 CountdownSecondsLeft(const FDominoSeasonStatus& Status, const FDateTime& Now, int64 WindowSeconds = 86400);
	/** "HH:MM:SS" for a non-negative number of seconds. */
	DOMINONLINE_API FString CountdownClock(int64 Seconds);
	/**
	 * Main-menu banner for the countdown: "New Year in 03:12:45" during the last day, "Happy New Year!" for the
	 * first hour after it, empty otherwise. Already translated.
	 */
	DOMINONLINE_API FText CountdownBanner(const FDominoSeasonStatus& Status, const FDateTime& Now);
	/** Cafe decoration keys to show now: every theme.cafe_decor entry whose stage is filled (stage 0 = whole season). */
	DOMINONLINE_API TArray<FString> ActiveCafeDecor(const FDominoSeasonStatus& Status);
	/** Effect to play on a won match while the season earns ("fireworks"), empty otherwise. */
	DOMINONLINE_API FString WinFlourish(const FDominoSeasonStatus& Status);
	/** "Tuesday bonus: x2 XP" / "Sunday bonus: x2 XP" / "Bonus day: x2 XP" for today, empty when no bonus. Translated. */
	DOMINONLINE_API FString BonusDayText(const FDominoSeasonStatus& Status);
	/** Section title of the community goal: theme.community_title, else the default "Let's restore the cafe together". */
	DOMINONLINE_API FText CommunityTitle(const FDominoSeasonStatus& Status);

	/** Seasonal cosmetic helpers read item metadata written by the season migration. */
	DOMINONLINE_API bool IsSeasonItem(const FDominonlineCosmeticItem& Item);
	DOMINONLINE_API bool TintFor(const FDominonlineCosmeticItem& Item, FLinearColor& OutTint);
	/**
	 * Seasonal drinks and snacks draw with an existing table-prop mesh until their own art lands.
	 * Returns the base table-prop key from metadata.base_mesh (only keys DominoTableProps knows).
	 */
	DOMINONLINE_API bool BaseTablePropKey(const FDominonlineCosmeticItem& Item, FString& OutBaseKey);
	/** Pattern key of a tile back (Novruz: "su", "od", "yel", "torpaq", "qizil", "birlik"; Yeni il: "qar", "chelenk",
	 *  "fishenq", "qizil_gece", "birlik_chelenk"), empty otherwise. */
	DOMINONLINE_API FString TileBackPattern(const FDominonlineCosmeticItem& Item);
}

UENUM(BlueprintType)
enum class EDominoSeasonState : uint8 { Idle, Loading, Ready, Claiming, Error, Unwired };

DECLARE_MULTICAST_DELEGATE(FDominoSeasonChanged);

/** Fetches and claims the running season. Requests go through a sender so tests and the account bridge plug in. */
UCLASS()
class DOMINONLINE_API UDominoSeasonSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	/** bClaim false = get_season_status, true = claim_season_rewards. Body is always "{}". */
	using FSender = TFunction<TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>(bool bClaim, FDominonlineHttpCompletion Completion)>;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void SetSender(FSender InSender);
	bool HasSender() const { return (bool)Sender; }
	void Refresh();
	void Claim();
	void ShowSeason();
	void HideSeason();

	const FDominoSeasonStatus& GetStatus() const { return Status; }
	EDominoSeasonState GetState() const { return State; }
	const FString& GetMessage() const { return Message; }
	const TArray<FString>& GetLastGranted() const { return LastGranted; }
	bool IsBusy() const { return State == EDominoSeasonState::Loading || State == EDominoSeasonState::Claiming; }
	bool CanClaim() const;

	FDominoSeasonChanged OnSeasonChanged;

#if WITH_DEV_AUTOMATION_TESTS
	void InstallAccountForTest(UDominonlineAccountSubsystem* InAccount);
	void SetStatusForTest(const FDominoSeasonStatus& InStatus) { Status = InStatus; SetState(EDominoSeasonState::Ready); }
#endif

private:
	UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
	UPROPERTY(Transient) TObjectPtr<UDominoSeasonWidget> Presentation;
	FSender Sender;
	FDominoSeasonStatus Status;
	EDominoSeasonState State = EDominoSeasonState::Idle;
	FString Message;
	TArray<FString> LastGranted;
	uint64 Generation = 0;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request;

	void Send(bool bClaim);
	void Cancel();
	void SetState(EDominoSeasonState Value, const FString& Text = FString());
	void Bind(UDominonlineAccountSubsystem* InAccount);
	void Unbind();
	UFUNCTION() void HandleAccountState(EDominonlineAuthState AuthState);
	UFUNCTION() void HandleProfileRefreshed();
};
