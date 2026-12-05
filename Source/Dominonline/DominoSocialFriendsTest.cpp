#if WITH_DEV_AUTOMATION_TESTS
#include "DominonlineSocialTypes.h"
#include "DominonlineSocialSubsystem.h"
#include "DominoText.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "Engine/GameInstance.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoBringFriendProtocolTest, "Dominonline.Social.BringFriendProtocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoBringFriendProtocolTest::RunTest(const FString&)
{
    const FString Row = TEXT("{\"friend_id\":\"22222222-2222-4222-8222-222222222222\",\"shared_matches\":3,\"needed\":3,\"claimable\":true,\"claimed\":false}");
    TMap<FString, FDominonlineBringFriendReward> Rows;
    TestTrue(TEXT("claimable reward parsed"), DominonlineSocialProtocol::ParseBringFriendRewards(TEXT("[") + Row + TEXT("]"), Rows));
    TestTrue(TEXT("counts and flags retained"), Rows.Num() == 1 && Rows.CreateConstIterator().Value().SharedMatches == 3 && Rows.CreateConstIterator().Value().bClaimable);
    for (const TCHAR* Bad : {TEXT("-1"), TEXT("1.5"), TEXT("\"3\""), TEXT("null"), TEXT("2147483648")})
        TestFalse(TEXT("invalid progress rejected"), DominonlineSocialProtocol::ParseBringFriendRewards(TEXT("[") + Row.Replace(TEXT("\"shared_matches\":3"), *(FString(TEXT("\"shared_matches\":")) + Bad)) + TEXT("]"), Rows));
    TestFalse(TEXT("duplicate friend rejected"), DominonlineSocialProtocol::ParseBringFriendRewards(TEXT("[") + Row + TEXT(",") + Row + TEXT("]"), Rows));
    TestFalse(TEXT("premature claim rejected"), DominonlineSocialProtocol::ParseBringFriendRewards(TEXT("[") + Row.Replace(TEXT("\"shared_matches\":3"), TEXT("\"shared_matches\":2")) + TEXT("]"), Rows));
    TestFalse(TEXT("claimed cannot be claimable"), DominonlineSocialProtocol::ParseBringFriendRewards(TEXT("[") + Row.Replace(TEXT("\"claimed\":false"), TEXT("\"claimed\":true")) + TEXT("]"), Rows));
    TestFalse(TEXT("bad friend identity rejected"), DominonlineSocialProtocol::ParseBringFriendRewards(TEXT("[") + Row.Replace(TEXT("22222222-2222-4222-8222-222222222222"), TEXT("bad")) + TEXT("]"), Rows));
    TestFalse(TEXT("wrong target rejected"), DominonlineSocialProtocol::ParseBringFriendRewards(TEXT("[") + Row.Replace(TEXT("\"needed\":3"), TEXT("\"needed\":2")) + TEXT("]"), Rows));
    TestFalse(TEXT("missing flag rejected"), DominonlineSocialProtocol::ParseBringFriendRewards(TEXT("[") + Row.Replace(TEXT(",\"claimed\":false"), TEXT("")) + TEXT("]"), Rows));
    TestFalse(TEXT("error is not a snapshot"), DominonlineSocialProtocol::ParseBringFriendRewards(TEXT("{\"error\":\"unauthenticated\"}"), Rows));
    TestTrue(TEXT("failure preserves prior snapshot"), Rows.Num() == 1);
    TestTrue(TEXT("empty snapshot clears rewards"), DominonlineSocialProtocol::ParseBringFriendRewards(TEXT("[]"), Rows) && Rows.IsEmpty());
    bool bAlready = true;
    TestTrue(TEXT("successful claim parses"), DominonlineSocialProtocol::ParseBringFriendClaim(TEXT("{\"claimed\":true,\"coins\":100,\"coin_balance\":120}"), bAlready) && !bAlready);
    TestTrue(TEXT("idempotent claim parses"), DominonlineSocialProtocol::ParseBringFriendClaim(TEXT("{\"already_claimed\":true}"), bAlready) && bAlready);
    for (const TCHAR* Bad : {TEXT("{}"), TEXT("{\"error\":\"bring_friend_limit\"}"), TEXT("{\"already_claimed\":false}"),
        TEXT("{\"claimed\":true,\"coins\":99,\"coin_balance\":120}"), TEXT("{\"claimed\":true,\"coins\":100,\"coin_balance\":-1}"),
        TEXT("{\"claimed\":true,\"coins\":100}"), TEXT("{\"claimed\":\"true\",\"coins\":100,\"coin_balance\":120}"),
        TEXT("{\"claimed\":1,\"coins\":100,\"coin_balance\":120}"), TEXT("{\"already_claimed\":\"true\"}"),
        TEXT("{\"already_claimed\":1}"), TEXT("{\"already_claimed\":null}"),
        TEXT("{\"already_claimed\":true,\"claimed\":true,\"coins\":100,\"coin_balance\":120}"),
        TEXT("{\"claimed\":true,\"coins\":\"100\",\"coin_balance\":120}"),
        TEXT("{\"claimed\":true,\"coins\":100,\"coin_balance\":\"120\"}"),
        TEXT("{\"claimed\":true,\"coins\":100,\"coin_balance\":120.5}")})
    {
        bAlready = true;
        TestFalse(*FString::Printf(TEXT("invalid claim receipt rejected: %s"), Bad), DominonlineSocialProtocol::ParseBringFriendClaim(Bad, bAlready));
        TestTrue(TEXT("invalid receipt preserves output"), bAlready);
    }
    for (const TCHAR* Key : {TEXT("Bring a new friend: after 3 games you both get 100 coins."), TEXT("Claim gift (100)"),
        TEXT("Together %d/3 games — for a gift"), TEXT("Bring-a-friend reward limit reached."),
        TEXT("This friend reward is not available yet."), TEXT("Friend reward already claimed."), TEXT("Friend reward claimed: 100 coins.")})
        TestTrue(TEXT("bring-friend text has Azerbaijani translation"), DominoText::HasTranslation(Key));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFriendRivalryProtocolTest, "Dominonline.Social.FriendRivalryProtocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoFriendRivalryProtocolTest::RunTest(const FString&)
{
    const FString Row = TEXT("{\"friend_id\":\"22222222-2222-4222-8222-222222222222\",\"my_wins\":5,\"their_wins\":3,\"together_games\":6,\"together_wins\":4}");
    TMap<FString, FDominonlineFriendRivalry> Rows;
    TestTrue(TEXT("RPC array parses opponent and partner totals"), DominonlineSocialProtocol::ParseFriendRivalries(TEXT("[") + Row + TEXT("]"), Rows));
    const auto* R = Rows.Find(TEXT("22222222-2222-4222-8222-222222222222"));
    TestTrue(TEXT("counts retain their meaning"), R && R->MyWins == 5 && R->TheirWins == 3 && R->TogetherGames == 6 && R->TogetherWins == 4);
    for (const TCHAR* Field : {TEXT("my_wins"), TEXT("their_wins"), TEXT("together_games"), TEXT("together_wins")})
    {
        const FString Key = FString(TEXT("\"")) + Field + TEXT("\":");
        TestFalse(TEXT("missing count rejected"), DominonlineSocialProtocol::ParseFriendRivalries(TEXT("[") + Row.Replace(*Key, TEXT("\"unknown\":")) + TEXT("]"), Rows));
    }
    for (const TCHAR* Bad : {TEXT("-1"), TEXT("1.5"), TEXT("\"5\""), TEXT("null"), TEXT("2147483648")})
        TestFalse(TEXT("invalid count rejected"), DominonlineSocialProtocol::ParseFriendRivalries(TEXT("[") + Row.Replace(TEXT("\"my_wins\":5"), *(FString(TEXT("\"my_wins\":")) + Bad)) + TEXT("]"), Rows));
    TestFalse(TEXT("partner wins cannot exceed games"), DominonlineSocialProtocol::ParseFriendRivalries(TEXT("[") + Row.Replace(TEXT("\"together_wins\":4"), TEXT("\"together_wins\":7")) + TEXT("]"), Rows));
    TestFalse(TEXT("bad identity rejected"), DominonlineSocialProtocol::ParseFriendRivalries(TEXT("[") + Row.Replace(TEXT("22222222-2222-4222-8222-222222222222"), TEXT("bad")) + TEXT("]"), Rows));
    TestFalse(TEXT("duplicate friend rejected atomically"), DominonlineSocialProtocol::ParseFriendRivalries(TEXT("[") + Row + TEXT(",") + Row + TEXT("]"), Rows));
    TestTrue(TEXT("failure leaves prior snapshot intact"), Rows.Num() == 1 && Rows.FindChecked(TEXT("22222222-2222-4222-8222-222222222222")).MyWins == 5);
    TestFalse(TEXT("error object rejected"), DominonlineSocialProtocol::ParseFriendRivalries(TEXT("{\"error\":\"unauthenticated\"}"), Rows));
    TestFalse(TEXT("non-object array row rejected"), DominonlineSocialProtocol::ParseFriendRivalries(TEXT("[null]"), Rows));
    TestTrue(TEXT("empty array clears snapshot"), DominonlineSocialProtocol::ParseFriendRivalries(TEXT("[]"), Rows) && Rows.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialFriendsTest, "Dominonline.Social.FriendProtocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialFriendsTest::RunTest(const FString&)
{
    const FString Row = TEXT("{\"id\":\"11111111-1111-4111-8111-111111111111\",\"friend_id\":\"22222222-2222-4222-8222-222222222222\",\"display_name\":\"Əli\",\"level\":4,\"online\":true,\"status\":\"pending\",\"direction\":\"incoming\"}");
    TArray<FDominonlineSocialFriend> Friends;
    TestTrue(TEXT("incoming request identity and direction"), DominonlineSocialProtocol::ParseFriends(TEXT("{\"friends\":[") + Row + TEXT("]}"), Friends) && Friends.Num() == 1 && Friends[0].Direction == TEXT("incoming") && Friends[0].Level == 4 && Friends[0].bOnline);
    TestFalse(TEXT("duplicate identity rejected atomically"), DominonlineSocialProtocol::ParseFriends(TEXT("{\"friends\":[") + Row + TEXT(",") + Row + TEXT("]}"), Friends));
    TestFalse(TEXT("null row rejected"), DominonlineSocialProtocol::ParseFriends(TEXT("{\"friends\":[null]}"), Friends));
    TestFalse(TEXT("wrong direction cannot be actionable"), DominonlineSocialProtocol::ParseFriends((TEXT("{\"friends\":[") + Row + TEXT("]}")).Replace(TEXT("incoming"), TEXT("admin")), Friends));
    TestFalse(TEXT("string level rejected"), DominonlineSocialProtocol::ParseFriends((TEXT("{\"friends\":[") + Row + TEXT("]}")).Replace(TEXT("\"level\":4"), TEXT("\"level\":\"4\"")), Friends));
    TestTrue(TEXT("empty friend list valid"), DominonlineSocialProtocol::ParseFriends(TEXT("{\"friends\":[]}"), Friends) && Friends.IsEmpty());
    TestTrue(TEXT("friend row carries the 8-digit player ID"), DominonlineSocialProtocol::ParseFriends(
        (TEXT("{\"friends\":[") + Row + TEXT("]}")).Replace(TEXT("\"level\":4"), TEXT("\"player_number\":48213907,\"level\":4")), Friends)
        && Friends.Num() == 1 && Friends[0].PlayerNumber == 48213907);
    TestTrue(TEXT("rows without a player ID still parse (older server)"), DominonlineSocialProtocol::ParseFriends(TEXT("{\"friends\":[") + Row + TEXT("]}"), Friends)
        && Friends.Num() == 1 && Friends[0].PlayerNumber == 0);
    TestTrue(TEXT("out-of-range player ID is ignored, not trusted"), DominonlineSocialProtocol::ParseFriends(
        (TEXT("{\"friends\":[") + Row + TEXT("]}")).Replace(TEXT("\"level\":4"), TEXT("\"player_number\":123,\"level\":4")), Friends)
        && Friends.Num() == 1 && Friends[0].PlayerNumber == 0);
    TArray<FDominonlineSocialInvite> Invites;
    TestTrue(TEXT("empty invite list valid"), DominonlineSocialProtocol::ParseInvites(TEXT("{\"invites\":[]}"), Invites));
    TestFalse(TEXT("malformed invite rejected"), DominonlineSocialProtocol::ParseInvites(TEXT("{\"invites\":[{}]}"), Invites));
    {
        const FString Expires = (FDateTime::UtcNow() + FTimespan::FromMinutes(5)).ToIso8601();
        const FString Base = TEXT("{\"id\":\"11111111-1111-1111-1111-111111111111\",\"from_user\":\"22222222-2222-2222-2222-222222222222\",\"from_display_name\":\"Dost\",\"expires_at\":\"") + Expires + TEXT("\",");
        const FString Fvb = Base + TEXT("\"kind\":\"friends_vs_bots\",\"match_id\":\"0123456789abcdef0123456789abcdef\"}");
        TestTrue(TEXT("code-free friends-vs-bots invite parses"), DominonlineSocialProtocol::ParseInvites(TEXT("{\"invites\":[") + Fvb + TEXT("]}"), Invites)
            && Invites.Num() == 1 && Invites[0].bFriendsVsBots && Invites[0].MatchId == TEXT("0123456789abcdef0123456789abcdef") && Invites[0].RoomCode.IsEmpty());
        TestFalse(TEXT("friends-vs-bots invite needs a valid match id"), DominonlineSocialProtocol::ParseInvites(
            TEXT("{\"invites\":[") + Base + TEXT("\"kind\":\"friends_vs_bots\",\"match_id\":\"ABC\"}]}"), Invites));
        TestTrue(TEXT("room invite with kind still parses"), DominonlineSocialProtocol::ParseInvites(
            TEXT("{\"invites\":[") + Base + TEXT("\"kind\":\"room\",\"room_code\":\"ABCDEF\"}]}"), Invites) && Invites.Num() == 1 && !Invites[0].bFriendsVsBots);
        TestTrue(TEXT("legacy room invite without kind still parses"), DominonlineSocialProtocol::ParseInvites(
            TEXT("{\"invites\":[") + Base + TEXT("\"room_code\":\"ABCDEF\"}]}"), Invites) && Invites.Num() == 1);
        TestTrue(TEXT("unknown invite kind is skipped, not fatal"), DominonlineSocialProtocol::ParseInvites(
            TEXT("{\"invites\":[") + Base + TEXT("\"kind\":\"other\",\"room_code\":\"ABCDEF\"}]}"), Invites) && Invites.IsEmpty());
        TestTrue(TEXT("listed friends-vs-bots invite needs no match id"), DominonlineSocialProtocol::ParseInvites(
            TEXT("{\"invites\":[") + Base + TEXT("\"kind\":\"friends_vs_bots\"}]}"), Invites) && Invites.Num() == 1 && Invites[0].bFriendsVsBots);
    }
    TestTrue(TEXT("existing account display names support 64 characters"), DominonlineSocialProtocol::ValidName(FString::ChrN(64, TEXT('A'))));
    TestFalse(TEXT("names above the account contract rejected"), DominonlineSocialProtocol::ValidName(FString::ChrN(65, TEXT('A'))));
    // Game-instance subsystems must be outered to a game instance.
    TStrongObjectPtr<UGameInstance> GameInstance(NewObject<UGameInstance>());
    TStrongObjectPtr<UDominonlineSocialSubsystem> Social(NewObject<UDominonlineSocialSubsystem>(GameInstance.Get()));
    TestFalse(TEXT("uninitialized/guest cannot send account social actions"), Social->IsAvailable());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSocialSafetyProtocolTest, "Dominonline.Social.SafetyAndClockSkew",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSocialSafetyProtocolTest::RunTest(const FString&)
{
    const FString BlockedRow = TEXT("{\"user_id\":\"22222222-2222-4222-8222-222222222222\",\"display_name\":\"Əli\",\"player_number\":48213907}");
    TArray<FDominonlineBlockedPlayer> Blocked;
    TestTrue(TEXT("empty blocked list valid"), DominonlineSocialProtocol::ParseBlocked(TEXT("{\"blocked\":[]}"), Blocked) && Blocked.IsEmpty());
    TestTrue(TEXT("blocked player parses with player_number"),
        DominonlineSocialProtocol::ParseBlocked(TEXT("{\"blocked\":[") + BlockedRow + TEXT("]}"), Blocked)
        && Blocked.Num() == 1 && Blocked[0].UserId == TEXT("22222222-2222-4222-8222-222222222222")
        && Blocked[0].DisplayName == TEXT("Əli") && Blocked[0].PlayerNumber == 48213907);
    TestFalse(TEXT("duplicate blocked user rejected atomically"),
        DominonlineSocialProtocol::ParseBlocked(TEXT("{\"blocked\":[") + BlockedRow + TEXT(",") + BlockedRow + TEXT("]}"), Blocked));
    TestFalse(TEXT("error payload rejected for blocked list"),
        DominonlineSocialProtocol::ParseBlocked(TEXT("{\"error\":\"social_auth_required\",\"blocked\":[]}"), Blocked));
    TestFalse(TEXT("invalid blocked uuid rejected"),
        DominonlineSocialProtocol::ParseBlocked(TEXT("{\"blocked\":[{\"user_id\":\"bad\",\"display_name\":\"A\"}]}"), Blocked));
    TestTrue(TEXT("out-of-range blocked player_number is ignored"),
        DominonlineSocialProtocol::ParseBlocked(TEXT("{\"blocked\":[{\"user_id\":\"22222222-2222-4222-8222-222222222222\",\"display_name\":\"A\",\"player_number\":42}]}"), Blocked)
        && Blocked.Num() == 1 && Blocked[0].PlayerNumber == 0);

    for (const TCHAR* Reason : {TEXT("abuse"), TEXT("cheating"), TEXT("name"), TEXT("spam"), TEXT("other")})
        TestTrue(*FString::Printf(TEXT("valid report reason accepted: %s"), Reason), DominonlineSocialProtocol::ValidReportReason(Reason));
    TestFalse(TEXT("unknown report reason rejected"), DominonlineSocialProtocol::ValidReportReason(TEXT("rude")));
    TestFalse(TEXT("empty report reason rejected"), DominonlineSocialProtocol::ValidReportReason(FString()));

    // I6 clock skew: simulate a phone clock 1 hour FAST (server timestamps appear 1 hour in the past).
    const FDateTime ServerNow = FDateTime::UtcNow() - FTimespan::FromHours(1);
    const FDateTime ServerExpires = ServerNow + FTimespan::FromSeconds(300);
    const FString Base = TEXT("{\"id\":\"11111111-1111-4111-8111-111111111111\",\"from_user\":\"22222222-2222-4222-8222-222222222222\",\"from_display_name\":\"Dost\",\"kind\":\"friends_vs_bots\",\"expires_at\":\"") + ServerExpires.ToIso8601() + TEXT("\"");
    TArray<FDominonlineSocialInvite> Invites;

    // 1. expires_in_seconds overrides wall clock skew.
    TestTrue(TEXT("invite with expires_in_seconds survives a 1-hour-fast phone clock"),
        DominonlineSocialProtocol::ParseInvites(TEXT("{\"invites\":[") + Base + TEXT(",\"expires_in_seconds\":300}]}"), Invites, 1000.0)
        && Invites.Num() == 1 && !Invites[0].IsExpired(1299.0) && Invites[0].IsExpired(1300.0));

    // 2. server_now in root JSON overrides wall clock skew.
    TestTrue(TEXT("invite with server_now survives a 1-hour-fast phone clock"),
        DominonlineSocialProtocol::ParseInvites(TEXT("{\"server_now\":\"") + ServerNow.ToIso8601() + TEXT("\",\"invites\":[") + Base + TEXT("}]}"), Invites, 2000.0)
        && Invites.Num() == 1 && !Invites[0].IsExpired(2299.0) && Invites[0].IsExpired(2301.0));

    // 3. Explicit ReferenceUtc (e.g. HTTP Date header) overrides wall clock skew.
    TestTrue(TEXT("invite with ReferenceUtc survives a 1-hour-fast phone clock"),
        DominonlineSocialProtocol::ParseInvites(TEXT("{\"invites\":[") + Base + TEXT("}]}"), Invites, 3000.0, &ServerNow)
        && Invites.Num() == 1 && !Invites[0].IsExpired(3299.0) && Invites[0].IsExpired(3301.0));

    // 4. Zero remaining seconds is dropped; malformed server_now fails closed.
    TestTrue(TEXT("expired expires_in_seconds is dropped"),
        DominonlineSocialProtocol::ParseInvites(TEXT("{\"invites\":[") + Base + TEXT(",\"expires_in_seconds\":0}]}"), Invites, 1000.0)
        && Invites.IsEmpty());
    TestFalse(TEXT("malformed server_now rejected"),
        DominonlineSocialProtocol::ParseInvites(TEXT("{\"server_now\":\"not-a-date\",\"invites\":[]}"), Invites, 1000.0));

    // Catalog coverage for safety and social strings.
    for (const TCHAR* Key : {TEXT("Blocked"), TEXT("Block"), TEXT("Unblock"), TEXT("Report"),
        TEXT("This player is blocked."), TEXT("%s invites you to play vs bots"), TEXT("Open a room first to invite")})
        TestTrue(*FString::Printf(TEXT("catalog has translation for %s"), Key), DominoText::HasTranslation(Key));

    return true;
}
#endif
