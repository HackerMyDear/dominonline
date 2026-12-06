#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominoVariantRules.h"
#include "DominoVariantWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoChaosRulesTest, "Dominonline.Variant.Chaos",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FDominoChaosRulesTest::RunTest(const FString&)
{
	TSet<EDominoChaosRule> Seen;
	for (int32 Seed = 1; Seed <= 40; ++Seed)
	{
		FDominoVariantRules Rules(EDominoVariant::Chaos, Seed);
		EDominoChaosRule Previous = EDominoChaosRule::None;
		for (int32 Hand = 0; Hand < 6 && Rules.GetMatchWinner() == INDEX_NONE; ++Hand)
		{
			if (Hand > 0)
			{
				// Finish the hand by letting the bot logic play both seats.
				for (int32 Guard = 0; Guard < 200 && !Rules.IsHandOver(); ++Guard)
				{
					const int32 Seat = Rules.GetTurn();
					Rules.DrawUntilPlayable(Seat);
					if (const auto Move = Rules.ChooseMove(Seat)) Rules.Play(Seat, Move->HandIndex, Move->Side);
					else Rules.Pass(Seat);
				}
				if (!TestTrue(TEXT("hand finishes"), Rules.IsHandOver())) return false;
				if (Rules.GetMatchWinner() != INDEX_NONE) break;
			}
			if (Hand == 0 || Rules.IsHandOver()) TestTrue(TEXT("next hand starts"), Rules.StartNextHand());
			const EDominoChaosRule Rule = Rules.GetChaosRule();
			Seen.Add(Rule);
			TestTrue(TEXT("a surprise rule is chosen"), Rule != EDominoChaosRule::None && Rule != EDominoChaosRule::Count);
			TestTrue(TEXT("never the same rule twice in a row"), Rule != Previous);
			TestTrue(TEXT("every rule has a label"), FCString::Strlen(GetDominoChaosRuleText(Rule)) > 0);
			const int32 HandSize = Rule == EDominoChaosRule::ShortHand ? 5 : 7;
			const int32 Dealt = Rules.GetHand(0).Num() + Rules.GetHand(1).Num();
			TestEqual(TEXT("hand size follows the rule"), Dealt, HandSize * 2);
			TestEqual(TEXT("closed market hides the stock"), Rules.GetMarketCount(),
				Rule == EDominoChaosRule::ClosedMarket ? 0 : 28 - HandSize * 2);
			TestEqual(TEXT("only peek shows the next tile"), Rules.GetPeekTile().IsSet(), Rule == EDominoChaosRule::PeekMarket);
			Previous = Rule;
		}
	}
	TestTrue(TEXT("all seven rules appear"), Seen.Num() == int32(EDominoChaosRule::Count) - 1);
	TestEqual(TEXT("chaos plays to 101"), FDominoVariantRules(EDominoVariant::Chaos, 3).GetTarget(), 101);
	return true;
}
#endif
