#include "DominoTransportSubsystem.h"
#include "DominoActiveMatchSubsystem.h"
#include "DominoOnlineEndpoint.h"

#include "DominoMockMatch.h"
#include "DominoTransportProtocol.h"
#include "DominoText.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WebSocketsModule.h"
#include "IWebSocket.h"
#include "Async/Async.h"
#include "Engine/Engine.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"

#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogDominoOnlineTransport, Log, All);

namespace
{
	void LogFriendsVsBotsEvent(const char* EventName)
	{
#if PLATFORM_ANDROID
		JNIEnv* Env = FAndroidApplication::GetJavaEnv();
		if (!Env) return;
		const jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID,
			"AndroidThunkJava_DominonlineTelemetryLogEvent",
			"(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V", true);
		if (!Method) return;
		jstring Name = Env->NewStringUTF(EventName);
		jstring Empty = Env->NewStringUTF("");
		// Use the existing Firebase bridge and its SDK consent settings.
		FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method, Name, Empty, Empty, Empty, Empty);
		Env->DeleteLocalRef(Empty);
		Env->DeleteLocalRef(Name);
#else
		(void)EventName;
#endif
	}

    bool IsMaster6LocalWorker(const FString& Url)
    {
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        return (FParse::Param(FCommandLine::Get(),TEXT("DominoMaster6Worker")) || FParse::Param(FCommandLine::Get(),TEXT("DominoMaster8Worker"))) && Url==TEXT("http://127.0.0.1:18786");
#else
        return false;
#endif
    }
	void SecureClear(FString& Value)
	{
		if (!Value.IsEmpty())
		{
			FMemory::Memzero(Value.GetCharArray().GetData(), Value.GetCharArray().Num() * sizeof(TCHAR));
			Value.Empty();
		}
	}

	bool IsAuthError(const FString& Code)
	{
		return Code == TEXT("auth_expired") || Code == TEXT("invalid_token") ||
			Code == TEXT("unauthenticated") || Code == TEXT("invalid_ticket");
	}

	int64 UnixMillis()
	{
		return FDateTime::UtcNow().ToUnixTimestamp() * 1000;
	}
}

const TCHAR* UDominoTransportSubsystem::SafeOnlineStatusKeyForError(const FString& Code)
{
	if (Code == TEXT("invalid_ticket") || Code == TEXT("online_security_check_failed") ||
		Code == TEXT("ticket_response_invalid") || Code == TEXT("unsupported_protocol"))
		return TEXT("Online room security verification failed");
	if (IsAuthError(Code)) return TEXT("Session expired; sign in again");
	if (Code == TEXT("auth_unavailable") || Code == TEXT("invalid_auth_config") ||
		Code == TEXT("pilot_disabled") || Code == TEXT("pilot_forbidden") ||
		Code == TEXT("pilot_unavailable") || Code == TEXT("pilot_config_invalid"))
		return TEXT("Online service is temporarily unavailable");
	if (Code == TEXT("player_banned")) return TEXT("Online play is restricted for this account");
	if (Code == TEXT("match_full")) return TEXT("Online room is full");
	if (Code == TEXT("match_expired") || Code == TEXT("not_found") ||
		Code == TEXT("online_room_unavailable"))
		return TEXT("Online room is unavailable or has expired");
	if (Code == TEXT("not_member")) return TEXT("This online room membership is no longer active");
	if (Code == TEXT("seat_taken")) return TEXT("That seat is already occupied");
	if (Code == TEXT("invalid_ready") || Code == TEXT("not_seated"))
		return TEXT("Choose a seat before changing readiness");
	if (Code == TEXT("lobby_not_ready")) return TEXT("Four seated, ready players are required");
	if (Code == TEXT("owner_required")) return TEXT("Only the room host can start the match");
	if (Code == TEXT("session_superseded")) return TEXT("This online session was replaced on another device");
	if (Code == TEXT("rate_limited") || Code == TEXT("resource_limit") ||
		Code == TEXT("active_match_limit") || Code == TEXT("connection_limit"))
		return TEXT("Online service capacity is currently reached. Please wait and try again.");
	if (Code == TEXT("invalid_phase")) return TEXT("This action is not available in the current room state");
	if (Code == TEXT("not_your_turn")) return TEXT("It is not your turn");
	if (Code == TEXT("tile_not_owned")) return TEXT("Selected tile is not in your hand");
	if (Code == TEXT("illegal_placement") || Code == TEXT("required_double") || Code == TEXT("tie_lock_forbidden"))
		return TEXT("That placement was rejected");
	if (Code == TEXT("legal_move_exists")) return TEXT("You have a legal move");
	if (Code == TEXT("stale_version")) return TEXT("Match state is being restored");
	if (Code == TEXT("no_state_change")) return TEXT("No change was needed");
	if (Code == TEXT("ticket_transport_failed") || Code == TEXT("room_transport_failed") ||
		Code == TEXT("room_request_timeout") || Code == TEXT("ticket_request_timeout") ||
		Code == TEXT("socket_connect_timeout") || Code == TEXT("snapshot_timeout") ||
		Code == TEXT("socket_connection_failed") || Code == TEXT("connection_closed") ||
		Code == TEXT("recovery_exhausted") || Code == TEXT("transport_not_connected") ||
		Code == TEXT("ticket_rejected"))
		return TEXT("Online network connection could not be completed");
	return TEXT("Online connection could not be completed");
}

UDominoTransportSubsystem::~UDominoTransportSubsystem() = default;

void UDominoTransportSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UDominonlineAccountSubsystem>();
	Collection.InitializeDependency<UDominonlineInventorySubsystem>();
	BindAccount(GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>());
	if (auto* Inventory = GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>())
		Inventory->OnInventoryChanged.AddUniqueDynamic(this, &ThisClass::CacheTablePropsFromInventory);
	CacheTablePropsFromInventory();
	if(GEngine)NetworkFailureHandle=GEngine->OnNetworkFailure().AddWeakLambda(this,[this](UWorld* World,UNetDriver*,ENetworkFailure::Type Type,const FString&)
    {if(!World || World->GetGameInstance()==GetGameInstance())LastNetworkErrorCode=ENetworkFailure::ToString(Type);});
	MatchViewModel.OnViewChanged.AddUObject(this, &ThisClass::HandleRemoteViewChanged);
	MatchViewModel.OnActionLifecycleChanged.AddUObject(this, &ThisClass::HandleActionLifecycleChanged);
	RecoveryTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		if (bOnlineFlow && !bShuttingDown) TickOnlineRecovery();
		if (!bShuttingDown) TickTableProps();
		// Keep idle lobbies alive (e.g. waiting for a friend to type the invite code).
		if (!bShuttingDown && Mode == EDominoTransportMode::CloudflareWebSocket && WebSocket.IsValid() && WebSocket->IsConnected()
			&& NextKeepAlivePing > 0.0 && FPlatformTime::Seconds() >= NextKeepAlivePing)
		{
			NextKeepAlivePing = FPlatformTime::Seconds() + 60.0;
			WebSocket->Send(TEXT("ping"));
		}
		return true;
	}), 0.25f);
	AppForegroundHandle = FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddWeakLambda(this, [this]()
	{
		HandleApplicationEnteredForeground();
	});
	SetState(EDominoTransportState::Disconnected);
}

