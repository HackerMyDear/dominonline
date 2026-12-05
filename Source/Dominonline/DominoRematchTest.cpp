#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominoRematchSubsystem.h"
#include "DominoTransportProtocol.h"
#include "Dom/JsonObject.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoRematchProtocol,
    "Dominonline.Online.Rematch.Protocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoRematchProtocol::RunTest(const FString&)
{
    const FString Match = TEXT("11111111111111111111111111111111");
    const FString Room = TEXT("0123456789abcdef0123456789abcdef");

    const FString Frame = DominoTransportProtocol::BuildSocialRematchMessage(Room);
    TestEqual(TEXT("offer frame"), Frame,
        TEXT("{\"v\":1,\"type\":\"social\",\"social\":{\"type\":\"rematch_offer\",\"roomId\":\"0123456789abcdef0123456789abcdef\"}}"));
    TestTrue(TEXT("upper-case room refused"), DominoTransportProtocol::BuildSocialRematchMessage(Room.ToUpper()).IsEmpty());
    TestTrue(TEXT("short room refused"), DominoTransportProtocol::BuildSocialRematchMessage(TEXT("abc")).IsEmpty());

    auto Inbound = [&](const FString& Json, TSharedPtr<FJsonObject>& Out)
    {
        FString Type, Error;
        return DominoTransportProtocol::ValidateInboundMessage(Json, Match, Out, Type, Error) && Type == TEXT("social");
    };
    TSharedPtr<FJsonObject> Parsed;
    const FString Good = FString::Printf(TEXT("{\"v\":1,\"type\":\"social\",\"matchId\":\"%s\",\"seat\":2,\"social\":{\"type\":\"rematch_offer\",\"roomId\":\"%s\"}}"), *Match, *Room);
    TestTrue(TEXT("server offer accepted"), Inbound(Good, Parsed));
    FString OfferMatch, OfferRoom; int32 Seat = INDEX_NONE;
    TestTrue(TEXT("offer parsed"), UDominoRematchSubsystem::ParseOffer(Parsed, OfferMatch, Seat, OfferRoom));
    TestEqual(TEXT("offer seat"), Seat, 2);
    TestEqual(TEXT("offer room"), OfferRoom, Room);
    TestEqual(TEXT("offer match"), OfferMatch, Match);

    TSharedPtr<FJsonObject> Bad;
    TestFalse(TEXT("same room refused"), Inbound(Good.Replace(*Room, *Match), Bad));
    TestFalse(TEXT("extra field refused"), Inbound(Good.Replace(TEXT("\"roomId\""), TEXT("\"x\":1,\"roomId\"")), Bad));
    TestFalse(TEXT("other match refused"), Inbound(Good.Replace(*Match, TEXT("22222222222222222222222222222222")), Bad));

    TestFalse(TEXT("reaction is not an offer"), UDominoRematchSubsystem::ParseOffer(nullptr, OfferMatch, Seat, OfferRoom));
    FString Created;
    TestTrue(TEXT("created room parsed"), UDominoRematchSubsystem::ParseCreatedRoom(
        FString::Printf(TEXT("{\"v\":1,\"type\":\"created\",\"matchId\":\"%s\",\"stateVersion\":1}"), *Room), Created));
    TestEqual(TEXT("created id"), Created, Room);
    TestFalse(TEXT("broken create refused"), UDominoRematchSubsystem::ParseCreatedRoom(TEXT("{\"matchId\":\"nope\"}"), Created));
    return true;
}
#endif
