#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineAccountServices.h"
#include "DominonlineAdProvider.h"
#include "DominoInterstitialPolicy.h"
#include "DominonlineAdsSubsystem.generated.h"

class UDominonlineAccountSubsystem;
class IHttpRequest;

/** Rewarded-ad offers. The server picks every coin amount (ADS_PLAN.md). */
enum class EDominonlineAdPlacement : uint8
{
	/** 25 → 50 → 75 coins, three times per Baku day. */
	FreeCoins,
	/** Today's daily bonus once more, after it was collected. */
	DailyDouble,
};

/** Where the current rewarded-ad request is. */
enum class EDominonlineRewardedAdState : uint8
{
	Idle,
	/** Asking the server for a grant. */
	Starting,
	/** Waiting for the SDK to load an ad. */
	Loading,
	Showing,
	/** Ad watched; waiting for the server to confirm Google's callback. */
	Verifying,
	/** Coins credited: GetLastGrantedCoins(). */
	Granted,
	/** Ad watched but the server has not confirmed yet; the coins arrive on their own. */
	Pending,
	/** See GetMessage(). */
	Failed,
};

/** Today's rewarded-ad offers as the server reports them. */
struct FDominonlineAdStatus
{
	bool bValid = false;
	/** Baku date, YYYY-MM-DD. */
	FString Day;
	int32 FreeCoinsUsed = 0;
	int32 FreeCoinsLimit = 0;
	/** Coins for each free-coins ad today, in order (25, 50, 75). */
	TArray<int64> FreeCoinsLadder;
	/** Coins the next free-coins ad pays, or 0 when today's limit is reached. */
	int64 NextFreeCoins = 0;
	/** Today's bonus was collected and not yet doubled. */
	bool bDailyDoubleAvailable = false;
	bool bDailyDoubleDone = false;
	/** Coins the daily double pays (today's bonus), or 0. */
	int64 DailyDoubleCoins = 0;
};

namespace DominonlineAdsProtocol
{
	DOMINONLINE_API const TCHAR* PlacementKey(EDominonlineAdPlacement Placement);
	DOMINONLINE_API FString BeginBody(EDominonlineAdPlacement Placement);
	DOMINONLINE_API FString ResultBody(const FString& GrantId);
	DOMINONLINE_API bool ParseStatus(const FString& Json, FDominonlineAdStatus& Out);
	/** A new grant: its id and the coins it will pay. On refusal returns false with the server's code in OutError. */
	DOMINONLINE_API bool ParseBegin(const FString& Json, FString& OutGrantId, int64& OutCoins, FString& OutError);
	/** OutStatus is pending, granted, rejected or expired. */
	DOMINONLINE_API bool ParseResult(const FString& Json, const FString& ExpectedGrantId, FString& OutStatus, int64& OutCoins);
	/** Authored English for DominoText for a server refusal code. */
	DOMINONLINE_API const TCHAR* RefusalMessage(const FString& Code);
}

/**
 * Google AdMob ads (Android): rewarded "free coins" and "daily bonus x2", and a
 * full-screen ad between computer matches. Coins come only from the server after
 * Google's signed server-side verification callback; the client never reports a watch.
 */