void UDominoTransportSubsystem::HandleApplicationEnteredForeground()
{
	if (!IsInGameThread() || !bOnlineFlow || bShuttingDown) return;
	const double Now = FPlatformTime::Seconds();
	const FDominoRemoteMatchView& View = MatchViewModel.GetView();
	const bool bTerminalMatch = View.bValid && (View.Status == TEXT("completed") || View.Status == TEXT("abandoned"));
	if (!bTerminalMatch && Mode == EDominoTransportMode::CloudflareWebSocket &&
		(State == EDominoTransportState::Connected || State == EDominoTransportState::MatchRecovered))
	{
#if WITH_DEV_AUTOMATION_TESTS
		if (TestSocketSendHook)
		{
			if (ForegroundProbeDeadline <= 0.0)
			{
				NextKeepAlivePing = Now + 60.0;
				ForegroundProbeDeadline = Now + ForegroundProbeTimeoutSeconds;
				TestSocketSendHook(TEXT("ping"));
				if (!bSnapshotRequested)
				{
					bSnapshotRequested = true;
					TestSocketSendHook(DominoTransportProtocol::BuildGetSnapshotMessage());
				}
			}
			return;
		}
#endif
		if (!WebSocket.IsValid() || !WebSocket->IsConnected())
		{
			ForegroundProbeDeadline = 0.0;
			LastNetworkErrorCode = TEXT("connection_closed");
			ReconnectOnline();
			return;
		}
		if (ForegroundProbeDeadline <= 0.0)
		{
			NextKeepAlivePing = Now + 60.0;
			ForegroundProbeDeadline = Now + ForegroundProbeTimeoutSeconds;
			WebSocket->Send(TEXT("ping"));
			RequestFreshSnapshot();
		}
		return;
	}
	if (State == EDominoTransportState::MatchRecoveryPending && !TicketRequest.IsValid() && OnlineConnectionDeadline <= 0.0)
		NextRecoveryAttempt = FMath::Max(OnlineRetryNotBefore, Now);
	TickOnlineRecovery();
}

void UDominoTransportSubsystem::Deinitialize()
{
	bShuttingDown = true;
	if (RecoveryTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(RecoveryTickerHandle);
		RecoveryTickerHandle.Reset();
	}
	if (AppForegroundHandle.IsValid())
	{
		FCoreDelegates::ApplicationHasEnteredForegroundDelegate.Remove(AppForegroundHandle);
		AppForegroundHandle.Reset();
	}
	if(GEngine)GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
	if (auto* Inventory = GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>())
		Inventory->OnInventoryChanged.RemoveDynamic(this, &ThisClass::CacheTablePropsFromInventory);
	BindAccount(nullptr);
	StopActiveTransport();
	MockMatch.Reset();
	MatchViewModel.OnViewChanged.RemoveAll(this);
	MatchViewModel.OnActionLifecycleChanged.RemoveAll(this);
	MatchViewModel.Clear();
	OnProtocolMessageReceived.Clear();
	OnRemoteMatchViewChanged.Clear();
	OnRemoteActionLifecycleChanged.Clear();
	Super::Deinitialize();
}

void UDominoTransportSubsystem::BindAccount(UDominonlineAccountSubsystem* InAccount)
{
	if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &ThisClass::HandleAccountState);
	Account=InAccount;
	if (Account) Account->OnAuthStateChanged.AddUniqueDynamic(this, &ThisClass::HandleAccountState);
}

const FDominonlineSession* UDominoTransportSubsystem::GetOnlineCredentials() const
{
    if (!Account) return nullptr;
    if (bFriendsVsBotsRoom && Account->IsOfflineGuest())
        return Account->HasGuestFriendSession() ? &Account->GuestFriendSession : nullptr;
    return Account->IsReady() ? &Account->Session : nullptr;
}

bool UDominoTransportSubsystem::HasCurrentCloudOwner() const
{
#if WITH_DEV_AUTOMATION_TESTS
    if (bTestCloudSessionActive) return !ConnectionOwner.IsEmpty();
#endif
    const auto* Credentials = GetOnlineCredentials();
    return Credentials && !ConnectionOwner.IsEmpty() && Credentials->UserId == ConnectionOwner;
}

void UDominoTransportSubsystem::HandleAccountState(EDominonlineAuthState NewState)
{
    if(!Account||!Account->IsReady())CancelOnlineRoomList();
	if (Mode==EDominoTransportMode::Udp || bShuttingDown) return;
	if (bFriendsVsBotsRoom && Account && Account->IsOfflineGuest()) return;
	if (!Account || !Account->HasSession() ||
		(Mode==EDominoTransportMode::LocalMock && Account->HasSession()) ||
		(NewState==EDominonlineAuthState::Ready && Account->GetProfile().UserId!=ConnectionOwner))
		DisconnectTransport();
}

void UDominoTransportSubsystem::SetState(EDominoTransportState NewState)
{
	const bool bStateChanged = State != NewState;
	if(NewState==EDominoTransportState::ConnectionFailed||NewState==EDominoTransportState::AuthenticationExpired)
	{
		OnlineConnectionDeadline=0;OnlineConnectionTimeoutCode.Reset();
#if !UE_BUILD_SHIPPING
		// Canonical application code only. Never log credentials, HTTP bodies,
		// websocket headers/tickets or the peer-provided socket error string.
		const TCHAR* DiagnosticCode=TEXT("unclassified_remote_error");
		for(const TCHAR* Known:{TEXT("room_transport_failed"),TEXT("ticket_transport_failed"),TEXT("socket_connection_failed"),
			TEXT("connection_closed"),TEXT("recovery_exhausted"),TEXT("room_request_timeout"),TEXT("ticket_request_timeout"),
			TEXT("socket_connect_timeout"),TEXT("snapshot_timeout"),TEXT("auth_expired"),TEXT("session_superseded"),
			TEXT("online_security_check_failed"),TEXT("ticket_response_invalid"),TEXT("rate_limited"),TEXT("not_member"),
			TEXT("online_room_unavailable"),TEXT("online_access_unavailable"),TEXT("auth_unavailable"),TEXT("pilot_unavailable")})
			if(LastNetworkErrorCode==Known){DiagnosticCode=Known;break;}
		UE_LOG(LogDominoOnlineTransport, Warning, TEXT("Online connection failed: code=%s"),DiagnosticCode);
#endif
	}
	const TCHAR* Key = TEXT("Disconnected");
	switch (NewState)
	{
	case EDominoTransportState::Connecting: Key = TEXT("Connecting…"); break;
	case EDominoTransportState::Connected:
		Key = Mode == EDominoTransportMode::LocalMock ? TEXT("Local mock connected") : TEXT("Connected");
		break;
	case EDominoTransportState::Reconnecting: Key = TEXT("Reconnecting…"); break;
	case EDominoTransportState::ConnectionFailed: Key = SafeOnlineStatusKeyForError(LastNetworkErrorCode); break;
	case EDominoTransportState::AuthenticationExpired: Key = TEXT("Session expired; sign in again"); break;
	case EDominoTransportState::MatchRecoveryPending: Key = TEXT("Restoring match…"); break;
	case EDominoTransportState::MatchRecovered: Key = TEXT("Match restored"); break;
	default: break;
	}
	State = NewState;
	ConnectionStatusKey = Key;
	RefreshStatusText(bStateChanged);
}

