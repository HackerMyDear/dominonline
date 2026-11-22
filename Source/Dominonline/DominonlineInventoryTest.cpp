#include "Components/TextBlock.h"
#include "Dom/JsonObject.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineNameRenderer.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_DEV_AUTOMATION_TESTS
namespace DominonlineInventoryTestInternal
{
const FString User = TEXT("11111111-1111-4111-8111-111111111111"),
              Standard = TEXT("22222222-2222-4222-8222-222222222222"),
              Gold = TEXT("33333333-3333-4333-8333-333333333333");
FString Snapshot(bool GoldOwned = false, bool GoldEquipped = false, int32 Level = 5)
{
    return FString::Printf(
        TEXT("{\"user_id\":\"%s\",\"server_time\":\"2026-10-08T18:00:00Z\",\"profile_level\":%d,\"categories\":[{"
             "\"category\":\"name_style\"}],\"catalog\":[{\"id\":\"%s\",\"item_key\":\"name_standard\",\"display_"
             "name\":\"Standart "
             "ad\",\"description\":null,\"category\":\"name_style\",\"rarity\":\"common\",\"required_level\":1,\"coin_"
             "price\":0,\"real_money_sku\":null,\"is_active\":true,\"is_giftable\":false,\"is_purchasable_with_coins\":"
             "false,\"is_real_money\":false,\"is_tournament_exclusive\":false,\"allow_tournament_coin_purchase\":false,"
             "\"is_admin_grant_only\":false,\"is_stackable\":false,\"max_owned\":1,\"metadata\":{}},{\"id\":\"%s\","
             "\"item_key\":\"name_gold\",\"display_name\":\"Qızılı ad\",\"description\":\"İsti qızılı "
             "mətn\",\"category\":\"name_style\",\"rarity\":\"rare\",\"required_level\":5,\"coin_price\":1000,\"real_"
             "money_sku\":null,\"is_active\":true,\"is_giftable\":true,\"is_purchasable_with_coins\":true,\"is_real_"
             "money\":false,\"is_tournament_exclusive\":false,\"allow_tournament_coin_purchase\":false,\"is_admin_"
             "grant_only\":false,\"is_stackable\":false,\"max_owned\":1,\"metadata\":{\"text_color\":\"#E8BE62\","
             "\"outline_strength\":1}}],\"owned\":[{\"id\":\"44444444-4444-4444-8444-444444444444\",\"user_id\":\"%s\","
             "\"item_id\":\"%s\",\"quantity\":1,\"acquisition_source\":\"default\",\"acquisition_reference\":null,"
             "\"acquired_at\":\"2026-10-08T17:00:00Z\",\"expires_at\":null}%s],\"equipped\":[{\"category\":\"name_"
             "style\",\"item_id\":\"%s\"}]}"),
        *User, Level, *Standard, *Gold, *User, *Standard,
        GoldOwned
            ? *FString::Printf(TEXT(",{\"id\":\"55555555-5555-4555-8555-555555555555\",\"user_id\":\"%s\",\"item_id\":"
                                    "\"%s\",\"quantity\":1,\"acquisition_source\":\"coin_purchase\",\"acquisition_"
                                    "reference\":null,\"acquired_at\":\"2026-10-08T17:00:00Z\",\"expires_at\":null}"),
                               *User, *Gold)
            : TEXT(""),
        GoldEquipped ? *Gold : *Standard);
}
FString Receipt(const FString &Ref, bool Duplicate = false)
{
    return FString::Printf(TEXT("{\"user_id\":\"%s\",\"request_id\":\"%s\",\"item_id\":\"%s\",\"item_key\":\"name_"
                                "gold\",\"inventory_id\":\"55555555-5555-4555-8555-555555555555\",\"amount_paid\":1000,"
                                "\"coin_balance\":1000,\"quantity\":1,\"duplicate\":%s}"),
                           *User, *Ref, *Gold, Duplicate ? TEXT("true") : TEXT("false"));
}
class FStore : public IDominonlineSessionStore
{
    FString Value;

