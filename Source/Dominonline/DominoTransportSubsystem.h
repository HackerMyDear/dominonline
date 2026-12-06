#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "DominoMatchViewModel.h"
#include "DominonlineAccountTypes.h"
#include "DominoTransportSubsystem.generated.h"

class FJsonObject;
class IWebSocket;
class IHttpRequest;
class FDominoMockMatch;
class UDominonlineAccountSubsystem;
struct FDominonlineSession;
struct FDominoOnlineRoom { FString MatchId; int32 Players = 0; bool bResume = false; };

UENUM(BlueprintType)
enum class EDominoTransportMode : uint8
{
	Udp,
	CloudflareWebSocket,
	LocalMock,
};

UENUM(BlueprintType)
enum class EDominoTransportState : uint8
{
	Disconnected,
	Connecting,
	Connected,
	Reconnecting,
	ConnectionFailed,
	AuthenticationExpired,
	MatchRecoveryPending,
	MatchRecovered,
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDominoTransportStateChanged, EDominoTransportState, State, const FText&, Status);
DECLARE_MULTICAST_DELEGATE_OneParam(FDominoProtocolMessageReceived, const TSharedPtr<FJsonObject>&);

/** Optional application WebSocket adapter. It does not replace Unreal's existing UDP/replication path. */
UCLASS()
class DOMINONLINE_API UDominoTransportSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual ~UDominoTransportSubsystem() override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category="Dominonline|Transport")
	EDominoTransportMode GetTransportMode() const { return Mode; }
	UFUNCTION(BlueprintPure, Category="Dominonline|Transport")
	EDominoTransportState GetTransportState() const { return State; }
	UFUNCTION(BlueprintPure, Category="Dominonline|Transport")
	FText GetTransportStatusText() const { return StatusText; }
	UFUNCTION(BlueprintPure, Category="Dominonline|Transport")
	bool ShouldDisplayTransportStatus() const
	{
		return Mode != EDominoTransportMode::Udp ||
			State == EDominoTransportState::ConnectionFailed ||
			State == EDominoTransportState::AuthenticationExpired;
	}

	UPROPERTY(BlueprintAssignable, Category="Dominonline|Transport")
	FDominoTransportStateChanged OnTransportStateChanged;
	FDominoProtocolMessageReceived OnProtocolMessageReceived;
	FDominoRemoteMatchViewChanged OnRemoteMatchViewChanged;
	FDominoRemoteActionLifecycleChanged OnRemoteActionLifecycleChanged;
	const FDominoRemoteMatchView& GetRemoteMatchView() const { return MatchViewModel.GetView(); }
	EDominoRemoteActionLifecycle GetRemoteActionLifecycle() const { return MatchViewModel.GetActionLifecycle(); }
	FString GetDiagnosticMatchId() const { return MatchId; }
    bool RefreshOnlineRooms();
    void CancelOnlineRoomList();
    const TArray<FDominoOnlineRoom>& GetOnlineRooms() const { return OnlineRooms; }
    FText GetOnlineRoomListStatus() const;
    bool IsOnlineRoomListBusy() const { return RoomListRequest.IsValid(); }
    int32 GetOnlineRoomListRevision() const { return RoomListRevision; }
    static bool ParseOnlineRoomList(const FString& Json,TArray<FDominoOnlineRoom>& OutRooms);
#if WITH_DEV_AUTOMATION_TESTS
    void PreviewOnlineRoomsForTest();