void UDominoTransportSubsystem::RefreshStatusText(bool bForceBroadcast)
{
	FString VisibleKey = ConnectionStatusKey;
	if (Mode != EDominoTransportMode::Udp && !ActionStatusKey.IsEmpty() &&
		(State == EDominoTransportState::Connected || State == EDominoTransportState::MatchRecovered || State == EDominoTransportState::MatchRecoveryPending))
		VisibleKey = ActionStatusKey;
	const FText NewStatus = DominoText::Text(VisibleKey);
	if (StatusText.EqualTo(NewStatus) && !bForceBroadcast) return;
	StatusText = NewStatus;
	OnTransportStateChanged.Broadcast(State, StatusText);
}

void UDominoTransportSubsystem::HandleActionLifecycleChanged(EDominoRemoteActionLifecycle NewState)
{
	switch (NewState)
	{
	case EDominoRemoteActionLifecycle::Selected: ActionStatusKey = TEXT("Tile selected"); break;
	case EDominoRemoteActionLifecycle::PendingServer:
		ActionStatusKey = bOnlineLobbyLeaveRequested ? TEXT("Leaving online room…") : TEXT("Waiting for move confirmation");
		break;
	case EDominoRemoteActionLifecycle::Accepted:
		if (bOnlineLobbyLeaveRequested)
		{
			bOnlineLobbyLeaveRequested = false;
			bOnlineLobbyLeaveConfirmed = true;
			ActionStatusKey = TEXT("Leaving online room…");
		}
		else ActionStatusKey = TEXT("Move accepted");
		break;
	case EDominoRemoteActionLifecycle::Rejected:
		if (bOnlineLobbyLeaveRequested) bOnlineLobbyLeaveRequested = false;
		ActionStatusKey = LastNetworkErrorCode.IsEmpty() ? TEXT("Move rejected") : SafeOnlineStatusKeyForError(LastNetworkErrorCode);
		break;
	case EDominoRemoteActionLifecycle::Recovering:
		ActionStatusKey = bOnlineLobbyLeaveRequested ? TEXT("Leaving online room…") : TEXT("Restoring pending move");
		break;
	default: ActionStatusKey.Reset(); break;
	}
	RefreshStatusText();
	OnRemoteActionLifecycleChanged.Broadcast(NewState);
}

void UDominoTransportSubsystem::HandleRemoteViewChanged(const FDominoRemoteMatchView& View)
{
	if (View.bValid && View.bFriendsVsBots)
	{
		if (View.bLocalOwner && !bFvbFriendLogged && View.Seats.IsValidIndex(2) && View.Seats[2].bAssigned)
		{
			bFvbFriendLogged = true;
			LogFriendsVsBotsEvent("fvb_friend_joined");
		}
		if (!bFvbStartLogged && View.Status == TEXT("playing"))
		{
			bFvbStartLogged = true;
			LogFriendsVsBotsEvent("fvb_start");
		}
		if (!bFvbEndLogged && View.Status == TEXT("completed"))
		{
			bFvbEndLogged = true;
			LogFriendsVsBotsEvent("fvb_end");
		}
	}
	OnRemoteMatchViewChanged.Broadcast(MatchViewModel.GetView());
}

void UDominoTransportSubsystem::ClearSensitiveToken()
{
	SecureClear(AccessToken);
}

void UDominoTransportSubsystem::StopActiveTransport()
{
    CancelOnlineRoomList();
	bWorkerSupportsTableProps = false;
	bWorkerSupportsSocial = false;
	LastCloudTablePropsSeat = INDEX_NONE;
	OnlineConnectionDeadline=0;OnlineConnectionTimeoutCode.Reset();
	OnlineRetryNotBefore=0;
	ForegroundProbeDeadline=0;
	bSnapshotRequested=false;
	++ConnectionGeneration;
	ClearSensitiveToken();
	if (TicketRequest.IsValid())
	{
		TicketRequest->OnProcessRequestComplete().Unbind();
		TicketRequest->SetHeader(TEXT("Authorization"),TEXT(""));
		TicketRequest->CancelRequest();
		TicketRequest.Reset();
	}
	if (WebSocket.IsValid())
	{
		WebSocket->OnConnected().Clear();
		WebSocket->OnConnectionError().Clear();
		WebSocket->OnClosed().Clear();
		WebSocket->OnMessage().Clear();
		// LWS retains a manager reference while connecting. Queue a close even
		// before IsConnected becomes true so a canceled handshake cannot orphan.
		WebSocket->Close(1000, TEXT("client_shutdown"));
		WebSocket.Reset();
	}
	bMockSimulatedConnected = false;
}

void UDominoTransportSubsystem::FailClosedOnlineProtocolViolation()
{
	// The incoming frame failed our strict protocol/privacy validation. Do not
	// retain its projection, retry its pending action, or reconnect to the same
	// socket. The authenticated account session remains untouched.
	LastNetworkErrorCode = TEXT("online_security_check_failed");
	bOnlineLobbyLeaveRequested = false;
	bOnlineLobbyLeaveConfirmed = false;
	StopActiveTransport();
	MatchViewModel.Clear();
	Mode = EDominoTransportMode::Udp;
	ActionStatusKey.Reset();
	BaseUrl.Reset();
	ConnectionOwner.Reset();
	MatchId.Reset();
	TournamentSessionId.Reset();
	CurrentStateVersion = INDEX_NONE;
	LastConfirmedAckRevision = INDEX_NONE;
	bHasConnected = false;
	bRecoveringExistingMatch = false;
	bSnapshotRequested = false;
	bOnlineFlow = false;
	bOnlineSessionAutoRecover = false;
	OnlineRecoveryAttempts = 0;
	RecoveryStarted = NextRecoveryAttempt = PendingStarted = 0;
	SetState(EDominoTransportState::ConnectionFailed);
}

void UDominoTransportSubsystem::CompleteOnlineLobbyLeave()
{
	DisconnectTransport();
	LastNetworkErrorCode.Reset();
	bOnlineLobbyLeaveConfirmed = true;
}

