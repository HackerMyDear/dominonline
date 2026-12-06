#include "DominoTransportSubsystem.h"
#include "DominoOnlineEndpoint.h"
#include "DominonlineAccountSubsystem.h"
#include "DominoTransportProtocol.h"
#include "Dom/JsonObject.h"
#include "HttpModule.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Async/Async.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "IWebSocket.h"
#include "DominoText.h"
#include "DominoTelemetry.h"

DEFINE_LOG_CATEGORY_STATIC(LogDominoOnlineAdmission, Log, All);

FText UDominoTransportSubsystem::GetOnlineRoomListStatus() const { return DominoText::Text(RoomListStatusSource); }
bool UDominoTransportSubsystem::ParseOnlineRoomList(const FString& Json,TArray<FDominoOnlineRoom>& OutRooms)
{
    OutRooms.Reset();if(Json.Len()>16384)return false;
    TSharedPtr<FJsonObject> O;const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;double Version=0;FString Type;
    if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),O)||!O||O->Values.Num()!=3||!O->TryGetNumberField(TEXT("v"),Version)||Version!=1||!O->TryGetStringField(TEXT("type"),Type)||Type!=TEXT("rooms")||!O->TryGetArrayField(TEXT("rooms"),Rows)||Rows->Num()>20)return false;
    TArray<FDominoOnlineRoom> Parsed;TSet<FString> Seen;
    for(const auto& Value:*Rows)
    {
        const TSharedPtr<FJsonObject>* Row=nullptr;FString Id;double Players=0,Capacity=0;bool Resume=false;
        if(!Value->TryGetObject(Row)||!Row||!Row->IsValid()||(*Row)->Values.Num()!=4||!(*Row)->TryGetStringField(TEXT("matchId"),Id)||!DominoTransportProtocol::IsValidMatchId(Id)||Seen.Contains(Id)||!(*Row)->TryGetNumberField(TEXT("players"),Players)||Players<1||Players>4||Players!=FMath::FloorToDouble(Players)||!(*Row)->TryGetNumberField(TEXT("capacity"),Capacity)||Capacity!=4||!(*Row)->TryGetBoolField(TEXT("resume"),Resume)||Players==4&&!Resume)return false;
        Seen.Add(Id);Parsed.Add({Id,int32(Players),Resume});
    }
    OutRooms=MoveTemp(Parsed);return true;
}
void UDominoTransportSubsystem::CancelOnlineRoomList()
{
    if(RoomListRequest){RoomListRequest->OnProcessRequestComplete().Unbind();RoomListRequest->SetHeader(TEXT("Authorization"),TEXT(""));RoomListRequest->CancelRequest();RoomListRequest.Reset();}
    OnlineRooms.Reset();RoomListStatusSource.Reset();++RoomListRevision;
}
#if WITH_DEV_AUTOMATION_TESTS
void UDominoTransportSubsystem::PreviewOnlineRoomsForTest()
{
    if(!GetWorld()||GetWorld()->GetNetMode()!=NM_Standalone||!FParse::Param(FCommandLine::Get(),TEXT("DominoNetworkFixture")))return;
    OnlineRooms={{TEXT("0123456789abcdef0123456789abcdef"),2},{TEXT("abcdef0123456789abcdef0123456789"),4,true}};
    RoomListStatusSource=TEXT("Choose a room and tap Join. No invite code needed.");++RoomListRevision;
}
#endif
bool UDominoTransportSubsystem::RefreshOnlineRooms()
{
    const FString Url=GetConfiguredOnlineBaseUrl();
    if(!IsInGameThread()||bShuttingDown||RoomListRequest||Mode!=EDominoTransportMode::Udp||!Account||!Account->IsReady()||Url.IsEmpty()||FPlatformTime::Seconds()-LastRoomListRequest<5.)return false;
    LastRoomListRequest=FPlatformTime::Seconds();OnlineRooms.Reset();++RoomListRevision;
    RoomListStatusSource=TEXT("Loading online rooms…");
    RoomListRequest=FHttpModule::Get().CreateRequest();auto R=RoomListRequest;
    R->SetURL(Url+TEXT("/matches"));R->SetVerb(TEXT("GET"));R->SetTimeout(15.f);
    R->SetHeader(TEXT("Authorization"),TEXT("Bearer ")+Account->Session.AccessToken);
    if(Url.StartsWith(TEXT("http://127.0.0.1:")))R->SetHeader(TEXT("CF-Connecting-IP"),TEXT("127.0.0.1"));
    const FString Owner=Account->GetProfile().UserId;
    R->OnProcessRequestComplete().BindWeakLambda(this,[this,Owner](FHttpRequestPtr Req,FHttpResponsePtr Response,bool Ok)
    {
        AsyncTask(ENamedThreads::GameThread,[Weak=TWeakObjectPtr<UDominoTransportSubsystem>(this),Owner,Req,Response,Ok]()
        {
            auto* S=Weak.Get();if(!S||S->bShuttingDown||S->RoomListRequest!=Req)return;
            const bool Current=S->Account&&S->Account->IsReady()&&S->Account->GetProfile().UserId==Owner&&S->Account->IsCurrentAccessToken(Req->GetHeader(TEXT("Authorization")).Mid(7));
            Req->SetHeader(TEXT("Authorization"),TEXT(""));S->RoomListRequest.Reset();S->OnlineRooms.Reset();++S->RoomListRevision;
            if(!Current){S->RoomListStatusSource=TEXT("Sign in to browse online rooms.");return;}
            S->RoomListStatusSource=TEXT("Could not load rooms. Tap Refresh to retry.");
            if(!Ok||!Response||Response->GetResponseCode()!=200||Response->GetContentLength()>16384)return;
            if(!ParseOnlineRoomList(Response->GetContentAsString(),S->OnlineRooms))return;
            S->RoomListStatusSource=S->OnlineRooms.IsEmpty()?TEXT("No open rooms. Create a room for your friends."):TEXT("Choose a room and tap Join. No invite code needed.");
        });
    });
    if(!R->ProcessRequest()){R->SetHeader(TEXT("Authorization"),TEXT(""));RoomListRequest.Reset();RoomListStatusSource=TEXT("Could not load rooms. Tap Refresh to retry.");return false;}
    return true;
}