#endif
	int64 GetLastAcknowledgedRevision() const { return LastConfirmedAckRevision; }
	int32 GetPendingRequestCount() const;
	FString GetPendingOnlineMoveId() const { return MatchViewModel.GetPendingMoveId(); }
	FString GetLastNetworkErrorCode() const { return LastNetworkErrorCode; }

	/** Native integration seam for a future authenticated client. No production request is made by this subsystem automatically. */
	bool BeginCloudflareConnection(const FString& HttpsBaseUrl, const FString& MatchId, const FString& AccessToken);
	bool BeginOnlineRoom(const FString& HttpsBaseUrl, const FString& InMatchId, const FString& Token, bool bCreate, bool bFriendsVsBots = false, bool bChaos = false);
	/** Rejoins a previously active online/Quick Play/FvB match using the current authenticated session. */
	bool RejoinActiveMatch(const FString& InMatchId, const FString& InMode);
	/** Sends a narrow authenticated JSON request to the configured Worker origin without exposing the token. */
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> SendAuthenticatedWorkerRequest(
		const FString& Method,
		const FString& Path,
		const FString& Body,
		TFunction<void(bool /*bConnected*/, int32 /*StatusCode*/, const FString& /*Body*/)> Completion);
	static constexpr double ForegroundProbeTimeoutSeconds = 5.0;
	/** Connects to a Worker-hosted 2x2 tournament session via /tournament-sessions/<sessionId>/{join,ticket,ws}. */
	bool BeginTournamentSession(const FString& HttpsBaseUrl, const FString& InSessionId, const FString& JoinToken, const FString& EncryptionToken);
	bool IsTournamentSession() const { return !TournamentSessionId.IsEmpty(); }
	static bool ResolveTournamentWorkerUrl(const FString& Host, int32 Port, FString& OutBaseUrl);
	static FString BuildTournamentJoinBody(const FString& JoinToken, const FString& EncryptionToken);
	static FString TournamentSessionToMatchId(const FString& InSessionId);
	FString GetConfiguredOnlineBaseUrl() const;
	bool CanSubmitOnlineAction() const;
	bool SendSocialReaction(uint8 ReactionId);
	bool SendSocialGift(int32 ToSeat, const FString& Item, const FString& ReceiptId);
	/** Sends a rematch offer on the still-open socket of a completed match. */
	bool SendSocialRematch(const FString& RoomId);
	/** True while this client watches a table as a spectator (no seat, no hand). */
	bool IsSpectating() const { return bSpectating && Mode == EDominoTransportMode::CloudflareWebSocket; }
	/** Sends a real backend-v1 leave_match only before a Cloudflare match starts. */
	bool WasFriendsVsBotsCreateUnavailable() const;
	void RequestFriendsVsBotsRewardStatus(TFunction<void(bool)> Completion);
	bool RequestOnlineLobbyLeave(FString& OutError);
	/** Returns true once for an accepted leave_match acknowledgement/event. */
	bool ConsumeOnlineLobbyLeaveConfirmed();
	void TickOnlineRecovery();
	void ReconnectOnline();
	/** A manual retry is available only for transient failures owned by the current account. */
	bool CanRetryOnlineConnection() const;
	bool RetryOnlineConnection();
	int32 GetOnlineRecoveryAttempts() const { return OnlineRecoveryAttempts; }
	bool SubmitAction(int64 ExpectedVersion, const FString& MoveId, const TSharedRef<FJsonObject>& Action, FString& OutError);
	bool SelectRemotePlayTile(int32 TileId, const FString& Side, FString& OutError);
	bool SubmitSelectedRemoteAction(FString& OutError);
	void CancelSelectedRemoteAction();
	bool RetryPendingRemoteActionAfterRecovery(FString& OutError);
	void DisconnectTransport();

	/** Local deterministic protocol fixture. It is rejected in networked worlds. */
	bool StartLocalMock();
	bool AdvanceMockLegalMove();
	bool AdvanceMockPass();
	bool CompleteMockRound();
	bool StartMockNextRound();
	void SimulateMockConnectionLoss();
	bool RecoverLocalMock();
	int32 GetMockTeamForSeat(int32 Seat) const;

private:
    UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
    FString ConnectionOwner;
    void BindAccount(UDominonlineAccountSubsystem* InAccount);
    UFUNCTION() void HandleAccountState(EDominonlineAuthState NewState);
    bool HasCurrentCloudOwner() const;
    const FDominonlineSession* GetOnlineCredentials() const;
    UFUNCTION() void CacheTablePropsFromInventory();
    void TickTableProps();
    FString TablePropsInventoryOwner;
    FDominoTablePropLoadout LocalTableProps;
    int32 LastCloudTablePropsSeat = INDEX_NONE;
    FDominoTablePropLoadout LastCloudTableProps;
    bool bWorkerSupportsTableProps = false;
	bool bWorkerSupportsSocial = false;
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FDominonlineMaster5Accessor;
    friend struct FDominonlineMaster6Accessor;
    friend struct FDominoMaster105TransportAccessor;
    friend struct FDominoAutonomousPerfectionAccessor;
    friend struct FDominoActiveMatchTestAccessor;
    bool bTestCloudSessionActive = false;
    TFunction<void(const FString&)> TestSocketSendHook;