UCLASS()
class DOMINONLINE_API UDominonlineAdsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The platform has an ad SDK (Android). False in the editor and on Windows. */
	bool IsSupported() const;
	/** Rewarded ads need a signed-in account: coins live on the server. */
	bool CanEarnCoins() const;
	/** Reloads today's offers. Panels call it when they open and after the daily bonus is collected. */
	void RefreshStatus();
	const FDominonlineAdStatus& GetStatus() const { return Status; }

	/** Starts a rewarded ad for the placement. Ignored while one is in progress. */
	void ShowRewarded(EDominonlineAdPlacement Placement);
	bool IsRewardedBusy() const;
	EDominonlineRewardedAdState GetRewardedState() const { return RewardedState; }
	EDominonlineAdPlacement GetActivePlacement() const { return ActivePlacement; }
	/** Coins credited by the last Granted request. */
	int64 GetLastGrantedCoins() const { return LastGrantedCoins; }
	/** Authored English for DominoText (DominoTextCatalogAds.inl), or empty. */
	const FString& GetMessage() const { return Message; }

	/**
	 * Call once when the player leaves a finished computer match (Play again or Main menu).
	 * Runs Continue at once, or after a full-screen ad closes when one is due. Never call it for online,
	 * tournament or friend-room matches.
	 */
	void RunAfterComputerMatch(TFunction<void()> Continue);
	bool IsFullscreenAdShowing() const;

	/** EEA/UK players must be able to change ad consent: show a settings button while this is true. */
	bool IsPrivacyOptionsRequired() const;
	void ShowPrivacyOptions();
	/**
	 * Re-evaluates consent after UMP Privacy Options changes: syncs Firebase Analytics consent,
	 * discards cached ad readiness flags from prior consent, and reloads fresh ads when allowed.
	 */
	void ReevaluateConsent(bool bCanRequestAds);

	/** Bumps on every change so panels can repaint. */
	int32 GetRevision() const { return Revision; }
	FSimpleMulticastDelegate OnAdsChanged;

#if WITH_DEV_AUTOMATION_TESTS
	void InstallForTest(UDominonlineAccountSubsystem* InAccount, TSharedRef<IDominonlineAdProvider> InProvider, const FString& InPacingPath, int64 InNowUnix);
	void SetNowForTest(int64 InNowUnix) { TestNowUnix = InNowUnix; }
	void TickForTest(float DeltaSeconds) { Tick(DeltaSeconds); }
	const FString& GetGrantIdForTest() const { return GrantId; }
#endif

private:
	static constexpr float LoadTimeoutSeconds = 12.f;
	static constexpr float VerifyTimeoutSeconds = 20.f;
	static constexpr float PollSeconds = 1.5f;
	static constexpr float LateCheckSeconds = 30.f;
	static constexpr int32 LateChecks = 4;

	UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
	TSharedPtr<IDominonlineAdProvider> Provider;
	FDominonlineAdStatus Status;
	FString Message;
	int32 Revision = 0;

	EDominonlineRewardedAdState RewardedState = EDominonlineRewardedAdState::Idle;
	EDominonlineAdPlacement ActivePlacement = EDominonlineAdPlacement::FreeCoins;
	FString GrantId;
	int64 GrantCoins = 0;
	int64 LastGrantedCoins = 0;
	bool bEarned = false;
	bool bRewardedLoaded = false;
	bool bInterstitialLoaded = false;
	bool bInterstitialShowing = false;
	bool bStatusDirty = false;
	bool bProviderStarted = false;
	TFunction<void()> AfterInterstitial;

	double Clock = 0.;
	double StateSince = 0.;
	double NextPollAt = 0.;
	double NextStatusTryAt = 0.;
	/** When a rewarded ad closed without its reward, or -1. */
	double ClosedAt = -1.;
	double InterstitialSince = 0.;
	int32 LateChecksLeft = 0;
	FTSTicker::FDelegateHandle TickHandle;

	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request;
	uint32 RequestTicket = 0;
	bool bRequestInFlight = false;
	double RequestSince = 0.;
	/** The account the status and grant belong to. */
	FString OwnerUserId;

	FString PacingPath;
	int64 TestNowUnix = 0;

	void BindProvider();
	void StartProvider();
	int64 NowUnix() const;
	bool Tick(float DeltaSeconds);
	void Changed(const FString& NewMessage);
	void Changed() { Changed(Message); }
	void SetRewardedState(EDominonlineRewardedAdState NewState, const FString& NewMessage);
	void Fail(const FString& NewMessage) { SetRewardedState(EDominonlineRewardedAdState::Failed, NewMessage); }
	void Send(EDominonlineAccountRequest Kind, const FString& Body, TFunction<void(UDominonlineAdsSubsystem&, const FDominonlineHttpResult&)> Handler);
	void CancelRequest();
	void TryRefreshStatus();
	void ShowLoadedRewarded();
	void PollGrant();
	void HandleProviderEvent(EDominonlineAdEvent Event);
	void FinishInterstitial();
	UFUNCTION() void HandleAccountState(EDominonlineAuthState State);
};
