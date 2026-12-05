// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominoQuickPlaySubsystem.generated.h"

class UDominonlineAccountSubsystem;
class UDominoTransportSubsystem;

UENUM(BlueprintType)
enum class EDominoQuickPlayState : uint8
{
	Idle = 0,
	Joining,
	Searching,
	Cancelling,
	Matched,
	Failed,
};

struct DOMINONLINE_API FDominoQuickPlayHttpResponse
{
	bool bConnected = false;
	int32 StatusCode = 0;
	FString Body;
};

using FDominoQuickPlayHttpCallback = TFunction<void(const FDominoQuickPlayHttpResponse&)>;

class DOMINONLINE_API IDominoQuickPlayTransport
{
public:
	virtual ~IDominoQuickPlayTransport() = default;
	virtual void Send(
		const FString& Method,
		const FString& Url,
		const FString& AccessToken,
		const FString& Body,
		FDominoQuickPlayHttpCallback Callback) = 0;
	virtual void CancelAll() = 0;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FDominoQuickPlayStateChanged, EDominoQuickPlayState, const FString&);

/**
 * Wave 4 (G14) Quick Play matchmaking client following Contract A:
 * POST /quickplay/join -> poll GET /quickplay/status?ticket=<id> every 2s -> join existing online room on matched.
 */
UCLASS()
class DOMINONLINE_API UDominoQuickPlaySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr double PollIntervalSeconds = 2.0;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Available when enabled locally and by the Worker. */
	bool IsQuickPlayAvailable() const;
	bool IsSearchingOrJoining() const { return State == EDominoQuickPlayState::Joining || State == EDominoQuickPlayState::Searching; }
	EDominoQuickPlayState GetState() const { return State; }
	int32 GetWaitedSeconds() const { return WaitedSeconds; }
	const FString& GetTicketId() const { return TicketId; }
	const FString& GetMatchedRoomId() const { return MatchedRoomId; }
	const FString& GetStatusMessage() const { return StatusMessage; }
	const TArray<int32>& GetActiveBotSeats() const { return ActiveBotSeats; }
	bool IsServerDisabled404() const { return bServerDisabled404; }
	void ApplyAvailabilityStatus(int32 HttpStatus)
	{
		if (HttpStatus == 404 || HttpStatus == 200) bServerDisabled404 = HttpStatus == 404;
	}

	/** True when < 2 humans participated in the active Quick Play match (Contract A: no rating/coins). */
	bool IsBotOnlyNoRewardMatch() const { return ActiveBotSeats.Num() >= 3; }
	static bool IsBotOnlyNoRewardMatch(const TArray<int32>& BotSeats) { return BotSeats.Num() >= 3; }

	bool StartQuickPlay();
	void CancelQuickPlay();
	/** The match was found but the room connection then failed for good: show the error instead of staying on "Connecting". */
	void FailMatchedJoin(const FString& Message);
	void ResetToIdle();

	FDominoQuickPlayStateChanged OnStateChanged;

#if WITH_DEV_AUTOMATION_TESTS
	void InstallTestTransport(
		TSharedRef<IDominoQuickPlayTransport> InTransport,
		const FString& InBaseUrl,
		const FString& InAccessToken,
		TFunction<void(const FString& /*BaseUrl*/, const FString& /*RoomId*/, const FString& /*Token*/)> InJoinHook = nullptr);
	void TickForTest(double DeltaSeconds);
	void ResetServerDisabledForTest() { bServerDisabled404 = false; }
#endif

private:
	EDominoQuickPlayState State = EDominoQuickPlayState::Idle;
	FString TicketId;
	FString MatchedRoomId;
	FString StatusMessage;
	FString ActiveBaseUrl;
	FString ActiveAccessToken;
	TArray<int32> ActiveBotSeats;
	int32 WaitedSeconds = 0;
	double SearchStartedSeconds = 0.0;
	double RefreshDeadline = 0.0;
	FString RejectedToken;
	FSimpleDelegate RetryAfterRefresh;
	bool bRefreshedRequest = false;
	double TimeSinceLastPoll = 0.0;
	bool bPollInFlight = false;
	bool bServerDisabled404 = false;
	uint64 RequestGeneration = 0;

	TSharedPtr<IDominoQuickPlayTransport> Transport;
	FTSTicker::FDelegateHandle PollTickerHandle;

#if WITH_DEV_AUTOMATION_TESTS
	FString TestBaseUrlOverride;
	FString TestAccessTokenOverride;
	TFunction<void(const FString&, const FString&, const FString&)> TestJoinHook;
#endif

	void SetState(EDominoQuickPlayState NewState, const FString& NewMessage = FString());
	void StartTicker();
	void StopTicker();
	bool HandleTick(float DeltaTime);
	void SendJoinRequest();
	void SendCancelRequest();
	void SendStatusPoll();
	bool HandleUnauthorized(const FDominoQuickPlayHttpResponse& Response, FSimpleDelegate Retry);
	void FailSearch(const FString& Message);
	void HandleJoinResponse(uint64 Gen, const FDominoQuickPlayHttpResponse& Response);
	void HandleStatusResponse(uint64 Gen, const FDominoQuickPlayHttpResponse& Response);
	void HandleCancelResponse(uint64 Gen, const FDominoQuickPlayHttpResponse& Response);
	void CompleteMatchJoin(const FString& RoomId, const TArray<int32>& BotSeats);
	bool ResolveCredentials(FString& OutBaseUrl, FString& OutAccessToken, FString& OutError) const;
};
