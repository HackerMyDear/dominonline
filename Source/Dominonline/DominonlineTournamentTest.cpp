#include "Dom/JsonObject.h"
#include "DominoTransportSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineMatchRoutingSubsystem.h"
#include "DominonlineTournamentSubsystem.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#if WITH_DEV_AUTOMATION_TESTS
namespace DominonlineTournamentTestInternal
{
const FString Own = TEXT("11111111-1111-4111-8111-111111111111"), Other = TEXT("22222222-2222-4222-8222-222222222222"),
              Tour = TEXT("33333333-3333-4333-8333-333333333333"), Part = TEXT("44444444-4444-4444-8444-444444444444"),
              Ref = TEXT("55555555-5555-4555-8555-555555555555");
FString Tournament()
{
    return FString::Printf(
        TEXT("{\"id\":\"%s\",\"tournament_key\":\"qa_tournament\",\"name\":\"Çempionat\",\"description\":\"Qaydalar\","
             "\"status\":\"registration_open\",\"format\":\"single_elimination\",\"team_mode\":\"solo_1v1\","
             "\"registration_start\":\"%s\",\"registration_end\":\"%s\",\"start_at\":\"%s\",\"minimum_level\":1,"
             "\"maximum_level\":null,\"max_participants\":2,\"participant_count\":1,\"entry_coin_cost\":10,\"refund_"
             "policy\":\"none\",\"is_visible\":true,\"allow_withdrawal\":true,\"rewards\":[{\"id\":\"%s\",\"placement_"
             "from\":1,\"placement_to\":1,\"coin_reward\":100,\"xp_reward\":25,\"cosmetic_item_id\":null,\"title_"
             "reward\":null,\"badge_key\":\"qa_badge\"}]}"),
        *Tour, *(FDateTime::UtcNow() - FTimespan::FromHours(1)).ToIso8601(),
        *(FDateTime::UtcNow() + FTimespan::FromHours(1)).ToIso8601(),
        *(FDateTime::UtcNow() + FTimespan::FromHours(1)).ToIso8601(), *Ref);
}
FString List()
{
    return TEXT("{\"tournaments\":[") + Tournament() +
           TEXT("],\"formats\":[\"single_elimination\",\"league\"],\"team_modes\":[\"solo_1v1\",\"team_2v2\"],\"refund_"
                "policies\":[\"none\",\"full_before_close\",\"admin_only\"],\"has_more\":false}");
}
FString Receipt(const FDominonlineTournamentJoinIntent &I, bool Duplicate = false)
{
    return FString::Printf(TEXT("{\"tournament_id\":\"%s\",\"participant_id\":\"%s\",\"user_id\":\"%s\",\"request_id\":"
                                "\"%s\",\"registration_status\":\"registered\",\"fee_paid\":10,\"balance_after\":190,"
                                "\"participant_count\":2,\"duplicate\":%s}"),
                           *I.Tournament, *Part, *I.Owner, *I.Request, Duplicate ? TEXT("true") : TEXT("false"));
}
FString Details(bool Registered = false)
{
    return FString::Printf(
        TEXT("{\"tournament\":%s,\"own_registration\":%s,\"participants\":[{\"id\":\"%s\",\"team_id\":null,"
             "\"username\":\"qa_player\",\"display_name\":\"Əhməd\",\"registration_status\":\"active\",\"rank\":1,"
             "\"score\":3,\"wins\":1,\"losses\":0,\"seed\":null}],\"matches\":[{\"id\":\"%s\",\"round_number\":1,"
             "\"match_number\":1,\"status\":\"ready\",\"participant_a_id\":\"%s\",\"participant_b_id\":null,\"team_a_"
             "id\":null,\"team_b_id\":null,\"winner_participant_id\":null,\"winner_team_id\":null}],\"teams\":[],\"own_"
             "rewards\":[],\"page_offset\":0,\"has_more\":false}"),
        *Tournament(),
        Registered ? *FString::Printf(TEXT("{\"id\":\"%s\",\"user_id\":\"%s\",\"team_id\":null,\"registration_status\":"
                                           "\"registered\",\"rank\":null,\"score\":0,\"wins\":0,\"losses\":0,\"seed\":"
                                           "null,\"fee_paid\":10,\"refund_paid\":0}"),
                                      *Part, *Own)
                   : TEXT("null"),
        *Part, *Other, *Part);
}
class FStore : public IDominonlineSessionStore
{
  public:
    bool Load(FString &) override
    {
        return false;
    }
    bool Save(const FString &) override
    {
        return true;
    }
    bool Clear() override
    {
        return true;
    }
};
class FHttp : public IDominonlineAccountTransport
{
  public:
    struct Q
    {
        EDominonlineAccountRequest K;
        FString B;
        FDominonlineHttpCompletion C;
    };
    TArray<Q> Queue;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest K, const FString &B, const FString &,
                                                       const FString &, FDominonlineHttpCompletion C) override
    {
        Queue.Add({K, B, MoveTemp(C)});
        return nullptr;
    }
    void Reply(EDominonlineAccountRequest K, const FString &J, int32 S = 200, bool Connected = true)
    {
        int32 N = Queue.IndexOfByPredicate([&](const auto &V) { return V.K == K; });
        if (N == INDEX_NONE)
            return;
        auto V = MoveTemp(Queue[N]);
        Queue.RemoveAt(N);
        V.C({Connected, S, J});
    }
    int32 Count(EDominonlineAccountRequest K) const
    {
        return Queue.FilterByPredicate([&](const auto &V) { return V.K == K; }).Num();
    }
};
struct Fixture
{
    TStrongObjectPtr<UGameInstance> GI{NewObject<UGameInstance>()};
    TStrongObjectPtr<UDominonlineAccountSubsystem> A{NewObject<UDominonlineAccountSubsystem>(GI.Get())};
    TStrongObjectPtr<UDominonlineTournamentSubsystem> T{NewObject<UDominonlineTournamentSubsystem>(GI.Get())};
    TSharedRef<FHttp> Http = MakeShared<FHttp>();
    Fixture()
    {
        DominonlineTournamentProtocol::ClearIntent(Own);
        A->InstallTestServices(Http, MakeShared<FStore>());
        T->InstallAccountForTest(A.Get());
    }
    ~Fixture()
    {
        T->Deinitialize();
        DominonlineTournamentProtocol::ClearIntent(Own);
    }
    void Profile(bool Admin = false, int64 Coins = 200)
    {
        Http->Reply(EDominonlineAccountRequest::Profile,
                    FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"qa_player\",\"display_name\":\"Əhməd\","
                                         "\"level\":1,\"xp\":0,\"coins\":%lld}]"),
                                    *Own, static_cast<long long>(Coins)));
        Http->Reply(EDominonlineAccountRequest::Role, Admin ? TEXT("\"admin\"") : TEXT("\"player\""));
        Http->Reply(EDominonlineAccountRequest::Progression,
                    TEXT("[{\"level\":1,\"total_xp\":0,\"level_start_xp\":0,\"next_level\":2,\"next_level_xp\":100}]"));
    }
    void Ready(bool Admin = false)
    {
        A->Login(TEXT("fixture@example.invalid"), TEXT("fixture-password"));
        Http->Reply(
            EDominonlineAccountRequest::Login,
            FString::Printf(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\","
                                 "\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),
                            *Own));
        Profile(Admin);
        Http->Reply(EDominonlineAccountRequest::TournamentList, List());
        T->FetchDetails(Tour);
        Http->Reply(EDominonlineAccountRequest::TournamentDetails, Details());
    }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentParsing, "Dominonline.Tournament.Unit.ParsingEligibilityAndDates",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FTournamentParsing::RunTest(const FString &)
{
    const FProperty *CoinProperty = FindFProperty<FProperty>(FDominonlineTournament::StaticStruct(), TEXT("EntryCost"));
    TestTrue(TEXT("Blueprint data exposes read-only backend fee"),
             CoinProperty && CoinProperty->HasAllPropertyFlags(CPF_BlueprintVisible | CPF_BlueprintReadOnly));
    TestTrue(TEXT("Blueprint details getter exposed"),
             UDominonlineTournamentSubsystem::StaticClass()->FindFunctionByName(TEXT("GetTournamentDetails")) !=
                 nullptr);
    FDominonlineTournament T;
    TestTrue(TEXT("Backend tournament parsing"),
             DominonlineTournamentProtocol::ParseTournament(DominonlineTournamentProtocol::Object(Tournament()), T));
    TestEqual(TEXT("Unicode tournament name"), T.Name, FString(TEXT("Çempionat")));
    TestTrue(TEXT("All six statuses"), DominonlineTournamentProtocol::Status(TEXT("completed")) &&
                                           DominonlineTournamentProtocol::Status(TEXT("cancelled")));
    TestFalse(TEXT("Unknown status rejected"), DominonlineTournamentProtocol::Status(TEXT("won")));
    TestTrue(TEXT("League supported"), DominonlineTournamentProtocol::Format(TEXT("league")));
    TestFalse(TEXT("Reserved Swiss unsupported"), DominonlineTournamentProtocol::Format(TEXT("swiss")));
    TestTrue(TEXT("Open window eligible"), DominonlineTournamentProtocol::Eligible(T, 1, 10, FDateTime::UtcNow()));
    T.MinimumLevel = 2;
    TestFalse(TEXT("Low level denied"), DominonlineTournamentProtocol::Eligible(T, 1, 100, FDateTime::UtcNow()));
    T.MinimumLevel = 1;
    T.MaximumLevel = 1;
    TestFalse(TEXT("Maximum level enforced"), DominonlineTournamentProtocol::Eligible(T, 2, 100, FDateTime::UtcNow()));
    T.MaximumLevel = 0;
    T.ParticipantCount = 2;
    TestFalse(TEXT("Capacity full"), DominonlineTournamentProtocol::Eligible(T, 1, 100, FDateTime::UtcNow()));
    T.ParticipantCount = 1;
    T.Status = TEXT("registration_closed");
    TestFalse(TEXT("Closed registration no button"),
              DominonlineTournamentProtocol::Eligible(T, 1, 100, FDateTime::UtcNow()));
    int64 After = 0;
    TestTrue(TEXT("Confirmation exact bigint math"),
             DominonlineTournamentProtocol::BalanceAfter(MAX_int64, 10, After) && After == MAX_int64 - 10);
    TestFalse(TEXT("Insufficient balance"), DominonlineTournamentProtocol::BalanceAfter(9, 10, After));
    TestTrue(TEXT("Date timezone UTC explicit"),
             DominonlineTournamentProtocol::Date(TEXT("2026-10-09T08:30:00+04:00")).Contains(TEXT("04:30 UTC")));
    TestFalse(TEXT("Invalid date not printed"), DominonlineTournamentProtocol::Date(TEXT("bad")).Contains(TEXT("bad")));
    TestTrue(TEXT("Reward badge package summary"), T.Rewards.Num() == 1 &&
                                                       T.Rewards[0].Summary().Contains(TEXT("100 Coin")) &&
                                                       T.Rewards[0].Summary().Contains(TEXT("Nişan")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentResponses, "Dominonline.Tournament.Unit.ReceiptsBracketAndStandings",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FTournamentResponses::RunTest(const FString &)
{
    const FDominonlineTournamentJoinIntent I{Own, Tour, Ref};
    FDominonlineTournamentRegistrationResult R;
    TestTrue(TEXT("Join response exact own UUID"),
             DominonlineTournamentProtocol::ParseReceipt(Receipt(I), I, R) && R.FeePaid == 10 && !R.bDuplicate);
    TestTrue(TEXT("Duplicate receipt"),
             DominonlineTournamentProtocol::ParseReceipt(Receipt(I, true), I, R) && R.bDuplicate);
    TestFalse(TEXT("Wrong owner response denied"),
              DominonlineTournamentProtocol::ParseReceipt(Receipt(I).Replace(*Own, *Other), I, R));
    TestFalse(TEXT("Bigint overflow rejected"),
              DominonlineTournamentProtocol::ParseReceipt(Receipt(I).Replace(TEXT("190"), TEXT("9223372036854775808")),
                                                          I, R));
    FDominonlineTournamentDetails D;
    TestTrue(TEXT("Bracket and standings parse"),
             DominonlineTournamentProtocol::ParseDetails(Details(true), Tour, Own, D) && D.Matches.Num() == 1 &&
                 D.Standings.Num() == 1 && D.Standings[0].Score == 3 && D.Matches[0].Round == 1);
    TestFalse(TEXT("Other user's registration rejected"),
              DominonlineTournamentProtocol::ParseDetails(Details(true).Replace(*Own, *Other), Tour, Own, D));
    TestFalse(TEXT("Wrong tournament identity rejected"),
              DominonlineTournamentProtocol::ParseDetails(Details(), Other, Own, D));
    TestFalse(
        TEXT("Unknown match state rejected"),
        DominonlineTournamentProtocol::ParseDetails(Details().Replace(TEXT("ready"), TEXT("winner")), Tour, Own, D));
    TestFalse(TEXT("Raw server error never displayed"),
              DominonlineTournamentProtocol::SafeError(500, TEXT("{\"message\":\"private SQL/password\"}"))
                  .Contains(TEXT("password")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentGates, "Dominonline.Tournament.Unit.AdminRoutingAndSessionGeneration",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FTournamentGates::RunTest(const FString &)
{
    Fixture F;
    F.Ready();
    TestFalse(TEXT("Player has no Admin route"), F.T->CanAdmin());
    F.T->AdminAction(TEXT("cancel"));
    TestEqual(TEXT("Player mutation not sent"), F.Http->Count(EDominonlineAccountRequest::TournamentAdmin), 0);
    bool Denied = false;
    F.A->SendTournamentRequest(EDominonlineAccountRequest::TournamentFinalize, TEXT("{}"),
                               [&](const auto &R) { Denied = !R.bConnected; });
    TestTrue(TEXT("Account bridge independently denies Player finalize"), Denied);
    F.T->FetchDetails(Tour);
    F.A->Logout();
    F.Http->Reply(EDominonlineAccountRequest::TournamentDetails, Details(true));
    TestTrue(TEXT("Logout clears cache and rejects delayed response"),
             F.T->GetList().IsEmpty() && !F.T->GetDetails().bRegistered);
    F.Ready(true);
    TestTrue(TEXT("Verified Admin route"), F.T->CanAdmin());
    F.T->AdminAction(TEXT("close"));
    TestEqual(TEXT("Admin uses protected RPC"), F.Http->Count(EDominonlineAccountRequest::TournamentAdmin), 1);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentRetry, "Dominonline.Tournament.Unit.DurableJoinRetryAndTouchState",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FTournamentRetry::RunTest(const FString &)
{
    Fixture F;
    F.Ready();
    F.T->Join();
    const auto Intent = F.T->IntentForTest();
    TestTrue(TEXT("Intent saved before spend"), !Intent.Request.IsEmpty());
    F.T->Join();
    TestEqual(TEXT("Double click single join"), F.Http->Count(EDominonlineAccountRequest::TournamentJoin), 1);
    TestFalse(TEXT("Touch disabled while pending"), F.T->CanJoin());
    F.Http->Reply(EDominonlineAccountRequest::TournamentJoin, FString(), 0, false);
    TestTrue(TEXT("Offline retains intent"), F.T->HasPendingJoin());
    FDominonlineTournamentJoinIntent Loaded;
    TestTrue(TEXT("Fresh process durable intent"),
             DominonlineTournamentProtocol::LoadIntent(Own, Loaded) && Loaded.Request == Intent.Request);
    F.T->RetryJoin();
    TestEqual(TEXT("Retry same request UUID"), F.T->IntentForTest().Request, Intent.Request);
    F.Http->Reply(EDominonlineAccountRequest::TournamentJoin, Receipt(Intent, true));
    F.Profile(false, 175);
    F.Http->Reply(EDominonlineAccountRequest::TournamentDetails, Details(true));
    TestTrue(TEXT("Duplicate accepted pending cleared"), F.T->GetReceipt().bDuplicate && !F.T->HasPendingJoin());
    TestEqual(TEXT("Historical balance never overwrites fresh profile"), F.A->GetProfile().Coins,
              static_cast<int64>(175));
    TestFalse(TEXT("Already joined no touch action"), F.T->CanJoin());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentWorkerRouting, "Dominonline.Tournament.Unit.WorkerRoutingContract",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FTournamentWorkerRouting::RunTest(const FString &)
{
    FString Url;
    TestTrue(TEXT("Port 8443 marker resolves to standard HTTPS Worker URL"),
             UDominoTransportSubsystem::ResolveTournamentWorkerUrl(TEXT("dominonline-pilot.workers.dev"), 8443, Url));
    TestEqual(TEXT("No :8443 appended to Worker HTTPS URL"), Url,
              FString(TEXT("https://dominonline-pilot.workers.dev")));
    TestFalse(TEXT("Legacy UDP port 7777 is not Worker transport"),
              UDominoTransportSubsystem::ResolveTournamentWorkerUrl(TEXT("127.0.0.1"), 7777, Url));
    TestFalse(TEXT("Host with path/colon is rejected"),
              UDominoTransportSubsystem::ResolveTournamentWorkerUrl(TEXT("evil.example:8443/path"), 8443, Url));

    const FString Stripped =
        UDominoTransportSubsystem::TournamentSessionToMatchId(TEXT("11111111-2222-4333-8444-555555555555"));
    TestEqual(TEXT("Session UUID maps to 32-hex DO matchId"), Stripped,
              FString(TEXT("11111111222243338444555555555555")));
    TestTrue(TEXT("Invalid session UUID rejected"),
             UDominoTransportSubsystem::TournamentSessionToMatchId(TEXT("not-a-uuid")).IsEmpty());

    const FString JoinBody = UDominoTransportSubsystem::BuildTournamentJoinBody(TEXT("jt-token-1"), TEXT("et-token-2"));
    TestTrue(TEXT("Join body carries join_token and encryption_token"),
             JoinBody.Contains(TEXT("\"join_token\"")) && JoinBody.Contains(TEXT("\"encryption_token\"")));
    TestFalse(TEXT("Join body never sends seat, team, user or encryption_key"),
              JoinBody.Contains(TEXT("seat")) || JoinBody.Contains(TEXT("team")) || JoinBody.Contains(TEXT("user")) ||
                  JoinBody.Contains(TEXT("encryption_key")));

    TStrongObjectPtr<UGameInstance> GI{NewObject<UGameInstance>()};
    GI->Init();
    auto *Tournaments = GI->GetSubsystem<UDominonlineTournamentSubsystem>();
    auto *Routing = GI->GetSubsystem<UDominonlineMatchRoutingSubsystem>();
    TestNotNull(TEXT("Tournament subsystem initialized"), Tournaments);
    TestNotNull(TEXT("Routing subsystem initialized"), Routing);
    TestTrue(TEXT("OnTournamentMatchLaunchRequested is bound in production by MatchRoutingSubsystem"),
             Tournaments && Tournaments->OnTournamentMatchLaunchRequested.IsBound());
    GI->Shutdown();
    return true;
}
} // namespace DominonlineTournamentTestInternal
#endif