bool UDominonlineAccountSubsystem::BeginCloudflareOnline(const FString& Url,const FString& Id,bool bCreate,bool bChaos)
{
    auto* T=GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
    return IsReady()&&T&&T->BeginOnlineRoom(Url,Id,Session.AccessToken,bCreate,false,bChaos);
}
bool UDominonlineAccountSubsystem::BeginFriendsVsBots(const FString& MatchId, bool bCreate)
{
    auto* GI = GetGameInstance();
    auto* T = GI ? GI->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
    if (!T || (!IsReady() && !HasGuestFriendSession())) return false;
    const auto& Credentials = IsOfflineGuest() ? GuestFriendSession : Session;
    return T->BeginOnlineRoom(T->GetConfiguredOnlineBaseUrl(), MatchId, Credentials.AccessToken, bCreate, true);
}
FString UDominoTransportSubsystem::GetConfiguredOnlineBaseUrl() const
{
    FString Value;GConfig->GetString(TEXT("Dominonline.Online"),TEXT("BaseUrl"),Value,GGameIni);
#if PLATFORM_ANDROID
    // Every Android build is compiled for one reviewed origin. A
    // packaged INI merge must not redirect or disable its reviewed endpoint.
    Value=DominoOnlineEndpoint::CompiledStagingBaseUrl;
#elif UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
    if(FParse::Param(FCommandLine::Get(),TEXT("DominonlineStaging")))Value=DominoOnlineEndpoint::CompiledStagingBaseUrl;
#endif
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if(FParse::Param(FCommandLine::Get(),TEXT("DominoMaster8Worker")))return TEXT("http://127.0.0.1:18786");
#endif
    return IsSafeBaseUrl(Value)&&DominoOnlineEndpoint::IsAllowedByCurrentBuild(Value)?Value:FString();
}
double UDominoTransportSubsystem::OnlineBackoffSeconds(int32 Attempt)
{
    return FMath::Min(15.0, FMath::Pow(2.0, static_cast<double>(FMath::Max(0, Attempt - 1))));
}
bool UDominoTransportSubsystem::ShouldAutoRecoverOnline() const
{
    return bHasConnected || (bOnlineSessionAutoRecover && OnlineRecoveryAttempts < 6 && IsRetryableOnlineError(LastNetworkErrorCode));
}
void UDominoTransportSubsystem::ScheduleAutoRecovery(double Now)
{
    if (RecoveryStarted <= 0.0) RecoveryStarted = Now;
    NextRecoveryAttempt = FMath::Max(OnlineRetryNotBefore, Now + OnlineBackoffSeconds(OnlineRecoveryAttempts + 1));
}
bool UDominoTransportSubsystem::BeginOnlineRoom(const FString& Url,const FString& Id,const FString& Token,bool bCreate,bool bFriendsVsBots,bool bChaos)
{
    if(!IsInGameThread()||bShuttingDown||TicketRequest||Mode!=EDominoTransportMode::Udp||
        !GetWorld()||GetWorld()->GetNetMode()!=NM_Standalone||!Account||
        !(Account->IsCurrentAccessToken(Token) || (bFriendsVsBots && Account->HasGuestFriendSession()
            && Token == Account->GuestFriendSession.AccessToken))||
        !IsSafeBaseUrl(Url)||!DominoOnlineEndpoint::IsAllowedByCurrentBuild(Url)||
        (!bCreate&&!DominoTransportProtocol::IsValidMatchId(Id)))return false;
    StopActiveTransport();bOnlineFlow=true;bOnlineSessionAutoRecover=true;bOnlineLobbyLeaveRequested=false;bOnlineLobbyLeaveConfirmed=false;
    bRetryRoomAdmission=true;bOnlineRoomCreate=bCreate;bFriendsVsBotsRoom=bFriendsVsBots;bChaosRoom=bChaos&&bCreate&&!bFriendsVsBots;bSpectating=false;
    LastNetworkErrorCode.Reset();OnlineRecoveryAttempts=0;AuthRecoveryAttempts=0;NextAuthRecovery=0;RecoveryStarted=NextRecoveryAttempt=PendingStarted=0;
    Mode=EDominoTransportMode::CloudflareWebSocket;BaseUrl=Url;MatchId=Id;TournamentSessionId.Reset();AccessToken=Token;
    ConnectionOwner=GetOnlineCredentials()->UserId;
    DominoTelemetry::Log(bCreate ? TEXT("online_room_create") : TEXT("online_room_join"));
    DominoTelemetry::LogMatchStart(TEXT("online"));
    return StartOnlineRoomRequest();
}

FString UDominoTransportSubsystem::GetWorkerRoutePrefix() const
{
    return TournamentSessionId.IsEmpty()
        ? (TEXT("/matches/") + MatchId)
        : (TEXT("/tournament-sessions/") + TournamentSessionId);
}

