#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoFairPlay.h"
#include "DominoText.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	TSharedPtr<FJsonObject> ParseObject(const FString& Json)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		FJsonSerializer::Deserialize(Reader, Object);
		return Object;
	}
	const FString Match = TEXT("0123456789abcdef0123456789abcdef");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFairPlayPresenceTest, "Dominonline.FairPlay.Presence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoFairPlayPresenceTest::RunTest(const FString&)
{
	TArray<FDominoSeatPresence> Seats;
	FString Error;
	const FString Valid = FString::Printf(TEXT(R"({"v":1,"type":"seat_presence","matchId":"%s","seats":[)"
		R"({"seat":0,"away":false,"awaySeconds":0,"notResponding":false},)"
		R"({"seat":1,"away":true,"awaySeconds":42,"notResponding":false},)"
		R"({"seat":2,"away":false,"awaySeconds":0,"notResponding":true}]})"), *Match);
	TestTrue(TEXT("A server presence frame validates"), DominoFairPlay::ValidatePresenceMessage(ParseObject(Valid), Match, Seats, Error));
	TestEqual(TEXT("Three human seats"), Seats.Num(), 3);
	TestTrue(TEXT("Seat 1 is away"), Seats[1].bAway && Seats[1].AwaySeconds == 42);
	TestTrue(TEXT("Seat 2 is not responding"), Seats[2].bNotResponding);

	TestFalse(TEXT("Another match is rejected"), DominoFairPlay::ValidatePresenceMessage(ParseObject(Valid), TEXT("ffffffffffffffffffffffffffffffff"), Seats, Error));
	TestFalse(TEXT("Extra keys are rejected"), DominoFairPlay::ValidatePresenceMessage(ParseObject(Valid.Replace(TEXT("\"v\":1,"), TEXT("\"v\":1,\"x\":1,"))), Match, Seats, Error));
	TestFalse(TEXT("A duplicated seat is rejected"), DominoFairPlay::ValidatePresenceMessage(ParseObject(Valid.Replace(TEXT("\"seat\":2"), TEXT("\"seat\":1"))), Match, Seats, Error));
	TestFalse(TEXT("A seat out of range is rejected"), DominoFairPlay::ValidatePresenceMessage(ParseObject(Valid.Replace(TEXT("\"seat\":2"), TEXT("\"seat\":4"))), Match, Seats, Error));
	TestFalse(TEXT("A string away flag is rejected"), DominoFairPlay::ValidatePresenceMessage(ParseObject(Valid.Replace(TEXT("\"away\":true"), TEXT("\"away\":\"yes\""))), Match, Seats, Error));
	TestEqual(TEXT("The error is stable"), Error, FString(TEXT("invalid_seat_presence")));
	TestEqual(TEXT("Header name"), FString(DominoFairPlay::HeaderName()), FString(TEXT("X-Domino-Fair-Play")));

	DominoFairPlay::ValidatePresenceMessage(ParseObject(Valid), Match, Seats, Error);
	TMap<int32, FString> Names{{0, TEXT("Aysel")}, {1, TEXT("Rauf")}, {2, TEXT("Nigar")}};
	const FString Line = DominoFairPlay::TableStatusText(Seats, Names);
	TestTrue(TEXT("The leaver is named"), Line.Contains(TEXT("Rauf")));
	TestTrue(TEXT("The idle player is named"), Line.Contains(TEXT("Nigar")));
	TestFalse(TEXT("Present players are not mentioned"), Line.Contains(TEXT("Aysel")));
	Seats[1].bAway = false; Seats[2].bNotResponding = false;
	TestTrue(TEXT("Nothing to say when everyone is back"), DominoFairPlay::TableStatusText(Seats, Names).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFairPlayBadgeTest, "Dominonline.FairPlay.Badges",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoFairPlayBadgeTest::RunTest(const FString&)
{
	TArray<FDominoFairPlayBadge> Badges;
	TestTrue(TEXT("Badges parse"), DominoFairPlay::ParseBadges(TEXT(R"([{"user_id":"a","tier":"good","clean_pct":96},)"
		R"({"user_id":"b","tier":"new","clean_pct":null},{"user_id":"c","tier":"low","clean_pct":40}])"), Badges));
	TestEqual(TEXT("Three badges"), Badges.Num(), 3);
	TestEqual(TEXT("Clean percent"), Badges[0].CleanPercent, 96);
	TestEqual(TEXT("Unknown percent for new players"), Badges[1].CleanPercent, -1);
	TestFalse(TEXT("Unknown tier is rejected"), DominoFairPlay::ParseBadges(TEXT(R"([{"user_id":"a","tier":"gold"}])"), Badges));
	TestFalse(TEXT("Percent above 100 is rejected"), DominoFairPlay::ParseBadges(TEXT(R"([{"user_id":"a","tier":"good","clean_pct":120}])"), Badges));
	TestFalse(TEXT("An error object is not a list"), DominoFairPlay::ParseBadges(TEXT(R"({"error":"x"})"), Badges));

	TestFalse(TEXT("Good tier has a badge"), DominoFairPlay::BadgeText(TEXT("good")).IsEmpty());
	TestFalse(TEXT("Low tier has a warning"), DominoFairPlay::BadgeText(TEXT("low")).IsEmpty());
	TestTrue(TEXT("Normal and new tiers show nothing"), DominoFairPlay::BadgeText(TEXT("normal")).IsEmpty() && DominoFairPlay::BadgeText(TEXT("new")).IsEmpty());
	FDominoFairPlayBadge Good; Good.Tier = TEXT("good"); Good.CleanPercent = 96;
	TestTrue(TEXT("Profile line shows the percent"), DominoFairPlay::ReliabilityLine(Good).Contains(TEXT("96")));
	TestFalse(TEXT("Withheld reasons are explained"), DominoFairPlay::WithheldRewardText(TEXT("win_trading")).IsEmpty());
	TestTrue(TEXT("Unknown reasons are silent"), DominoFairPlay::WithheldRewardText(TEXT("other")).IsEmpty());

	for (const TCHAR* Authored : {TEXT("%s left the table"), TEXT("%s is not responding"), TEXT("Player"),
		TEXT("The server plays their tiles; the game goes on and your result counts."), TEXT("Reliable player"),
		TEXT("Often leaves games"), TEXT("Not enough online games yet"), TEXT("Finishes %d%% of games"),
		TEXT("No reward: the server played most of your turns."), TEXT("No reward: you left the table before the end."),
		TEXT("No reward: these games look arranged. Play fair to earn again.")})
		TestTrue(FString::Printf(TEXT("Azerbaijani text exists: %s"), Authored), DominoText::HasTranslation(Authored));
	return true;
}
#endif