  public:
    bool Load(FString &Out) override
    {
        Out = Value;
        return !Value.IsEmpty();
    }
    bool Save(const FString &In) override
    {
        Value = In;
        return true;
    }
    bool Clear() override
    {
        Value.Empty();
        return true;
    }
};
class FHttp : public IDominonlineAccountTransport
{
  public:
    struct FPending
    {
        EDominonlineAccountRequest Kind;
        FString Body;
        FDominonlineHttpCompletion Completion;
    };
    TArray<FPending> Queue;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString &Body,
                                                       const FString &, const FString &,
                                                       FDominonlineHttpCompletion Completion) override
    {
        Queue.Add({Kind, Body, MoveTemp(Completion)});
        return nullptr;
    }
    void Reply(const FString &Json, int32 Status = 200, bool Connected = true)
    {
        if (Queue.IsEmpty())
            return;
        auto P = MoveTemp(Queue[0]);
        Queue.RemoveAt(0);
        P.Completion({Connected, Status, Json});
    }
};
struct FFixture
{
    TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};
    TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(Owner.Get())};
    TStrongObjectPtr<UDominonlineInventorySubsystem> Inventory{NewObject<UDominonlineInventorySubsystem>(Owner.Get())};
    TSharedRef<FHttp> Http = MakeShared<FHttp>();
    FFixture()
    {
        Account->InstallTestServices(Http, MakeShared<FStore>());
        Inventory->InstallAccountForTest(Account.Get());
    }
    void Profile(int64 Coins)
    {
        Http->Reply(FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"inventory_qa\",\"display_name\":\"Əhməd\","
                                         "\"level\":5,\"xp\":400,\"coins\":%lld}]"),
                                    *User, static_cast<long long>(Coins)));
        Http->Reply(TEXT("\"player\""));
        Http->Reply(
            TEXT("[{\"level\":5,\"total_xp\":400,\"level_start_xp\":400,\"next_level\":null,\"next_level_xp\":null}]"));
    }
    void Ready()
    {
        Account->Login(TEXT("qa@example.invalid"), TEXT("fixture-password"));
        Http->Reply(
            FString::Printf(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\","
                                 "\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),
                            *User));
        Profile(2000);
        Http->Reply(Snapshot());
    }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryParsing, "Dominonline.Inventory.Unit.CatalogOwnershipEquipped",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FInventoryParsing::RunTest(const FString &)
{
    FDominonlineInventorySnapshot S;
    using namespace DominonlineInventoryProtocol;
    TestTrue(TEXT("Catalog, ownership and equipment parse"),
             ParseSnapshot(Snapshot(), User, S) && S.Catalog.Num() == 2 && S.Owned.Num() == 1 && S.Equipped.Num() == 1);
    TestTrue(TEXT("Standard owned equipped"),
             S.Catalog[0].bOwned && S.Catalog[0].bEquipped && !S.Catalog[0].bLockedByLevel);
    TestTrue(TEXT("Gold purchase metadata"), S.Catalog[1].RequiredLevel == 5 && S.Catalog[1].CoinPrice == 1000 &&
                                                 S.Catalog[1].bGiftable && !S.Catalog[1].bOwned);
    TestTrue(TEXT("Locked by server Level"),
             ParseSnapshot(Snapshot(false, false, 1), User, S) && S.Catalog[1].bLockedByLevel);
    TestTrue(TEXT("Owned and equipped Gold"),
             ParseSnapshot(Snapshot(true, true), User, S) && S.Catalog[1].bOwned && S.Catalog[1].bEquipped);
    TestFalse(TEXT("Wrong owner rejected"), ParseSnapshot(Snapshot(), Gold, S));
    TestFalse(TEXT("Unowned equipped rejected"), ParseSnapshot(Snapshot(false, true), User, S));
    TestFalse(TEXT("Unknown category rejected"),
              ParseSnapshot(Snapshot().Replace(TEXT("\"category\":\"name_style\",\"rarity\":\"common\""),
                                               TEXT("\"category\":\"invalid\",\"rarity\":\"common\"")),
                            User, S));
    TestTrue(TEXT("Exact bigint maximum"),
             ParseSnapshot(Snapshot().Replace(TEXT("\"coin_price\":1000"), TEXT("\"coin_price\":9223372036854775807")),
                           User, S) &&
                 S.Catalog[1].CoinPrice == MAX_int64);
    for (const auto *N : {TEXT("-1"), TEXT("1.1"), TEXT("1e3"), TEXT("9223372036854775808")})
        TestFalse(
            TEXT("Invalid price rejected"),
            ParseSnapshot(Snapshot().Replace(TEXT("\"coin_price\":1000"), *(FString(TEXT("\"coin_price\":")) + N)),
                          User, S));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryStyle, "Dominonline.Inventory.Unit.SafeMetadataAndNameRendering",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FInventoryStyle::RunTest(const FString &)
{
    using namespace DominonlineInventoryProtocol;
    const auto GoldStyle = ParseNameStyle(TEXT("{\"text_color\":\"#E8BE62\",\"outline_color\":\"#241A12\",\"outline_"
                                               "strength\":1,\"glow_strength\":0.1,\"animated\":false}"));
    TestEqual(TEXT("Gold safe outline"), GoldStyle.OutlineStrength, 1);
    const auto Bad = ParseNameStyle(TEXT("{\"text_color\":\"/Game/Injected\",\"outline_strength\":999,\"badge_key\":\"/"
                                         "Game/Injected\",\"frame_key\":\"unknown\",\"glow_strength\":100}"));
    TestTrue(TEXT("Unknown asset aliases ignored and strengths bounded"),
             Bad.BadgeKey.IsEmpty() && Bad.FrameKey.IsEmpty() && Bad.OutlineStrength == 2 && Bad.GlowStrength == .2f);
    TestEqual(TEXT("Malformed metadata uses defaults"), ParseNameStyle(TEXT("[]")).OutlineStrength, 0);
    auto *Label = NewObject<UTextBlock>();
    DominonlineNameRenderer::Apply(Label, TEXT("Əhməd · Qızılı ad"), GoldStyle);
    TestEqual(TEXT("Azerbaijani Android-safe text retained"), Label->GetText().ToString(),
              FString(TEXT("Əhməd · Qızılı ad")));
    TestTrue(TEXT("Static font outline only, no materials"),
             Label->GetFont().OutlineSettings.OutlineSize == 1 &&
                 Label->GetFont().OutlineSettings.OutlineMaterial == nullptr &&
                 Label->GetFont().FontMaterial == nullptr);
    DominonlineNameRenderer::Apply(Label, TEXT("Əhməd"), {});
    TestEqual(TEXT("Fallback clears previous Gold outline"), Label->GetFont().OutlineSettings.OutlineSize, 0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryReceipt, "Dominonline.Inventory.Unit.PurchaseAndSanitizedErrors",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FInventoryReceipt::RunTest(const FString &)
{
    using namespace DominonlineInventoryProtocol;
    FDominonlinePurchaseResult R;
    const FString Ref = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
    TestTrue(TEXT("Purchase result parses"),
             ParsePurchase(Receipt(Ref), User, TEXT("name_gold"), Ref, R) && R.AmountPaid == 1000 && !R.bDuplicate);
    TestTrue(TEXT("Duplicate result parses"),
             ParsePurchase(Receipt(Ref, true), User, TEXT("name_gold"), Ref, R) && R.bDuplicate);
    TestFalse(TEXT("Wrong request rejected"), ParsePurchase(Receipt(Ref), User, TEXT("name_gold"), Gold, R));
    TestFalse(TEXT("Wrong item rejected"), ParsePurchase(Receipt(Ref), User, TEXT("drink_cola"), Ref, R));
    TestTrue(TEXT("Insufficient coins localized"),
             SafeError(400, TEXT("{\"message\":\"cosmetic_insufficient_coins\"}")).Contains(TEXT("kifayət")));
    TestTrue(TEXT("Invalid category localized"),
             SafeError(400, TEXT("{\"message\":\"cosmetic_category_invalid\"}")).Contains(TEXT("uyğun")));
    TestFalse(TEXT("Raw backend details never displayed"),
              SafeError(500, TEXT("{\"message\":\"secret-detail\"}")).Contains(TEXT("secret-detail")));
    const auto B = Body(TEXT("name_gold"), FString(), Ref);
    TestFalse(TEXT("Purchase body cannot choose UUID price or balance"),
              B.Contains(TEXT("user_id")) || B.Contains(TEXT("price")) || B.Contains(TEXT("coins")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryPurchaseFlow,
                                 "Dominonline.Inventory.Unit.SerializedPurchaseRetryAndProfileRefresh",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FInventoryPurchaseFlow::RunTest(const FString &)
{
    FFixture F;
    F.Ready();
    TestTrue(TEXT("Initial snapshot ready and Gold purchasable"), F.Inventory->CanPurchase(TEXT("name_gold")));
    F.Inventory->Purchase(TEXT("name_gold"));
    const FString First = F.Http->Queue[0].Body;
    F.Inventory->Purchase(TEXT("name_gold"));
    TestEqual(TEXT("Double click serialized"), F.Http->Queue.Num(), 1);
    F.Http->Reply(FString(), 0, false);
    TestEqual(TEXT("Offline balance unchanged"), F.Account->GetProfile().Coins, static_cast<int64>(2000));
    const FString PendingError = F.Inventory->GetUserMessage();
    F.Inventory->RefreshInventory();
    F.Inventory->Equip(TEXT("name_standard"), TEXT("name_style"));
    F.Inventory->Unequip(TEXT("name_style"));
    TestTrue(TEXT("Refresh and equipment preserve unresolved purchase and its error"),
             F.Http->Queue.IsEmpty() && F.Inventory->HasPendingPurchase() &&
                 F.Inventory->GetInventoryState() == EDominonlineInventoryState::Error &&
                 F.Inventory->GetUserMessage() == PendingError);
    TestFalse(TEXT("An unresolved purchase cannot be started again as a new purchase"),
              F.Inventory->CanPurchase(TEXT("name_gold")));
    F.Inventory->Retry();
    TestEqual(TEXT("Retry preserves request UUID"), F.Http->Queue[0].Body, First);
    TSharedPtr<FJsonObject> Obj;
    FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(First), Obj);
    const FString Ref = Obj->GetStringField(TEXT("purchase_reference"));
    F.Http->Reply(Receipt(Ref, true));
    F.Profile(1500);
    F.Http->Reply(Snapshot(true));
    TestTrue(TEXT("Duplicate receipt does not overwrite newer authoritative coins"),
             F.Account->GetProfile().Coins == 1500 && F.Inventory->GetPurchaseResult().bDuplicate);
    TestFalse(TEXT("Owned non-stackable rebuy disabled"), F.Inventory->CanPurchase(TEXT("name_gold")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryEquipFlow, "Dominonline.Inventory.Unit.EquipUnequipAndLateLogout",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FInventoryEquipFlow::RunTest(const FString &)
{
    FFixture F;
    F.Ready();
    F.Inventory->RefreshInventory();
    F.Http->Reply(Snapshot(true));
    F.Inventory->Equip(TEXT("name_gold"), TEXT("drink"));
    TestTrue(TEXT("Wrong category sends no request"), F.Http->Queue.IsEmpty());
    F.Inventory->Equip(TEXT("name_gold"), TEXT("name_style"));
    F.Http->Reply(Snapshot(true, true));
    TestEqual(TEXT("Equip response selects name style"), F.Inventory->GetEquippedNameLabel(),
              FString(TEXT("Qızılı ad")));
    F.Inventory->Unequip(TEXT("name_style"));
    F.Http->Reply(Snapshot(true));
    TestEqual(TEXT("Unequip response restores fallback"), F.Inventory->GetEquippedNameLabel(),
              FString(TEXT("Standart ad")));
    F.Inventory->RefreshInventory();
    auto Late = MoveTemp(F.Http->Queue[0]);
    F.Http->Queue.RemoveAt(0);
    F.Account->Logout();
    Late.Completion({true, 200, Snapshot(true, true)});
    TestTrue(TEXT("Logout clears inventory and ignores late callback"),
             F.Inventory->GetSnapshot().Catalog.IsEmpty() &&
                 F.Inventory->GetInventoryState() == EDominonlineInventoryState::Idle);
    return true;
}
} // namespace DominonlineInventoryTestInternal
#endif