bool UDominoTransportSubsystem::ResolveTournamentWorkerUrl(const FString& Host, int32 Port, FString& OutBaseUrl)
{
    OutBaseUrl.Reset();
    // Codex O5 contract: port 8443 is the Worker transport marker; real HTTPS/WSS uses standard 443.
    if (Port != 8443 || Host.IsEmpty() || Host.Contains(TEXT(":")) || Host.Contains(TEXT("/")) || Host.Contains(TEXT(" ")))
        return false;
    const FString Candidate = TEXT("https://") + Host;
    if (!IsSafeBaseUrl(Candidate)) return false;
    OutBaseUrl = Candidate;
    return true;
}

FString UDominoTransportSubsystem::TournamentSessionToMatchId(const FString& InSessionId)
{
    FGuid Guid;
    if (!FGuid::ParseExact(InSessionId, EGuidFormats::DigitsWithHyphens, Guid) || !Guid.IsValid())
        return FString();
    return InSessionId.Replace(TEXT("-"), TEXT("")).ToLower();
}

FString UDominoTransportSubsystem::BuildTournamentJoinBody(const FString& JoinToken, const FString& EncryptionToken)
{
    TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
    Obj->SetStringField(TEXT("join_token"), JoinToken);
    Obj->SetStringField(TEXT("encryption_token"), EncryptionToken);
    FString Out;
    FJsonSerializer::Serialize(Obj, TJsonWriterFactory<>::Create(&Out));
    return Out;
}

