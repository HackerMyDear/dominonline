// The same boundary tests run in Unreal and in a small standalone MSVC harness.
#include "DominoQuickReactionRules.h"
#if defined(DOMINO_SOCIAL_STANDALONE)
#include <cassert>
#include <iostream>
#define SOCIAL_CHECK(Condition) assert(Condition)
int main()
#else
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoTransportProtocol.h"
#include "Dom/JsonObject.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialReactionRulesTest, "Dominonline.Social.ReactionRules",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
#define SOCIAL_CHECK(Condition) TestTrue(TEXT(#Condition), bool(Condition))
bool FDominoSocialReactionRulesTest::RunTest(const FString&)
#endif
#endif
#if defined(DOMINO_SOCIAL_STANDALONE) || WITH_DEV_AUTOMATION_TESTS
{
    using namespace DominoQuickReaction;
    SOCIAL_CHECK(IsValidId(0) && IsValidId(7) && !IsValidId(8) && !IsValidId(-1));
    RateLimiter Limit;
    SOCIAL_CHECK(!Limit.TryAccept(-1, 0) && !Limit.TryAccept(4, 0));
    SOCIAL_CHECK(Limit.TryAccept(0, 0));
    SOCIAL_CHECK(!Limit.TryAccept(0, 1.999));
    SOCIAL_CHECK(Limit.TryAccept(0, 2));
    SOCIAL_CHECK(Limit.TryAccept(0, 4));
    SOCIAL_CHECK(Limit.TryAccept(0, 6));
    SOCIAL_CHECK(Limit.TryAccept(0, 8));
    SOCIAL_CHECK(!Limit.TryAccept(0, 10) && !Limit.TryAccept(0, 29.999));
    SOCIAL_CHECK(Limit.TryAccept(0, 30));
    SOCIAL_CHECK(Limit.TryAccept(1, 0));
    SOCIAL_CHECK(!Limit.TryAccept(1, -1));
    SOCIAL_CHECK(!Limit.TryAccept(1, std::numeric_limits<double>::infinity()));
    BotObservation Bot;
    SOCIAL_CHECK(!Bot.Observe(1, 0, 0, -1, false, false));
    SOCIAL_CHECK(Bot.Observe(1, 1, 0, -1, false, true));
    SOCIAL_CHECK(!Bot.Observe(1, 2, 0, -1, false, true));
    SOCIAL_CHECK(Bot.Observe(2, 3, 0, -1, false, true));
#if defined(DOMINO_SOCIAL_STANDALONE)
    std::cout << "Social rate/id/bot boundaries PASS\n";
    return 0;
#else
    return true;
#endif
}
#endif

#if !defined(DOMINO_SOCIAL_STANDALONE) && WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialProtocolTest, "Dominonline.Social.Protocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialProtocolTest::RunTest(const FString&)
{
    const FString Match = TEXT("11111111111111111111111111111111");
    for (uint8 Id = 0; Id < 8; ++Id)
    {
        FString Out = DominoTransportProtocol::BuildSocialReactionMessage(Id);
        TestTrue(TEXT("outbound contains fixed numeric id"), Out.Contains(FString::Printf(TEXT("\"reactionId\":%d"), Id)));
        const FString Incoming = FString::Printf(TEXT("{\"v\":1,\"type\":\"social\",\"matchId\":\"%s\",\"seat\":2,\"social\":{\"type\":\"reaction\",\"reactionId\":%d}}"), *Match, Id);
        TSharedPtr<FJsonObject> Parsed; FString Type, Error;
        TestTrue(TEXT("social frame parsed independently of gameplay version"), DominoTransportProtocol::ValidateInboundMessage(Incoming, Match, Parsed, Type, Error));
        TestEqual(TEXT("type"), Type, FString(TEXT("social")));
        TestFalse(TEXT("no revision"), Parsed && Parsed->HasField(TEXT("stateVersion")));
    }
    for (const TCHAR* Payload : {TEXT("8"), TEXT("-1"), TEXT("0.5"), TEXT("\"0\""), TEXT("null")})
    {
        const FString Bad = FString::Printf(TEXT("{\"v\":1,\"type\":\"social\",\"matchId\":\"%s\",\"seat\":2,\"social\":{\"type\":\"reaction\",\"reactionId\":%s}}"), *Match, Payload);
        TSharedPtr<FJsonObject> Parsed; FString Type, Error;
        TestFalse(TEXT("malformed reaction rejected"), DominoTransportProtocol::ValidateInboundMessage(Bad, Match, Parsed, Type, Error));
    }
    TestTrue(TEXT("invalid outbound id rejected"), DominoTransportProtocol::BuildSocialReactionMessage(8).IsEmpty());
    return true;
}
#endif
