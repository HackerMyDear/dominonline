#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineAccountTypes.h"
#include "DominoActiveMatchSubsystem.generated.h"

class UDominonlineAccountSubsystem;
class UDominoTransportSubsystem;
class UDominoActiveMatchBannerWidget;

struct DOMINONLINE_API FDominoActiveMatchInfo
{
	bool bValid = false;
	FString MatchId;
	FString Mode;   // "quickplay", "friends_vs_bots", or "online"
	FString Status; // Non-terminal match status
	int32 Seat = INDEX_NONE;
};

struct DOMINONLINE_API FDominoActiveMatchHttpResponse
{
	bool bConnected = false;
	int32 StatusCode = 0;
	FString Body;
};

using FDominoActiveMatchHttpCallback = TFunction<void(const FDominoActiveMatchHttpResponse&)>;

class DOMINONLINE_API IDominoActiveMatchTransport
{
public:
	virtual ~IDominoActiveMatchTransport() = default;
	virtual void Send(
		const FString& Method,
		const FString& Path,
		const FString& Body,
		FDominoActiveMatchHttpCallback Callback) = 0;
	virtual void CancelAll() = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDominoActiveMatchChanged);

/**
 * Checks GET /my-active-match when the player is signed in on the main menu (and on
 * foreground resume) so a player whose app was killed mid-match can return to their seat
 * with one tap or dismiss/leave the match cleanly.
 */
UCLASS()
class DOMINONLINE_API UDominoActiveMatchSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	bool HasActiveMatch() const { return ActiveMatch.bValid; }
	const FDominoActiveMatchInfo& GetActiveMatch() const { return ActiveMatch; }
	bool IsBusy() const { return bRejoinPending || bLeaveInFlight; }
	bool IsCheckInFlight() const { return bCheckInFlight; }
	FString GetStatusMessage() const;

	void RequestCheck(bool bForce = false);
	bool RejoinActiveMatch();
	void DismissActiveMatch();
	/** Records an intentional local leave so the banner does not flash while the leave POST finishes. */
	void MarkMatchDismissed(const FString& InMatchId);

	static bool ParseActiveMatchResponse(
		int32 StatusCode,
		const FString& Json,
		FDominoActiveMatchInfo& OutInfo,
		bool& OutHasActive);

	UPROPERTY(BlueprintAssignable)
	FDominoActiveMatchChanged OnChanged;

#if WITH_DEV_AUTOMATION_TESTS
	void InstallTestTransport(
		TSharedRef<IDominoActiveMatchTransport> InTransport,
		TFunction<bool(const FString& /*MatchId*/, const FString& /*Mode*/)> InRejoinHook = nullptr);
	void SetTestMenuReady(bool bReady, bool bOnMenu);
	void HandleForegroundForTest();
	void TickForTest();
#endif

private:
	static constexpr double MinCheckIntervalSeconds = 3.0;
	static constexpr double StatusMessageDurationSeconds = 6.0;

	UPROPERTY(Transient)
	TObjectPtr<UDominonlineAccountSubsystem> Account;

	UPROPERTY(Transient)
	TObjectPtr<UDominoTransportSubsystem> Transport;

	UPROPERTY(Transient)
	TObjectPtr<UDominoActiveMatchBannerWidget> BannerWidget;

	TSharedPtr<IDominoActiveMatchTransport> HttpTransport;
	FTSTicker::FDelegateHandle TickerHandle;
	FDelegateHandle ForegroundHandle;

	FDominoActiveMatchInfo ActiveMatch;
	FString CurrentOwner;
	FString DismissedMatchId;
	FString StatusMessage;
	double StatusMessageUntil = 0.0;
	double LastCheckSeconds = -100.0;
	uint64 RequestGeneration = 0;

	bool bShuttingDown = false;
	bool bCheckInFlight = false;
	bool bLeaveInFlight = false;
	bool bRejoinPending = false;
	bool bPendingCheck = false;
	bool bWasOnMainMenu = false;

#if WITH_DEV_AUTOMATION_TESTS
	bool bUseTestMenuOverride = false;
	bool bTestAccountReady = false;
	bool bTestOnMainMenu = false;
	TFunction<bool(const FString&, const FString&)> TestRejoinHook;
#endif

	UFUNCTION()
	void HandleAccountState(EDominonlineAuthState NewState);

	void HandleApplicationForeground();
	bool HandleTick(float DeltaSeconds);
	void EvaluateState();
	bool IsAccountReady() const;
	bool IsOnMainMenu() const;
	bool IsTransportIdle() const;
	void CancelRequests();
	void ClearState();
	void SetTransientStatus(const FString& Message);
	void UpdateBannerVisibility();
	void HideBanner();
	void HandleCheckResponse(uint64 Gen, const FDominoActiveMatchHttpResponse& Response);
	void HandleLeaveResponse(uint64 Gen, const FDominoActiveMatchHttpResponse& Response);
};