bool UDominoTransportSubsystem::BeginTournamentSession(
    const FString& Url,
    const FString& InSessionId,
    const FString& JoinToken,
    const FString& EncryptionToken)
{
    const FString StrippedMatchId = TournamentSessionToMatchId(InSessionId);
    if (!IsInGameThread() || bShuttingDown || TicketRequest || Mode != EDominoTransportMode::Udp ||
        !GetWorld() || GetWorld()->GetNetMode() != NM_Standalone || !Account || !Account->IsReady() ||
        !IsSafeBaseUrl(Url) || !DominoOnlineEndpoint::IsAllowedByCurrentBuild(Url) ||
        !DominoTransportProtocol::IsValidMatchId(StrippedMatchId) ||
        JoinToken.IsEmpty() || EncryptionToken.IsEmpty())
    {
        return false;
    }
    const FString Token = Account->Session.AccessToken;
    if (Token.IsEmpty()) return false;
    StopActiveTransport();
    bOnlineFlow = true;
    bOnlineSessionAutoRecover = true;
    bOnlineLobbyLeaveRequested = false;
    bOnlineLobbyLeaveConfirmed = false;
    bRetryRoomAdmission = false;
    bOnlineRoomCreate = false;
    LastNetworkErrorCode.Reset();
    OnlineRecoveryAttempts = 0;
    RecoveryStarted = NextRecoveryAttempt = PendingStarted = 0;
    Mode = EDominoTransportMode::CloudflareWebSocket;
    BaseUrl = Url;
    MatchId = StrippedMatchId;
    TournamentSessionId = InSessionId;
    AccessToken = Token;
    ConnectionOwner = Account->GetProfile().UserId;
    SetState(EDominoTransportState::Connecting);
    DominoTelemetry::Log(TEXT("tournament_session_join"));
    DominoTelemetry::LogMatchStart(TEXT("tournament"));
    OnlineConnectionDeadline = FPlatformTime::Seconds() + 20.0;
    OnlineConnectionTimeoutCode = TEXT("room_request_timeout");

    TicketRequest = FHttpModule::Get().CreateRequest();
    auto R = TicketRequest;
    R->SetURL(Url + TEXT("/tournament-sessions/") + InSessionId + TEXT("/join"));
    R->SetVerb(TEXT("POST"));
    R->SetTimeout(15.f);
    R->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Token);
    R->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
    if (Url.StartsWith(TEXT("http://127.0.0.1:"))) R->SetHeader(TEXT("CF-Connecting-IP"), TEXT("127.0.0.1"));
    R->SetContentAsString(BuildTournamentJoinBody(JoinToken, EncryptionToken));
    const uint64 Generation = ConnectionGeneration;
    R->OnProcessRequestComplete().BindWeakLambda(this, [this, Generation](FHttpRequestPtr Req, FHttpResponsePtr Response, bool Ok)
    {
        AsyncTask(ENamedThreads::GameThread, [Weak = TWeakObjectPtr<UDominoTransportSubsystem>(this), Generation, Req, Response, Ok]()
        {
            auto* S = Weak.Get();
            if (!S || S->bShuttingDown || Generation != S->ConnectionGeneration || S->TicketRequest != Req) return;
            Req->SetHeader(TEXT("Authorization"), TEXT(""));
            Req->SetContent(TArray<uint8>());
            S->TicketRequest.Reset();
            if (!S->HasCurrentCloudOwner()) { S->DisconnectTransport(); return; }
            if (!Ok || !Response.IsValid() || Response->GetResponseCode() != 200)
            {
                S->RecordOnlineHttpFailure(Response ? Response->GetResponseCode() : 0,
                    Response ? Response->GetContentAsString() : FString(), false,
                    Response ? Response->GetHeader(TEXT("Retry-After")) : FString());
                if (Req->GetFailureReason() == EHttpFailureReason::TimedOut) S->LastNetworkErrorCode = TEXT("room_request_timeout");
                DominoTelemetry::LogOnlineJoinFailed(S->LastNetworkErrorCode);
                DominoTelemetry::RecordNonFatal(TEXT("tournament_join_failed"), S->LastNetworkErrorCode);
                S->ClearSensitiveToken();
                if (S->LastNetworkErrorCode == TEXT("auth_expired")) { S->SetState(EDominoTransportState::AuthenticationExpired); return; }
                S->SetState(EDominoTransportState::ConnectionFailed);
                return;
            }
            const FString FreshToken = S->Account->Session.AccessToken;
            const FString WorkerUrl = S->BaseUrl;
            const FString ActiveMatchId = S->MatchId;
            S->State = EDominoTransportState::Disconnected;
            if (!S->BeginCloudflareConnection(WorkerUrl, ActiveMatchId, FreshToken)
                && S->State != EDominoTransportState::MatchRecoveryPending
                && S->State != EDominoTransportState::AuthenticationExpired)
            {
                S->SetState(EDominoTransportState::ConnectionFailed);
            }
        });
    });
    if (!R->ProcessRequest())
    {
        R->OnProcessRequestComplete().Unbind();
        R->SetHeader(TEXT("Authorization"), TEXT(""));
        R->SetContent(TArray<uint8>());
        TicketRequest.Reset();
        LastNetworkErrorCode = TEXT("room_transport_failed");
        ClearSensitiveToken();
        SetState(EDominoTransportState::ConnectionFailed);
        return false;
    }
    return true;
}
bool UDominoTransportSubsystem::StartOnlineRoomRequest()
{
    if(!IsInGameThread()||bShuttingDown||TicketRequest||!GetWorld()||GetWorld()->GetNetMode()!=NM_Standalone||
        !HasCurrentCloudOwner()||!IsSafeBaseUrl(BaseUrl)||!DominoOnlineEndpoint::IsAllowedByCurrentBuild(BaseUrl)||
        (!bOnlineRoomCreate&&!DominoTransportProtocol::IsValidMatchId(MatchId)))
    {DisconnectTransport();return false;}
    const bool bCreate=bOnlineRoomCreate;
    const FString Url=BaseUrl,Id=MatchId,Token=GetOnlineCredentials()->AccessToken;
    AccessToken=Token;
    SetState(OnlineRecoveryAttempts>0?EDominoTransportState::Reconnecting:EDominoTransportState::Connecting);
    OnlineConnectionDeadline=FPlatformTime::Seconds()+20.;OnlineConnectionTimeoutCode=TEXT("room_request_timeout");
    TicketRequest=FHttpModule::Get().CreateRequest();auto R=TicketRequest;
    R->SetURL(Url+(bCreate?TEXT("/matches"):TEXT("/matches/")+Id+TEXT("/join")));
    R->SetVerb(TEXT("POST"));R->SetTimeout(15);R->SetHeader(TEXT("Authorization"),TEXT("Bearer ")+Token);
    R->SetHeader(TEXT("Content-Type"),TEXT("application/json"));
    if(Url.StartsWith(TEXT("http://127.0.0.1:")))R->SetHeader(TEXT("CF-Connecting-IP"),TEXT("127.0.0.1"));
    if (bFriendsVsBotsRoom) R->SetHeader(TEXT("X-Domino-Expected-Mode"), TEXT("friends_vs_bots"));
    FString Body = bFriendsVsBotsRoom && bCreate ? TEXT("{\"mode\":\"friends_vs_bots\"}")
        : bChaosRoom && bCreate ? TEXT("{\"mode\":\"chaos\"}") : TEXT("{}");
    if(!bCreate)
    {
        auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("type"),TEXT("join_match"));FString Error;
        if(!DominoTransportProtocol::BuildActionEnvelope(Id,0,FGuid::NewGuid().ToString(EGuidFormats::Digits),A,Body,Error)){DisconnectTransport();return false;}
    }
    R->SetContentAsString(Body);
    const uint64 Generation=ConnectionGeneration;
    R->OnProcessRequestComplete().BindWeakLambda(this,[this,Generation,bCreate](FHttpRequestPtr Req,FHttpResponsePtr Response,bool Ok)
    {
        AsyncTask(ENamedThreads::GameThread,[Weak=TWeakObjectPtr<UDominoTransportSubsystem>(this),Generation,bCreate,Req,Response,Ok]()
        {
            auto* S=Weak.Get();if(!S||S->bShuttingDown||Generation!=S->ConnectionGeneration||S->TicketRequest!=Req)return;
            Req->SetHeader(TEXT("Authorization"),TEXT(""));S->TicketRequest.Reset();
#if !UE_BUILD_SHIPPING
            UE_LOG(LogDominoOnlineAdmission, Display, TEXT("Online room response: create=%d transport_ok=%d http_status=%d failure=%s"),
                bCreate,Ok,Response.IsValid()?Response->GetResponseCode():0,LexToString(Req->GetFailureReason()));
#endif
            if(!S->HasCurrentCloudOwner()) {S->DisconnectTransport();return;}
            TSharedPtr<FJsonObject> O;
            const bool Parsed=Response&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()),O)&&O;
            if(!Ok||!Parsed||Response->GetResponseCode()!=200)
            {
                // A full or already running table: watch it instead of failing ("İzlə").
                const FString JoinCode=Response?DominoTransportProtocol::ReadStructuredErrorCode(Response->GetContentAsString()):FString();
                if(!bCreate&&!S->bFriendsVsBotsRoom&&!S->bSpectating&&S->Account&&S->Account->IsReady()&&!S->Account->IsOfflineGuest()&&
                    (JoinCode==TEXT("match_full")||JoinCode==TEXT("invalid_phase")))
                {
                    S->bSpectating=true;S->bRetryRoomAdmission=false;
                    const FString Token=S->GetOnlineCredentials()->AccessToken,Url=S->BaseUrl,Id=S->MatchId;S->State=EDominoTransportState::Disconnected;
                    if(!S->BeginCloudflareConnection(Url,Id,Token)&&S->State!=EDominoTransportState::AuthenticationExpired)S->SetState(EDominoTransportState::ConnectionFailed);
                    return;
                }
                S->RecordOnlineHttpFailure(Response?Response->GetResponseCode():0,
                    Response?Response->GetContentAsString():FString(),false,
                    Response?Response->GetHeader(TEXT("Retry-After")):FString());
                if(Req->GetFailureReason()==EHttpFailureReason::TimedOut)S->LastNetworkErrorCode=TEXT("room_request_timeout");
                DominoTelemetry::LogOnlineJoinFailed(S->LastNetworkErrorCode);
                DominoTelemetry::RecordNonFatal(TEXT("online_join_failed"), S->LastNetworkErrorCode);
                S->ClearSensitiveToken();
                if(S->LastNetworkErrorCode==TEXT("auth_expired")){S->SetState(EDominoTransportState::AuthenticationExpired);return;}
                if(S->ShouldAutoRecoverOnline()){S->ScheduleAutoRecovery(FPlatformTime::Seconds());S->SetState(EDominoTransportState::MatchRecoveryPending);return;}
                S->SetState(EDominoTransportState::ConnectionFailed);return;
            }
            FString Id=S->MatchId;if(bCreate&&(!O->TryGetStringField(TEXT("matchId"),Id)||!DominoTransportProtocol::IsValidMatchId(Id)))
            {S->LastNetworkErrorCode=TEXT("online_security_check_failed");S->bOnlineSessionAutoRecover=false;S->ClearSensitiveToken();S->SetState(EDominoTransportState::ConnectionFailed);return;}
            S->bRetryRoomAdmission=false;S->MatchId=Id;
            S->OnlineRecoveryAttempts=0;S->RecoveryStarted=S->NextRecoveryAttempt=0;
            const FString Token=S->GetOnlineCredentials()->AccessToken,Url=S->BaseUrl;S->State=EDominoTransportState::Disconnected;
            if(!S->BeginCloudflareConnection(Url,Id,Token)&&S->State!=EDominoTransportState::MatchRecoveryPending&&S->State!=EDominoTransportState::AuthenticationExpired)
                S->SetState(EDominoTransportState::ConnectionFailed);
        });
    });
    if(!R->ProcessRequest())
    {
        R->OnProcessRequestComplete().Unbind();R->SetHeader(TEXT("Authorization"),TEXT(""));TicketRequest.Reset();
        LastNetworkErrorCode=TEXT("room_transport_failed");ClearSensitiveToken();
        if(ShouldAutoRecoverOnline()){ScheduleAutoRecovery(FPlatformTime::Seconds());SetState(EDominoTransportState::MatchRecoveryPending);return true;}
        SetState(EDominoTransportState::ConnectionFailed);return false;
    }
    return true;
}
bool UDominoTransportSubsystem::CanSubmitOnlineAction() const
{
    const auto L=MatchViewModel.GetActionLifecycle();
    return !bSpectating&&HasCurrentCloudOwner()&&Mode==EDominoTransportMode::CloudflareWebSocket&&WebSocket&&WebSocket->IsConnected()&&
        (State==EDominoTransportState::Connected||State==EDominoTransportState::MatchRecovered)&&
        MatchViewModel.GetView().bValid&&MatchViewModel.GetView().bPrivateHandSynchronized&&
        L!=EDominoRemoteActionLifecycle::PendingServer&&L!=EDominoRemoteActionLifecycle::Recovering&&
        MatchViewModel.GetAcknowledgedVersion()<=MatchViewModel.GetView().StateVersion;
}

