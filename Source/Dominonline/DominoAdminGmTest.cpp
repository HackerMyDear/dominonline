#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominoAdminProtocol.h"
#include "DominoText.h"
#include "DominonlineAccountServices.h"

namespace DominoAdminGmData
{
    const TCHAR* Other = TEXT("a1111111-1111-4111-8111-111111111111");
    // Shapes from the RPC contract in Docs/ADMIN_GM_PLAN.md.
    const TCHAR* Dashboard = TEXT(R"({"players_total":1520,"players_new_24h":41,"online_now":12,"online_15m":30,"matches_24h":388,
        "coins_total":12500000,"open_reports_7d":3,"open_fair_play_flags":1,"active_bans":2,"active_announcements":1,"server_time":"2026-12-03T10:00:00Z"})");
    const TCHAR* Players = TEXT(R"([{"id":"a1111111-1111-4111-8111-111111111111","username":"rashad_92","display_name":"Rəşad Əliyev","level":12,"coins":1500,
        "created_at":"2026-11-01T10:00:00Z","is_admin":false,"online_matches":40,"banned_until":null,"ban_reason":null},
        {"id":"not-a-uuid","username":"broken"}])");
    const TCHAR* Card = TEXT(R"({"profile":{"id":"a1111111-1111-4111-8111-111111111111","username":"rashad_92","display_name":"Rəşad Əliyev","level":12,"xp":5400,
        "coins":1500,"created_at":"2026-11-01T10:00:00Z","last_seen_at":"2026-12-03T09:58:00Z","is_admin":false,"banned_until":null,"ban_reason":null},
        "rating":1234,"inventory":[{"item_key":"name_standard","display_name":"Standart ad","category":"name_style","quantity":1,"source":"default"},
        {"item_key":"name_gold","display_name":"Qızılı ad","category":"name_style","quantity":1,"source":"purchase"}],
        "coin_tx":[{"amount":500,"source":"admin_grant","reference_id":"x","balance_after":1500,"created_at":"2026-12-03T09:00:00Z"}],
        "xp_tx":[],"matches":[{"mode":"online","won":true,"created_at":"2026-12-02T20:00:00Z","coins":50,"xp":20}],
        "reports_against":[{"reason":"söyüş","details":"çatda","created_at":"2026-12-02T21:00:00Z","reporter":"ahmad"}],
        "reports_made_count":2,"fair_play_flags":[{"id":1}],"club":{"name":"Yasamal Ustaları"}})");
    const TCHAR* Cosmetics = TEXT(R"([{"item_key":"name_gold","display_name":"Qızılı ad","category":"name_style","rarity":"rare","coin_price":1000,
        "is_active":true,"is_purchasable_with_coins":true,"required_level":1,"sort_order":1,"owners":40},
        {"item_key":"table_novruz","display_name":"Novruz süfrəsi","category":"table","rarity":"epic","coin_price":5000,"is_active":true,"owners":3}])");
    const TCHAR* Config = TEXT(R"({"weekly_cup":{"enabled":true},"fair_play":{"enforce":false},
        "seasons":[{"season_key":"novruz_2027","title":"Novruz","starts_at":"2027-03-15T00:00:00Z","ends_at":"2027-03-25T00:00:00Z","is_enabled":true}],
        "announcements":[{"id":"b2222222-2222-4222-8222-222222222222","title":"Bayram turniri","body":"Şənbə 20:00","style":"event",
        "starts_at":"2026-12-03T00:00:00Z","ends_at":"2026-12-06T00:00:00Z"}]})");
    const TCHAR* Announcements = TEXT(R"([{"id":"b2222222-2222-4222-8222-222222222222","title":"<b>Bayram</b> turniri","body":"Şənbə 20:00 — <i>qeydiyyat açıqdır</i>\u202E","style":"event",
        "starts_at":"2026-12-03T00:00:00Z","ends_at":"2026-12-06T00:00:00Z"},{"id":"c","title":"Texniki iş","body":"","style":"maintenance"}])");
    const TCHAR* Messages = TEXT(R"([{"id":"m1","title":"Hədiyyə","body":"Admin sənə 500 coin verdi.","kind":"coins","created_at":"2026-12-03T09:00:00Z","is_read":false},
        {"id":"m2","title":"Yeni əşya: Qızılı ad","body":"","kind":"item","created_at":"2026-12-02T09:00:00Z","is_read":true}])");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoAdminGmProtocolTest, "Dominonline.AdminGm.Protocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAdminGmProtocolTest::RunTest(const FString&)
{
    using namespace DominoAdminProtocol;
    using K = EDominonlineAccountRequest;
    struct FEndpoint { K Kind; const TCHAR* Path; };
    const FEndpoint Endpoints[] = {
        {K::AdminDashboard, TEXT("admin_dashboard")}, {K::AdminFindPlayers, TEXT("admin_find_players")}, {K::AdminGetPlayer, TEXT("admin_get_player")},
        {K::AdminListReports, TEXT("admin_list_reports")}, {K::AdminResolveReport, TEXT("admin_resolve_report")}, {K::AdminGameConfig, TEXT("admin_get_game_config")},
        {K::AdminAdjustCoins, TEXT("admin_adjust_coins")}, {K::AdminAdjustXp, TEXT("admin_adjust_xp")}, {K::AdminGrantItem, TEXT("admin_grant_item")},
        {K::AdminRevokeItem, TEXT("admin_revoke_item")}, {K::AdminUnlockAllMine, TEXT("admin_unlock_all_cosmetics")},
        {K::AdminUnlockAllFor, TEXT("admin_unlock_all_cosmetics_for")}, {K::AdminRenamePlayer, TEXT("admin_rename_player")},
        {K::AdminSendMessage, TEXT("admin_send_message")}, {K::AdminSetBan, TEXT("admin_set_player_ban")},
        {K::AdminUpsertAnnouncement, TEXT("admin_upsert_announcement")}, {K::AdminEndAnnouncement, TEXT("admin_end_announcement")},
        {K::AdminSetWeeklyCup, TEXT("admin_set_weekly_cup")}, {K::AdminListCosmetics, TEXT("admin_list_cosmetics")},
        {K::AdminAuditLog, TEXT("admin_get_audit_log")}, {K::AdminListRecentMatches, TEXT("admin_list_recent_matches")},
        {K::NewsAnnouncements, TEXT("get_announcements")}, {K::NewsMyMessages, TEXT("get_my_messages")}, {K::NewsMarkRead, TEXT("mark_my_messages_read")},
    };
    for (const auto& E : Endpoints)
        TestEqual(*FString::Printf(TEXT("%s endpoint"), E.Path), DominonlineAccountServices::Endpoint(E.Kind, FString()), FString(TEXT("/rest/v1/rpc/")) + E.Path);

    TArray<FDominoAdminStat> Stats;
    TestTrue(TEXT("Dashboard parses"), ParseDashboard(DominoAdminGmData::Dashboard, Stats));
    TestEqual(TEXT("Ten dashboard numbers"), Stats.Num(), 10);
    TestEqual(TEXT("Grouped coin total"), Stats[5].Value, FString(TEXT("12 500 000")));
    for (const auto& S : Stats) TestTrue(*(S.Label + TEXT(" label translated")), DominoText::HasTranslation(S.Label));
    TestFalse(TEXT("Dashboard error rejected"), ParseDashboard(TEXT(R"({"error":"admin_required"})"), Stats));

    TArray<FDominoAdminPlayerRow> Rows;
    TestTrue(TEXT("Players parse"), ParsePlayers(DominoAdminGmData::Players, Rows));
    TestEqual(TEXT("Rows without a uuid are dropped"), Rows.Num(), 1);
    TestEqual(TEXT("Display name keeps Azerbaijani letters"), Rows[0].DisplayName, FString(TEXT("Rəşad Əliyev")));

    FDominoAdminPlayerCard Card;
    TestTrue(TEXT("Player card parses"), ParsePlayerCard(DominoAdminGmData::Card, Card));
    TestEqual(TEXT("Card coins"), Card.Row.Coins, int64(1500));
    TestEqual(TEXT("Card XP"), Card.Xp, int64(5400));
    TestEqual(TEXT("Inventory"), Card.Inventory.Num(), 2);
    TestEqual(TEXT("Rating"), Card.Rating, FString(TEXT("1 234")));
    TestEqual(TEXT("Club"), Card.Club, FString(TEXT("Yasamal Ustaları")));
    TestEqual(TEXT("Fair play flags"), Card.FairPlayFlagCount, 1);
    TestEqual(TEXT("Reports made"), Card.ReportsMadeCount, int64(2));
    TestTrue(TEXT("Coin line"), Card.CoinTx.Num() == 1 && Card.CoinTx[0].Title.StartsWith(TEXT("+500 coin")));
    TestFalse(TEXT("Not found rejected"), ParsePlayerCard(TEXT(R"({"error":"admin_player_not_found"})"), Card));

    TArray<FDominoAdminCosmetic> Items;
    TestTrue(TEXT("Cosmetics parse"), ParseCosmetics(DominoAdminGmData::Cosmetics, Items) && Items.Num() == 2);
    FDominoAdminConfig Config;
    TestTrue(TEXT("Config parses"), ParseConfig(DominoAdminGmData::Config, Config));
    TestTrue(TEXT("Weekly cup on"), Config.bHasWeeklyCup && Config.bWeeklyCupEnabled);
    TestTrue(TEXT("Fair play watch-only"), Config.bHasFairPlay && !Config.bFairPlayEnforce);
    TestEqual(TEXT("Config announcements"), Config.Announcements.Num(), 1);
    TestEqual(TEXT("Seasons"), Config.Seasons.Num(), 1);

    TArray<FDominoAnnouncement> News;
    TestTrue(TEXT("Announcements parse"), ParseAnnouncements(DominoAdminGmData::Announcements, News));
    TestEqual(TEXT("Two announcements"), News.Num(), 2);
    TestEqual(TEXT("Markup is kept as literal text"), News[0].Title, FString(TEXT("<b>Bayram</b> turniri")));
    TestFalse(TEXT("Bidi override stripped"), News[0].Body.Contains(FString::Chr(TCHAR(0x202E))));
    TArray<FDominoInboxMessage> Inbox;
    TestTrue(TEXT("Messages parse"), ParseMessages(DominoAdminGmData::Messages, Inbox) && Inbox.Num() == 2);
    TestTrue(TEXT("Unread flag"), !Inbox[0].bRead && Inbox[1].bRead);
    TestFalse(TEXT("Non-array announcements rejected"), ParseAnnouncements(TEXT(R"({"error":"x"})"), News));

    FString Dirty = TEXT("a"); Dirty.AppendChar(TCHAR(1)); Dirty += TEXT("b\tc\nd");
    TestEqual(TEXT("Control characters stripped"), PlainText(Dirty), FString(TEXT("abc\nd")));
    TestEqual(TEXT("Length bounded"), PlainText(FString::ChrN(900, TEXT('x')), 80).Len(), 80);
    TestTrue(TEXT("Uuid check"), IsUuid(DominoAdminGmData::Other) && !IsUuid(TEXT("A1111111-1111-4111-8111-111111111111")) && !IsUuid(TEXT("x")));
    TestEqual(TEXT("Negative grouping"), FormatNumber(-1234567), FString(TEXT("−1 234 567")));

    // Server errors are shown in Azerbaijani (catalogued) and never as raw codes.
    const FDominonlineHttpResult Raised{true, 403, TEXT(R"({"code":"42501","message":"admin_required"})")};
    TestEqual(TEXT("Raised admin_required"), ErrorText(Raised), DominoText::String(TEXT("Admin hüququ yoxdur.")));
    TestFalse(TEXT("Jsonb error is not success"), Succeeded({true, 200, TEXT(R"({"error":"admin_balance_negative"})")}));
    TestTrue(TEXT("Array result is success"), Succeeded({true, 200, TEXT("[]")}));
    TestEqual(TEXT("Offline message"), ErrorText({false, 0, FString()}), DominoText::String(TEXT("Serverə qoşulmaq olmadı. Yenidən cəhd et.")));
    for (const TCHAR* Code : {TEXT("admin_required"), TEXT("admin_self_ban"), TEXT("admin_target_is_admin"), TEXT("admin_ban_reason_required"),
        TEXT("admin_ban_days_invalid"), TEXT("admin_player_not_found"), TEXT("admin_invalid_request"), TEXT("admin_amount_invalid"),
        TEXT("admin_balance_negative"), TEXT("admin_self_coins"), TEXT("admin_self_demote"), TEXT("admin_item_not_found"),
        TEXT("admin_item_not_owned"), TEXT("admin_item_protected"), TEXT("admin_name_invalid"), TEXT("admin_message_invalid"),
        TEXT("admin_announcement_invalid"), TEXT("admin_announcement_not_found"), TEXT("admin_report_not_found"), TEXT("admin_something_new")})
    {
        const FString Text = ErrorText({true, 200, FString::Printf(TEXT(R"({"error":"%s"})"), Code)});
        TestFalse(*FString::Printf(TEXT("%s is not shown raw"), Code), Text.Contains(TEXT("admin_")));
        TestTrue(*FString::Printf(TEXT("%s has a catalogued message"), Code), DominoText::HasTranslation(Text));
    }
    for (const TCHAR* Style : {TEXT("info"), TEXT("event"), TEXT("warning"), TEXT("maintenance")})
        TestTrue(*FString::Printf(TEXT("%s style label"), Style), DominoText::HasTranslation(StyleLabel(Style)));
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominoAdminPanelWidget.h"
#include "DominoAdminSubsystem.h"
#include "DominoInboxWidget.h"
#include "DominoNewsCardWidget.h"
#include "DominoNewsSubsystem.h"
#include "DominoPlayerController.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "UObject/StrongObjectPtr.h"

namespace DominoAdminGmTest
{
class FSession final : public IDominonlineSessionStore
{
public:
    bool Load(FString&) override { return false; }
    bool Save(const FString&) override { return true; }
    bool Clear() override { return true; }
};
class FTransport final : public IDominonlineAccountTransport
{
public:
    struct FPending { EDominonlineAccountRequest Kind; FString Body; FString Token; FDominonlineHttpCompletion Complete; };
    TArray<FPending> Pending;
    TMap<EDominonlineAccountRequest, int32> Sent;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString& Body, const FString& Token, const FString&,
        FDominonlineHttpCompletion Complete) override
    {
        Pending.Add({Kind, Body, Token, MoveTemp(Complete)}); Sent.FindOrAdd(Kind)++; return nullptr;
    }
    int32 Count(EDominonlineAccountRequest Kind) const { return Sent.FindRef(Kind); }
    int32 PendingCount(EDominonlineAccountRequest Kind) const
    {
        int32 N = 0; for (const auto& P : Pending) if (P.Kind == Kind) ++N; return N;
    }
    FString Body(EDominonlineAccountRequest Kind) const
    {
        for (int32 I = Pending.Num() - 1; I >= 0; --I) if (Pending[I].Kind == Kind) return Pending[I].Body;
        return FString();
    }
    FString Token(EDominonlineAccountRequest Kind) const
    {
        for (int32 I = Pending.Num() - 1; I >= 0; --I) if (Pending[I].Kind == Kind) return Pending[I].Token;
        return TEXT("<none>");
    }
    bool Reply(EDominonlineAccountRequest Kind, const FString& Json, int32 Status = 200)
    {
        const int32 Index = Pending.IndexOfByPredicate([&](const FPending& P) { return P.Kind == Kind; });
        if (Index == INDEX_NONE) return false;
        FPending P = MoveTemp(Pending[Index]); Pending.RemoveAt(Index);
        P.Complete({true, Status, Json}); return true;
    }
};
struct FFixture
{
    TStrongObjectPtr<UGameInstance> Instance{NewObject<UGameInstance>(GEngine)};
    TSharedRef<FTransport> Http = MakeShared<FTransport>();
    FString User = TEXT("21111111-1111-4111-8111-111111111111");
    UWorld* World = nullptr;
    ADominoPlayerController* Controller = nullptr;
    UDominonlineAccountSubsystem* Account = nullptr;
    UDominoAdminSubsystem* Admin = nullptr;
    UDominoNewsSubsystem* News = nullptr;
    FFixture()
    {
        Instance->InitializeForMinimalNetRPC(FName(*(TEXT("/Temp/DominoAdminGm_") + FGuid::NewGuid().ToString(EGuidFormats::Digits))));
        World = Instance->GetWorld();
        Account = Instance->GetSubsystem<UDominonlineAccountSubsystem>();
        Account->InstallTestServices(Http, MakeShared<FSession>());
        Admin = Instance->GetSubsystem<UDominoAdminSubsystem>(); Admin->InstallAccountForTest(Account);
        News = Instance->GetSubsystem<UDominoNewsSubsystem>(); News->InstallAccountForTest(Account);
        auto* Player = NewObject<ULocalPlayer>(GEngine); Instance->AddLocalPlayer(Player, FPlatformUserId::CreateFromInternalId(0));
        Controller = World->SpawnActor<ADominoPlayerController>(); Controller->Player = Player; Player->PlayerController = Controller; Controller->SetAsLocalPlayerController();
    }
    void Ready(bool bAdmin)
    {
        Account->Login(TEXT("admin_gm@example.invalid"), TEXT("fixture-password"));
        Http->Reply(EDominonlineAccountRequest::Login, FString::Printf(TEXT("{\"access_token\":\"fixture.token\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *User));
        Http->Reply(EDominonlineAccountRequest::Profile, FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"admin_qa\",\"display_name\":\"Səbinə Admin\",\"level\":30,\"xp\":90000,\"coins\":5000}]"), *User));
        Http->Reply(EDominonlineAccountRequest::Role, bAdmin ? TEXT("\"admin\"") : TEXT("\"player\""));
        Http->Reply(EDominonlineAccountRequest::Progression, TEXT("[{\"level\":30,\"total_xp\":90000,\"level_start_xp\":88000,\"next_level\":31,\"next_level_xp\":95000}]"));
    }
    FString OwnCard() const
    {
        return FString(DominoAdminGmData::Card).Replace(DominoAdminGmData::Other, *User).Replace(TEXT("\"is_admin\":false"), TEXT("\"is_admin\":true"));
    }
    ~FFixture() { Account->Logout(); FlushRenderingCommands(); Instance->Shutdown(); GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoAdminGmGateTest, "Dominonline.AdminGm.ServerIsTheGate",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAdminGmGateTest::RunTest(const FString&)
{
    using namespace DominoAdminGmTest;
    using K = EDominonlineAccountRequest;
    FFixture F;
    // Signed out: announcements still go out (anon), personal and admin calls do not.
    F.News->SetPollingForTest(true); F.News->Poll();
    TestEqual(TEXT("Guest asks for announcements"), F.Http->PendingCount(K::NewsAnnouncements), 1);
    TestTrue(TEXT("Guest call carries no access token"), F.Http->Token(K::NewsAnnouncements).IsEmpty());
    TestEqual(TEXT("Guest has no inbox call"), F.Http->Count(K::NewsMyMessages), 0);
    F.Http->Reply(K::NewsAnnouncements, DominoAdminGmData::Announcements);
    TestEqual(TEXT("Guest sees announcements"), F.News->GetAnnouncements().Num(), 2);

    F.Ready(false);
    bool bRefused = false;
    F.Account->SendAdminRequest(K::AdminDashboard, TEXT("{}"), [&](const FDominonlineHttpResult& R) { bRefused = !R.bConnected; });
    TestTrue(TEXT("A player build never sends admin traffic"), bRefused && F.Http->Count(K::AdminDashboard) == 0);
    F.Admin->LoadDashboard();
    TestEqual(TEXT("Player dashboard not sent"), F.Http->Count(K::AdminDashboard), 0);
    TestEqual(TEXT("Player sees the Azerbaijani refusal"), F.Admin->GetStatus(), DominoText::String(TEXT("Admin hüququ yoxdur.")));
    TestFalse(TEXT("Player cannot write"), F.Admin->AdjustCoins(DominoAdminGmData::Other, 500, TEXT("test səbəbi")));
    TestEqual(TEXT("No write sent"), F.Http->Count(K::AdminAdjustCoins), 0);
    F.Account->SendAdminRequest(K::NewsAnnouncements, TEXT("{}"), [&](const FDominonlineHttpResult& R) { bRefused = !R.bConnected; });
    TestTrue(TEXT("Admin bridge refuses non-admin kinds"), bRefused);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoAdminGmPanelTest, "Dominonline.AdminGm.PanelFlowsAndFits",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAdminGmPanelTest::RunTest(const FString&)
{
    using namespace DominoAdminGmTest;
    using K = EDominonlineAccountRequest;
    using ESection = UDominoAdminSubsystem::ESection;
    FFixture F;
    F.Ready(true);
    TestTrue(TEXT("Admin verified"), F.Account->CanOpenAdminPanel());

    auto* Panel = CreateWidget<UDominoAdminPanelWidget>(F.Controller);
    TArray<TSharedRef<SWidget>> Live; Live.Add(Panel->TakeWidget());
    Panel->Configure(F.Admin);
    FWidgetRenderer Renderer(true);
    auto Fits = [&](FIntPoint Size, const TCHAR* Screen)
    {
        Panel->SetPortraitForTest(Size.Y > Size.X);
        TStrongObjectPtr<UTextureRenderTarget2D> Target(FWidgetRenderer::CreateTargetFor(FVector2D(Size), TF_Bilinear, false));
        const auto Slate = Panel->TakeWidget();
        for (int32 Frame = 0; Frame < 4; ++Frame) { Renderer.DrawWidget(Target.Get(), Slate, FVector2D(Size), .1f); FlushRenderingCommands(); }
        float Desired = 0.f, Available = 0.f; Panel->GetFitForTest(Desired, Available);
        TestTrue(*FString::Printf(TEXT("%s %dx%d fits without scrolling (%.0f of %.0f)"), Screen, Size.X, Size.Y, Desired, Available),
            Desired > 0.f && Desired <= Available + 1.f);
    };

    // Dashboard
    Panel->ShowSection(ESection::Dashboard);
    TestEqual(TEXT("Dashboard requested"), F.Http->PendingCount(K::AdminDashboard), 1);
    F.Http->Reply(K::AdminDashboard, DominoAdminGmData::Dashboard);
    F.Http->Reply(K::AdminAuditLog, TEXT(R"([{"action":"coins","target":"x","payload":{},"created_at":"2026-12-03T09:00:00Z","actor":"admin_qa"}])"));
    TestEqual(TEXT("Dashboard numbers"), F.Admin->GetDashboard().Num(), 10);
    TestTrue(TEXT("Dashboard shows the numbers"), Panel->GetAllTextForTest().Contains(TEXT("12 500 000")));
    for (const FIntPoint Size : {FIntPoint(1280, 720), FIntPoint(720, 1280)}) Fits(Size, TEXT("Dashboard"));
    Fits(FIntPoint(1280, 720), TEXT("Dashboard landscape"));

    // Unlock all for me: confirm first, then refresh own coins/inventory/inbox.
    TestTrue(TEXT("Unlock-all-mine offered"), Panel->ClickActionForTest(TEXT("unlock_mine")));
    TestTrue(TEXT("Confirmation asked"), Panel->IsConfirmOpenForTest());
    TestEqual(TEXT("Nothing sent before confirming"), F.Http->Count(K::AdminUnlockAllMine), 0);
    Panel->Act(TEXT("confirm"));
    TestEqual(TEXT("Unlock-all-mine sent"), F.Http->PendingCount(K::AdminUnlockAllMine), 1);
    const int32 ProfileBefore = F.Http->Count(K::Profile), InventoryBefore = F.Http->Count(K::CosmeticsSnapshot), InboxBefore = F.Http->Count(K::NewsMyMessages);
    F.Http->Reply(K::AdminUnlockAllMine, TEXT(R"({"granted":12,"already_owned":3,"skipped":0})"));
    TestTrue(TEXT("Own profile refreshes after a self action"), F.Http->Count(K::Profile) > ProfileBefore);
    TestTrue(TEXT("Own inventory refreshes after a self action"), F.Http->Count(K::CosmeticsSnapshot) > InventoryBefore || F.Http->PendingCount(K::CosmeticsSnapshot) > 0);
    TestTrue(TEXT("Own inbox refreshes after a self action"), F.Http->Count(K::NewsMyMessages) > InboxBefore);
    TestEqual(TEXT("Success status"), F.Admin->GetStatus(), DominoText::String(TEXT("Bütün əşyalar açıldı.")));

    // Players: search, open the card, give coins with a confirmation step.
    Panel->ShowSection(ESection::Players);
    Panel->SetInputForTest(TEXT("Search"), TEXT("rəş"));
    TestTrue(TEXT("Search offered"), Panel->ClickActionForTest(TEXT("search")));
    TestTrue(TEXT("Search body"), F.Http->Body(K::AdminFindPlayers).Contains(TEXT("\"p_query\":\"rəş\"")));
    F.Http->Reply(K::AdminFindPlayers, DominoAdminGmData::Players);
    const FString OpenOther = FString(TEXT("open:")) + DominoAdminGmData::Other;
    TestTrue(TEXT("Result row opens the card"), Panel->ClickActionForTest(OpenOther));
    F.Http->Reply(K::AdminGetPlayer, DominoAdminGmData::Card);
    F.Http->Reply(K::AdminListCosmetics, DominoAdminGmData::Cosmetics);
    TestTrue(TEXT("Card open"), F.Admin->HasPlayer());
    for (int32 Tab = 0; Tab < 5; ++Tab)
    {
        Panel->Act(FString::Printf(TEXT("ptab:%d"), Tab));
        for (const FIntPoint Size : {FIntPoint(1280, 720), FIntPoint(720, 1280)}) Fits(Size, *FString::Printf(TEXT("Player card tab %d"), Tab));
    }
    Fits(FIntPoint(1280, 720), TEXT("Player card landscape"));
    Panel->Act(TEXT("ptab:1"));
    Panel->SetInputForTest(TEXT("Amount"), TEXT("abc"));
    Panel->SetInputForTest(TEXT("Reason"), TEXT("Turnir mükafatı"));
    Panel->ClickActionForTest(TEXT("coins:give"));
    TestFalse(TEXT("Bad amount never reaches the confirmation"), Panel->IsConfirmOpenForTest());
    TestEqual(TEXT("Amount rule shown"), F.Admin->GetStatus(), DominoText::String(TEXT("Miqdar 1 ilə 1 000 000 arasında olmalıdır.")));
    Panel->SetInputForTest(TEXT("Amount"), TEXT("500"));
    TestTrue(TEXT("Give coins offered"), Panel->ClickActionForTest(TEXT("coins:give")));
    TestTrue(TEXT("Give coins asks first"), Panel->IsConfirmOpenForTest() && Panel->GetConfirmTextForTest().Contains(TEXT("500")));
    Panel->Act(TEXT("cancel"));
    TestEqual(TEXT("Cancel sends nothing"), F.Http->Count(K::AdminAdjustCoins), 0);
    Panel->ClickActionForTest(TEXT("coins:give")); Panel->Act(TEXT("confirm"));
    TestEqual(TEXT("Coins sent once"), F.Http->PendingCount(K::AdminAdjustCoins), 1);
    const FString CoinBody = F.Http->Body(K::AdminAdjustCoins);
    TestTrue(TEXT("Coin body"), CoinBody.Contains(TEXT("\"p_delta\":500")) && CoinBody.Contains(DominoAdminGmData::Other) && CoinBody.Contains(TEXT("Turnir mükafatı")));
    TestFalse(TEXT("Second write blocked while one is in flight"), F.Admin->AdjustXp(DominoAdminGmData::Other, 10, TEXT("eyni anda")));
    F.Http->Reply(K::AdminAdjustCoins, TEXT(R"({"ok":true,"balance":2000})"));
    TestEqual(TEXT("Coins status"), F.Admin->GetStatus(), DominoText::String(TEXT("Coin verildi.")));
    TestEqual(TEXT("Card reloads after the write"), F.Http->PendingCount(K::AdminGetPlayer), 1);
    F.Http->Reply(K::AdminGetPlayer, DominoAdminGmData::Card);
    // A server refusal comes back in Azerbaijani.
    Panel->ClickActionForTest(TEXT("coins:take")); Panel->Act(TEXT("confirm"));
    F.Http->Reply(K::AdminAdjustCoins, TEXT(R"({"error":"admin_balance_negative"})"));
    TestTrue(TEXT("Error status flagged"), F.Admin->IsStatusError());
    TestEqual(TEXT("Error in Azerbaijani"), F.Admin->GetStatus(), DominoText::String(TEXT("Balans sıfırdan aşağı düşə bilməz.")));
    TestEqual(TEXT("Status visible in the panel"), Panel->GetStatusForTest(), F.Admin->GetStatus());

    // Items: revoke from the inventory, grant from the catalog; the default name is protected.
    Panel->Act(TEXT("ptab:2"));
    TestFalse(TEXT("Default name cannot be revoked"), Panel->HasActionForTest(TEXT("revoke:name_standard")));
    TestTrue(TEXT("Owned item can be revoked"), Panel->ClickActionForTest(TEXT("revoke:name_gold")));
    TestTrue(TEXT("Revoke asks first"), Panel->IsConfirmOpenForTest()); Panel->Act(TEXT("confirm"));
    TestTrue(TEXT("Revoke body"), F.Http->Body(K::AdminRevokeItem).Contains(TEXT("\"p_item_key\":\"name_gold\"")));
    F.Http->Reply(K::AdminRevokeItem, TEXT(R"({"ok":true})")); F.Http->Reply(K::AdminGetPlayer, DominoAdminGmData::Card);
    TestTrue(TEXT("Catalog item can be granted"), Panel->ClickActionForTest(TEXT("grant:table_novruz")));
    Panel->Act(TEXT("confirm"));
    TestEqual(TEXT("Grant sent"), F.Http->PendingCount(K::AdminGrantItem), 1);
    F.Http->Reply(K::AdminGrantItem, TEXT(R"({"ok":true})")); F.Http->Reply(K::AdminGetPlayer, DominoAdminGmData::Card);

    // Message and ban.
    Panel->Act(TEXT("ptab:3"));
    Panel->SetInputForTest(TEXT("MsgTitle"), TEXT("Salam")); Panel->SetInputForTest(TEXT("MsgBody"), TEXT("Turnirə xoş gəldin!"));
    Panel->ClickActionForTest(TEXT("message")); Panel->Act(TEXT("confirm"));
    TestTrue(TEXT("Message body"), F.Http->Body(K::AdminSendMessage).Contains(TEXT("\"p_title\":\"Salam\"")));
    F.Http->Reply(K::AdminSendMessage, TEXT(R"({"ok":true})")); F.Http->Reply(K::AdminGetPlayer, DominoAdminGmData::Card);
    Panel->Act(TEXT("ptab:4"));
    Panel->SetInputForTest(TEXT("BanDays"), TEXT("7"));
    TestTrue(TEXT("Ban offered"), Panel->ClickActionForTest(TEXT("ban")));
    TestTrue(TEXT("Ban asks first"), Panel->IsConfirmOpenForTest() && Panel->GetConfirmTextForTest().Contains(TEXT("7")));
    Panel->Act(TEXT("confirm"));
    TestTrue(TEXT("Ban body"), F.Http->Body(K::AdminSetBan).Contains(TEXT("\"p_banned\":true")) && F.Http->Body(K::AdminSetBan).Contains(TEXT("\"p_days\":7")));
    F.Http->Reply(K::AdminSetBan, TEXT(R"({"banned":true})")); F.Http->Reply(K::AdminGetPlayer, DominoAdminGmData::Card);

    // Own card: taking coins from yourself and banning yourself are not offered.
    Panel->Act(TEXT("self"));
    F.Http->Reply(K::AdminGetPlayer, F.OwnCard());
    Panel->Act(TEXT("ptab:1"));
    TestFalse(TEXT("No coin take on yourself"), Panel->HasActionForTest(TEXT("coins:take")));
    Panel->Act(TEXT("ptab:4"));
    TestFalse(TEXT("No self ban"), Panel->HasActionForTest(TEXT("ban")));

    // Announcements
    Panel->ShowSection(ESection::Announcements);
    F.Http->Reply(K::AdminGameConfig, DominoAdminGmData::Config);
    for (const FIntPoint Size : {FIntPoint(1280, 720), FIntPoint(720, 1280)}) Fits(Size, TEXT("Announcements"));
    Fits(FIntPoint(1280, 720), TEXT("Announcements landscape"));
    Panel->SetInputForTest(TEXT("AnnTitle"), TEXT("Bayram turniri")); Panel->SetInputForTest(TEXT("AnnBody"), TEXT("Şənbə 20:00"));
    Panel->Act(TEXT("style:event")); Panel->Act(TEXT("dur:72"));
    Panel->ClickActionForTest(TEXT("publish")); Panel->Act(TEXT("confirm"));
    const FString AnnBody = F.Http->Body(K::AdminUpsertAnnouncement);
    TestTrue(TEXT("Announcement body"), AnnBody.Contains(TEXT("\"p_id\":null")) && AnnBody.Contains(TEXT("\"p_style\":\"event\"")) && AnnBody.Contains(TEXT("p_ends_at")));
    const int32 NewsBefore = F.Http->Count(K::NewsAnnouncements);
    F.Http->Reply(K::AdminUpsertAnnouncement, TEXT(R"({"id":"b2222222-2222-4222-8222-222222222222"})"));
    TestTrue(TEXT("Banner refreshes after publishing"), F.Http->Count(K::NewsAnnouncements) > NewsBefore);
    F.Http->Reply(K::AdminGameConfig, DominoAdminGmData::Config);
    TestTrue(TEXT("Active announcement can be ended"), Panel->ClickActionForTest(TEXT("end:b2222222-2222-4222-8222-222222222222")));
    Panel->Act(TEXT("confirm"));
    TestEqual(TEXT("End sent"), F.Http->PendingCount(K::AdminEndAnnouncement), 1);
    F.Http->Reply(K::AdminEndAnnouncement, TEXT(R"({"ok":true})"));

    // Reports and settings
    Panel->ShowSection(ESection::Reports);
    F.Http->Reply(K::AdminListReports, TEXT(R"([{"id":"r1","reporter":"x","reporter_name":"Əhməd","target":"a1111111-1111-4111-8111-111111111111","target_name":"Rəşad","reason":"söyüş","details":"çatda","created_at":"2026-12-02T21:00:00Z","target_report_count":3}])"));
    for (const FIntPoint Size : {FIntPoint(1280, 720), FIntPoint(720, 1280)}) Fits(Size, TEXT("Reports"));
    TestTrue(TEXT("Report row"), Panel->ClickActionForTest(TEXT("report:r1")));
    TestTrue(TEXT("Report can be resolved"), Panel->ClickActionForTest(TEXT("resolve:r1")));
    Panel->Act(TEXT("confirm"));
    TestEqual(TEXT("Resolve sent"), F.Http->PendingCount(K::AdminResolveReport), 1);
    F.Http->Reply(K::AdminResolveReport, TEXT(R"({"ok":true})"));
    Panel->ShowSection(ESection::Settings);
    F.Http->Reply(K::AdminGameConfig, DominoAdminGmData::Config);
    for (const FIntPoint Size : {FIntPoint(1280, 720), FIntPoint(720, 1280)}) Fits(Size, TEXT("Settings"));
    Fits(FIntPoint(1280, 720), TEXT("Settings landscape"));
    TestTrue(TEXT("Weekly cup can be closed"), Panel->ClickActionForTest(TEXT("cup:off")));
    Panel->Act(TEXT("confirm"));
    TestTrue(TEXT("Cup body"), F.Http->Body(K::AdminSetWeeklyCup).Contains(TEXT("\"p_enabled\":false")));
    F.Http->Reply(K::AdminSetWeeklyCup, TEXT(R"({"ok":true})"));

    // Losing the session drops the admin state.
    F.Account->Logout();
    TestFalse(TEXT("No admin after logout"), F.Admin->CanAdmin());
    TestTrue(TEXT("Admin reads dropped"), F.Admin->GetDashboard().IsEmpty() && !F.Admin->HasPlayer());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoAdminGmNewsTest, "Dominonline.AdminGm.AnnouncementsAndInbox",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAdminGmNewsTest::RunTest(const FString&)
{
    using namespace DominoAdminGmTest;
    using K = EDominonlineAccountRequest;
    FFixture F;
    auto* Card = CreateWidget<UDominoNewsCardWidget>(F.Controller);
    TArray<TSharedRef<SWidget>> Live; Live.Add(Card->TakeWidget());
    TestFalse(TEXT("Empty card stays hidden"), Card->HasContent(false) || Card->HasContent(true));
    F.News->Poll();
    TestEqual(TEXT("Fixtures keep the poller quiet"), F.Http->Count(K::NewsAnnouncements), 0);
    F.News->SetPollingForTest(true); F.News->Poll();
    F.Http->Reply(K::NewsAnnouncements, DominoAdminGmData::Announcements);
    TestTrue(TEXT("Guest card shows the banner"), Card->HasContent(true));
    TestEqual(TEXT("Banner title is literal server text"), Card->GetTitleForTest(), FString(TEXT("<b>Bayram</b> turniri")));
    TestFalse(TEXT("No inbox for a guest"), Card->IsInboxButtonVisibleForTest());

    F.Ready(false);
    F.News->SetPollingForTest(true); F.News->Poll();
    TestEqual(TEXT("Signed-in player asks for messages"), F.Http->PendingCount(K::NewsMyMessages), 1);
    TestEqual(TEXT("Messages use the session"), F.Http->Token(K::NewsMyMessages), FString(TEXT("fixture.token")));
    F.Http->Reply(K::NewsAnnouncements, DominoAdminGmData::Announcements);
    F.Http->Reply(K::NewsMyMessages, DominoAdminGmData::Messages);
    TestEqual(TEXT("One unread"), F.News->GetUnreadCount(), 1);
    TestTrue(TEXT("Inbox button for a player"), Card->IsInboxButtonVisibleForTest());
    TestEqual(TEXT("Unread badge"), Card->GetBadgeForTest(), DominoText::Format(TEXT("%d yeni"), 1));

    // A new admin note while in the menu refreshes balance and items at once.
    const int32 ProfileBefore = F.Http->Count(K::Profile), InventoryBefore = F.Http->Count(K::CosmeticsSnapshot);
    F.News->SetPollingForTest(true); F.News->Poll();
    F.Http->Reply(K::NewsAnnouncements, DominoAdminGmData::Announcements);
    F.Http->Reply(K::NewsMyMessages, FString(DominoAdminGmData::Messages).Replace(TEXT("[{\"id\":\"m1\""),
        TEXT("[{\"id\":\"m3\",\"title\":\"Hədiyyə\",\"body\":\"Admin sənə 100 XP verdi.\",\"kind\":\"xp\",\"created_at\":\"2026-12-03T10:00:00Z\",\"is_read\":false},{\"id\":\"m1\"")));
    TestEqual(TEXT("Two unread"), F.News->GetUnreadCount(), 2);
    TestTrue(TEXT("Profile refreshed for the new note"), F.Http->Count(K::Profile) > ProfileBefore);
    TestTrue(TEXT("Inventory refreshed for the new note"), F.Http->Count(K::CosmeticsSnapshot) > InventoryBefore || F.Http->PendingCount(K::CosmeticsSnapshot) > 0);

    auto* Inbox = CreateWidget<UDominoInboxWidget>(F.Controller);
    Live.Add(Inbox->TakeWidget());
    Inbox->ShowAnnouncements(false);
    TestEqual(TEXT("Inbox rows"), Inbox->GetVisibleRowCountForTest(), 3);
    TestTrue(TEXT("Admin note shown as plain text"), Inbox->GetBodyTextForTest().Contains(TEXT("Admin sənə 500 coin verdi.")));
    Inbox->ShowAnnouncements(true);
    TestTrue(TEXT("Announcement page"), Inbox->IsShowingAnnouncementsForTest() && Inbox->GetVisibleRowCountForTest() == 2);
    TestEqual(TEXT("Leaving the messages marks them read"), F.Http->PendingCount(K::NewsMarkRead), 1);
    TestEqual(TEXT("Badge cleared"), F.News->GetUnreadCount(), 0);
    TestTrue(TEXT("Badge hidden"), Card->GetBadgeForTest().IsEmpty());
    F.Http->Reply(K::NewsMarkRead, TEXT(R"({"marked":2})"));

    F.Account->Logout();
    TestTrue(TEXT("Inbox cleared on sign-out"), F.News->GetMessages().IsEmpty());
    return true;
}
#endif