#endif
	EDominoTransportMode Mode = EDominoTransportMode::Udp;
	EDominoTransportState State = EDominoTransportState::Disconnected;
	FText StatusText;
	FString ConnectionStatusKey = TEXT("Disconnected");
	FHttpRequestPtr TicketRequest;
	TSharedPtr<IWebSocket> WebSocket;
	TSharedPtr<FDominoMockMatch> MockMatch;
	FString BaseUrl;
	FString MatchId;
	FString TournamentSessionId;
	FString AccessToken;
	int64 CurrentStateVersion = INDEX_NONE;
	int64 LastConfirmedAckRevision = INDEX_NONE;
	uint64 ConnectionGeneration = 0;
	bool bHasConnected = false;
	bool bRecoveringExistingMatch = false;
	bool bSnapshotRequested = false;
	bool bMockSimulatedConnected = false;
	bool bShuttingDown = false;
	FString ActionStatusKey;
	FString LastNetworkErrorCode;
	bool bOnlineFlow = false;
	bool bOnlineSessionAutoRecover = false;
	bool bRetryRoomAdmission = false;
	bool bFriendsVsBotsRoom = false;
	/** Creating a chaos friend room (one random house rule per round, unrated). */
	bool bChaosRoom = false;
	bool bFvbFriendLogged = false, bFvbStartLogged = false, bFvbEndLogged = false;
	bool bOnlineRoomCreate = false;
	/** "İzlə": watching a full or running table without a seat (server spectator ticket). */
	bool bSpectating = false;
	double OnlineConnectionDeadline = 0;
	/** Next keepalive "ping": the Worker abandons rooms after 3 minutes without client traffic. */
	double NextKeepAlivePing = 0;
	/** Foreground liveness probe deadline; reconnects if no server message arrives in time. */
	double ForegroundProbeDeadline = 0;
	/** Reconnect after the Worker closes a socket whose JWT expired, once the account holds a fresh token. */
	int32 AuthRecoveryAttempts = 0;
	double NextAuthRecovery = 0;
	double OnlineRetryNotBefore = 0;
	FString OnlineConnectionTimeoutCode;
	bool bOnlineLobbyLeaveRequested = false;
	bool bOnlineLobbyLeaveConfirmed = false;
	int32 OnlineRecoveryAttempts = 0;
	double RecoveryStarted = 0, NextRecoveryAttempt = 0, PendingStarted = 0;
	FDelegateHandle NetworkFailureHandle;
	FTSTicker::FDelegateHandle RecoveryTickerHandle;
	FDelegateHandle AppForegroundHandle;
	FDominoMatchViewModel MatchViewModel;

	void SetState(EDominoTransportState NewState);
	FString GetWorkerRoutePrefix() const;
	void ClearSensitiveToken();
	void StopActiveTransport();
	bool ShouldAutoRecoverOnline() const;
	void ScheduleAutoRecovery(double Now);
	bool StartOnlineRoomRequest();
	static double OnlineBackoffSeconds(int32 Attempt);
	static bool IsRetryableOnlineError(const FString& Code);
	void RecordOnlineHttpFailure(int32 HttpStatus, const FString& Body, bool bTicket, const FString& RetryAfter);
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> RoomListRequest;
    TArray<FDominoOnlineRoom> OnlineRooms;
    FString RoomListStatusSource;
    int32 RoomListRevision = 0;
    double LastRoomListRequest = -100.;
	void HandleTicketResponse(uint64 Generation, FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void HandleWebSocketConnected();
	void HandleWebSocketConnectionError(const FString& Error);
	void HandleWebSocketClosed(int32 StatusCode, const FString& Reason, bool bWasClean);
	void HandleWebSocketMessage(const FString& Message);
	void HandleApplicationEnteredForeground();
	void NotifyIntentionalActiveMatchLeave(const FString& InBaseUrl, const FString& InMatchId, const FString& InAccessToken);
	void RequestFreshSnapshot();
	bool ProcessInboundFrame(const FString& Message);
	void PublishMockFrame(const FString& Message);
	void RefreshStatusText(bool bForceBroadcast = false);
	void HandleActionLifecycleChanged(EDominoRemoteActionLifecycle NewState);
	void HandleRemoteViewChanged(const FDominoRemoteMatchView& View);
	void FailClosedOnlineProtocolViolation();
	void CompleteOnlineLobbyLeave();
	static const TCHAR* SafeOnlineStatusKeyForError(const FString& Code);
	static bool IsSafeBaseUrl(const FString& Value);
	static bool IsSafeTicket(const FString& Value);
};