bool UDominoTransportSubsystem::WasFriendsVsBotsCreateUnavailable() const
{
    return bFriendsVsBotsRoom && bOnlineRoomCreate
        && (LastNetworkErrorCode == TEXT("not_found") || LastNetworkErrorCode == TEXT("online_room_unavailable"));
}

void UDominoTransportSubsystem::RequestFriendsVsBotsRewardStatus(TFunction<void(bool)> Completion)
{
    const auto* Credentials = GetOnlineCredentials();
    if (!Credentials || !HasCurrentCloudOwner() || !GetRemoteMatchView().bFriendsVsBots)
    { Completion(false); return; }
    auto Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(BaseUrl + GetWorkerRoutePrefix() + TEXT("/result"));
    Request->SetVerb(TEXT("GET"));
    Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Credentials->AccessToken);
    Request->SetHeader(TEXT("X-Domino-Room-Modes"), TEXT("1"));
    Request->SetTimeout(5.f);
    Request->OnProcessRequestComplete().BindWeakLambda(this,
        [Weak = TWeakObjectPtr<UDominoTransportSubsystem>(this), Match = MatchId, Completion = MoveTemp(Completion)]
        (FHttpRequestPtr Req, FHttpResponsePtr Response, bool bOk)
        {
            Req->SetHeader(TEXT("Authorization"), FString());
            if (!Weak.IsValid() || Weak->MatchId != Match) return;
            TSharedPtr<FJsonObject> Json;
            bool bUnpaid = false;
            if (bOk && Response && Response->GetResponseCode() == 200 &&
                FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()), Json) && Json)
                Json->TryGetBoolField(TEXT("unpaid"), bUnpaid);
            Completion(bUnpaid);
        });
    Request->ProcessRequest();
}