void UDominoTransportSubsystem::DisconnectTransport()
{
	if (!IsInGameThread() || bShuttingDown) return;
	const FDominoRemoteMatchView& ActiveView = MatchViewModel.GetView();
	const bool bIntentionalActiveLeave = bOnlineFlow
		&& Mode == EDominoTransportMode::CloudflareWebSocket
		&& TournamentSessionId.IsEmpty()
		&& !bSpectating
		&& !bOnlineLobbyLeaveRequested
		&& !bOnlineLobbyLeaveConfirmed
		&& ActiveView.bValid
		&& ActiveView.Status != TEXT("completed")
		&& ActiveView.Status != TEXT("abandoned")
		&& DominoTransportProtocol::IsValidMatchId(MatchId)
		&& HasCurrentCloudOwner();
	FString LeavingBaseUrl, LeavingMatchId, LeavingToken;
	if (bIntentionalActiveLeave)
	{
		LeavingBaseUrl = BaseUrl;
		LeavingMatchId = MatchId;
		LeavingToken = GetOnlineCredentials()->AccessToken;
	}
	StopActiveTransport();
	MatchViewModel.Clear();
	bSpectating = false;
	Mode = EDominoTransportMode::Udp;
	ActionStatusKey.Reset();
	BaseUrl.Reset();
	ConnectionOwner.Reset();
	MatchId.Reset();
	TournamentSessionId.Reset();
	CurrentStateVersion = INDEX_NONE;
	LastConfirmedAckRevision=INDEX_NONE;
	bHasConnected = false;
	bRecoveringExistingMatch = false;
	bSnapshotRequested = false;
	MockMatch.Reset();
	StatusText = FText::GetEmpty();
	bFriendsVsBotsRoom=false;
	bFvbFriendLogged=bFvbStartLogged=bFvbEndLogged=false;
	bOnlineFlow=false;bOnlineSessionAutoRecover=false;bRetryRoomAdmission=false;bOnlineRoomCreate=false;bOnlineLobbyLeaveRequested=false;bOnlineLobbyLeaveConfirmed=false;
	OnlineRecoveryAttempts=0;RecoveryStarted=NextRecoveryAttempt=PendingStarted=0;
	SetState(EDominoTransportState::Disconnected);
	if (bIntentionalActiveLeave)
	{
		if (UGameInstance* GI = GetGameInstance())
			if (auto* ActiveMatch = GI->GetSubsystem<UDominoActiveMatchSubsystem>())
				ActiveMatch->MarkMatchDismissed(LeavingMatchId);
		NotifyIntentionalActiveMatchLeave(LeavingBaseUrl, LeavingMatchId, LeavingToken);
		SecureClear(LeavingToken);
	}
}

bool UDominoTransportSubsystem::IsSafeBaseUrl(const FString& Value)
{
	if(IsMaster6LocalWorker(Value))return true;
	if (!Value.StartsWith(TEXT("https://")) || Value.Contains(TEXT("?")) || Value.Contains(TEXT("#")) ||
		Value.Contains(TEXT("@")) || Value.Contains(TEXT("\\")) || Value.Contains(TEXT(" ")) || Value.EndsWith(TEXT("/"))) return false;
	const FString AuthorityAndPath = Value.Mid(8);
	if (AuthorityAndPath.IsEmpty() || AuthorityAndPath.StartsWith(TEXT("/")) || AuthorityAndPath.Contains(TEXT("//"))) return false;
	for (TCHAR C : AuthorityAndPath)
	{
		if (!((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) ||
			(C >= TEXT('0') && C <= TEXT('9')) || C == TEXT('.') || C == TEXT('-') || C == TEXT(':') || C == TEXT('/'))) return false;
	}
	if (AuthorityAndPath.Contains(TEXT("/../")) || AuthorityAndPath.EndsWith(TEXT("/..")) || AuthorityAndPath.Contains(TEXT("/./"))) return false;
	return true;
}

int32 UDominoTransportSubsystem::GetPendingRequestCount() const
{
    const auto Lifecycle=MatchViewModel.GetActionLifecycle();
    return (TicketRequest.IsValid()?1:0)+((Lifecycle==EDominoRemoteActionLifecycle::PendingServer || Lifecycle==EDominoRemoteActionLifecycle::Recovering) && !MatchViewModel.GetPendingMoveId().IsEmpty()?1:0);
}

bool UDominoTransportSubsystem::IsSafeTicket(const FString& Value)
{
	if (Value.Len() < 16 || Value.Len() > 512) return false;
	for (TCHAR C : Value)
	{
		if (!((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) ||
			(C >= TEXT('0') && C <= TEXT('9')) || C == TEXT('_') || C == TEXT('-'))) return false;
	}
	return true;
}

