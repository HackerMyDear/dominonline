#include "Misc/AutomationTest.h"
#include "DominoMainMenuWidget.h"
#include "DominoPlayerController.h"
#include "DominoPresentationStyle.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountWidget.h"
#include "DominonlineGiftSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineInventoryWidget.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineTournamentOperationsSubsystem.h"
#include "DominonlineTournamentWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Slate/WidgetRenderer.h"
#include "Styling/CoreStyle.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace DominoPaletteVisual
{
    const FString TournamentId = TEXT("21111111-1111-4111-8111-111111111111");
    const FString StandardId = TEXT("31111111-1111-4111-8111-111111111111");
    const FString GoldId = TEXT("41111111-1111-4111-8111-111111111111");
    const FString LockedId = TEXT("51111111-1111-4111-8111-111111111111");
    const FString SeatA = TEXT("61111111-1111-4111-8111-111111111111");
    const FString SeatB = TEXT("71111111-1111-4111-8111-111111111111");

    class FMemorySession final : public IDominonlineSessionStore
    {
    public:
        bool Load(FString&) override { return false; }
        bool Save(const FString&) override { return true; }
        bool Clear() override { return true; }
    };
    class FMemoryGiftIntent final : public IDominonlineGiftIntentStore
    {
    public:
        bool Load(const FString&, FDominonlineGiftIntent& Out, bool& Exists) override
        { Out = {}; Exists = false; return true; }
        bool Save(const FDominonlineGiftIntent&) override { return true; }
        bool Clear(const FString&) override { return true; }
    };
    // Every request stays in memory. The production HTTP transport is never called.
    class FTransport final : public IDominonlineAccountTransport
    {
        struct FPending { EDominonlineAccountRequest Kind; FDominonlineHttpCompletion Complete; };
        TArray<FPending> Pending;
    public:
        TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,
            const FString&, const FString&, const FString&, FDominonlineHttpCompletion Complete) override
        { Pending.Add({Kind, MoveTemp(Complete)}); return nullptr; }
        bool Reply(EDominonlineAccountRequest Kind, const FString& Json)
        {
            const int32 Index = Pending.IndexOfByPredicate([&](const auto& P) { return P.Kind == Kind; });
            if (Index == INDEX_NONE) return false;
            auto P = MoveTemp(Pending[Index]); Pending.RemoveAt(Index);
            P.Complete({true, 200, Json}); return true;
        }
    };
    FString Catalog(const FString& User)
    {
        return FString::Printf(TEXT("{\"user_id\":\"%s\",\"server_time\":\"2026-10-11T12:00:00Z\",\"profile_level\":5,\"categories\":[{\"category\":\"name_style\"}],\"catalog\":["
            "{\"id\":\"%s\",\"item_key\":\"name_standard\",\"display_name\":\"Standart ad\",\"description\":\"Sadə və aydın oyunçu adı\",\"category\":\"name_style\",\"rarity\":\"common\",\"required_level\":1,\"coin_price\":0,\"real_money_sku\":null,\"is_active\":true,\"is_giftable\":false,\"is_purchasable_with_coins\":false,\"is_real_money\":false,\"is_tournament_exclusive\":false,\"allow_tournament_coin_purchase\":false,\"is_admin_grant_only\":false,\"is_stackable\":false,\"max_owned\":1,\"metadata\":{}},"
            "{\"id\":\"%s\",\"item_key\":\"name_gold\",\"display_name\":\"Qızılı ad\",\"description\":\"İsti qızılı mətn və incə çərçivə\",\"category\":\"name_style\",\"rarity\":\"rare\",\"required_level\":5,\"coin_price\":1000,\"real_money_sku\":null,\"is_active\":true,\"is_giftable\":true,\"is_purchasable_with_coins\":true,\"is_real_money\":false,\"is_tournament_exclusive\":false,\"allow_tournament_coin_purchase\":false,\"is_admin_grant_only\":false,\"is_stackable\":false,\"max_owned\":1,\"metadata\":{\"text_color\":\"#E8BE62\",\"outline_strength\":1}},"
            "{\"id\":\"%s\",\"item_key\":\"name_champion\",\"display_name\":\"Çempion adı\",\"description\":\"Turnir çempionu üçün xüsusi ad\",\"category\":\"name_style\",\"rarity\":\"exclusive\",\"required_level\":10,\"coin_price\":null,\"real_money_sku\":null,\"is_active\":true,\"is_giftable\":false,\"is_purchasable_with_coins\":false,\"is_real_money\":false,\"is_tournament_exclusive\":true,\"allow_tournament_coin_purchase\":false,\"is_admin_grant_only\":true,\"is_stackable\":false,\"max_owned\":1,\"metadata\":{} }],"
            "\"owned\":[{\"id\":\"81111111-1111-4111-8111-111111111111\",\"user_id\":\"%s\",\"item_id\":\"%s\",\"quantity\":1,\"acquisition_source\":\"default\",\"acquisition_reference\":null,\"acquired_at\":\"2026-10-10T12:00:00Z\",\"expires_at\":null}],\"equipped\":[{\"category\":\"name_style\",\"item_id\":\"%s\"}]}"),
            *User, *StandardId, *GoldId, *LockedId, *User, *StandardId, *StandardId);
    }
    FString Tournament()
    {
        return FString::Printf(TEXT("{\"id\":\"%s\",\"tournament_key\":\"palette_fixture\",\"name\":\"Bakı Çay Evi Kuboku\",\"description\":\"Dostlarla ənənəvi domino çempionatı\",\"status\":\"registration_open\",\"format\":\"single_elimination\",\"team_mode\":\"solo_1v1\",\"registration_start\":\"2026-10-10T12:00:00Z\",\"registration_end\":\"2026-10-12T12:00:00Z\",\"start_at\":\"2026-10-12T13:00:00Z\",\"minimum_level\":1,\"maximum_level\":null,\"max_participants\":16,\"participant_count\":12,\"entry_coin_cost\":100,\"refund_policy\":\"full_before_close\",\"is_visible\":true,\"allow_withdrawal\":true,\"rewards\":[{\"id\":\"91111111-1111-4111-8111-111111111111\",\"placement_from\":1,\"placement_to\":1,\"coin_reward\":1000,\"xp_reward\":250,\"cosmetic_item_id\":null,\"title_reward\":null,\"badge_key\":\"champion\"}]}"), *TournamentId);
    }
    FString List()
    { return TEXT("{\"tournaments\":[") + Tournament() + TEXT("],\"formats\":[\"single_elimination\",\"league\"],\"team_modes\":[\"solo_1v1\",\"team_2v2\"],\"refund_policies\":[\"none\",\"full_before_close\",\"admin_only\"],\"has_more\":false}"); }
    FString Details()
    {
        return FString::Printf(TEXT("{\"tournament\":%s,\"own_registration\":null,\"participants\":["
            "{\"id\":\"%s\",\"team_id\":null,\"username\":\"rashad_92\",\"display_name\":\"Rəşad\",\"registration_status\":\"active\",\"rank\":null,\"score\":3,\"wins\":1,\"losses\":0,\"seed\":1},"
            "{\"id\":\"%s\",\"team_id\":null,\"username\":\"elnur_87\",\"display_name\":\"Elnur\",\"registration_status\":\"active\",\"rank\":null,\"score\":0,\"wins\":0,\"losses\":1,\"seed\":2}],\"matches\":["
            "{\"id\":\"a1111111-1111-4111-8111-111111111111\",\"round_number\":1,\"match_number\":1,\"status\":\"completed\",\"participant_a_id\":\"%s\",\"participant_b_id\":\"%s\",\"team_a_id\":null,\"team_b_id\":null,\"winner_participant_id\":\"%s\",\"winner_team_id\":null,\"completion_reason\":\"normal\"},"
            "{\"id\":\"b1111111-1111-4111-8111-111111111111\",\"round_number\":2,\"match_number\":2,\"status\":\"ready\",\"participant_a_id\":\"%s\",\"participant_b_id\":null,\"team_a_id\":null,\"team_b_id\":null,\"winner_participant_id\":null,\"winner_team_id\":null}],\"teams\":[],\"own_rewards\":[],\"page_offset\":0,\"has_more\":false}"),
            *Tournament(), *SeatA, *SeatB, *SeatA, *SeatB, *SeatA, *SeatA);
    }
    FString Notifications(const FString& User)
    {
        return FString::Printf(TEXT("{\"notifications\":[{\"id\":\"c1111111-1111-4111-8111-111111111111\",\"user_id\":\"%s\",\"type\":\"team_invite\",\"title\":\"Komandaya dəvət\",\"body\":\"Rəşad sizi Çay Evi komandasına dəvət edir.\",\"reference_type\":\"team\",\"reference_id\":\"d1111111-1111-4111-8111-111111111111\",\"tournament_id\":\"%s\",\"created_at\":\"2026-10-11T12:00:00Z\",\"is_read\":false}],\"unread_count\":1,\"has_more\":false}"), *User, *TournamentId);
    }
    struct FFixture
    {
        TStrongObjectPtr<UGameInstance> Instance{NewObject<UGameInstance>(GEngine)};
        TSharedRef<FTransport> Transport = MakeShared<FTransport>();
        FString User = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
        UWorld* World = nullptr;
        ADominoPlayerController* Controller = nullptr;
        UDominonlineAccountSubsystem* Account = nullptr;
        UDominonlineInventorySubsystem* Inventory = nullptr;
        UDominonlineTournamentSubsystem* Tournaments = nullptr;
        UDominonlineTournamentOperationsSubsystem* Operations = nullptr;
        FFixture()
        {
            Instance->InitializeForMinimalNetRPC(FName(TEXT("/Temp/DominoPalette_V2")));
            World = Instance->GetWorld();
            Account = Instance->GetSubsystem<UDominonlineAccountSubsystem>();
            Account->InstallTestServices(Transport, MakeShared<FMemorySession>());
            Inventory = Instance->GetSubsystem<UDominonlineInventorySubsystem>();
            Tournaments = Instance->GetSubsystem<UDominonlineTournamentSubsystem>();
            Operations = Instance->GetSubsystem<UDominonlineTournamentOperationsSubsystem>();
            Instance->GetSubsystem<UDominonlineGiftSubsystem>()->InstallForTest(Account, Inventory, MakeShared<FMemoryGiftIntent>());
            auto* Player = NewObject<ULocalPlayer>(GEngine);
            Instance->AddLocalPlayer(Player, FPlatformUserId::CreateFromInternalId(0));
            Controller = World->SpawnActor<ADominoPlayerController>();
            Controller->Player = Player; Player->PlayerController = Controller;
            Controller->SetAsLocalPlayerController();
        }
        ~FFixture()
        {
            Account->Logout();
            FlushRenderingCommands();
            Instance->Shutdown();
            GEngine->DestroyWorldContext(World);
            World->DestroyWorld(false);
        }
        void Ready()
        {
            Account->Login(TEXT("palette@example.invalid"), TEXT("fixture-password"));
            Transport->Reply(EDominonlineAccountRequest::Login, FString::Printf(TEXT("{\"access_token\":\"palette.fixture.token\",\"refresh_token\":\"palette-fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *User));
            Transport->Reply(EDominonlineAccountRequest::Profile, FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"rashad_92\",\"display_name\":\"Rəşad\",\"level\":5,\"xp\":425,\"coins\":2000}]"), *User));
            Transport->Reply(EDominonlineAccountRequest::Role, TEXT("\"player\""));
            Transport->Reply(EDominonlineAccountRequest::Progression, TEXT("[{\"level\":5,\"total_xp\":425,\"level_start_xp\":400,\"next_level\":6,\"next_level_xp\":500}]"));
            Transport->Reply(EDominonlineAccountRequest::CosmeticsSnapshot, Catalog(User));
            Transport->Reply(EDominonlineAccountRequest::GiftHistory, FString::Printf(TEXT("{\"user_id\":\"%s\",\"unread_count\":0,\"gifts\":[]}"), *User));
            Transport->Reply(EDominonlineAccountRequest::TournamentList, List());
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoPaletteVisualTest, "Dominonline.Palette.Visual.Surfaces",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoPaletteVisualTest::RunTest(const FString&)
{
    using namespace DominoPaletteVisual;
    FFixture Fixture;
    Fixture.Ready();
    if (!TestTrue(TEXT("Isolated account fixture ready"), Fixture.Account->IsReady())) return false;
    TestEqual(TEXT("Authoritative shop fixture contains three items"), Fixture.Inventory->GetSnapshot().Catalog.Num(), 3);
    const FString Directory = FPaths::ProjectSavedDir() / TEXT("PaletteValidation/Screens");
    IFileManager::Get().MakeDirectory(*Directory, true);
    FWidgetRenderer Renderer(true);
    // NativeConstruct/NativeDestruct follow the Slate wrapper lifetime. Retain wrappers
    // between captures so navigation keeps the same live subsystem subscriptions.
    TArray<TSharedRef<SWidget>> LiveWidgets;
    auto Capture = [&](UUserWidget* UI, const FString& Name)
    {
        const auto Widget = UI->TakeWidget();
        LiveWidgets.AddUnique(Widget);
        // Neutral backdrop makes transparent native overlays reviewable without changing production trees.
        const TSharedRef<SWidget> Surface = SNew(SOverlay)
            + SOverlay::Slot()[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(DominoPresentationStyle::Charcoal)]
            + SOverlay::Slot()[Widget];
        for (const FVector2D Size : {FVector2D(1280, 720), FVector2D(854, 480)})
        {
            auto* Target = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, false);
            Renderer.DrawWidget(Target, Surface, Size, 0.3f); FlushRenderingCommands();
            Renderer.DrawWidget(Target, Surface, Size, 0.f); FlushRenderingCommands();
            const FString Path = Directory / FString::Printf(TEXT("%s-%d.png"), *Name, int32(Size.X));
            TUniquePtr<FArchive> File(IFileManager::Get().CreateFileWriter(*Path));
            TestTrue(*Path, File && FImageUtils::ExportRenderTarget2DAsPNG(Target, *File));
        }
    };
    auto* Menu = CreateWidget<UDominoMainMenuWidget>(Fixture.Controller);
    Capture(Menu, TEXT("MainMenu"));
    TestTrue(TEXT("Menu auth gate opens with the genuine ready fixture"), Menu->IsMenuSurfaceVisibleForTest());
    if (UFunction* Settings = Menu->FindFunction(TEXT("HandleSettingsClicked"))) Menu->ProcessEvent(Settings, nullptr);
    Capture(Menu, TEXT("Settings"));
    TestEqual(TEXT("Settings navigation unchanged"), Menu->GetLastPanelName(), FString(TEXT("SETTINGS")));

    auto* Account = CreateWidget<UDominonlineAccountWidget>(Fixture.Controller);
    Capture(Account, TEXT("Profile")); Account->OpenPasswordForTest();
    Capture(Account, TEXT("ProfilePassword")); Account->CloseUtilityForTest();

    auto* Shop = CreateWidget<UDominonlineInventoryWidget>(Fixture.Controller);
    Capture(Shop, TEXT("Shop"));
    TestTrue(TEXT("Real shop cards populated"), Shop->CardCountForTest() >= 3);
    Shop->ViewForTest(1); Capture(Shop, TEXT("InventoryEquipped"));
    Shop->ViewForTest(0); Fixture.Inventory->RefreshInventory();
    Capture(Shop, TEXT("ShopDisabled"));
    Fixture.Transport->Reply(EDominonlineAccountRequest::CosmeticsSnapshot, Catalog(Fixture.User));

    auto* Tournament = CreateWidget<UDominonlineTournamentWidget>(Fixture.Controller);
    Tournament->Configure(false); LiveWidgets.AddUnique(Tournament->TakeWidget());
    Fixture.Transport->Reply(EDominonlineAccountRequest::TournamentNotifications, Notifications(Fixture.User));
    Fixture.Tournaments->FetchList(); Fixture.Transport->Reply(EDominonlineAccountRequest::TournamentList, List());
    Tournament->Act(TEXT("filter"), TEXT("registration_open")); Capture(Tournament, TEXT("Tournament"));
    TestTrue(TEXT("Real tournament rows populated"), Tournament->RowCountForTest() >= 8);
    TestFalse(TEXT("Tournament list fixture settled before detail navigation"), Fixture.Tournaments->IsBusy());
    TestFalse(TEXT("Notification fixture settled before detail navigation"), Fixture.Operations->IsBusy());
    Fixture.Tournaments->FetchDetails(TournamentId);
    Fixture.Transport->Reply(EDominonlineAccountRequest::TournamentDetails, Details());
    Tournament->Act(TEXT("bracket")); Tournament->ScrollForTest(0); Capture(Tournament, TEXT("TournamentBracket"));
    TestEqual(TEXT("Bracket navigation unchanged"), Tournament->ViewForTest(), FString(TEXT("bracket")));
    Tournament->Act(TEXT("op_notifications"));
    Fixture.Transport->Reply(EDominonlineAccountRequest::TournamentNotifications, Notifications(Fixture.User));
    Capture(Tournament, TEXT("Notifications"));
    TestEqual(TEXT("Unread notification fixture accepted"), Fixture.Operations->UnreadCount(), 1);
    TestEqual(TEXT("Notifications navigation unchanged"), Tournament->ViewForTest(), FString(TEXT("op_notifications")));
    FlushRenderingCommands();
    const TArray<UUserWidget*> Widgets{Menu, Account, Shop, Tournament};
    for (UUserWidget* UI : Widgets) UI->ReleaseSlateResources(true);
    LiveWidgets.Empty();
    AddInfo(TEXT("Mock-only native UMG screenshots exported. Inspect them separately for palette, contrast and clipping; export success is not visual approval."));
    return true;
}
#endif