bool UDominoTransportSubsystem::RequestOnlineLobbyLeave(FString& OutError)
{
    OutError.Reset();
    const FDominoRemoteMatchView& View=MatchViewModel.GetView();
    if(!IsInGameThread()||bShuttingDown||bOnlineLobbyLeaveRequested||!TournamentSessionId.IsEmpty()||!CanSubmitOnlineAction()||!View.bValid||
        (View.Status!=TEXT("waiting")&&View.Status!=TEXT("lobby_ready")))
    {
        OutError=TEXT("online_lobby_leave_unavailable");
        return false;
    }

    TSharedRef<FJsonObject> Action=MakeShared<FJsonObject>();
    Action->SetStringField(TEXT("type"),TEXT("leave_match"));
    bOnlineLobbyLeaveRequested=true;
    bOnlineLobbyLeaveConfirmed=false;
    if(!SubmitAction(View.StateVersion,FGuid::NewGuid().ToString(EGuidFormats::Digits),Action,OutError))
    {
        bOnlineLobbyLeaveRequested=false;
        return false;
    }
    return true;
}

bool UDominoTransportSubsystem::ConsumeOnlineLobbyLeaveConfirmed()
{
    if(!bOnlineLobbyLeaveConfirmed)return false;
    bOnlineLobbyLeaveConfirmed=false;
    return true;
}