bool UDominoTransportSubsystem::BeginCloudflareConnection(
	const FString& HttpsBaseUrl,
	const FString& InMatchId,
	const FString& InAccessToken)
{
	if (!IsInGameThread() || bShuttingDown) return false;
	if (State == EDominoTransportState::Connecting || State == EDominoTransportState::Connected ||
		State == EDominoTransportState::Reconnecting || State == EDominoTransportState::MatchRecovered) return false;
	const auto* Credentials = GetOnlineCredentials();
	if (!Credentials || InAccessToken.IsEmpty() || Credentials->AccessToken != InAccessToken)
	{ SetState(EDominoTransportState::AuthenticationExpired); return false; }
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() != NM_Standalone)
	{
		SetState(EDominoTransportState::ConnectionFailed);
		return false;
	}
	if (!IsSafeBaseUrl(HttpsBaseUrl) || !DominoOnlineEndpoint::IsAllowedByCurrentBuild(HttpsBaseUrl) ||
        !DominoTransportProtocol::IsValidMatchId(InMatchId) ||
		InAccessToken.IsEmpty() || InAccessToken.Len() > 4096)
	{
		LastNetworkErrorCode=TEXT("online_security_check_failed");
		SetState(EDominoTransportState::ConnectionFailed);
		return false;
	}

	const bool bSameMatchRecovery = bHasConnected && MatchId == InMatchId && BaseUrl==HttpsBaseUrl &&
		ConnectionOwner==Credentials->UserId &&
		(State == EDominoTransportState::MatchRecoveryPending || State == EDominoTransportState::AuthenticationExpired ||
			State == EDominoTransportState::ConnectionFailed || State == EDominoTransportState::MatchRecovered);
	StopActiveTransport();
	if (bSameMatchRecovery) MatchViewModel.BeginRecovery();
	else MatchViewModel.Clear();
	ActionStatusKey.Reset();
	if (!bSameMatchRecovery)
	{
		bHasConnected = false;
		bOnlineLobbyLeaveRequested = false;
		bOnlineLobbyLeaveConfirmed = false;
	}
	Mode = EDominoTransportMode::CloudflareWebSocket;
	ConnectionOwner=Credentials->UserId;
	BaseUrl = HttpsBaseUrl;
	MatchId = InMatchId;
	CurrentStateVersion = bSameMatchRecovery ? MatchViewModel.GetView().StateVersion : INDEX_NONE;
	bRecoveringExistingMatch = bSameMatchRecovery;
	bSnapshotRequested = false;
	AccessToken = InAccessToken;
	SetState(bSameMatchRecovery ? EDominoTransportState::Reconnecting : EDominoTransportState::Connecting);
	OnlineConnectionDeadline=FPlatformTime::Seconds()+20.;OnlineConnectionTimeoutCode=TEXT("ticket_request_timeout");

	TicketRequest = FHttpModule::Get().CreateRequest();
	TicketRequest->SetURL(BaseUrl + GetWorkerRoutePrefix() + TEXT("/ticket"));
	TicketRequest->SetVerb(TEXT("POST"));
	TicketRequest->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + AccessToken);
	TicketRequest->SetHeader(TEXT("Accept"), TEXT("application/json"));
	TicketRequest->SetHeader(TEXT("X-Domino-Table-Props"), TEXT("1"));
	if (bSpectating) TicketRequest->SetHeader(TEXT("X-Domino-Spectate"), TEXT("1"));
	if (!TournamentSessionId.IsEmpty())
	{
		TicketRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		TicketRequest->SetContentAsString(TEXT("{}"));
	}
	TicketRequest->SetTimeout(15.f);
	if(IsMaster6LocalWorker(BaseUrl))TicketRequest->SetHeader(TEXT("CF-Connecting-IP"),TEXT("127.0.0.1"));
	const uint64 RequestGeneration = ConnectionGeneration;
	const TWeakObjectPtr<UDominoTransportSubsystem> WeakThis(this);
	TicketRequest->OnProcessRequestComplete().BindLambda([WeakThis, RequestGeneration](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
	{
		AsyncTask(ENamedThreads::GameThread, [WeakThis, RequestGeneration, Request = MoveTemp(Request), Response = MoveTemp(Response), bSucceeded]() mutable
		{
			if (UDominoTransportSubsystem* Self = WeakThis.Get(); Self && !Self->bShuttingDown && Self->ConnectionGeneration == RequestGeneration)
				Self->HandleTicketResponse(RequestGeneration, MoveTemp(Request), MoveTemp(Response), bSucceeded);
		});
	});
	if (!TicketRequest->ProcessRequest())
	{
		TicketRequest->OnProcessRequestComplete().Unbind();
		TicketRequest->SetHeader(TEXT("Authorization"),TEXT(""));
		TicketRequest.Reset();
		LastNetworkErrorCode=TEXT("ticket_transport_failed");
		ClearSensitiveToken();
		if (ShouldAutoRecoverOnline())
		{
			MatchViewModel.BeginRecovery();
			ScheduleAutoRecovery(FPlatformTime::Seconds());
			SetState(EDominoTransportState::MatchRecoveryPending);
			return true;
		}
		SetState(EDominoTransportState::ConnectionFailed);
		return false;
	}
	return true;
}

void UDominoTransportSubsystem::HandleTicketResponse(uint64 Generation, FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!IsInGameThread() || bShuttingDown || Generation != ConnectionGeneration || !TicketRequest.IsValid() || Request != TicketRequest) return;
	Request->SetHeader(TEXT("Authorization"),TEXT(""));
	TicketRequest.Reset();
#if !UE_BUILD_SHIPPING
	UE_LOG(LogDominoOnlineTransport, Display, TEXT("Online ticket response: transport_ok=%d http_status=%d failure=%s"),
		bWasSuccessful,Response.IsValid()?Response->GetResponseCode():0,LexToString(Request->GetFailureReason()));
