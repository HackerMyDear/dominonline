#include "DominonlineSocialTypes.h"
#include "DominoText.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFriendNewspaperTest, "Dominonline.Social.FriendNewspaper",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoFriendNewspaperTest::RunTest(const FString&)
{
    const FString Me = TEXT("11111111-1111-4111-8111-111111111111");
    const FString Friend = TEXT("22222222-2222-4222-8222-222222222222");
    auto P = [](const FString& Id, const TCHAR* Name) { return FString::Printf(TEXT("{\"id\":\"%s\",\"name\":%s}"), *Id, Name); };
    const FString Json = FString(TEXT("{\"week_start\":\"2026-11-29\",\"items\":["))
        + TEXT("{\"kind\":\"master_of_week\",\"a\":") + P(Me, TEXT("\"Rəşad\"")) + TEXT(",\"b\":null,\"n\":4,\"m\":6},")
        + TEXT("{\"kind\":\"best_pair\",\"a\":") + P(Me, TEXT("\"Rəşad\"")) + TEXT(",\"b\":") + P(Friend, TEXT("\"Elçin\"")) + TEXT(",\"n\":3,\"m\":3},")
        + TEXT("{\"kind\":\"revenge\",\"a\":") + P(Me, TEXT("\"Rəşad\"")) + TEXT(",\"b\":") + P(Friend, TEXT("null")) + TEXT(",\"n\":4,\"m\":2},")
        + TEXT("{\"kind\":\"streak\",\"a\":") + P(Friend, TEXT("\"Elçin\"")) + TEXT(",\"b\":null,\"n\":4,\"m\":0},")
        + TEXT("{\"kind\":\"my_rivalry\",\"a\":") + P(Me, TEXT("\"Rəşad\"")) + TEXT(",\"b\":") + P(Friend, TEXT("\"Elçin\"")) + TEXT(",\"n\":2,\"m\":2},")
        + TEXT("{\"kind\":\"most_active\",\"a\":") + P(Me, TEXT("\"Rəşad\"")) + TEXT(",\"b\":null,\"n\":6,\"m\":0}]}");
    TArray<FDominonlineNewsItem> Items;
    TestTrue(TEXT("six-item paper parses"), DominonlineSocialProtocol::ParseFriendNewspaper(Json, Items));
    TestEqual(TEXT("all items kept in order"), Items.Num(), 6);
    if (Items.Num() != 6) return false;
    TestEqual(TEXT("null name falls back"), Items[2].BName, FString(TEXT("?")));
    TestEqual(TEXT("pair partner parsed"), Items[1].BName, FString(TEXT("Elçin")));

    FString Body;
    TestEqual(TEXT("reader is the master"), DominoFriendNewspaperHeadline(Items[0], Me, true, Body), FString(TEXT("Həftənin ustası sənsən!")));
    TestTrue(TEXT("master body has games then wins"), Body.Contains(TEXT("6 oyunda 4 qələbə")));
    TestEqual(TEXT("friend sees the master by name"), DominoFriendNewspaperHeadline(Items[0], Friend, true, Body), FString(TEXT("Həftənin ustası: Rəşad")));
    TestEqual(TEXT("pair from the partner view"), DominoFriendNewspaperHeadline(Items[1], Friend, true, Body), FString(TEXT("Sən və Rəşad: qızıl cütlük")));
    TestTrue(TEXT("revenge headline"), DominoFriendNewspaperHeadline(Items[2], Me, true, Body).StartsWith(TEXT("Revanş alındı")));
    TestTrue(TEXT("tie rivalry"), DominoFriendNewspaperHeadline(Items[4], Me, true, Body).Contains(TEXT("bərabərlik")));
    TestTrue(TEXT("english copy"), DominoFriendNewspaperHeadline(Items[3], Me, false, Body).Contains(TEXT("Elçin is on fire")));
    for (const auto& Item : Items)
        TestFalse(TEXT("every kind has a headline and body"), DominoFriendNewspaperHeadline(Item, Me, true, Body).IsEmpty() || Body.IsEmpty());

    TArray<FDominonlineNewsItem> Kept = Items;
    TestTrue(TEXT("empty week parses"), DominonlineSocialProtocol::ParseFriendNewspaper(TEXT("{\"week_start\":\"2026-11-29\",\"items\":[]}"), Kept) && Kept.IsEmpty());
    Kept = Items;
    for (const FString& Bad : {
        FString(TEXT("{\"error\":\"unauthenticated\"}")),
        FString(TEXT("[]")),
        Json.Replace(TEXT("\"streak\""), TEXT("\"unknown\"")),
        Json.Replace(TEXT("\"n\":4,\"m\":0"), TEXT("\"n\":-1,\"m\":0")),
        Json.Replace(TEXT("\"n\":6,\"m\":0"), TEXT("\"n\":1.5,\"m\":0")),
        Json.Replace(*Friend, TEXT("bad")),
        Json.Replace(TEXT("\"most_active\",\"a\":"), TEXT("\"best_pair\",\"a\":")) })
        TestFalse(TEXT("bad paper rejected"), DominonlineSocialProtocol::ParseFriendNewspaper(Bad, Kept));
    TestEqual(TEXT("failure keeps prior paper"), Kept.Num(), 6);
    for (const TCHAR* Key : {TEXT("Newspaper"), TEXT("Loading the newspaper..."), TEXT("A quiet week. Play with friends and make the news!")})
        TestTrue(TEXT("newspaper UI text translated"), DominoText::HasTranslation(Key));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFriendTablesProtocolTest, "Dominonline.Social.FriendTables",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoFriendTablesProtocolTest::RunTest(const FString&)
{
    const FString Json = TEXT(R"({"tables":[{"id":"AAAAAAAA-1111-4111-8111-111111111111","name":"Küncdəki stol","created_at":1796000000000,
        "my_role":"owner","matches":4,"last_played":1796400000000,"members":[
        {"user_id":"11111111-1111-4111-8111-111111111111","name":"Rəşad","role":"owner","me":true,"games":4,"wins":2},
        {"user_id":"22222222-2222-4222-8222-222222222222","name":null,"role":"member","me":false,"games":3,"wins":2}]}]})");
    TArray<FDominonlineFriendTable> Tables;
    TestTrue(TEXT("tables parse"), DominonlineSocialProtocol::ParseFriendTables(Json, Tables));
    if (!TestEqual(TEXT("one table"), Tables.Num(), 1)) return false;
    const auto& T = Tables[0];
    TestTrue(TEXT("table fields"), T.Id == TEXT("aaaaaaaa-1111-4111-8111-111111111111") && T.Name == TEXT("Küncdəki stol") && T.bOwner && T.Matches == 4 && T.LastPlayedMs == 1796400000000);
    TestTrue(TEXT("members"), T.Members.Num() == 2 && T.Members[0].bMe && T.Members[0].bOwner && T.Members[1].Name == TEXT("?") && T.Members[1].Wins == 2);
    TestTrue(TEXT("empty list"), DominonlineSocialProtocol::ParseFriendTables(TEXT(R"({"tables":[]})"), Tables) && Tables.IsEmpty());
    TArray<FDominonlineFriendTable> Kept; DominonlineSocialProtocol::ParseFriendTables(Json, Kept);
    for (const FString& Bad : {
        FString(TEXT(R"({"error":"table_auth_required"})")),
        Json.Replace(TEXT("\"wins\":2}]"), TEXT("\"wins\":5}]")),
        Json.Replace(TEXT("\"matches\":4"), TEXT("\"matches\":1")),
        Json.Replace(TEXT("Küncdəki stol"), TEXT("<b>x</b>")),
        Json.Replace(TEXT("AAAAAAAA-1111-4111-8111-111111111111"), TEXT("bad")) })
        TestFalse(TEXT("bad table list rejected"), DominonlineSocialProtocol::ParseFriendTables(Bad, Kept));
    TestEqual(TEXT("failure keeps prior tables"), Kept.Num(), 1);
    TestEqual(TEXT("name cleaned"), DominonlineSocialProtocol::CleanTableName(TEXT("  Bizim   stol ")), FString(TEXT("Bizim stol")));
    for (const TCHAR* Bad : {TEXT("ab"), TEXT("123"), TEXT("Admin masası"), TEXT("Çox uzun ad bu stola yaraşmır")})
        TestTrue(TEXT("bad name refused"), DominonlineSocialProtocol::CleanTableName(Bad).IsEmpty());
    TestEqual(TEXT("Azerbaijani letters allowed"), DominonlineSocialProtocol::CleanTableName(TEXT("Şəki Çayçıları")), FString(TEXT("Şəki Çayçıları")));
    for (const TCHAR* Key : {TEXT("Tables"), TEXT("Call to the table"), TEXT("Open a table"), TEXT("Seat %s"), TEXT("%d games together"),
        TEXT("%d friends called to the table."), TEXT("The table is full: four seats.")})
        TestTrue(TEXT("tables text translated"), DominoText::HasTranslation(Key));
    return true;
}
#endif