void UDominoTransportSubsystem::ReconnectOnline()
{
    if(!IsInGameThread()||!bOnlineFlow||Mode!=EDominoTransportMode::CloudflareWebSocket||!HasCurrentCloudOwner())return;
    StopActiveTransport();MatchViewModel.BeginRecovery();SetState(EDominoTransportState::MatchRecoveryPending);
}
bool UDominoTransportSubsystem::IsRetryableOnlineError(const FString& Code)
{
    return Code==TEXT("room_transport_failed")||Code==TEXT("ticket_transport_failed")||
        Code==TEXT("socket_connection_failed")||Code==TEXT("connection_closed")||
        Code==TEXT("recovery_exhausted")||Code==TEXT("room_request_timeout")||
        Code==TEXT("ticket_request_timeout")||Code==TEXT("socket_connect_timeout")||
        Code==TEXT("snapshot_timeout")||Code==TEXT("auth_unavailable")||
        Code==TEXT("pilot_unavailable")||Code==TEXT("rate_limited");
}
void UDominoTransportSubsystem::RecordOnlineHttpFailure(int32 HttpStatus,const FString& Body,bool bTicket,const FString& RetryAfter)
{
    FString Code=Body.Len()<=16384?DominoTransportProtocol::ReadStructuredErrorCode(Body):FString();
    if(Code.IsEmpty()&&Body.Len()<=16384)
    {
        // The gateway returns {error: code}; Durable Objects also use the v1
        // envelope. Only known plain gateway codes may influence retry policy.
        TSharedPtr<FJsonObject> Object;FString GatewayCode;
        if(FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body),Object)&&Object&&
            Object->Values.Num()==1&&Object->TryGetStringField(TEXT("error"),GatewayCode))
            for(const TCHAR* Known:{TEXT("auth_expired"),TEXT("invalid_token"),TEXT("unauthenticated"),TEXT("invalid_ticket"),
                TEXT("online_security_check_failed"),TEXT("ticket_response_invalid"),TEXT("not_member"),TEXT("session_superseded"),
                TEXT("online_room_unavailable"),TEXT("not_found"),TEXT("pilot_forbidden"),TEXT("pilot_disabled"),TEXT("player_banned"),
                TEXT("pilot_config_invalid"),TEXT("invalid_auth_config"),TEXT("auth_unavailable"),TEXT("pilot_unavailable"),TEXT("rate_limited")})
                if(GatewayCode==Known){Code=Known;break;}
    }
    OnlineConnectionDeadline=0;OnlineConnectionTimeoutCode.Reset();OnlineRetryNotBefore=0;
    const bool Auth=Code==TEXT("auth_expired")||Code==TEXT("invalid_token")||Code==TEXT("unauthenticated")||Code==TEXT("invalid_ticket");
    const bool Terminal=Code==TEXT("online_security_check_failed")||Code==TEXT("ticket_response_invalid")||Code==TEXT("not_member")||
        Code==TEXT("session_superseded")||Code==TEXT("online_room_unavailable")||Code==TEXT("not_found")||Code==TEXT("pilot_forbidden")||
        Code==TEXT("pilot_disabled")||Code==TEXT("pilot_config_invalid")||Code==TEXT("invalid_auth_config")||Code==TEXT("player_banned");
    if(HttpStatus==401||Auth){LastNetworkErrorCode=TEXT("auth_expired");return;}
    if(Terminal){LastNetworkErrorCode=Code;return;}
    if(HttpStatus==403){LastNetworkErrorCode=TEXT("online_access_unavailable");return;}
    if(HttpStatus==404||HttpStatus==410){LastNetworkErrorCode=TEXT("online_room_unavailable");return;}
    if(HttpStatus==408){LastNetworkErrorCode=bTicket?TEXT("ticket_request_timeout"):TEXT("room_request_timeout");return;}
    if(HttpStatus==429)
    {
        double Delay=5.;const FString Header=RetryAfter.TrimStartAndEnd();
        bool Digits=!Header.IsEmpty()&&Header.Len()<=10;
        for(TCHAR C:Header)if(C<TEXT('0')||C>TEXT('9')){Digits=false;break;}
        FDateTime RetryDate;
        if(Digits)Delay=FCString::Atod(*Header);
        else if(Header.Len()<=128&&FDateTime::ParseHttpDate(Header,RetryDate))Delay=(RetryDate-FDateTime::UtcNow()).GetTotalSeconds();
        OnlineRetryNotBefore=FPlatformTime::Seconds()+FMath::Clamp(Delay,1.,86400.);
        NextRecoveryAttempt=FMath::Max(NextRecoveryAttempt,OnlineRetryNotBefore);
        LastNetworkErrorCode=TEXT("rate_limited");return;
    }
    if(HttpStatus>=500&&HttpStatus<=599){LastNetworkErrorCode=bTicket?TEXT("ticket_transport_failed"):TEXT("room_transport_failed");return;}
    LastNetworkErrorCode=!Code.IsEmpty()?Code:(bTicket?TEXT("ticket_rejected"):TEXT("room_transport_failed"));
}
bool UDominoTransportSubsystem::CanRetryOnlineConnection() const
{
    return !bShuttingDown&&bOnlineFlow&&Mode==EDominoTransportMode::CloudflareWebSocket&&
        State==EDominoTransportState::ConnectionFailed&&!TicketRequest&&HasCurrentCloudOwner()&&
        FPlatformTime::Seconds()>=OnlineRetryNotBefore&&IsRetryableOnlineError(LastNetworkErrorCode);
}
bool UDominoTransportSubsystem::RetryOnlineConnection()
{
    if(!IsInGameThread()||!CanRetryOnlineConnection())return false;
    // Copy before cancellation: BaseUrl/MatchId are transport-owned strings, and
    // retry must acquire the current credential after a possible token refresh.
    const FString Url=BaseUrl,Id=MatchId,Token=GetOnlineCredentials()->AccessToken;
    const bool Admission=bRetryRoomAdmission,Create=bOnlineRoomCreate,bFriendsVsBots=bFriendsVsBotsRoom,bChaos=bChaosRoom;
    if(Admission)
    {
        DisconnectTransport();
        return BeginOnlineRoom(Url,Id,Token,Create,bFriendsVsBots,bChaos);
    }
    OnlineRecoveryAttempts=0;RecoveryStarted=NextRecoveryAttempt=PendingStarted=0;
    // Existing-match recovery retains the canonical pending move ID/envelope.
    return BeginCloudflareConnection(Url,Id,Token);
}
void UDominoTransportSubsystem::TickOnlineRecovery()
{
    if(!bOnlineFlow||bShuttingDown||Mode!=EDominoTransportMode::CloudflareWebSocket)return;
    const double Now=FPlatformTime::Seconds();
#if WITH_DEV_AUTOMATION_TESTS
    if (!bTestCloudSessionActive)
#endif
    {
        if (bFriendsVsBotsRoom && Account && Account->IsOfflineGuest())
        {
            if (!Account->HasGuestFriendSession())
            {
                if (!Account->bGuestFriendRequestPending && Now >= OnlineRetryNotBefore)
                {
                    OnlineRetryNotBefore = Now + 5.;
                    Account->EnsureGuestFriendSession([](bool) {});
                }
                return;
            }
        }
        else
        {
            if (!Account || !Account->HasSession()) { DisconnectTransport(); return; }
            if (!Account->IsReady()) return;
        }
    }
    if(!HasCurrentCloudOwner()){DisconnectTransport();return;}
    if(OnlineConnectionDeadline>0&&Now>=OnlineConnectionDeadline)
    {
        const FString TimeoutCode=OnlineConnectionTimeoutCode;
        StopActiveTransport();MatchViewModel.BeginRecovery();LastNetworkErrorCode=TimeoutCode;
        if(ShouldAutoRecoverOnline()){ScheduleAutoRecovery(Now);SetState(EDominoTransportState::MatchRecoveryPending);}
        else SetState(EDominoTransportState::ConnectionFailed);
        return;
    }
    if(ForegroundProbeDeadline>0&&Now>=ForegroundProbeDeadline)
    {
        ForegroundProbeDeadline=0;
        LastNetworkErrorCode=TEXT("connection_closed");
        ReconnectOnline();
        return;
    }
    // A newly reconnected socket is waiting for its authenticated snapshot.
    // Do not replace it with another ticket while this bounded phase is active.
    if(OnlineConnectionDeadline>0&&State==EDominoTransportState::MatchRecoveryPending)return;
    const bool Pending=MatchViewModel.GetActionLifecycle()==EDominoRemoteActionLifecycle::PendingServer;
    if(Pending&&PendingStarted==0)PendingStarted=Now;
    if(!Pending)PendingStarted=0;
    if(Pending&&Now-PendingStarted>15){PendingStarted=0;ReconnectOnline();}
    // The socket was bound to the JWT that was current when it connected. When that JWT
    // expires mid-match (4001), the account has normally refreshed already: reconnect
    // with the fresh token instead of stranding the player on "session expired".
    if(State==EDominoTransportState::AuthenticationExpired&&!TicketRequest&&AuthRecoveryAttempts<3&&Now>=NextAuthRecovery)
    {
        const auto* Credentials=GetOnlineCredentials();
        const int64 UnixNow=FDateTime::UtcNow().ToUnixTimestamp();
        NextAuthRecovery=Now+10.;
        if(Credentials&&Credentials->NeedsRefresh(UnixNow))
        {
            if(Account&&Account->IsReady()&&!Account->IsOfflineGuest())Account->RefreshSession();
            return;
        }
        if(Credentials)
        {
            ++AuthRecoveryAttempts;
            LastNetworkErrorCode.Reset();OnlineRecoveryAttempts=0;RecoveryStarted=0;
            MatchViewModel.BeginRecovery();
            ScheduleAutoRecovery(Now);
            SetState(EDominoTransportState::MatchRecoveryPending);
        }
        return;
    }
    if(State==EDominoTransportState::MatchRecovered||State==EDominoTransportState::Connected)
    {
        RecoveryStarted=NextRecoveryAttempt=0;OnlineRecoveryAttempts=0;AuthRecoveryAttempts=0;
        if(MatchViewModel.GetActionLifecycle()==EDominoRemoteActionLifecycle::Recovering)
        {FString Error;RetryPendingRemoteActionAfterRecovery(Error);}
        return;
    }
    if(State!=EDominoTransportState::MatchRecoveryPending||TicketRequest)return;
    if(RecoveryStarted==0)RecoveryStarted=Now;
    // Revision conflicts recover on the existing authenticated socket first.
    // A fresh snapshot has a bounded wait, without spending another ticket.
    if(bSnapshotRequested&&WebSocket&&WebSocket->IsConnected()&&Now-RecoveryStarted<15)return;
    if(Now-RecoveryStarted>=90||OnlineRecoveryAttempts>=6)
    {StopActiveTransport();MatchViewModel.Clear();LastNetworkErrorCode=TEXT("recovery_exhausted");SetState(EDominoTransportState::ConnectionFailed);return;}
    if(Now<NextRecoveryAttempt)return;
    ++OnlineRecoveryAttempts;NextRecoveryAttempt=FMath::Max(OnlineRetryNotBefore,Now+OnlineBackoffSeconds(OnlineRecoveryAttempts+1));
    if(bRetryRoomAdmission)StartOnlineRoomRequest();
    else BeginCloudflareConnection(BaseUrl,MatchId,GetOnlineCredentials()->AccessToken);
}

