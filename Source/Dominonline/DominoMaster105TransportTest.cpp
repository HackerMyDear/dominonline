#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "DominoTransportSubsystem.h"
#include "DominoOnlineEndpoint.h"
#include "DominonlineAccountSubsystem.h"
#include "Engine/GameInstance.h"
#include "HttpModule.h"
#include "IWebSocket.h"
#include "UObject/StrongObjectPtr.h"

struct FDominoMaster105TransportAccessor
{
    static void Bind(UDominoTransportSubsystem& Transport, UDominonlineAccountSubsystem* Account)
    { Transport.BindAccount(Account); }
    static void Failure(UDominoTransportSubsystem& Transport, const FString& Code)
    {
        Transport.Mode=EDominoTransportMode::CloudflareWebSocket;
        Transport.bOnlineFlow=true;
        Transport.ConnectionOwner=Transport.Account->GetProfile().UserId;
        Transport.BaseUrl=DominoOnlineEndpoint::CompiledStagingBaseUrl;
        Transport.LastNetworkErrorCode=Code;
        Transport.SetState(EDominoTransportState::ConnectionFailed);
    }
    static uint64 ExpiringRequest(UDominoTransportSubsystem& Transport, bool bEstablished)
    {
        Transport.Mode=EDominoTransportMode::CloudflareWebSocket;
        Transport.bOnlineFlow=true;
        Transport.ConnectionOwner=Transport.Account->GetProfile().UserId;
        Transport.BaseUrl=DominoOnlineEndpoint::CompiledStagingBaseUrl;
        Transport.bHasConnected=bEstablished;
        Transport.bRetryRoomAdmission=!bEstablished;
        Transport.TicketRequest=FHttpModule::Get().CreateRequest(); // Never ProcessRequest.
        Transport.SetState(EDominoTransportState::Connecting);
        Transport.OnlineConnectionDeadline=FPlatformTime::Seconds()-1.;
        Transport.OnlineConnectionTimeoutCode=bEstablished?TEXT("snapshot_timeout"):TEXT("room_request_timeout");
        return Transport.ConnectionGeneration;
    }
    static uint64 Generation(const UDominoTransportSubsystem& Transport)
    { return Transport.ConnectionGeneration; }
    static void Connecting(UDominoTransportSubsystem& Transport)
    { Transport.SetState(EDominoTransportState::Connecting); }
    static uint64 AwaitingSnapshot(UDominoTransportSubsystem& Transport)
    {
        Transport.StopActiveTransport();
        Transport.bHasConnected=true;
        Transport.OnlineRecoveryAttempts=3;
        Transport.NextRecoveryAttempt=0;
        Transport.SetState(EDominoTransportState::MatchRecoveryPending);
        Transport.OnlineConnectionDeadline=FPlatformTime::Seconds()+15.;
        Transport.OnlineConnectionTimeoutCode=TEXT("snapshot_timeout");
        return Transport.ConnectionGeneration;
    }
    static void HttpFailure(UDominoTransportSubsystem& Transport,int32 Status,const FString& Body,bool Ticket,const FString& RetryAfter=FString())
    {
        Failure(Transport,TEXT("room_transport_failed"));
        Transport.RecordOnlineHttpFailure(Status,Body,Ticket,RetryAfter);
        Transport.SetState(Transport.LastNetworkErrorCode==TEXT("auth_expired")?EDominoTransportState::AuthenticationExpired:EDominoTransportState::ConnectionFailed);
    }
    static void TicketReply(UDominoTransportSubsystem& Transport,const FHttpResponsePtr& Response)
    {
        Failure(Transport,TEXT("ticket_transport_failed"));
        Transport.bHasConnected=false;
        Transport.TicketRequest=FHttpModule::Get().CreateRequest(); // Never ProcessRequest.
        Transport.SetState(EDominoTransportState::Connecting);
        Transport.HandleTicketResponse(Transport.ConnectionGeneration,Transport.TicketRequest,Response,true);
    }
    static void ExpireRetryAfter(UDominoTransportSubsystem& Transport)
    { Transport.OnlineRetryNotBefore=FPlatformTime::Seconds()-1.; }
    static double RetryWait(const UDominoTransportSubsystem& Transport)
    { return Transport.OnlineRetryNotBefore-FPlatformTime::Seconds(); }
    static void Socket(UDominoTransportSubsystem& Transport,const TSharedPtr<IWebSocket>& Socket)
    { Transport.WebSocket=Socket; }
};