#endif
	if (!bWasSuccessful || !Response.IsValid())
	{
		LastNetworkErrorCode=Request->GetFailureReason()==EHttpFailureReason::TimedOut?TEXT("ticket_request_timeout"):TEXT("ticket_transport_failed");
		ClearSensitiveToken();
		MatchViewModel.BeginRecovery();
		if (ShouldAutoRecoverOnline())
		{
			ScheduleAutoRecovery(FPlatformTime::Seconds());
			SetState(EDominoTransportState::MatchRecoveryPending);
		}
		else
		{
			SetState(EDominoTransportState::ConnectionFailed);
		}
		return;
	}

	const int32 StatusCode = Response->GetResponseCode();
	const FString ResponseBody = Response->GetContentAsString();
	FString ErrorCode = DominoTransportProtocol::ReadStructuredErrorCode(ResponseBody);
	if (StatusCode == 401 || IsAuthError(ErrorCode))
	{
		LastNetworkErrorCode=TEXT("auth_expired");
		ClearSensitiveToken();
		MatchViewModel.BeginRecovery();
		SetState(EDominoTransportState::AuthenticationExpired);
		return;
	}
	if (StatusCode < 200 || StatusCode >= 300)
	{
		RecordOnlineHttpFailure(StatusCode,ResponseBody,true,Response->GetHeader(TEXT("Retry-After")));
		ClearSensitiveToken();
		MatchViewModel.BeginRecovery();
		if (LastNetworkErrorCode == TEXT("auth_expired"))
		{
			SetState(EDominoTransportState::AuthenticationExpired);
		}
		else if (ShouldAutoRecoverOnline() && IsRetryableOnlineError(LastNetworkErrorCode))
		{
			ScheduleAutoRecovery(FPlatformTime::Seconds());
			SetState(EDominoTransportState::MatchRecoveryPending);
		}
		else
		{
			SetState(EDominoTransportState::ConnectionFailed);
		}
		return;
	}

	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseBody);
	TSharedPtr<FJsonObject> TicketJson;
	FString Ticket;
	double ExpiresAt = 0.0;
	double ProtocolVersion = 0.0;
	FString Type;
	// Judge the ticket lifetime against the server's clock (HTTP Date header), not the
	// phone's: a device clock a few seconds slow used to reject every valid ticket.
	double ClockNow = static_cast<double>(UnixMillis());
	{
		FDateTime ServerDate;
		const FString DateHeader = Response->GetHeader(TEXT("Date"));
		if (!DateHeader.IsEmpty() && FDateTime::ParseHttpDate(DateHeader, ServerDate))
			ClockNow = static_cast<double>(ServerDate.ToUnixTimestamp()) * 1000.0;
	}
	if (!FJsonSerializer::Deserialize(Reader, TicketJson) || !TicketJson.IsValid() ||
		!TicketJson->TryGetNumberField(TEXT("v"), ProtocolVersion) || ProtocolVersion != 1.0 ||
		!TicketJson->TryGetStringField(TEXT("type"), Type) || Type != TEXT("ticket") ||
		!TicketJson->TryGetStringField(TEXT("ticket"), Ticket) || !IsSafeTicket(Ticket) ||
		!TicketJson->TryGetNumberField(TEXT("expiresAt"), ExpiresAt) ||
		ExpiresAt <= ClockNow - 2000.0 || ExpiresAt > ClockNow + 67000.0)
	{
		SecureClear(Ticket);
		LastNetworkErrorCode=TEXT("ticket_response_invalid");
		ClearSensitiveToken();
		MatchViewModel.BeginRecovery();
		SetState(EDominoTransportState::ConnectionFailed);
		return;
	}

	const bool LocalWorker=IsMaster6LocalWorker(BaseUrl);
	const FString SocketUrl = (LocalWorker?FString(TEXT("ws://"))+BaseUrl.Mid(7):FString(TEXT("wss://"))+BaseUrl.Mid(8)) + GetWorkerRoutePrefix() + TEXT("/ws");
	TArray<FString> Protocols;
	TMap<FString, FString> Headers;
	Headers.Add(TEXT("Authorization"), TEXT("Bearer ") + AccessToken);
	Headers.Add(TEXT("X-WebSocket-Ticket"), Ticket);
	Headers.Add(TEXT("X-Domino-Room-Modes"), TEXT("2")); // 2 = room modes plus chaos rooms
	TicketJson->TryGetBoolField(TEXT("tableProps"), bWorkerSupportsTableProps);
	TicketJson->TryGetBoolField(TEXT("social"), bWorkerSupportsSocial);
	if (bWorkerSupportsTableProps) Headers.Add(TEXT("X-Domino-Table-Props"), TEXT("1"));
	if(LocalWorker)Headers.Add(TEXT("CF-Connecting-IP"),TEXT("127.0.0.1"));
	SecureClear(Ticket);
	FWebSocketsModule& WebSockets = FModuleManager::LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets"));
	WebSocket = WebSockets.CreateWebSocket(SocketUrl, Protocols, Headers);
	ClearSensitiveToken();
	if (!WebSocket.IsValid())
	{
		LastNetworkErrorCode=TEXT("socket_connection_failed");
		MatchViewModel.BeginRecovery();
		SetState(EDominoTransportState::ConnectionFailed);
		return;
	}
	const uint64 SocketGeneration = ConnectionGeneration;
	const TWeakObjectPtr<UDominoTransportSubsystem> WeakThis(this);
	WebSocket->OnConnected().AddLambda([WeakThis, SocketGeneration]()
	{
		AsyncTask(ENamedThreads::GameThread, [WeakThis, SocketGeneration]()
		{
			if (UDominoTransportSubsystem* Self = WeakThis.Get(); Self && !Self->bShuttingDown && Self->ConnectionGeneration == SocketGeneration) Self->HandleWebSocketConnected();
		});
	});
	WebSocket->OnConnectionError().AddLambda([WeakThis, SocketGeneration](const FString& Error)
	{
		AsyncTask(ENamedThreads::GameThread, [WeakThis, SocketGeneration, Error]()
		{
			if (UDominoTransportSubsystem* Self = WeakThis.Get(); Self && !Self->bShuttingDown && Self->ConnectionGeneration == SocketGeneration) Self->HandleWebSocketConnectionError(Error);
		});
	});
	WebSocket->OnClosed().AddLambda([WeakThis, SocketGeneration](int32 Code, const FString& Reason, bool bClean)
	{
		AsyncTask(ENamedThreads::GameThread, [WeakThis, SocketGeneration, Code, Reason, bClean]()
		{
			if (UDominoTransportSubsystem* Self = WeakThis.Get(); Self && !Self->bShuttingDown && Self->ConnectionGeneration == SocketGeneration) Self->HandleWebSocketClosed(Code, Reason, bClean);
		});
	});
	WebSocket->OnMessage().AddLambda([WeakThis, SocketGeneration](const FString& Message)
	{
		AsyncTask(ENamedThreads::GameThread, [WeakThis, SocketGeneration, Message]()
		{
			if (UDominoTransportSubsystem* Self = WeakThis.Get(); Self && !Self->bShuttingDown && Self->ConnectionGeneration == SocketGeneration) Self->HandleWebSocketMessage(Message);
		});
	});
	OnlineConnectionDeadline=FPlatformTime::Seconds()+20.;OnlineConnectionTimeoutCode=TEXT("socket_connect_timeout");
	WebSocket->Connect();
}

void UDominoTransportSubsystem::HandleWebSocketConnected()
{
	if (bWorkerSupportsSocial && WebSocket.IsValid())
		WebSocket->Send(TEXT("{\"v\":1,\"type\":\"social_hello\"}"));
	LastNetworkErrorCode.Reset();
	bHasConnected = true;
	NextKeepAlivePing = FPlatformTime::Seconds() + 60.0;
	OnlineConnectionDeadline=FPlatformTime::Seconds()+15.;OnlineConnectionTimeoutCode=TEXT("snapshot_timeout");
	SetState(bRecoveringExistingMatch ? EDominoTransportState::MatchRecoveryPending : EDominoTransportState::Connected);
}

void UDominoTransportSubsystem::HandleWebSocketConnectionError(const FString& Error)
{
	(void)Error;
	const double SavedRetryNotBefore = OnlineRetryNotBefore;
	StopActiveTransport();
	OnlineRetryNotBefore = SavedRetryNotBefore;
	LastNetworkErrorCode=TEXT("socket_connection_failed");
	MatchViewModel.BeginRecovery();
	if (ShouldAutoRecoverOnline())
	{
		ScheduleAutoRecovery(FPlatformTime::Seconds());
		SetState(EDominoTransportState::MatchRecoveryPending);
	}
	else
	{
		SetState(EDominoTransportState::ConnectionFailed);
	}
}

