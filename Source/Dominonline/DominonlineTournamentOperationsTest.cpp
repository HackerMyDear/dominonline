#include "Dom/JsonObject.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineTournamentOperationsSubsystem.h"
#include "DominonlineTournamentOperationsTypes.h"
#include "DominonlineTournamentTypes.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_DEV_AUTOMATION_TESTS
namespace DomTournamentOpsTests
{
const FString User = TEXT("11111111-1111-4111-8111-111111111111"),
              Partner = TEXT("22222222-2222-4222-8222-222222222222"),
              Tour = TEXT("33333333-3333-4333-8333-333333333333"),
              TeamId = TEXT("44444444-4444-4444-8444-444444444444"),
              Match = TEXT("55555555-5555-4555-8555-555555555555"),
              Invite = TEXT("66666666-6666-4666-8666-666666666666");
TSharedRef<FJsonObject> Member(const FString &Id, bool Captain)
{
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("user_id"), Id);
    O->SetStringField(TEXT("username"), Captain ? TEXT("captain") : TEXT("partner"));
    O->SetStringField(TEXT("display_name"), Captain ? TEXT("Əhməd") : TEXT("Əli"));
    O->SetBoolField(TEXT("captain"), Captain);
    O->SetBoolField(TEXT("checked_in"), true);
    return O;
}
TSharedRef<FJsonObject> Team()
{
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("id"), TeamId);
    O->SetStringField(TEXT("name"), TEXT("AB Komandası"));
    O->SetStringField(TEXT("captain_user_id"), User);
    O->SetStringField(TEXT("status"), TEXT("ready"));
    O->SetNumberField(TEXT("checked_in_count"), 2);
    O->SetArrayField(TEXT("members"), {MakeShared<FJsonValueObject>(Member(User, true)),
                                       MakeShared<FJsonValueObject>(Member(Partner, false))});
    return O;
}
TSharedRef<FJsonObject> Ops()
{
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("tournament_id"), Tour);
    O->SetBoolField(TEXT("operations_enabled"), true);
    O->SetBoolField(TEXT("check_in_required"), true);
    O->SetStringField(TEXT("team_mode"), TEXT("team_2v2"));
    O->SetStringField(TEXT("team_entry_fee_policy"), TEXT("per_player"));
    O->SetStringField(TEXT("no_show_policy"), TEXT("manual_admin"));
    O->SetNumberField(TEXT("entry_coin_cost"), 500);
    O->SetStringField(TEXT("check_in_state"), TEXT("checked_in"));
    O->SetStringField(TEXT("check_in_opens_at"), TEXT("2026-10-09T10:00:00Z"));
    O->SetStringField(TEXT("check_in_closes_at"), TEXT("2026-10-09T11:00:00Z"));
    O->SetStringField(TEXT("server_time"), TEXT("2026-10-09T10:30:00Z"));
    O->SetObjectField(TEXT("own_team"), Team());
    O->SetArrayField(TEXT("teams"), {});
    O->SetArrayField(TEXT("invitations"), {});
    O->SetArrayField(TEXT("matches"), {});
    return O;
}
TSharedRef<FJsonObject> Invitation(const FString &Status)
{
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("id"), Invite);
    O->SetStringField(TEXT("team_id"), TeamId);
    O->SetStringField(TEXT("inviter_user_id"), Partner);
    O->SetStringField(TEXT("invitee_user_id"), User);
    O->SetStringField(TEXT("team_name"), TEXT("AB"));
    O->SetStringField(TEXT("inviter_username"), TEXT("partner"));
    O->SetStringField(TEXT("status"), Status);
    O->SetStringField(TEXT("expires_at"), TEXT("2026-10-09T11:00:00Z"));
    return O;
}
TSharedRef<FJsonObject> Scheduled()
{
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("match_id"), Match);
    O->SetStringField(TEXT("state"), TEXT("ready_to_launch"));
    O->SetStringField(TEXT("scheduled_at"), TEXT("2026-10-09T10:30:00Z"));
    O->SetStringField(TEXT("ready_window_opens_at"), TEXT("2026-10-09T10:00:00Z"));
    O->SetStringField(TEXT("ready_deadline_at"), TEXT("2026-10-09T11:00:00Z"));
    O->SetStringField(TEXT("grace_deadline_at"), TEXT("2026-10-09T11:10:00Z"));
    O->SetNumberField(TEXT("round_number"), 1);
    O->SetNumberField(TEXT("match_number"), 1);
    O->SetNumberField(TEXT("ready_count"), 4);
    O->SetNumberField(TEXT("required_players"), 4);
    O->SetNumberField(TEXT("team_ready_count"), 2);
    O->SetNumberField(TEXT("schedule_revision"), 1);
    O->SetBoolField(TEXT("player_ready"), true);
    O->SetBoolField(TEXT("can_mark_ready"), true);
    O->SetBoolField(TEXT("can_launch"), true);
    return O;
}
TSharedRef<FJsonObject> Notice()
{
    auto N = MakeShared<FJsonObject>();
    N->SetStringField(TEXT("id"), Invite);
    N->SetStringField(TEXT("user_id"), User);
    N->SetStringField(TEXT("type"), TEXT("team_invite"));
    N->SetStringField(TEXT("title"), TEXT("Dəvət"));
    N->SetStringField(TEXT("body"), TEXT("AB"));
    N->SetStringField(TEXT("reference_type"), TEXT("team"));
    N->SetStringField(TEXT("reference_id"), TeamId);
    N->SetStringField(TEXT("tournament_id"), Tour);
    N->SetStringField(TEXT("created_at"), TEXT("2026-10-09T10:00:00Z"));
    N->SetBoolField(TEXT("is_read"), false);
    return N;
}
class Store : public IDominonlineSessionStore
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
class Http : public IDominonlineAccountTransport
{
  public:
    struct Pending
    {
        EDominonlineAccountRequest K;
        FString B;
        FDominonlineHttpCompletion C;
    };
    TArray<Pending> Queue;
    TArray<FString> Creates;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest K, const FString &B, const FString &,
                                                       const FString &, FDominonlineHttpCompletion C) override
    {
        Queue.Add({K, B, MoveTemp(C)});
        if (K == EDominonlineAccountRequest::TournamentTeamCreate)
            Creates.Add(B);
        return nullptr;
    }
    void Reply(EDominonlineAccountRequest K, const FString &Body, int32 Status = 200, bool Connected = true)
    {
        int32 I = Queue.IndexOfByPredicate([&](const auto &P) { return P.K == K; });
        if (I == INDEX_NONE)
            return;
        auto P = MoveTemp(Queue[I]);
        Queue.RemoveAt(I);
        P.C({Connected, Status, Body});
    }
    int32 Count(EDominonlineAccountRequest K) const
    {
        return Queue.FilterByPredicate([&](const auto &P) { return P.K == K; }).Num();
    }
};
struct Fixture
{
    FString Id = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
    TStrongObjectPtr<UGameInstance> GI{NewObject<UGameInstance>()};
    TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(GI.Get())};
    TStrongObjectPtr<UDominonlineTournamentOperationsSubsystem> Operations{
        NewObject<UDominonlineTournamentOperationsSubsystem>(GI.Get())};
    TSharedRef<Http> Transport = MakeShared<Http>();
    Fixture()
    {
        Account->InstallTestServices(Transport, MakeShared<Store>());
        Operations->InstallAccountForTest(Account.Get());
    }
    ~Fixture()
    {
        Operations->Deinitialize();
        IFileManager::Get().Delete(
            *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Accounts"), TEXT("TournamentOps-") + Id + TEXT(".json")),
            false, true, true);
    }
    void Ready(bool Admin = false)
    {
        Account->Login(TEXT("qa@example.invalid"), TEXT("fixture-password"));
        Transport->Reply(
            EDominonlineAccountRequest::Login,
            FString::Printf(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\","
                                 "\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),
                            *Id));
        Transport->Reply(EDominonlineAccountRequest::Profile,
                         FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"qa_player\",\"display_name\":\"Əhməd\","
                                              "\"level\":1,\"xp\":0,\"coins\":1000}]"),
                                         *Id));
        Transport->Reply(EDominonlineAccountRequest::Role, Admin ? TEXT("\"admin\"") : TEXT("\"player\""));
        Transport->Reply(
            EDominonlineAccountRequest::Progression,
            TEXT("[{\"level\":1,\"total_xp\":0,\"level_start_xp\":0,\"next_level\":2,\"next_level_xp\":100}]"));
    }
};
} // namespace DomTournamentOpsTests
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpsTeam, "Dominonline.Tournament.Operations.TeamCaptainAndExactRoster",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FOpsTeam::RunTest(const FString &)
{
    using namespace DomTournamentOpsTests;
    FDomTournamentTeam T;
    auto O = Team();
    TestTrue(TEXT("Two members and captain valid"), DominonlineTournamentOperationsProtocol::Team(O, T));
    TestTrue(TEXT("Captain can register ready pair"), T.CanRegister(User));
    TestFalse(TEXT("Member cannot register"), T.CanRegister(Partner));
    T.Status = TEXT("registered");
    TestTrue(TEXT("Registered captain transfer before close"), T.CanTransfer(User));
    TestFalse(TEXT("Partner cannot transfer captain"), T.CanTransfer(Partner));
    T.Status = TEXT("locked");
    TestFalse(TEXT("Locked captain cannot transfer"), T.CanTransfer(User));
    TestFalse(TEXT("Locked cannot register"), T.CanRegister(User));
    O->SetArrayField(TEXT("members"), {MakeShared<FJsonValueObject>(Member(User, true)),
                                       MakeShared<FJsonValueObject>(Member(Partner, false)),
                                       MakeShared<FJsonValueObject>(Member(Match, false))});
    TestFalse(TEXT("Third member rejected"), DominonlineTournamentOperationsProtocol::Team(O, T));
    O = Team();
    O->SetArrayField(TEXT("members"), {MakeShared<FJsonValueObject>(Member(User, true)),
                                       MakeShared<FJsonValueObject>(Member(User, false))});
    TestFalse(TEXT("Duplicate member rejected"), DominonlineTournamentOperationsProtocol::Team(O, T));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpsInvites, "Dominonline.Tournament.Operations.InvitationOwnershipAndResponses",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FOpsInvites::RunTest(const FString &)
{
    using namespace DomTournamentOpsTests;
    FDomTournamentOperations D;
    for (const TCHAR *S : {TEXT("pending"), TEXT("accepted"), TEXT("declined"), TEXT("expired"), TEXT("cancelled")})
    {
        auto O = Ops();
        O->SetArrayField(TEXT("invitations"), {MakeShared<FJsonValueObject>(Invitation(S))});
        TestTrue(TEXT("Invitation states parse"), DominonlineTournamentOperationsProtocol::Parse(
                                                      DominonlineTournamentProtocol::Write(O), Tour, User, D));
        if (D.Invitations.Num())
            TestEqual(TEXT("Incoming only pending recipient"), D.Invitations[0].Incoming(User),
                      FString(S) == TEXT("pending"));
    }
    auto O = Ops();
    auto I = Invitation(TEXT("pending"));
    I->SetStringField(TEXT("invitee_user_id"), Match);
    O->SetArrayField(TEXT("invitations"), {MakeShared<FJsonValueObject>(I)});
    TestFalse(TEXT("Unrelated invitation rejected"),
              DominonlineTournamentOperationsProtocol::Parse(DominonlineTournamentProtocol::Write(O), Tour, User, D));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpsWindows, "Dominonline.Tournament.Operations.CheckInWindowsAndDates",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FOpsWindows::RunTest(const FString &)
{
    using namespace DomTournamentOpsTests;
    FDomTournamentOperations D;
    for (const TCHAR *S : {TEXT("not_required"), TEXT("not_open"), TEXT("open"), TEXT("checked_in"), TEXT("missed")})
    {
        auto O = Ops();
        O->SetStringField(TEXT("check_in_state"), S);
        TestTrue(TEXT("Checkin states parse"), DominonlineTournamentOperationsProtocol::Parse(
                                                   DominonlineTournamentProtocol::Write(O), Tour, User, D));
    }
    FDateTime Now;
    FDateTime::ParseIso8601(TEXT("2026-10-09T10:00:00Z"), Now);
    TestEqual(TEXT("Offset clock conversion"),
              DominonlineTournamentOperationsProtocol::SecondsUntil(TEXT("2026-10-09T14:45:12+04:00"), Now),
              static_cast<int64>(2712));
    TestEqual(TEXT("Expired countdown clamps"),
              DominonlineTournamentOperationsProtocol::SecondsUntil(TEXT("2026-10-09T09:00:00Z"), Now),
              static_cast<int64>(0));
    TestEqual(TEXT("Malformed countdown safe"), DominonlineTournamentOperationsProtocol::SecondsUntil(TEXT("bad"), Now),
              static_cast<int64>(0));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpsReady, "Dominonline.Tournament.Operations.SoloAnd2v2LaunchReadModel",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FOpsReady::RunTest(const FString &)
{
    using namespace DomTournamentOpsTests;
    auto O = Ops();
    auto M = Scheduled();
    O->SetArrayField(TEXT("matches"), {MakeShared<FJsonValueObject>(M)});
    FDomTournamentOperations D;
    TestTrue(TEXT("Four ready parse eligible"),
             DominonlineTournamentOperationsProtocol::Parse(DominonlineTournamentProtocol::Write(O), Tour, User, D) &&
                 D.Matches[0].CanLaunch);
    M->SetNumberField(TEXT("ready_count"), 3);
    TestFalse(TEXT("Incomplete four cannot claim launch"),
              DominonlineTournamentOperationsProtocol::Parse(DominonlineTournamentProtocol::Write(O), Tour, User, D));
    M->SetNumberField(TEXT("ready_count"), 2);
    M->SetNumberField(TEXT("required_players"), 2);
    O->SetStringField(TEXT("team_mode"), TEXT("solo_1v1"));
    O->SetField(TEXT("own_team"), MakeShared<FJsonValueNull>());
    TestTrue(TEXT("Solo readiness parses"),
             DominonlineTournamentOperationsProtocol::Parse(DominonlineTournamentProtocol::Write(O), Tour, User, D));
    M->SetStringField(TEXT("scheduled_at"), TEXT("bad"));
    TestFalse(TEXT("Malformed schedule rejected"),
              DominonlineTournamentOperationsProtocol::Parse(DominonlineTournamentProtocol::Write(O), Tour, User, D));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpsNotices, "Dominonline.Tournament.Operations.OwnNotificationsAndUnread",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FOpsNotices::RunTest(const FString &)
{
    using namespace DomTournamentOpsTests;
    auto O = MakeShared<FJsonObject>();
    auto N = Notice();
    O->SetArrayField(TEXT("notifications"), {MakeShared<FJsonValueObject>(N)});
    O->SetNumberField(TEXT("unread_count"), 1);
    O->SetBoolField(TEXT("has_more"), false);
    TArray<FDomTournamentNotification> Rows;
    int32 Unread = 0;
    bool More = false;
    TestTrue(TEXT("Own feed parses count"), DominonlineTournamentOperationsProtocol::Notifications(
                                                DominonlineTournamentProtocol::Write(O), User, Rows, Unread, More) &&
                                                Unread == 1 && !Rows[0].Read);
    TestFalse(TEXT("Other owner rejected"), DominonlineTournamentOperationsProtocol::Notifications(
                                                DominonlineTournamentProtocol::Write(O), Partner, Rows, Unread, More));
    N->SetStringField(TEXT("type"), TEXT("fake_admin"));
    TestFalse(TEXT("Unknown notification rejected"),
              DominonlineTournamentOperationsProtocol::Notifications(DominonlineTournamentProtocol::Write(O), User,
                                                                     Rows, Unread, More));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpsGates, "Dominonline.Tournament.Operations.AdminSessionRouting",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FOpsGates::RunTest(const FString &)
{
    using namespace DomTournamentOpsTests;
    Fixture F;
    F.Ready();
    bool Denied = false;
    F.Account->SendTournamentRequest(EDominonlineAccountRequest::TournamentOperationsAdmin, TEXT("{}"),
                                     [&](const auto &R) { Denied = !R.bConnected; });
    TestTrue(TEXT("Player cannot use Admin scheduling transport"), Denied);
    TestEqual(TEXT("No Admin request sent"), F.Transport->Count(EDominonlineAccountRequest::TournamentOperationsAdmin),
              0);
    F.Ready(true);
    TestTrue(TEXT("Verified Admin enabled"), F.Operations->CanAdmin());
    TestTrue(TEXT("Readiness endpoint is user readiness only"),
             DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::TournamentMatchReady, User)
                 .EndsWith(TEXT("mark_tournament_match_ready")));
    F.Operations->Fetch(Tour);
    F.Account->Logout();
    F.Transport->Reply(EDominonlineAccountRequest::TournamentOperations, DominonlineTournamentProtocol::Write(Ops()));
    TestTrue(TEXT("Logout ignores late own cache"),
             F.Operations->Data().TournamentId.IsEmpty() && F.Operations->UnreadCount() == 0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpsRetry, "Dominonline.Tournament.Operations.DurableRequestReplay",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FOpsRetry::RunTest(const FString &)
{
    using namespace DomTournamentOpsTests;
    Fixture F;
    F.Ready();
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("tournament_id"), Tour);
    O->SetStringField(TEXT("team_name"), TEXT("AB"));
    F.Operations->Mutate(EDominonlineAccountRequest::TournamentTeamCreate, O);
    F.Operations->Mutate(EDominonlineAccountRequest::TournamentTeamCreate, O);
    TestEqual(TEXT("Double touch sends once"), F.Transport->Creates.Num(), 1);
    F.Transport->Reply(EDominonlineAccountRequest::TournamentTeamCreate, FString(), 0, false);
    TestTrue(TEXT("Uncertain response durable"), F.Operations->HasPending());
    F.Operations->RetryPending();
    TestEqual(TEXT("Retry retains exact request body"), F.Transport->Creates[0], F.Transport->Creates[1]);
    F.Transport->Reply(EDominonlineAccountRequest::TournamentTeamCreate, TEXT("{}"));
    TestTrue(TEXT("Malformed 200 cannot discard intent"), F.Operations->HasPending());
    F.Operations->RetryPending();
    auto R = MakeShared<FJsonObject>();
    R->SetStringField(TEXT("tournament_id"), Tour);
    R->SetStringField(TEXT("team_id"), TeamId);
    F.Transport->Reply(EDominonlineAccountRequest::TournamentTeamCreate, DominonlineTournamentProtocol::Write(R));
    TestFalse(TEXT("Verified success clears intent"), F.Operations->HasPending());
    return true;
}
#endif