namespace DominoMaster105TransportTests
{
    class FConnectingWebSocket final : public IWebSocket
    {
    public:
        int32 CloseCount=0,CloseCode=0;
        bool bCallbacksClearedBeforeClose=false;
        void Connect() override {}
        void Close(int32 Code,const FString&) override
        {
            ++CloseCount;CloseCode=Code;
            bCallbacksClearedBeforeClose=!Connected.IsBound()&&!Error.IsBound()&&!Closed.IsBound()&&!Message.IsBound();
        }
        bool IsConnected() override { return false; }
        void Send(const FString&) override {}
        void Send(const void*,SIZE_T,bool) override {}
        void SetTextMessageMemoryLimit(uint64) override {}
        FWebSocketConnectedEvent& OnConnected() override { return Connected; }
        FWebSocketConnectionErrorEvent& OnConnectionError() override { return Error; }
        FWebSocketClosedEvent& OnClosed() override { return Closed; }
        FWebSocketMessageEvent& OnMessage() override { return Message; }
        FWebSocketBinaryMessageEvent& OnBinaryMessage() override { return Binary; }
        FWebSocketRawMessageEvent& OnRawMessage() override { return Raw; }
        FWebSocketMessageSentEvent& OnMessageSent() override { return Sent; }
    private:
        FWebSocketConnectedEvent Connected;
        FWebSocketConnectionErrorEvent Error;
        FWebSocketClosedEvent Closed;
        FWebSocketMessageEvent Message;
        FWebSocketBinaryMessageEvent Binary;
        FWebSocketRawMessageEvent Raw;
        FWebSocketMessageSentEvent Sent;
    };
    class FResponse final : public IHttpResponse
    {
    public:
        FResponse(int32 InStatus,const FString& InBody,const FString& InRetryAfter=FString())
            : Status(InStatus),Body(InBody),RetryAfter(InRetryAfter)
        { const FTCHARToUTF8 Utf8(*Body);Content.Append(reinterpret_cast<const uint8*>(Utf8.Get()),Utf8.Length()); }
        const FString& GetURL() const override { return Url; }
        const FString& GetEffectiveURL() const override { return Url; }
        EHttpRequestStatus::Type GetStatus() const override { return EHttpRequestStatus::Succeeded; }
        EHttpFailureReason GetFailureReason() const override { return EHttpFailureReason::None; }
        FString GetURLParameter(const FString&) const override { return FString(); }
        FString GetHeader(const FString& Name) const override { return Name==TEXT("Retry-After")?RetryAfter:FString(); }
        TArray<FString> GetAllHeaders() const override { return {}; }
        FString GetContentType() const override { return TEXT("application/json"); }
        uint64 GetContentLength() const override { return Content.Num(); }
        const TArray<uint8>& GetContent() const override { return Content; }
        TArray<uint8> TakeContent() override { return MoveTemp(Content); }
        int32 GetResponseCode() const override { return Status; }
        FString GetContentAsString() const override { return Body; }
        FUtf8StringView GetContentAsUtf8StringView() const override
        { return FUtf8StringView(reinterpret_cast<const UTF8CHAR*>(Content.GetData()),Content.Num()); }
    private:
        int32 Status;
        FString Body,RetryAfter,Url=TEXT("https://fixture.invalid");
        TArray<uint8> Content;
    };
    class FSessionStore final : public IDominonlineSessionStore
    {
    public:
        bool Load(FString&) override { return false; }
        bool Save(const FString&) override { return true; }
        bool Clear() override { return true; }
    };
    class FAccountHttp final : public IDominonlineAccountTransport
    {
    public:
        TArray<FDominonlineHttpCompletion> Pending;
        TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest,const FString&,
            const FString&,const FString&,FDominonlineHttpCompletion Completion) override
        { Pending.Add(MoveTemp(Completion));return nullptr; }
        void Reply(const FString& Json)
        { auto Completion=MoveTemp(Pending[0]);Pending.RemoveAt(0);Completion({true,200,Json}); }
    };
    struct FFixture
    {
        TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};
        TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(Owner.Get())};
        TStrongObjectPtr<UDominoTransportSubsystem> Transport{NewObject<UDominoTransportSubsystem>(Owner.Get())};
        TSharedRef<FAccountHttp> Http=MakeShared<FAccountHttp>();
        FFixture()
        {
            Account->InstallTestServices(Http,MakeShared<FSessionStore>());
            FDominoMaster105TransportAccessor::Bind(*Transport,Account.Get());
        }
        ~FFixture(){Transport->DisconnectTransport();Account->Logout();}
        void Ready()
        {
            Account->Login(TEXT("master105@example.invalid"),TEXT("fixture-password"));
            Http->Reply(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"11111111-1111-4111-8111-111111111111\"}}"));
            Http->Reply(TEXT("[{\"id\":\"11111111-1111-4111-8111-111111111111\",\"username\":\"master105_fixture\",\"display_name\":\"QA\",\"level\":1,\"xp\":95,\"coins\":7}]"));
            Http->Reply(TEXT("\"player\""));
            Http->Reply(TEXT("[{\"level\":1,\"total_xp\":95,\"level_start_xp\":0,\"next_level\":2,\"next_level_xp\":100}]"));
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster105ConnectionTimeout,
    "Dominonline.Master105.Transport.BoundedConnectionAndRetry",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoMaster105ConnectionTimeout::RunTest(const FString&)
{
    using namespace DominoMaster105TransportTests;FFixture F;F.Ready();
    TestTrue(TEXT("Authenticated fixture ready"),F.Account->IsReady());
    const uint64 Before=FDominoMaster105TransportAccessor::ExpiringRequest(*F.Transport,false);
    F.Transport->TickOnlineRecovery();
    TestEqual(TEXT("An unresponsive initial admission ends instead of waiting forever"),
        F.Transport->GetTransportState(),EDominoTransportState::ConnectionFailed);
    TestEqual(TEXT("Failure identifies the admission phase without raw platform errors"),
        F.Transport->GetLastNetworkErrorCode(),FString(TEXT("room_request_timeout")));
    TestEqual(TEXT("Timed out request is canceled and no longer blocks retry"),F.Transport->GetPendingRequestCount(),0);
    TestTrue(TEXT("Late callbacks are invalidated before exposing retry"),FDominoMaster105TransportAccessor::Generation(*F.Transport)>Before);
    TestTrue(TEXT("Current account can explicitly retry transient admission failure"),F.Transport->CanRetryOnlineConnection());
    FDominoMaster105TransportAccessor::Connecting(*F.Transport);
    TestFalse(TEXT("Rapid taps cannot retry an already connecting request"),F.Transport->CanRetryOnlineConnection());
    F.Transport->DisconnectTransport();
    FDominoMaster105TransportAccessor::ExpiringRequest(*F.Transport,true);
    F.Transport->TickOnlineRecovery();
    TestEqual(TEXT("An established match timeout enters bounded recovery"),
        F.Transport->GetTransportState(),EDominoTransportState::MatchRecoveryPending);
    TestEqual(TEXT("Socket snapshot timeout is distinguishable from admission failure"),
        F.Transport->GetLastNetworkErrorCode(),FString(TEXT("snapshot_timeout")));
    const uint64 WaitingGeneration=FDominoMaster105TransportAccessor::AwaitingSnapshot(*F.Transport);
    F.Transport->TickOnlineRecovery();
    TestEqual(TEXT("A reconnected socket may wait for its bounded authenticated snapshot"),
        F.Transport->GetTransportState(),EDominoTransportState::MatchRecoveryPending);
    TestEqual(TEXT("Slow mobile snapshot delivery does not spend another recovery attempt"),F.Transport->GetOnlineRecoveryAttempts(),3);
    TestEqual(TEXT("Waiting for a snapshot does not cancel the current socket generation"),
        FDominoMaster105TransportAccessor::Generation(*F.Transport),WaitingGeneration);
    FDominoMaster105TransportAccessor::Failure(*F.Transport,TEXT("socket_connection_failed"));
    F.Account->Logout();
    TestFalse(TEXT("Logout cannot replay a previous account's request"),F.Transport->CanRetryOnlineConnection());
    TestFalse(TEXT("Logout retry makes no new connection"),F.Transport->RetryOnlineConnection());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster105TerminalRetryGuards,
    "Dominonline.Master105.Transport.TerminalFailuresCannotRetry",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoMaster105TerminalRetryGuards::RunTest(const FString&)
{
    using namespace DominoMaster105TransportTests;FFixture F;
    TestFalse(TEXT("Unauthenticated account cannot retry"),F.Transport->RetryOnlineConnection());F.Ready();
    for(const TCHAR* Code:{TEXT("auth_expired"),TEXT("session_superseded"),TEXT("online_security_check_failed"),
        TEXT("ticket_response_invalid"),TEXT("not_member"),TEXT("online_room_unavailable")})
    {
        FDominoMaster105TransportAccessor::Failure(*F.Transport,Code);
        TestFalse(FString::Printf(TEXT("Terminal failure %s cannot bypass the guard"),Code),F.Transport->CanRetryOnlineConnection());
        TestFalse(TEXT("Terminal retry cannot issue HTTP"),F.Transport->RetryOnlineConnection());
    }
    FDominoMaster105TransportAccessor::Failure(*F.Transport,TEXT("ticket_request_timeout"));
    TestTrue(TEXT("A transient ticket timeout permits manual retry"),F.Transport->CanRetryOnlineConnection());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster105HttpRetryPolicy,
    "Dominonline.Master105.Transport.HttpTransientAndTerminalRetryPolicy",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoMaster105HttpRetryPolicy::RunTest(const FString&)
{
    using namespace DominoMaster105TransportTests;FFixture F;F.Ready();
    for(bool Ticket:{false,true})
    {
        for(int32 Status:{408,500,502,503,504})
        {
            FDominoMaster105TransportAccessor::HttpFailure(*F.Transport,Status,TEXT("{\"error\":\"auth_unavailable\"}"),Ticket);
            TestTrue(FString::Printf(TEXT("HTTP %d can retry its %s phase"),Status,Ticket?TEXT("ticket"):TEXT("admission")),F.Transport->CanRetryOnlineConnection());
        }
        FDominoMaster105TransportAccessor::HttpFailure(*F.Transport,429,TEXT("{\"error\":\"rate_limited\"}"),Ticket,TEXT("30"));
        TestFalse(TEXT("HTTP 429 prevents manual retry during Retry-After"),F.Transport->CanRetryOnlineConnection());
        const double Wait=FDominoMaster105TransportAccessor::RetryWait(*F.Transport);
        TestTrue(TEXT("Retry-After seconds are honored"),Wait>29.&&Wait<=30.);
        FDominoMaster105TransportAccessor::ExpireRetryAfter(*F.Transport);
        TestTrue(TEXT("HTTP 429 exposes manual retry after its delay"),F.Transport->CanRetryOnlineConnection());
        FDominoMaster105TransportAccessor::HttpFailure(*F.Transport,429,TEXT("{}"),Ticket,(FDateTime::UtcNow()+FTimespan::FromSeconds(60)).ToHttpDate());
        TestTrue(TEXT("Retry-After HTTP date is honored"),FDominoMaster105TransportAccessor::RetryWait(*F.Transport)>58.);
        for(int32 Status:{401,403,404})
        {
            FDominoMaster105TransportAccessor::HttpFailure(*F.Transport,Status,TEXT("{}"),Ticket);
            TestFalse(TEXT("Authentication/access/not-found responses stay terminal"),F.Transport->CanRetryOnlineConnection());
        }
        for(const TCHAR* Code:{TEXT("online_security_check_failed"),TEXT("not_member"),TEXT("invalid_ticket"),TEXT("session_superseded")})
        {
            const FString Body=FString::Printf(TEXT("{\"error\":\"%s\"}"),Code);
            FDominoMaster105TransportAccessor::HttpFailure(*F.Transport,503,Body,Ticket);
            TestFalse(TEXT("Explicit terminal gateway errors override transient HTTP status"),F.Transport->CanRetryOnlineConnection());
        }
    }
    FDominoMaster105TransportAccessor::TicketReply(*F.Transport,MakeShared<FResponse,ESPMode::ThreadSafe>(503,TEXT("{\"error\":\"auth_unavailable\"}")));
    TestTrue(TEXT("Real ticket response handler exposes retry for gateway 503"),F.Transport->CanRetryOnlineConnection());
    FDominoMaster105TransportAccessor::TicketReply(*F.Transport,MakeShared<FResponse,ESPMode::ThreadSafe>(408,TEXT("{}")));
    TestEqual(TEXT("Real ticket response handler classifies HTTP 408"),F.Transport->GetLastNetworkErrorCode(),FString(TEXT("ticket_request_timeout")));
    FDominoMaster105TransportAccessor::TicketReply(*F.Transport,MakeShared<FResponse,ESPMode::ThreadSafe>(429,TEXT("{}"),TEXT("30")));
    TestFalse(TEXT("Real ticket response handler honors rate-limit cooldown"),F.Transport->CanRetryOnlineConnection());
    FDominoMaster105TransportAccessor::ExpireRetryAfter(*F.Transport);
    TestTrue(TEXT("Real ticket response handler permits retry after cooldown"),F.Transport->CanRetryOnlineConnection());
    FDominoMaster105TransportAccessor::TicketReply(*F.Transport,MakeShared<FResponse,ESPMode::ThreadSafe>(503,TEXT("{\"error\":\"not_member\"}")));
    TestFalse(TEXT("Real ticket response handler keeps not-member terminal"),F.Transport->CanRetryOnlineConnection());
    FDominoMaster105TransportAccessor::TicketReply(*F.Transport,MakeShared<FResponse,ESPMode::ThreadSafe>(401,TEXT("{}")));
    TestEqual(TEXT("Real ticket response handler requires sign-in after 401"),F.Transport->GetTransportState(),EDominoTransportState::AuthenticationExpired);
    FDominoMaster105TransportAccessor::TicketReply(*F.Transport,MakeShared<FResponse,ESPMode::ThreadSafe>(503,TEXT("{\"error\":\"invalid_token\"}")));
    TestEqual(TEXT("Explicit expired auth remains an authentication failure even with gateway 503"),F.Transport->GetTransportState(),EDominoTransportState::AuthenticationExpired);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster105ConnectingCancellation,
    "Dominonline.Master105.Transport.CancelConnectingSocket",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoMaster105ConnectingCancellation::RunTest(const FString&)
{
    using namespace DominoMaster105TransportTests;FFixture F;
    auto Socket=MakeShared<FConnectingWebSocket>();
    Socket->OnConnected().AddLambda([](){});Socket->OnConnectionError().AddLambda([](const FString&){});
    Socket->OnClosed().AddLambda([](int32,const FString&,bool){});Socket->OnMessage().AddLambda([](const FString&){});
    FDominoMaster105TransportAccessor::Socket(*F.Transport,Socket);
    const uint64 Generation=FDominoMaster105TransportAccessor::Generation(*F.Transport);
    F.Transport->DisconnectTransport();
    TestEqual(TEXT("Cancel queues close for a socket whose handshake has not completed"),Socket->CloseCount,1);
    TestEqual(TEXT("Cancel uses a normal application shutdown code"),Socket->CloseCode,1000);
    TestTrue(TEXT("Callbacks are removed before a potentially synchronous Close callback"),Socket->bCallbacksClearedBeforeClose);
    TestTrue(TEXT("Queued callbacks from the canceled generation are fenced"),FDominoMaster105TransportAccessor::Generation(*F.Transport)>Generation);
    F.Transport->DisconnectTransport();
    TestEqual(TEXT("Repeated cancellation does not close a detached socket twice"),Socket->CloseCount,1);
    return true;
}
#endif