bool UDominoTransportSubsystem::RejoinActiveMatch(const FString& InMatchId, const FString& InMode)
{
    if (!IsInGameThread() || bShuttingDown || !Account || !Account->IsReady() || Account->IsOfflineGuest())
        return false;
    const FString Url = GetConfiguredOnlineBaseUrl();
    if (Url.IsEmpty()) return false;
    return BeginOnlineRoom(Url, InMatchId, Account->Session.AccessToken, false, InMode == TEXT("friends_vs_bots"));
}

TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> UDominoTransportSubsystem::SendAuthenticatedWorkerRequest(
    const FString& Method,
    const FString& Path,
    const FString& Body,
    TFunction<void(bool, int32, const FString&)> Completion)
{
    const FString Url = GetConfiguredOnlineBaseUrl();
    if (!IsInGameThread() || bShuttingDown || !Account || !Account->IsReady() || Account->IsOfflineGuest() ||
        Url.IsEmpty() || !Path.StartsWith(TEXT("/")))
        return nullptr;

    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(Url + Path);
    Request->SetVerb(Method);
    Request->SetTimeout(10.f);
    Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Account->Session.AccessToken);
    Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
    if (!Body.IsEmpty() || Method == TEXT("POST"))
    {
        Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
        Request->SetContentAsString(Body.IsEmpty() ? TEXT("{}") : Body);
    }
    if (Url.StartsWith(TEXT("http://127.0.0.1:"))) Request->SetHeader(TEXT("CF-Connecting-IP"), TEXT("127.0.0.1"));

    const FString Owner = Account->GetProfile().UserId;
    const TWeakObjectPtr<UDominoTransportSubsystem> WeakThis(this);
    const TSharedRef<TFunction<void(bool, int32, const FString&)>> SharedCompletion =
        MakeShared<TFunction<void(bool, int32, const FString&)>>(MoveTemp(Completion));
    Request->OnProcessRequestComplete().BindLambda(
        [WeakThis, Owner, SharedCompletion](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bOk)
        {
            const bool bConnected = bOk && Response.IsValid();
            const int32 StatusCode = bConnected ? Response->GetResponseCode() : 0;
            const FString ResponseBody = bConnected ? Response->GetContentAsString() : FString();
            AsyncTask(ENamedThreads::GameThread,
                [WeakThis, Owner, Req, bConnected, StatusCode, ResponseBody, SharedCompletion]()
                {
                    if (Req.IsValid()) Req->SetHeader(TEXT("Authorization"), TEXT(""));
                    UDominoTransportSubsystem* Self = WeakThis.Get();
                    if (!Self || Self->bShuttingDown || !Self->Account || !Self->Account->IsReady() ||
                        Self->Account->GetProfile().UserId != Owner)
                        return;
                    if (*SharedCompletion) (*SharedCompletion)(bConnected, StatusCode, ResponseBody);
                });
        });
    if (!Request->ProcessRequest())
    {
        Request->OnProcessRequestComplete().Unbind();
        Request->SetHeader(TEXT("Authorization"), TEXT(""));
        return nullptr;
    }
    return Request;
}

void UDominoTransportSubsystem::NotifyIntentionalActiveMatchLeave(
    const FString& InBaseUrl,
    const FString& InMatchId,
    const FString& InAccessToken)
{
    if (!IsInGameThread() || bShuttingDown || InAccessToken.IsEmpty() ||
        !IsSafeBaseUrl(InBaseUrl) || !DominoOnlineEndpoint::IsAllowedByCurrentBuild(InBaseUrl) ||
        !DominoTransportProtocol::IsValidMatchId(InMatchId))
        return;

    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(InBaseUrl + TEXT("/my-active-match/leave"));
    Request->SetVerb(TEXT("POST"));
    Request->SetTimeout(10.f);
    Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + InAccessToken);
    Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
    Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
    if (InBaseUrl.StartsWith(TEXT("http://127.0.0.1:"))) Request->SetHeader(TEXT("CF-Connecting-IP"), TEXT("127.0.0.1"));
    Request->SetContentAsString(FString::Printf(TEXT("{\"matchId\":\"%s\"}"), *InMatchId));
    Request->OnProcessRequestComplete().BindLambda([](FHttpRequestPtr Req, FHttpResponsePtr, bool)
    {
        if (Req.IsValid()) Req->SetHeader(TEXT("Authorization"), TEXT(""));
    });
    if (!Request->ProcessRequest())
    {
        Request->OnProcessRequestComplete().Unbind();
        Request->SetHeader(TEXT("Authorization"), TEXT(""));
    }
}
