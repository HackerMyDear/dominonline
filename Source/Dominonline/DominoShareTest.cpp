#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominoShare.h"
#include "DominoPushSubsystem.h"
#include "DominonlineSocialTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoShareTableLink,
    "Dominonline.Online.Share.TableLink",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoShareTableLink::RunTest(const FString&)
{
    const FString Room = TEXT("0123456789abcdef0123456789abcdef");
    TestEqual(TEXT("link"), DominoShare::TableLink(TEXT("https://example.workers.dev"), Room),
        TEXT("https://example.workers.dev/t/0123456789abcdef0123456789abcdef"));
    TestEqual(TEXT("trailing slash"), DominoShare::TableLink(TEXT("https://example.workers.dev/"), Room),
        TEXT("https://example.workers.dev/t/0123456789abcdef0123456789abcdef"));
    TestTrue(TEXT("http refused"), DominoShare::TableLink(TEXT("http://example.workers.dev"), Room).IsEmpty());
    TestTrue(TEXT("bad room refused"), DominoShare::TableLink(TEXT("https://example.workers.dev"), TEXT("abc")).IsEmpty());

    const FDominoPushDeepLink Link = FDominoPushDeepLink::Parse(TEXT("share"), TEXT("table:") + Room);
    TestTrue(TEXT("table link kind"), Link.Kind == EDominoPushTargetKind::Table);
    TestEqual(TEXT("table id"), Link.TargetId, Room);
    TestFalse(TEXT("short table refused"), FDominoPushDeepLink::Parse(TEXT("share"), TEXT("table:abc")).IsValid());
    TestFalse(TEXT("upper table refused"), FDominoPushDeepLink::Parse(TEXT("share"), TEXT("table:") + Room.ToUpper()).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFreeTeaReceipt,
    "Dominonline.Social.FreeTeaReceipt",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoFreeTeaReceipt::RunTest(const FString&)
{
    const FString Owner = TEXT("11111111-1111-4111-8111-111111111111"), Match = TEXT("22222222-2222-4222-8222-222222222222"),
        To = TEXT("33333333-3333-4333-8333-333333333333"), Request = TEXT("44444444-4444-4444-8444-444444444444"),
        Receipt = TEXT("55555555-5555-4555-8555-555555555555");
    auto Json = [&](const TCHAR* Item, int32 Cost)
    {
        return FString::Printf(TEXT("{\"id\":\"%s\",\"match_id\":\"%s\",\"from_user\":\"%s\",\"to_user\":\"%s\",\"item_key\":\"%s\",\"coin_cost\":%d,\"coin_balance\":100,\"idempotency_key\":\"%s\",\"duplicate\":false}"),
            *Receipt, *Match, *Owner, *To, Item, Cost, *Request);
    };
    FString Id;
    const FDominonlineTableGiftIntent Tea {Owner, Match, To, TEXT("drink_classic_tea"), Request};
    const FDominonlineTableGiftIntent Coffee {Owner, Match, To, TEXT("drink_turkish_coffee"), Request};
    TestTrue(TEXT("free tea accepted"), DominonlineSocialProtocol::ParseGiftReceipt(Json(TEXT("drink_classic_tea"), 0), Tea, Id));
    TestTrue(TEXT("paid tea accepted"), DominonlineSocialProtocol::ParseGiftReceipt(Json(TEXT("drink_classic_tea"), 20), Tea, Id));
    TestFalse(TEXT("free coffee refused"), DominonlineSocialProtocol::ParseGiftReceipt(Json(TEXT("drink_turkish_coffee"), 0), Coffee, Id));
    TestFalse(TEXT("wrong tea price refused"), DominonlineSocialProtocol::ParseGiftReceipt(Json(TEXT("drink_classic_tea"), 30), Tea, Id));
    return true;
}
#endif
