#include "Misc/AutomationTest.h"
#include "DominoMainMenuWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoPlayerState.h"
#include "DominoGameState.h"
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
#include "Components/Overlay.h"
#include "DominoViewRig.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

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
        bool bCanClear = true;
        bool Load(FString&) override { return false; }
        bool Save(const FString&) override { return true; }
        bool Clear() override { return bCanClear; }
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
        int32 Sent = 0;
        TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,
            const FString&, const FString&, const FString&, FDominonlineHttpCompletion Complete) override
        { ++Sent; Pending.Add({Kind, MoveTemp(Complete)}); return nullptr; }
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
        TSharedRef<FMemorySession> Session = MakeShared<FMemorySession>();
        FString User = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
        UWorld* World = nullptr;
        ADominoPlayerController* Controller = nullptr;
        UDominonlineAccountSubsystem* Account = nullptr;
        UDominonlineInventorySubsystem* Inventory = nullptr;
        UDominonlineTournamentSubsystem* Tournaments = nullptr;
        UDominonlineTournamentOperationsSubsystem* Operations = nullptr;
        bool bOwnWorld = true;
        explicit FFixture(UGameInstance* LiveInstance = nullptr)
        {
            bOwnWorld = LiveInstance == nullptr;
            if (LiveInstance) Instance.Reset(LiveInstance);
            if (bOwnWorld) Instance->InitializeForMinimalNetRPC(FName(*(TEXT("/Temp/DominoPalette_V2_")+FGuid::NewGuid().ToString(EGuidFormats::Digits))));
            World = Instance->GetWorld();
            Account = Instance->GetSubsystem<UDominonlineAccountSubsystem>();
            Account->InstallTestServices(Transport, Session);
            Inventory = Instance->GetSubsystem<UDominonlineInventorySubsystem>();
            Tournaments = Instance->GetSubsystem<UDominonlineTournamentSubsystem>();
            Operations = Instance->GetSubsystem<UDominonlineTournamentOperationsSubsystem>();
            Instance->GetSubsystem<UDominonlineGiftSubsystem>()->InstallForTest(Account, Inventory, MakeShared<FMemoryGiftIntent>());
            if (!bOwnWorld)
            {
                Controller = Cast<ADominoPlayerController>(World->GetFirstPlayerController());
                return;
            }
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
            if (!bOwnWorld) return;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoOfflineGuestVisualTest, "Dominonline.Account.Visual.OfflineGuestNavigation",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoOfflineGuestVisualTest::RunTest(const FString&)
{
    DominoPaletteVisual::FFixture Fixture;
    auto* Menu = CreateWidget<UDominoMainMenuWidget>(Fixture.Controller);
    auto* AccountUI = CreateWidget<UDominonlineAccountWidget>(Fixture.Controller);
    if (!TestNotNull(TEXT("Menu widget created"), Menu) || !TestNotNull(TEXT("Account widget created"), AccountUI)) return false;
    const TSharedRef<SWidget> MenuSlate = Menu->TakeWidget();
    const TSharedRef<SWidget> AccountSlate = AccountUI->TakeWidget();
    TestFalse(TEXT("Unauthenticated menu stays gated"), Menu->IsMenuSurfaceVisibleForTest());
    const int32 RequestsBeforeGuest = Fixture.Transport->Sent;
    AccountUI->ClickGuestForTest();
    TestTrue(TEXT("Guest click reaches explicit offline state"), Fixture.Account->IsOfflineGuest());
    TestTrue(TEXT("Guest sees the main menu"), Menu->IsMenuSurfaceVisibleForTest());
    TestTrue(TEXT("Guest sees a route back to account sign-in"), AccountUI->IsGuestExitVisibleForTest());
    TestTrue(TEXT("Guest online and account features remain disabled"), Menu->AreGuestOnlineActionsDisabledForTest());
    TestFalse(TEXT("Guest has no authenticated multiplayer readiness"), Fixture.Account->IsReady());
    TestEqual(TEXT("Guest click creates no Auth or online request"), Fixture.Transport->Sent, RequestsBeforeGuest);
    Menu->ShowPlayModesForTest();
    TestEqual(TEXT("Guest can navigate to local play choices"), Menu->GetLastPanelName(), FString(TEXT("PLAY MODES")));
    AccountUI->ExitGuestForTest();
    TestEqual(TEXT("Guest exit returns to account sign-in"), Fixture.Account->GetAuthState(), EDominonlineAuthState::Unauthenticated);
    TestFalse(TEXT("Account gate returns after guest exit"), Menu->IsMenuSurfaceVisibleForTest());

    Fixture.Session->bCanClear = false;
    AccountUI->ClickGuestForTest();
    TestFalse(TEXT("Cleanup failure cannot open the menu"), Menu->IsMenuSurfaceVisibleForTest());
    TestTrue(TEXT("Guest cleanup failure has nearby visible feedback"), AccountUI->IsGuestFeedbackVisibleForTest());
    TestTrue(TEXT("Feedback identifies guest mode without private data"), AccountUI->GetGuestFeedbackForTest().Contains(TEXT("Qonaq rejimi")));
    TestEqual(TEXT("Failed guest entry still sends no request"), Fixture.Transport->Sent, RequestsBeforeGuest);
    Menu->ReleaseSlateResources(true);
    AccountUI->ReleaseSlateResources(true);
    return true;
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
    const FString Directory = FPaths::ProjectSavedDir() / TEXT("StitchUI/Screens");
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
        for (const FVector2D Size : {FVector2D(1280, 720), FVector2D(360, 800), FVector2D(720, 1280)})
        {
            auto* Target = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, false);
            for(int32 Frame=0;Frame<4;++Frame)
            { Renderer.DrawWidget(Target, Surface, Size, 0.1f); FlushRenderingCommands(); }
            const FString Path = Directory / FString::Printf(TEXT("%s-%d.png"), *Name, int32(Size.X));
            TUniquePtr<FArchive> File(IFileManager::Get().CreateFileWriter(*Path));
            TestTrue(*Path, File && FImageUtils::ExportRenderTarget2DAsPNG(Target, *File));
        }
    };
    auto* Menu = CreateWidget<UDominoMainMenuWidget>(Fixture.Controller);
    Menu->InitializeForPlayer(Fixture.Controller);
    Capture(Menu, TEXT("MainMenu"));
    auto* GateOverlay=Cast<UOverlay>(Menu->GetRootWidget());
    UDominonlineAccountWidget* EmbeddedAccount=nullptr;
    if (GateOverlay)
        for (UWidget* Child : GateOverlay->GetAllChildren())
            if ((EmbeddedAccount=Cast<UDominonlineAccountWidget>(Child))) break;
    TestNotNull(TEXT("Main menu embeds account welcome"),EmbeddedAccount);
    if(EmbeddedAccount){TestEqual(TEXT("Embedded account uses live fixture name"),EmbeddedAccount->GetCompactProfileNameForTest(),FString(TEXT("Rəşad")));TestFalse(TEXT("Ready embedded account leaves home unblocked"),EmbeddedAccount->IsBlockingModalActive());TestTrue(TEXT("Embedded welcome reserves a visible profile region"),EmbeddedAccount->GetProfileBottomInDesign(FVector2D(720,1280))>0.f);}

    TestTrue(TEXT("Menu auth gate opens with the genuine ready fixture"), Menu->IsMenuSurfaceVisibleForTest());
    Menu->ShowPlayModesForTest(); Capture(Menu, TEXT("PlayModes"));
    Menu->ClosePanelForTest();
    if (UFunction* Friends=Menu->FindFunction(TEXT("HandleFriendsClicked"))) Menu->ProcessEvent(Friends,nullptr);
    Capture(Menu,TEXT("Friends")); Menu->ClosePanelForTest();
    if (UFunction* Settings = Menu->FindFunction(TEXT("HandleSettingsClicked"))) Menu->ProcessEvent(Settings, nullptr);
    Capture(Menu, TEXT("Settings"));
    TestEqual(TEXT("Settings navigation unchanged"), Menu->GetLastPanelName(), FString(TEXT("SETTINGS")));

    auto* LobbyState=Fixture.World->SpawnActor<ADominoGameState>();
    auto* LobbyPlayer=Fixture.World->SpawnActor<ADominoPlayerState>();
    LobbyState->bSeatSelectionLobby=true;
    LobbyState->GameplayPhase=EDominoGameplayPhase::WaitingForPlayers;
    LobbyState->PublicSeatOccupied={true,true,false,false}; LobbyState->LobbySeatReady={true,false,false,false};
    LobbyState->LobbySeatNames={TEXT("Rəşad"),TEXT("Elnur"),TEXT(""),TEXT("")};
    LobbyState->LobbyPlayerCount=2; LobbyPlayer->SeatIndex=0;
    auto* Lobby=CreateWidget<UDominoPrototypeHUDWidget>(Fixture.Controller);
    LiveWidgets.AddUnique(Lobby->TakeWidget());
    Lobby->InitializeWithState(Fixture.Controller,LobbyState,LobbyPlayer);
    Capture(Lobby,TEXT("OnlineLobby"));

    // UI redesign fixtures: the table HUD mid-hand, then the moment a pass is the only move.
    auto* TableState=Fixture.World->SpawnActor<ADominoGameState>();
    auto* TablePlayer=Fixture.World->SpawnActor<ADominoPlayerState>();
    TableState->GameplayPhase=EDominoGameplayPhase::TurnInProgress; TableState->bHandActive=true;
    TableState->PublicSeatHandCounts={7,6,7,5}; TableState->PublicSeatBotControlled={false,true,true,true};
    TableState->TeamASetScore=42; TableState->TeamBSetScore=18; TableState->MatchTarget=3;
    TableState->CurrentPlayerIndex=0; TableState->CurrentTimerMode=EDominoPublicTimerMode::NormalMove;
    TableState->CurrentTimerDurationSeconds=20; TableState->ServerTimerEndTime=Fixture.World->GetTimeSeconds()+12.f;
    TableState->PlayedTileCount=1; TableState->LeftOpenPip=6; TableState->RightOpenPip=3;
    TablePlayer->SeatIndex=0;
    TablePlayer->PrivateHand={FDominoTile(6,2),FDominoTile(3,3),FDominoTile(5,1),FDominoTile(4,0),FDominoTile(6,6),FDominoTile(2,1),FDominoTile(5,3)};
    auto* Table=CreateWidget<UDominoPrototypeHUDWidget>(Fixture.Controller);
    LiveWidgets.AddUnique(Table->TakeWidget());
    Table->InitializeWithState(Fixture.Controller,TableState,TablePlayer);
    Capture(Table,TEXT("TableHud"));
    TableState->CurrentTimerMode=EDominoPublicTimerMode::Pass; Table->RefreshFromReplicatedState();
    Capture(Table,TEXT("TableHudPass"));

    auto* Account = CreateWidget<UDominonlineAccountWidget>(Fixture.Controller);
    Capture(Account, TEXT("Profile")); Account->ShowProfileForTest(); Capture(Account,TEXT("ProfileDetails")); Account->CloseUtilityForTest(); Account->OpenPasswordForTest();
    Capture(Account, TEXT("ProfilePassword")); Account->CloseUtilityForTest();

    auto* Shop = CreateWidget<UDominonlineInventoryWidget>(Fixture.Controller);
    Capture(Shop, TEXT("Shop"));
    TestTrue(TEXT("First shop page populated"), Shop->CardCountForTest() >= 3);
    Shop->ViewForTest(1); Capture(Shop, TEXT("InventoryEquipped"));
    Shop->ViewForTest(0); Fixture.Inventory->RefreshInventory();
    Capture(Shop, TEXT("ShopDisabled"));
    Fixture.Transport->Reply(EDominonlineAccountRequest::CosmeticsSnapshot, Catalog(Fixture.User));

    auto* Tournament = CreateWidget<UDominonlineTournamentWidget>(Fixture.Controller);
    Tournament->Configure(false); LiveWidgets.AddUnique(Tournament->TakeWidget());
    Fixture.Transport->Reply(EDominonlineAccountRequest::TournamentNotifications, Notifications(Fixture.User));
    Fixture.Tournaments->FetchList(); Fixture.Transport->Reply(EDominonlineAccountRequest::TournamentList, List());
    Tournament->Act(TEXT("filter"), TEXT("registration_open")); Capture(Tournament, TEXT("Tournament"));
    TestTrue(TEXT("Paged tournament content populated"), Tournament->RowCountForTest() >= 8);
    TestTrue(TEXT("Tournament page fits without scrolling"), Tournament->ScrollEndForTest() < 1.f);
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
    const TArray<UUserWidget*> Widgets{Menu, Account, Shop, Tournament, Lobby, Table};
    for (UUserWidget* UI : Widgets) UI->ReleaseSlateResources(true);
    LiveWidgets.Empty();
    AddInfo(TEXT("Mock-only native UMG screenshots exported. Inspect them separately for palette, contrast and clipping; export success is not visual approval."));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoUnifiedMenuLeaseTest, "Dominonline.Master10_8.UnifiedTheme.LayerRestoration",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoUnifiedMenuLeaseTest::RunTest(const FString&)
{
    DominoPaletteVisual::FFixture Fixture;
    Fixture.Ready();
    auto* Menu = CreateWidget<UDominoMainMenuWidget>(Fixture.Controller);
    const auto Slate = Menu->TakeWidget();
    Menu->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Menu->SuspendForExternalSheet(); Menu->SuspendForExternalSheet();
    TestEqual(TEXT("Both sheets suppress home controls"),Menu->GetVisibility(),ESlateVisibility::Collapsed);
    Menu->ResumeFromExternalSheet();
    TestEqual(TEXT("Closing one nested sheet cannot expose home"),Menu->GetVisibility(),ESlateVisibility::Collapsed);
    Menu->ResumeFromExternalSheet();
    TestEqual(TEXT("Last close restores exact prior visibility"),Menu->GetVisibility(),ESlateVisibility::SelfHitTestInvisible);
    Menu->SetVisibility(ESlateVisibility::Collapsed);
    Menu->SuspendForExternalSheet(); Menu->ResumeFromExternalSheet(); Menu->ResumeFromExternalSheet();
    TestEqual(TEXT("Preexisting hidden menu stays hidden; extra teardown is harmless"),Menu->GetVisibility(),ESlateVisibility::Collapsed);
    Menu->ReleaseSlateResources(true);
    return true;
}