void UDominoTransportSubsystem::HandleWebSocketClosed(int32 StatusCode, const FString& Reason, bool bWasClean)
{
	(void)bWasClean;
	// A successful leave removes this authenticated member before the Durable
	// Object broadcasts. Its documented close is therefore the confirmation
	// path for this one locally initiated lobby-only action. Compare the
	// constrained protocol reason but never retain or display peer text.
	const bool bConfirmedLobbyLeave =
		(bOnlineLobbyLeaveRequested || bOnlineLobbyLeaveConfirmed) &&
		bOnlineFlow && Mode == EDominoTransportMode::CloudflareWebSocket &&
		StatusCode == 4003 && Reason == TEXT("not_member");
	if (bConfirmedLobbyLeave)
	{
		CompleteOnlineLobbyLeave();
		return;
	}
	const double SavedRetryNotBefore = OnlineRetryNotBefore;
	StopActiveTransport();
	OnlineRetryNotBefore = SavedRetryNotBefore;
	// A newer authenticated session owns this account. Automatic reconnect must
	// not repeatedly evict that session or retain this superseded private hand.
	if (StatusCode == 4002)
	{
		LastNetworkErrorCode=TEXT("session_superseded");
		bOnlineFlow=false;
		bOnlineSessionAutoRecover=false;
		MatchViewModel.Clear();
		SetState(EDominoTransportState::ConnectionFailed);return;
	}
	if (StatusCode == 4008)
	{
		LastNetworkErrorCode=TEXT("rate_limited");
		const double Now = FPlatformTime::Seconds();
		OnlineRetryNotBefore = FMath::Max(OnlineRetryNotBefore, Now + 5.0);
		if (ShouldAutoRecoverOnline())
		{
			MatchViewModel.BeginRecovery();
			ScheduleAutoRecovery(Now);
			SetState(EDominoTransportState::MatchRecoveryPending);
		}
		else
		{
			MatchViewModel.Clear();
			SetState(EDominoTransportState::ConnectionFailed);
		}
		return;
	}
	if (StatusCode == 4003 || StatusCode == 4004)
	{
		LastNetworkErrorCode = StatusCode == 4004 ? TEXT("online_room_unavailable")
			: Reason == TEXT("player_banned") ? TEXT("player_banned")
			: Reason == TEXT("not_member") ? TEXT("not_member") : TEXT("online_access_unavailable");
		MatchViewModel.Clear();
		bOnlineFlow=false;
		bOnlineSessionAutoRecover=false;
		SetState(EDominoTransportState::ConnectionFailed);
		return;
	}
	LastNetworkErrorCode=StatusCode==4001?TEXT("auth_expired"):TEXT("connection_closed");
	MatchViewModel.BeginRecovery();
	if (StatusCode == 4001)
	{
		SetState(EDominoTransportState::AuthenticationExpired);
		return;
	}
	if (ShouldAutoRecoverOnline())
	{
		ScheduleAutoRecovery(FPlatformTime::Seconds());
		SetState(EDominoTransportState::MatchRecoveryPending);
	}
	else
	{
		SetState(EDominoTransportState::ConnectionFailed);
	}
}

void UDominoTransportSubsystem::HandleWebSocketMessage(const FString& Message)
{
	ProcessInboundFrame(Message);
}

bool UDominoTransportSubsystem::ProcessInboundFrame(const FString& Message)
{
	if (!IsInGameThread() || bShuttingDown) return false;
	TSharedPtr<FJsonObject> Parsed;
	FString Type, Error;
	if (!DominoTransportProtocol::ValidateInboundMessage(Message, MatchId, Parsed, Type, Error))
	{
		FailClosedOnlineProtocolViolation();
		return false;
	}
	ForegroundProbeDeadline = 0.0;
	if (Type == TEXT("pong")) return true;
	if (Type == TEXT("social") || Type == TEXT("social_state"))
	{
		// No gameplay view, revision, request receipt, selected tile or pending move is touched.
		OnProtocolMessageReceived.Broadcast(Parsed);
		return true;
	}
	if (Type == TEXT("error"))
	{
		const FString Code = DominoTransportProtocol::ReadStructuredErrorCode(Message);
		const bool bConfirmedLobbyLeaveError = Code == TEXT("not_member") &&
			bOnlineLobbyLeaveRequested && bOnlineFlow &&
			Mode == EDominoTransportMode::CloudflareWebSocket;
		if (bConfirmedLobbyLeaveError)
		{
			CompleteOnlineLobbyLeave();
			OnProtocolMessageReceived.Broadcast(Parsed);
			return true;
		}
		LastNetworkErrorCode=Code;
		MatchViewModel.HandleServerError(Code);
		ActionStatusKey = SafeOnlineStatusKeyForError(Code);
		RefreshStatusText();
		if (IsAuthError(Code)) SetState(EDominoTransportState::AuthenticationExpired);
		else if (Code == TEXT("session_superseded"))
		{
			MatchViewModel.Clear();
			bOnlineFlow=false;
			SetState(EDominoTransportState::ConnectionFailed);
		}
		else if (Code == TEXT("not_member"))
		{
			MatchViewModel.Clear();
			bOnlineFlow=false;
			SetState(EDominoTransportState::ConnectionFailed);
		}
		else if (Code == TEXT("stale_version"))
		{
			SetState(EDominoTransportState::MatchRecoveryPending);
			RequestFreshSnapshot();
		}
		OnProtocolMessageReceived.Broadcast(Parsed);
		return true;
	}

	int64 IncomingVersion = 0;
	double VersionNumber = 0.0;
	if (Parsed->TryGetNumberField(TEXT("stateVersion"), VersionNumber)) IncomingVersion = static_cast<int64>(VersionNumber);
	if (Type == TEXT("event"))
	{
		FString ApplyError;
		const EDominoMatchViewApplyResult ApplyResult = MatchViewModel.ApplyEvent(Parsed, ApplyError);
		if (ApplyResult == EDominoMatchViewApplyResult::IgnoredStaleOrDuplicate) return true;
		if (ApplyResult == EDominoMatchViewApplyResult::NeedsSnapshot)
		{
			SetState(EDominoTransportState::MatchRecoveryPending);
			MatchViewModel.BeginRecovery();
			RequestFreshSnapshot();
			return true;
		}
		if (ApplyResult == EDominoMatchViewApplyResult::Rejected)
		{
			FailClosedOnlineProtocolViolation();
			return false;
		}
		CurrentStateVersion = IncomingVersion;
	}
	else if (Type == TEXT("snapshot") || Type == TEXT("private_snapshot"))
	{
		FString ApplyError;
		const EDominoMatchViewApplyResult ApplyResult = MatchViewModel.ApplySnapshot(Parsed, MatchId, ApplyError);
		if (ApplyResult == EDominoMatchViewApplyResult::IgnoredStaleOrDuplicate)
		{
			bSnapshotRequested=false;
			if(State==EDominoTransportState::MatchRecoveryPending||State==EDominoTransportState::Reconnecting)RequestFreshSnapshot();
			return true;
		}
		if (ApplyResult != EDominoMatchViewApplyResult::Applied)
		{
			FailClosedOnlineProtocolViolation();
			return false;
		}
		CurrentStateVersion = IncomingVersion;
		bSnapshotRequested = false;
		OnlineConnectionDeadline=0;OnlineConnectionTimeoutCode.Reset();
		if (bRecoveringExistingMatch)
		{
			bRecoveringExistingMatch = false;
			SetState(EDominoTransportState::MatchRecovered);
		}
		else
		{
			SetState(EDominoTransportState::Connected);
		}
	}
	else if (Type == TEXT("ack"))
	{
		LastConfirmedAckRevision=FMath::Max(LastConfirmedAckRevision,IncomingVersion);
		MatchViewModel.HandleAcknowledgement(Parsed);
	}
	OnProtocolMessageReceived.Broadcast(Parsed);
	return true;
}

