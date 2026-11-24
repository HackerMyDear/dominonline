#include "DominonlineAccountSubsystem.h"
#include "DominonlineMatchRoutingSubsystem.h"
#include "DominonlineTournamentWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealClient.h"
#if WITH_DEV_AUTOMATION_TESTS
namespace DomRoutingVisual
{
const FString User = TEXT("11111111-1111-4111-8111-111111111111");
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
class Transport : public IDominonlineAccountTransport
{
  public:
    TMap<EDominonlineAccountRequest, FDominonlineHttpCompletion> Pending;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest K, const FString &, const FString &,
                                                       const FString &, FDominonlineHttpCompletion C) override
    {
        Pending.Add(K, MoveTemp(C));
        return nullptr;
    }
    void Reply(EDominonlineAccountRequest K, const FString &Json)
    {
        auto *C = Pending.Find(K);
        if (C)
        {
            auto Done = MoveTemp(*C);
            Pending.Remove(K);
            Done({true, 200, Json});
        }
    }
};
class Review : public IAutomationLatentCommand
{
    FAutomationTestBase *Test;
    TStrongObjectPtr<UGameInstance> GI;
    TStrongObjectPtr<UDominonlineTournamentWidget> Widget;
    UDominonlineAccountSubsystem *Account = nullptr;
    UDominonlineMatchRoutingSubsystem *Routing = nullptr;
    TSharedRef<Transport> Http = MakeShared<Transport>();
    int32 Index = -1;
    double Next = 0;