// Real ES3.1 viewport capture: no static cafe image and no production RPCs.
namespace DominoPaletteVisual
{
class FUnifiedThemePreview final : public IAutomationLatentCommand
{
    FAutomationTestBase* Test;
    TUniquePtr<FFixture> Fixture;
    TStrongObjectPtr<UUserWidget> Sheet;
    UDominoMainMenuWidget* Menu = nullptr;
    UDominonlineAccountWidget* AccountUI = nullptr;
    FDelegateHandle ScreenshotHandle;
    double Deadline = FPlatformTime::Seconds() + 180.;
    double Next = 0.;
    int32 Step = 0;
    bool bWaiting = false;
    bool bSaved = false;
    FString Name;
    const FString Output = FPaths::ProjectSavedDir() / (FParse::Param(FCommandLine::Get(),TEXT("UnifiedThemePortrait")) ? TEXT("Master10_8_UnifiedTheme/ES31Portrait/Screens") : TEXT("Master10_8_UnifiedTheme/ES31/Screens"));
    void Received(int32 Width, int32 Height, const TArray<FColor>& Pixels)
    {
        if (!bWaiting) return;
        if (Name == TEXT("01_MainMenu") && Width == 1280 && Height == 720)
        {
            const FColor Top=Pixels[145*Width+1000], Bottom=Pixels[230*Width+1000];
            Test->TestTrue(TEXT("Hero renders amber pixels, not an opaque white bevel"),Top.R>Top.G && Top.G>Top.B && Top.B<150);
            Test->TestTrue(TEXT("Amber hero has a visible bright-to-honey gradient"),int32(Top.R)+Top.G > int32(Bottom.R)+Bottom.G+15);
        }
        TArray64<uint8> Png;
        FImageUtils::PNGCompressImageArray(Width, Height, Pixels, Png);
        Test->TestTrue(*Name, FFileHelper::SaveArrayToFile(Png, *(Output / (Name + TEXT(".png")))));
        bSaved = true;
    }
    void CloseSheet()
    {
        if (Sheet.IsValid()) { Sheet->RemoveFromParent(); Sheet.Reset(); }
    }
public:
    explicit FUnifiedThemePreview(FAutomationTestBase* InTest) : Test(InTest) {}
    ~FUnifiedThemePreview()
    {
        if (ScreenshotHandle.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(ScreenshotHandle);
        CloseSheet();
    }
    bool Update() override
    {
        const double Now = FPlatformTime::Seconds();
        if (Now > Deadline) { Test->AddError(TEXT("Unified theme ES3.1 capture timed out")); return true; }
        if (Now < Next) return false;
        if (!Fixture)
        {
            ADominoPlayerController* Controller = nullptr;
            for (const auto& Context : GEngine->GetWorldContexts())
                if (Context.WorldType == EWorldType::Game && Context.World())
                    Controller = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
            if (!Controller || !Controller->GetMainMenuWidget() || !Controller->GetViewRig()) return false;
            if (!Test->TestTrue(TEXT("Live world is ES3.1, not desktop fallback"), Controller->GetWorld()->GetFeatureLevel() == ERHIFeatureLevel::ES3_1)) return true;
            Fixture = MakeUnique<FFixture>(Controller->GetGameInstance());
            Fixture->Ready();
            if (!Test->TestTrue(TEXT("In-memory account ready without live credentials"), Fixture->Account->IsReady())) return true;
            Menu = Controller->GetMainMenuWidget();
            if (auto* Root = Cast<UOverlay>(Menu->GetRootWidget()))
                for (auto* Child : Root->GetAllChildren())
                    if (auto* Account = Cast<UDominonlineAccountWidget>(Child)) AccountUI = Account;
            if (!Test->TestNotNull(TEXT("Embedded account"), AccountUI)) return true;
            Controller->GetViewRig()->SkipMenuIntro();
            IFileManager::Get().MakeDirectory(*Output, true);
            ScreenshotHandle = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FUnifiedThemePreview::Received);
            Next = Now + 6.; return false;
        }
        if (bWaiting)
        {
            if (!bSaved) return false;
            bWaiting = false; ++Step;
        }
        // Even steps navigate; odd steps capture after animations and layout settle.
        if (Step % 2 == 1)
        {
            bSaved = false; bWaiting = true;
            FScreenshotRequest::RequestScreenshot(Output / (Name + TEXT(".png")), true, false);
            return false;
        }
        switch (Step / 2)
        {
        case 0: Name=TEXT("01_MainMenu"); break;
        case 1: Menu->ShowPlayModesForTest(); Name=TEXT("02_PlayModes"); break;
        case 2:
            Menu->ClosePanelForTest();
            if (auto* Fn=Menu->FindFunction(TEXT("HandleFriendsClicked"))) Menu->ProcessEvent(Fn,nullptr);
            Name=TEXT("03_Friends"); break;
        case 3: Menu->ClosePanelForTest(); Menu->ShowSettingsForTest(); Name=TEXT("04_Settings"); break;
        case 4: Menu->ClosePanelForTest(); if(auto* Fn=AccountUI->FindFunction(TEXT("HandleProfileMenu"))) AccountUI->ProcessEvent(Fn,nullptr); Name=TEXT("05_Account"); break;
        case 5:
            AccountUI->CloseUtilityForTest();
            Sheet.Reset(CreateWidget<UDominonlineInventoryWidget>(Fixture->Controller)); Sheet->AddToViewport(160);
            Test->TestEqual(TEXT("Inventory hides underlying home controls"),Menu->GetVisibility(),ESlateVisibility::Collapsed);
            Name=TEXT("06_Shop"); break;
        case 6: Cast<UDominonlineInventoryWidget>(Sheet.Get())->ViewForTest(1); Name=TEXT("07_Inventory"); break;
        case 7:
            CloseSheet(); Test->TestTrue(TEXT("Inventory close restores home"),Menu->IsVisible());
            Sheet.Reset(CreateWidget<UDominonlineTournamentWidget>(Fixture->Controller)); Sheet->AddToViewport(180);
            Fixture->Transport->Reply(EDominonlineAccountRequest::TournamentNotifications,Notifications(Fixture->User));
            Fixture->Tournaments->FetchList(); Fixture->Transport->Reply(EDominonlineAccountRequest::TournamentList,List());
            Test->TestEqual(TEXT("Tournament hides underlying home controls"),Menu->GetVisibility(),ESlateVisibility::Collapsed);
            Name=TEXT("08_Tournaments"); break;
        case 8:
            Fixture->Tournaments->FetchDetails(TournamentId); Fixture->Transport->Reply(EDominonlineAccountRequest::TournamentDetails,Details());
            Cast<UDominonlineTournamentWidget>(Sheet.Get())->Act(TEXT("bracket")); Name=TEXT("09_Bracket"); break;
        case 9:
            CloseSheet(); Test->TestTrue(TEXT("Tournament close restores home"),Menu->IsVisible());
            Name=TEXT("10_ReturnToMain"); break;
        default: Test->AddInfo(TEXT("Ten live ES3.1 scene+UMG captures exported with in-memory services.")); return true;
        }
        ++Step; Next = Now + 1.0; return false;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoUnifiedThemePreviewTest, "Dominonline.Master10_8.UnifiedTheme.LiveES31",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoUnifiedThemePreviewTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(DominoPaletteVisual::FUnifiedThemePreview(this));
    return true;
}
#endif
