#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "DominonlineAccountSubsystem.h"
#include "DominonlineMatchRoutingSubsystem.h"
#include "DominoTransportSubsystem.h"
#include "DominoMockMatch.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"

struct FDominonlineMaster5Accessor
{
    static void Account(UDominonlineMatchRoutingSubsystem* Routing,UDominonlineAccountSubsystem* Value){Routing->Account=Value;}
    static void Fail(UDominonlineMatchRoutingSubsystem* Routing){Routing->Failure(nullptr,nullptr,ENetworkFailure::ConnectionLost,TEXT("isolated failure"));}
    static void Account(UDominoTransportSubsystem* Transport,UDominonlineAccountSubsystem* Value){Transport->BindAccount(Value);}
    static uint64 Generation(UDominoTransportSubsystem* Transport){return Transport->ConnectionGeneration;}
    static bool StagePrivateView(UDominoTransportSubsystem* Transport,UDominonlineAccountSubsystem* Account)
    {
        FDominoMockMatch Fixture; if(!Fixture.Reset())return false;
        Transport->Mode=EDominoTransportMode::CloudflareWebSocket;
        Transport->ConnectionOwner=Account->GetProfile().UserId;
        Transport->MatchId=TEXT("0123456789abcdef0123456789abcdef");
        Transport->bHasConnected=true;
        return Transport->ProcessInboundFrame(Fixture.BuildSnapshot());
    }
};
namespace Master5Tests
{
const FString User=TEXT("11111111-1111-4111-8111-111111111111"),Match=TEXT("22222222-2222-4222-8222-222222222222"),Session=TEXT("33333333-3333-4333-8333-333333333333");
class FStore final : public IDominonlineSessionStore
{
public:
    bool Load(FString&)override{return false;} bool Save(const FString&)override{return true;} bool Clear()override{return true;}
};
class FHttp final : public IDominonlineAccountTransport
{
public:
    struct FPending{EDominonlineAccountRequest Kind;FDominonlineHttpCompletion Callback;};
    TArray<FPending> Pending;
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,const FString&,const FString&,const FString&,FDominonlineHttpCompletion Callback)override
    {Pending.Add({Kind,MoveTemp(Callback)});return nullptr;}
    void Reply(int32 I,const FString& Json,int32 Status=200)
    {if(!Pending.IsValidIndex(I))return;auto P=MoveTemp(Pending[I]);Pending.RemoveAt(I);P.Callback({true,Status,Json});}
};
struct FFixture
{
    TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};
    TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(Owner.Get())};
    TStrongObjectPtr<UDominonlineMatchRoutingSubsystem> Routing{NewObject<UDominonlineMatchRoutingSubsystem>(Owner.Get())};
    TStrongObjectPtr<UDominoTransportSubsystem> Transport{NewObject<UDominoTransportSubsystem>(Owner.Get())};
    TSharedRef<FHttp> Http=MakeShared<FHttp>();
    FFixture()
    {
        Account->InstallTestServices(Http,MakeShared<FStore>());
        FDominonlineMaster5Accessor::Account(Routing.Get(),Account.Get());
        FDominonlineMaster5Accessor::Account(Transport.Get(),Account.Get());
    }
    ~FFixture(){Routing->ClearLocalRouting();Transport->DisconnectTransport();Account->Logout();}
    void Ready()
    {
        Account->Login(TEXT("master5@example.invalid"),TEXT("fixture-password"));
        Http->Reply(0,FString::Printf(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),*User));
        Http->Reply(0,FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"master5_fixture\",\"display_name\":\"QA\",\"level\":1,\"xp\":95,\"coins\":7}]"),*User));
        Http->Reply(0,TEXT("\"player\""));
        Http->Reply(0,TEXT("[{\"level\":1,\"total_xp\":95,\"level_start_xp\":0,\"next_level\":2,\"next_level_xp\":100}]"));
    }
};
FString RoutingReady()
{
    return FString::Printf(TEXT("{\"session\":{\"id\":\"%s\",\"tournament_match_id\":\"%s\",\"tournament_id\":\"%s\",\"status\":\"ready\",\"expected_player_count\":4,\"connected_player_count\":4,\"build_version\":\"dominonline-2\",\"protocol_version\":2,\"host\":\"127.0.0.1\",\"port\":7777},\"player\":{\"user_id\":\"%s\",\"seat_index\":0,\"team_index\":0,\"assignment_status\":\"assigned\"}}"),*Session,*Match,*Match,*User);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster5RoutingLateReply,"Dominonline.Master5.Routing.DelayedReplyAfterFailure",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster5RoutingLateReply::RunTest(const FString&)
{
    using namespace Master5Tests; FFixture F;F.Ready();TestTrue(TEXT("Isolated account ready"),F.Account->IsReady());
    F.Routing->Fetch(Match);
    for(int32 I=0;I<12;++I)F.Routing->Fetch(Match);
    TestEqual(TEXT("Rapid fetch clicks issue one request"),F.Http->Pending.Num(),1);
    FDominonlineMaster5Accessor::Fail(F.Routing.Get());
    TestEqual(TEXT("Network recovery starts one new fetch"),F.Http->Pending.Num(),2);
    F.Http->Reply(1,RoutingReady());
    TestEqual(TEXT("Fresh recovery response supplies session"),F.Routing->Snapshot().Id,Session);
    F.Http->Reply(0,TEXT("{}"),503);
    TestEqual(TEXT("Delayed older failure cannot erase the recovered session"),F.Routing->Snapshot().Id,Session);
    TestTrue(TEXT("Fresh seat can join after stale reply"),F.Routing->CanJoin());
    F.Routing->JoinMatch();F.Routing->JoinMatch();
    TestEqual(TEXT("Repeated join issues one grant request"),F.Http->Pending.Num(),1);
    F.Routing->ClearLocalRouting();F.Http->Reply(0,TEXT("{}"),503);
    TestTrue(TEXT("Leaving clears routing and ignores outstanding grant"),F.Routing->Snapshot().Id.IsEmpty()&&!F.Routing->Busy()&&!F.Routing->CanJoin());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster5TransportOwnership,"Dominonline.Master5.Transport.AccountIsolation",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster5TransportOwnership::RunTest(const FString&)
{
    using namespace Master5Tests; FFixture F;F.Ready();
    TestFalse(TEXT("A different account's or stale token cannot start a transport"),F.Transport->BeginCloudflareConnection(TEXT("https://fixture.invalid"),TEXT("0123456789abcdef0123456789abcdef"),TEXT("foreign.token.value")));
    TestEqual(TEXT("Foreign credential is rejected before any HTTP/world operation"),F.Transport->GetTransportState(),EDominoTransportState::AuthenticationExpired);
    TestTrue(TEXT("Established transport fixture has a per-player private view"),FDominonlineMaster5Accessor::StagePrivateView(F.Transport.Get(),F.Account.Get()));
    TestEqual(TEXT("Fixture owns seven private tiles"),F.Transport->GetRemoteMatchView().PrivateHand.Num(),7);
    FString Error;TestTrue(TEXT("Current owner can select its tile"),F.Transport->SelectRemotePlayTile(0,TEXT("right"),Error));
    F.Account->RefreshSession();
    TestFalse(TEXT("Refreshing account cannot start another game action"),F.Transport->SelectRemotePlayTile(0,TEXT("right"),Error));
    const uint64 Before=FDominonlineMaster5Accessor::Generation(F.Transport.Get());
    F.Account->Logout();
    TestEqual(TEXT("Logout returns transport to UDP/disconnected"),F.Transport->GetTransportState(),EDominoTransportState::Disconnected);
    TestFalse(TEXT("Logout invalidates the private projection"),F.Transport->GetRemoteMatchView().bValid);
    TestTrue(TEXT("Logout removes private hand and pending selection"),F.Transport->GetRemoteMatchView().PrivateHand.IsEmpty()&&F.Transport->GetRemoteActionLifecycle()==EDominoRemoteActionLifecycle::Idle);
    TestTrue(TEXT("Logout invalidates all queued transport callbacks"),FDominonlineMaster5Accessor::Generation(F.Transport.Get())>Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster5TransportMenuCleanup,"Dominonline.Master5.Transport.DepartureCleanup",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FMaster5TransportMenuCleanup::RunTest(const FString&)
{
    using namespace Master5Tests;FFixture F;F.Ready();
    TestTrue(TEXT("Recovery fixture contains remote state"),FDominonlineMaster5Accessor::StagePrivateView(F.Transport.Get(),F.Account.Get()));
    F.Transport->DisconnectTransport();
    TestTrue(TEXT("Explicit departure clears private state"),!F.Transport->GetRemoteMatchView().bValid&&F.Transport->GetRemoteMatchView().PrivateHand.IsEmpty());
    TestEqual(TEXT("Departure does not mutate account Coins"),F.Account->GetProfile().Coins,int64(7));
    TestEqual(TEXT("Departure does not mutate account XP"),F.Account->GetProfile().XP,int64(95));
    return true;
}
#endif