void UDominoTransportSubsystem::RequestFreshSnapshot()
{
	if (bSnapshotRequested || !WebSocket.IsValid() || !WebSocket->IsConnected()) return;
	bSnapshotRequested = true;
	WebSocket->Send(DominoTransportProtocol::BuildGetSnapshotMessage());
}

bool UDominoTransportSubsystem::SubmitAction(
	int64 ExpectedVersion,
	const FString& MoveId,
	const TSharedRef<FJsonObject>& Action,
	FString& OutError)
{
	OutError.Reset();
	if (!IsInGameThread() || bShuttingDown || !HasCurrentCloudOwner() || Mode != EDominoTransportMode::CloudflareWebSocket ||
		(State != EDominoTransportState::Connected && State != EDominoTransportState::MatchRecovered) ||
		!WebSocket.IsValid() || !WebSocket->IsConnected())
	{
		OutError = TEXT("transport_not_connected");
		return false;
	}
	FString Envelope;
	if (!DominoTransportProtocol::BuildActionEnvelope(MatchId, ExpectedVersion, MoveId, Action, Envelope, OutError)) return false;
	if (!MatchViewModel.BeginAction(Action, MoveId, ExpectedVersion, OutError)) return false;
	WebSocket->Send(Envelope);
	return true;
}

bool UDominoTransportSubsystem::SelectRemotePlayTile(int32 TileId, const FString& Side, FString& OutError)
{
	OutError.Reset();
	if (!IsInGameThread() || bShuttingDown || !HasCurrentCloudOwner() || Mode != EDominoTransportMode::CloudflareWebSocket ||
		(State != EDominoTransportState::Connected && State != EDominoTransportState::MatchRecovered))
	{ OutError = TEXT("transport_not_connected"); return false; }
	return MatchViewModel.SelectPlayTile(TileId, Side, OutError);
}

bool UDominoTransportSubsystem::SubmitSelectedRemoteAction(FString& OutError)
{
	OutError.Reset();
	if (!IsInGameThread() || bShuttingDown || !HasCurrentCloudOwner() || Mode != EDominoTransportMode::CloudflareWebSocket ||
		(State != EDominoTransportState::Connected && State != EDominoTransportState::MatchRecovered) ||
		!WebSocket.IsValid() || !WebSocket->IsConnected())
	{ OutError = TEXT("transport_not_connected"); return false; }
	FString Envelope;
	if (!MatchViewModel.BuildSelectedActionEnvelope(Envelope, OutError)) return false;
	WebSocket->Send(Envelope);
	MatchViewModel.MarkActionSubmitted();
	return true;
}

void UDominoTransportSubsystem::CancelSelectedRemoteAction()
{
	if (IsInGameThread() && !bShuttingDown) MatchViewModel.CancelSelectedAction();
}

bool UDominoTransportSubsystem::RetryPendingRemoteActionAfterRecovery(FString& OutError)
{
	OutError.Reset();
	if (!IsInGameThread() || bShuttingDown || !HasCurrentCloudOwner() || Mode != EDominoTransportMode::CloudflareWebSocket ||
		(State != EDominoTransportState::Connected && State != EDominoTransportState::MatchRecovered) ||
		!WebSocket.IsValid() || !WebSocket->IsConnected())
	{ OutError = TEXT("transport_not_connected"); return false; }
	FString Envelope;
	if (!MatchViewModel.BuildRecoveryRetryEnvelope(Envelope, OutError)) return false;
	WebSocket->Send(Envelope);
	MatchViewModel.MarkActionSubmitted();
	return true;
}

bool UDominoTransportSubsystem::StartLocalMock()
{
	UWorld* World = GetWorld();
	if (!IsInGameThread() || bShuttingDown || !World || World->GetNetMode() != NM_Standalone ||
		Mode!=EDominoTransportMode::Udp || State!=EDominoTransportState::Disconnected ||
		(Account && Account->HasSession())) return false;
	StopActiveTransport();
	MatchViewModel.Clear();
	ActionStatusKey.Reset();
	Mode = EDominoTransportMode::LocalMock;
	MockMatch = MakeShared<FDominoMockMatch>();
	if (!MockMatch->Reset()) { MockMatch.Reset(); Mode = EDominoTransportMode::Udp; return false; }
	MatchId = TEXT("0123456789abcdef0123456789abcdef");
	CurrentStateVersion = INDEX_NONE;
	bHasConnected = true;
	bRecoveringExistingMatch = false;
	bMockSimulatedConnected = true;
	SetState(EDominoTransportState::Connected);
	return ProcessInboundFrame(MockMatch->BuildSnapshot());
}

void UDominoTransportSubsystem::PublishMockFrame(const FString& Message)
{
	if (!bMockSimulatedConnected || Mode != EDominoTransportMode::LocalMock) return;
	ProcessInboundFrame(Message);
}

bool UDominoTransportSubsystem::AdvanceMockLegalMove()
{
	FString Frame;
	if (!MockMatch || !bMockSimulatedConnected || !MockMatch->AdvanceLegalMove(Frame)) return false;
	PublishMockFrame(Frame);
	return true;
}

bool UDominoTransportSubsystem::AdvanceMockPass()
{
	FString Frame;
	if (!MockMatch || !bMockSimulatedConnected || !MockMatch->AdvancePass(Frame)) return false;
	PublishMockFrame(Frame);
	return true;
}

bool UDominoTransportSubsystem::CompleteMockRound()
{
	FString Frame;
	if (!MockMatch || !bMockSimulatedConnected || !MockMatch->CompleteRound(Frame)) return false;
	PublishMockFrame(Frame);
	return true;
}

bool UDominoTransportSubsystem::StartMockNextRound()
{
	FString Event, PrivateSnapshot;
	if (!MockMatch || !bMockSimulatedConnected || !MockMatch->StartNextRound(Event, PrivateSnapshot)) return false;
	PublishMockFrame(Event);
	PublishMockFrame(PrivateSnapshot);
	return true;
}

void UDominoTransportSubsystem::SimulateMockConnectionLoss()
{
	if (Mode != EDominoTransportMode::LocalMock || !bMockSimulatedConnected) return;
	bMockSimulatedConnected = false;
	bRecoveringExistingMatch = true;
	MatchViewModel.BeginRecovery();
	SetState(EDominoTransportState::MatchRecoveryPending);
}

bool UDominoTransportSubsystem::RecoverLocalMock()
{
	if (Mode != EDominoTransportMode::LocalMock || !MockMatch || bMockSimulatedConnected || !bRecoveringExistingMatch) return false;
	bMockSimulatedConnected = true;
	bHasConnected = true;
	SetState(EDominoTransportState::Reconnecting);
	return ProcessInboundFrame(MockMatch->BuildSnapshot());
}

int32 UDominoTransportSubsystem::GetMockTeamForSeat(int32 Seat) const
{
	return MockMatch.IsValid() ? MockMatch->GetTeamForSeat(Seat) : DominoTransportProtocol::TeamForSeat(Seat);
}