  public:
    explicit Review(FAutomationTestBase *T) : Test(T)
    {
    }
    bool Update() override
    {
        if (FPlatformTime::Seconds() < Next)
            return false;
        if (Index < 0)
        {
            for (const auto &C : GEngine->GetWorldContexts())
                if (C.World() && C.WorldType == EWorldType::Game)
                {
                    GI.Reset(C.World()->GetGameInstance());
                    break;
                }
            if (!GI.IsValid())
            {
                Test->AddError(TEXT("Rendered GameInstance required"));
                return true;
            }
            Account = GI->GetSubsystem<UDominonlineAccountSubsystem>();
            Routing = GI->GetSubsystem<UDominonlineMatchRoutingSubsystem>();
            Account->InstallTestServices(Http, MakeShared<Store>());
            Account->Login(TEXT("fixture@example.invalid"), TEXT("fixture-password"));
            Http->Reply(
                EDominonlineAccountRequest::Login,
                FString::Printf(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\","
                                     "\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),
                                *User));
            Http->Reply(EDominonlineAccountRequest::Profile,
                        FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"qa_visual\",\"display_name\":\"Əhməd\","
                                             "\"level\":1,\"xp\":0,\"coins\":1000}]"),
                                        *User));
            Http->Reply(EDominonlineAccountRequest::Role, TEXT("\"admin\""));
            Http->Reply(
                EDominonlineAccountRequest::Progression,
                TEXT("[{\"level\":1,\"total_xp\":0,\"level_start_xp\":0,\"next_level\":2,\"next_level_xp\":100}]"));
            if (!Test->TestTrue(TEXT("Isolated visual Auth role fixture ready"), Account->IsReady()))
                return true;
            Widget.Reset(CreateWidget<UDominonlineTournamentWidget>(GI.Get()));
            Widget->AddToViewport(500);
            Index = 0;
            Next = FPlatformTime::Seconds() + 1;
            return false;
        }
        const TArray<FString> States = {TEXT("server_starting"), TEXT("ready"),      TEXT("allocating"),
                                        TEXT("ready"),           TEXT("connecting"), TEXT("in_progress"),
                                        TEXT("in_progress"),     TEXT("completed"),  TEXT("failed")};
        const TArray<FString> Names = {
            TEXT("01-admin-starting"),   TEXT("02-admin-ready"),       TEXT("03-player-allocating"),
            TEXT("04-player-join"),      TEXT("05-player-connecting"), TEXT("06-player-in-match"),
            TEXT("07-player-reconnect"), TEXT("08-player-completed"),  TEXT("09-player-unavailable")};
        if (Index >= States.Num())
        {
            Widget->Act(TEXT("routing_back"));
            Test->TestFalse(TEXT("Routing return navigation survives unrelated polling"), Widget->RoutingViewForTest());
            Widget->RemoveFromParent();
            Widget.Reset();
            Account->Logout();
            Test->TestTrue(TEXT("Logout clears routing context"), Routing->Snapshot().Id.IsEmpty());
            return true;
        }
        FDomMatchSession S;
        S.Id = TEXT("22222222-2222-4222-8222-222222222222");
        S.MatchId = TEXT("33333333-3333-4333-8333-333333333333");
        S.TournamentId = TEXT("44444444-4444-4444-8444-444444444444");
        S.Status = States[Index] == TEXT("connecting") ? FString(TEXT("ready")) : States[Index];
        S.Build = DomSessionProtocol::Build;
        S.Protocol = DomSessionProtocol::Version;
        S.Expected = 4;
        S.Connected = Index == 1 ? 3 : Index == 6 ? 3 : Index >= 5 ? 4 : 0;
        S.Heartbeat = (Index == 0 || Index == 2)
                          ? FString()
                          : (Index == 8 ? (FDateTime::UtcNow() - FTimespan::FromSeconds(120)).ToIso8601()
                                        : FDateTime::UtcNow().ToIso8601());
        FDomSessionPlayer P;
        P.UserId = User;
        P.Seat = 0;
        P.Team = 0;
        P.Status = Index == 6 ? TEXT("disconnected") : Index == 5 ? TEXT("connected") : TEXT("assigned");
        Routing->InstallViewFixture(S, P, States[Index]);
        Widget->Configure(Index < 2);
        Widget->ShowRoutingForTest();
        Widget->ScrollForTest(0);
        if (Index == 3)
        {
            Account->RefreshSession();
            Test->TestEqual(TEXT("Refresh retains immutable match session"), Routing->Snapshot().Id, S.Id);
            Test->TestFalse(TEXT("Refresh blocks joining until identity revalidated"), Routing->CanJoin());
            Http->Reply(EDominonlineAccountRequest::Refresh,
                        FString::Printf(
                            TEXT("{\"access_token\":\"fixture.refreshed.value\",\"refresh_token\":\"fixture-"
                                 "refreshed\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),
                            *User));
            Http->Reply(EDominonlineAccountRequest::Profile,
                        FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"qa_visual\",\"display_name\":\"Əhməd\","
                                             "\"level\":1,\"xp\":0,\"coins\":1000}]"),
                                        *User));
            Http->Reply(EDominonlineAccountRequest::Role, TEXT("\"admin\""));
            Http->Reply(
                EDominonlineAccountRequest::Progression,
                TEXT("[{\"level\":1,\"total_xp\":0,\"level_start_xp\":0,\"next_level\":2,\"next_level_xp\":100}]"));
            Test->TestTrue(TEXT("Refresh revalidates the same owner"), Account->IsReady());
            Test->TestEqual(TEXT("Revalidated owner retains routing context"), Routing->Snapshot().Id, S.Id);
            Widget->ShowRoutingForTest();
        }
        Test->TestTrue(TEXT("Unrelated operations polling does not disable routing buttons"),
                       Widget->RoutingInputsEnabledForTest());
        Test->TestTrue(TEXT("Native routing rows rendered"), Widget->RowCountForTest() >= 4);
        Test->TestTrue(TEXT("Routing controls fit without scrolling"), Widget->ScrollEndForTest() < 1.f);
        Test->TestEqual(TEXT("Reconnect and ready button gate"), Routing->CanJoin(),
                        Index == 1 || Index == 3 || Index == 6);
        FScreenshotRequest::RequestScreenshot(
            FPaths::ConvertRelativePathToFull(FPaths::Combine(
                FPaths::ProjectSavedDir(), TEXT("DedicatedServerValidation/Screens"), Names[Index] + TEXT(".png"))),
            true, false);
        ++Index;
        Next = FPlatformTime::Seconds() + 2;
        return false;
    }
};
} // namespace DomRoutingVisual
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoutingReview, "Dominonline.Server.Visual.Routing",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FRoutingReview::RunTest(const FString &)
{
    ADD_LATENT_AUTOMATION_COMMAND(DomRoutingVisual::Review(this));
    return true;
}
#endif
