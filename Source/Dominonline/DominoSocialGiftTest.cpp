#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominonlineSocialTypes.h"
#include "DominoTransportProtocol.h"
#include "Dom/JsonObject.h"
#include "DominonlineSocialSubsystem.h"
#include "UObject/StrongObjectPtr.h"
#include "Engine/GameInstance.h"

struct FDominoSocialGiftTestAccessor
{
    static void Seed(UDominonlineSocialSubsystem& Social, const FDominonlineTableGiftIntent& Intent, const FString& Receipt)
    { Social.PendingGift = Intent; Social.PendingGiftReceipt = Receipt; Social.SavePendingGift(Intent); }
    static bool Ack(UDominonlineSocialSubsystem& S, const FString& Receipt, const FDominonlineTableGiftIntent& I)
    { return S.AcknowledgeGift(Receipt, I.Match, I.Owner, I.Recipient, I.Item); }
    static void Reload(UDominonlineSocialSubsystem& S, const FString& Owner)
    { S.SocialOwner = Owner; S.LoadPendingGift(); }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialGiftDeliveryTest, "Dominonline.Social.GiftDeliveryAcknowledgement",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialGiftDeliveryTest::RunTest(const FString&)
{
    FDominonlineTableGiftIntent I {FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens).ToLower(),
        FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens).ToLower(), FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens).ToLower(),
        TEXT("drink_classic_tea"), FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens).ToLower()};
    const FString Receipt = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens).ToLower();
    // Game-instance subsystems must be outered to a game instance.
    TStrongObjectPtr<UGameInstance> GameInstance(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(GameInstance.Get()));
    FDominoSocialGiftTestAccessor::Seed(*Social, I, Receipt);
    TestTrue(TEXT("paid intent remains pending until delivery echo"), Social->HasPendingTableGift());
    FDominoSocialGiftTestAccessor::Reload(*Social, I.Owner);
    TestTrue(TEXT("paid intent and receipt survive restart"), Social->HasPendingTableGift());
    TestFalse(TEXT("another receipt cannot acknowledge delivery"), FDominoSocialGiftTestAccessor::Ack(*Social, I.Request, I));
    auto Wrong = I; Wrong.Recipient = I.Owner;
    TestFalse(TEXT("wrong target cannot acknowledge delivery"), FDominoSocialGiftTestAccessor::Ack(*Social, Receipt, Wrong));
    TestTrue(TEXT("an exact server echo completes delivery"), FDominoSocialGiftTestAccessor::Ack(*Social, Receipt, I));
    TestFalse(TEXT("acknowledged intent is released"), Social->HasPendingTableGift());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialGiftProtocolTest, "Dominonline.Social.TableGiftProtocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialGiftProtocolTest::RunTest(const FString&)
{
    const FString Match = TEXT("11111111-1111-4111-8111-111111111111");
    FDominonlineTableGiftIntent Intent {TEXT("22222222-2222-4222-8222-222222222222"), Match,
        TEXT("33333333-3333-4333-8333-333333333333"), TEXT("drink_classic_tea"), TEXT("44444444-4444-4444-8444-444444444444")};
    FString ReceiptId;
    const FString Receipt = TEXT("{\"id\":\"55555555-5555-4555-8555-555555555555\",\"match_id\":\"11111111-1111-4111-8111-111111111111\",\"from_user\":\"22222222-2222-4222-8222-222222222222\",\"to_user\":\"33333333-3333-4333-8333-333333333333\",\"item_key\":\"drink_classic_tea\",\"idempotency_key\":\"44444444-4444-4444-8444-444444444444\",\"coin_cost\":20,\"duplicate\":false}");
    TestTrue(TEXT("receipt bound to exact persisted intent"), DominonlineSocialProtocol::ParseGiftReceipt(Receipt, Intent, ReceiptId));
    TestFalse(TEXT("altered recipient cannot authorize a visual gift"), DominonlineSocialProtocol::ParseGiftReceipt(Receipt.Replace(TEXT("33333333-3333-4333-8333-333333333333"), TEXT("66666666-6666-4666-8666-666666666666")), Intent, ReceiptId));
    TestFalse(TEXT("changed cost rejected"), DominonlineSocialProtocol::ParseGiftReceipt(Receipt.Replace(TEXT("\"coin_cost\":20"), TEXT("\"coin_cost\":40")), Intent, ReceiptId));
    TestEqual(TEXT("tea price"), DominonlineSocialProtocol::GiftCost(TEXT("drink_classic_tea")), 20);
    TestEqual(TEXT("lemon price"), DominonlineSocialProtocol::GiftCost(TEXT("drink_lemon_tea")), 30);
    TestEqual(TEXT("coffee price"), DominonlineSocialProtocol::GiftCost(TEXT("drink_turkish_coffee")), 40);
    TestEqual(TEXT("catalog drink cannot bypass gift whitelist"), DominonlineSocialProtocol::GiftCost(TEXT("drink_energy")), 0);
    const FString Frame = FString::Printf(TEXT("{\"v\":1,\"type\":\"social\",\"matchId\":\"%s\",\"seat\":0,\"social\":{\"type\":\"table_gift\",\"eventId\":\"55555555-5555-4555-8555-555555555555\",\"toSeat\":2,\"itemKey\":\"drink_classic_tea\"}}"), *Match.Replace(TEXT("-"), TEXT("")));
    TSharedPtr<FJsonObject> Parsed; FString Type, Error;
    TestTrue(TEXT("gift social frame independent of gameplay revision"), DominoTransportProtocol::ValidateInboundMessage(Frame, Match.Replace(TEXT("-"), TEXT("")), Parsed, Type, Error));
    TestFalse(TEXT("wrong gift seat rejected"), DominoTransportProtocol::ValidateInboundMessage(Frame.Replace(TEXT("\"toSeat\":2"), TEXT("\"toSeat\":4")), Match.Replace(TEXT("-"), TEXT("")), Parsed, Type, Error));
    TestFalse(TEXT("self gift rejected"), DominoTransportProtocol::ValidateInboundMessage(Frame.Replace(TEXT("\"toSeat\":2"), TEXT("\"toSeat\":0")), Match.Replace(TEXT("-"), TEXT("")), Parsed, Type, Error));
    return true;
}
#endif
