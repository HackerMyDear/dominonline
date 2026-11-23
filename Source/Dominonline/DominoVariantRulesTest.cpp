#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoVariantRules.h"
#include "DominoSet.h"

struct FDominoVariantRulesTestAccess
{
	static FDominoVariantRules Position(EDominoVariant Mode, TArray<FDominoTile> Player,
		TArray<FDominoTile> Opponent, TArray<FDominoTile> Stock = {},
		FDominoTile Opening = FDominoTile(5, 5), int32 StartingScore = 0)
	{
		FDominoVariantRules Rules(Mode, 7);
		Rules.Board.PlaceFirstTile(Opening);
		Rules.Hands[0] = MoveTemp(Player);
		Rules.Hands[1] = MoveTemp(Opponent);
		Rules.Stock = MoveTemp(Stock);
		Rules.Turn = 0;
		Rules.Scores[0] = StartingScore;
		return Rules;
	}

	static void SetOpening(FDominoVariantRules& Rules, TArray<FDominoTile> Player, TArray<FDominoTile> Opponent)
	{
		Rules.Hands[0] = MoveTemp(Player);
		Rules.Hands[1] = MoveTemp(Opponent);
		Rules.SelectOpening();
	}

	static const TArray<FDominoTile>& GetStock(const FDominoVariantRules& Rules) { return Rules.Stock; }
};

namespace DominoVariantRulesTests
{
	constexpr EDominoVariant Modes[] = {EDominoVariant::Draw, EDominoVariant::Block, EDominoVariant::AllFives};
	constexpr EDominoBoardSide Left = EDominoBoardSide::Left;
	constexpr EDominoBoardSide Right = EDominoBoardSide::Right;
	using FFixture = FDominoVariantRulesTestAccess;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVariantDealTest, "Dominonline.Variants.Rules.DealAndOpening",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVariantDealTest::RunTest(const FString&)
{
	using namespace DominoVariantRulesTests;
	for (EDominoVariant Mode : Modes)
	{
		FDominoVariantRules Rules(Mode, 93), SameSeed(Mode, 93);
		TestTrue(TEXT("Start first hand"), Rules.StartNextHand());
		TestTrue(TEXT("Same seed starts a hand"), SameSeed.StartNextHand());
		TSet<FDominoTile> Tiles;
		int32 LargestDouble = INDEX_NONE;
		int32 OwnerOfDouble = INDEX_NONE;
		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			TestEqual(TEXT("Seven per player"), Rules.GetHand(Seat).Num(), 7);
			TestTrue(TEXT("Seed reproduces hand order"), Rules.GetHand(Seat) == SameSeed.GetHand(Seat));
			for (const FDominoTile& Tile : Rules.GetHand(Seat))
			{
				Tiles.Add(Tile);
				if (Tile.IsDouble() && Tile.Left > LargestDouble)
				{
					LargestDouble = Tile.Left;
					OwnerOfDouble = Seat;
				}
			}
		}
		const auto& Stock = FFixture::GetStock(Rules);
		TestEqual(TEXT("Fourteen undealt"), Stock.Num(), 14);
		TestTrue(TEXT("Seed reproduces stock order"), Stock == FFixture::GetStock(SameSeed));
		for (const FDominoTile& Tile : Stock) Tiles.Add(Tile);
		TestEqual(TEXT("A full unique double-six set"), Tiles.Num(), FDominoSet::TotalTiles);
		TestEqual(TEXT("Only draw modes expose a market"), Rules.GetMarketCount(), Mode == EDominoVariant::Block ? 0 : 14);
		TestFalse(TEXT("Cannot redeal an active hand"), Rules.StartNextHand());
		if (OwnerOfDouble != INDEX_NONE)
		{
			TestEqual(TEXT("Highest dealt double owns opening turn"), Rules.GetTurn(), OwnerOfDouble);
			const auto Move = Rules.ChooseMove(OwnerOfDouble);
			if (TestTrue(TEXT("Opening tile exists"), Move.IsSet()))
				TestTrue(TEXT("Highest double is mandatory"), Rules.GetHand(OwnerOfDouble)[Move->HandIndex] == FDominoTile(LargestDouble, LargestDouble));
		}

		FDominoVariantRules Opening(Mode, 0);
		FFixture::SetOpening(Opening, {{4, 5}, {3, 6}}, {{1, 2}, {2, 4}});
		TestEqual(TEXT("With no doubles, highest total opens"), Opening.GetTurn(), 0);
		TestFalse(TEXT("Opening tie resolved by higher single pip"), Opening.Play(0, 0, Left));
		TestFalse(TEXT("Other seat cannot open"), Opening.Play(1, 0, Left));
		TestTrue(TEXT("Highest tile can open"), Opening.Play(0, 1, Left));

		FDominoVariantRules Double(Mode, 0);
		FFixture::SetOpening(Double, {{5, 6}}, {{0, 0}, {1, 1}});
		TestEqual(TEXT("Any double outranks a non-double"), Double.GetTurn(), 1);
		TestFalse(TEXT("Lower double is rejected"), Double.Play(1, 0, Left));
		TestTrue(TEXT("Higher double is accepted"), Double.Play(1, 1, Left));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVariantDrawTest, "Dominonline.Variants.Rules.DrawAndPass",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVariantDrawTest::RunTest(const FString&)
{
	using namespace DominoVariantRulesTests;
	for (EDominoVariant Mode : Modes)
	{
		auto Rules = FFixture::Position(Mode, {{0, 1}}, {{2, 3}}, {{4, 5}, {1, 2}, {0, 2}});
		TestFalse(TEXT("Wrong seat cannot draw or pass"), Rules.DrawUntilPlayable(1) || Rules.Pass(1));
		TestFalse(TEXT("Tile must match requested end"), Rules.Play(0, 0, Left));
		if (Mode == EDominoVariant::Block)
		{
			TestFalse(TEXT("Block forbids drawing with undealt tiles"), Rules.DrawUntilPlayable(0));
			TestTrue(TEXT("Block allows pass despite unused stock"), Rules.Pass(0));
			TestEqual(TEXT("Block stock stays untouched"), FFixture::GetStock(Rules).Num(), 3);
		}
		else
		{
			TestFalse(TEXT("Cannot pass while stock remains"), Rules.Pass(0));
			TestTrue(TEXT("Draw repeatedly through misses"), Rules.DrawUntilPlayable(0));
			TestEqual(TEXT("Three draws added to original tile"), Rules.GetHand(0).Num(), 4);
			TestEqual(TEXT("Market is empty"), Rules.GetMarketCount(), 0);
			TestEqual(TEXT("Drawing does not change turn"), Rules.GetTurn(), 0);
			TestFalse(TEXT("Cannot pass with a playable tile"), Rules.Pass(0));
			TestTrue(TEXT("Newly drawn match can be played"), Rules.Play(0, 3, Right));

			auto StopsEarly = FFixture::Position(Mode, {{1, 2}}, {{2, 3}}, {{0, 1}, {4, 5}});
			TestTrue(TEXT("Draw matching tile"), StopsEarly.DrawUntilPlayable(0));
			TestEqual(TEXT("Stops at first match"), StopsEarly.GetMarketCount(), 1);
			TestFalse(TEXT("Cannot draw with a match in hand"), StopsEarly.DrawUntilPlayable(0));

			auto Exhausted = FFixture::Position(Mode, {{1, 2}}, {{2, 3}}, {{0, 1}});
			TestTrue(TEXT("Draw final nonmatching tile"), Exhausted.DrawUntilPlayable(0));
			TestFalse(TEXT("No draw available on empty market"), Exhausted.DrawUntilPlayable(0));
			TestTrue(TEXT("Pass when market is exhausted and nothing fits"), Exhausted.Pass(0));
		}

		auto ResetPasses = FFixture::Position(Mode, {{0, 1}}, {{2, 5}, {2, 3}});
		TestTrue(TEXT("First pass keeps hand active"), ResetPasses.Pass(0) && !ResetPasses.IsHandOver());
		TestTrue(TEXT("Successful move breaks sequence of passes"), ResetPasses.Play(1, 0, Left));
		TestTrue(TEXT("Pass after placement does not close hand"), ResetPasses.Pass(0) && !ResetPasses.IsHandOver());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVariantScoringTest, "Dominonline.Variants.Rules.HandAndMatchScoring",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVariantScoringTest::RunTest(const FString&)
{
	using namespace DominoVariantRulesTests;
	for (EDominoVariant Mode : Modes)
	{
		const bool bFives = Mode == EDominoVariant::AllFives;
		const int32 Target = bFives ? 150 : 101;
		const int32 Points = bFives ? 10 : 8;
		auto Finish = FFixture::Position(Mode, {{1, 5}}, {{2, 6}}, {}, FDominoTile(5, 5), Target - Points);
		TestEqual(TEXT("Mode target"), Finish.GetTarget(), Target);
		TestTrue(TEXT("Go out"), Finish.Play(0, 0, Left));
		TestEqual(TEXT("Non-multiple open ends award no placement score"), Finish.GetLastMovePoints(), 0);
		TestEqual(TEXT("Winner takes opponent pips, rounded in Fives"), Finish.GetLastHandPoints(), Points);
		TestEqual(TEXT("Exact target wins the match"), Finish.GetMatchWinner(), 0);
		TestFalse(TEXT("Cannot redeal after match ends"), Finish.StartNextHand());

		auto Blocked = FFixture::Position(Mode, {{2, 6}}, {{0, 1}});
		TestTrue(TEXT("Two passes close hand"), Blocked.Pass(0) && Blocked.Pass(1) && Blocked.IsHandOver());
		TestEqual(TEXT("Lower pip total wins, even when second to pass"), Blocked.GetHandWinner(), 1);
		TestEqual(TEXT("Blocked winner gets opponent's full total with mode rounding"), Blocked.GetScore(1), Points);
		TestTrue(TEXT("Can deal next hand"), Blocked.StartNextHand());
		TestEqual(TEXT("Match score carries forward"), Blocked.GetScore(1), Points);
		TestTrue(TEXT("New hand has an empty board"), Blocked.GetBoard().IsEmpty());

		auto Tie = FFixture::Position(Mode, {{0, 3}}, {{1, 2}});
		TestTrue(TEXT("Two passes also close a tie"), Tie.Pass(0) && Tie.Pass(1) && Tie.IsHandOver());
		TestEqual(TEXT("Ties have no winner"), Tie.GetHandWinner(), INDEX_NONE);
		TestEqual(TEXT("Ties award no points"), Tie.GetScore(0) + Tie.GetScore(1), 0);
	}

	auto RoundDown = FFixture::Position(EDominoVariant::AllFives, {{1, 5}}, {{1, 6}});
	TestTrue(TEXT("Go out against seven pips"), RoundDown.Play(0, 0, Left));
	TestEqual(TEXT("Seven rounds down to five"), RoundDown.GetLastHandPoints(), 5);
	auto Fives = FFixture::Position(EDominoVariant::AllFives, {{1, 4}}, {{5, 6}});
	// This fixture starts directly on an empty board to exercise the opening double.
	FDominoVariantRules Opening(EDominoVariant::AllFives, 1);
	FFixture::SetOpening(Opening, {{5, 5}, {1, 2}}, {{0, 5}, {1, 6}});
	TestTrue(TEXT("Open with double five"), Opening.Play(0, 0, Left));
	TestEqual(TEXT("Opening double counts twice, with two playable sides"), Opening.GetLastMovePoints(), 10);
	TestTrue(TEXT("Play on either of the two ends"), Opening.Play(1, 0, Right));
	TestEqual(TEXT("Remaining terminal double counts both halves"), Opening.GetLastMovePoints(), 10);
	TestFalse(TEXT("There is no spinner branch"), Opening.Play(0, 0, static_cast<EDominoBoardSide>(2)));
	TestFalse(TEXT("Unmatched tile is rejected"), Fives.Play(0, 0, Right));

	for (EDominoVariant Mode : Modes)
	{
		auto Doubles = FFixture::Position(Mode, {{1, 4}, {0, 2}}, {{4, 4}, {3, 6}}, {}, FDominoTile(1, 1));
		TestTrue(TEXT("Connect the first double"), Doubles.Play(0, 0, Right));
		TestEqual(TEXT("Open-end total of six awards zero points"), Doubles.GetLastMovePoints(), 0);
		TestTrue(TEXT("Place a double on the other end"), Doubles.Play(1, 0, Right));
		TestEqual(TEXT("Count both halves of both terminal doubles in Fives"),
			Doubles.GetLastMovePoints(), Mode == EDominoVariant::AllFives ? 10 : 0);
	}

	auto FiveTarget = FFixture::Position(EDominoVariant::AllFives, {{0, 5}, {1, 3}}, {{1, 6}}, {}, FDominoTile(5, 5), 145);
	TestTrue(TEXT("Playable scoring move keeps tiles in hand"), FiveTarget.Play(0, 0, Left) && FiveTarget.GetHand(0).Num() == 1);
	TestEqual(TEXT("Open end score can win mid-hand above target"), FiveTarget.GetScore(0), 155);
	TestEqual(TEXT("Mid-hand match winner"), FiveTarget.GetMatchWinner(), 0);
	TestFalse(TEXT("No play or pass after a mid-hand win"), FiveTarget.Play(1, 0, Right) || FiveTarget.Pass(1));

	auto FinalDoubleAward = FFixture::Position(EDominoVariant::AllFives, {{0, 5}}, {{1, 6}}, {}, FDominoTile(5, 5), 145);
	TestTrue(TEXT("Final tile also scores the exposed ends"), FinalDoubleAward.Play(0, 0, Left));
	TestEqual(TEXT("Placement and hand awards are both counted"), FinalDoubleAward.GetScore(0), 160);
	TestEqual(TEXT("Final hand winner is recorded"), FinalDoubleAward.GetHandWinner(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVariantBotTest, "Dominonline.Variants.Rules.BotMove",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVariantBotTest::RunTest(const FString&)
{
	using namespace DominoVariantRulesTests;
	for (EDominoVariant Mode : Modes)
	{
		// 0-4 on the 4 end leaves 0+5 = 5 (scores in Fives); 3-5 is heavier but leaves 4+3 = 7.
		auto Bot = FFixture::Position(Mode, {{1, 2}}, {{3, 5}, {0, 4}}, {}, FDominoTile(4, 5));
		TestTrue(TEXT("Blocked human passes to bot"), Bot.Pass(0));
		const auto Move = Bot.ChooseMove(1);
		if (TestTrue(TEXT("Bot finds legal move"), Move.IsSet()))
		{
			TestEqual(TEXT("Fives prefers ten points; other modes prefer the heaviest tile"),
				Move->HandIndex, Mode == EDominoVariant::AllFives ? 1 : 0);
			TestEqual(TEXT("Bot chooses the scoring end"), static_cast<int32>(Move->Side),
				static_cast<int32>(Mode == EDominoVariant::AllFives ? Left : Right));
			TestTrue(TEXT("Bot choice can be committed"), Bot.Play(1, Move->HandIndex, Move->Side));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVariantFullMatches, "Dominonline.Variants.Rules.SeededFullMatches",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVariantFullMatches::RunTest(const FString&)
{
	using namespace DominoVariantRulesTests;
	for (EDominoVariant Mode : Modes)
	{
		for (int32 Seed = 0; Seed < 12; ++Seed)
		{
			FDominoVariantRules Match(Mode, Seed);
			if (!TestTrue(TEXT("First deal succeeds"), Match.StartNextHand())) return false;
			for (int32 Action = 0; Action < 3000 && Match.GetMatchWinner() == INDEX_NONE; ++Action)
			{
				if (Match.IsHandOver())
				{
					if (!TestTrue(TEXT("Finished hand redeals"), Match.StartNextHand())) return false;
				}
				else
				{
					const int32 Seat = Match.GetTurn();
					Match.DrawUntilPlayable(Seat);
					const auto Move = Match.ChooseMove(Seat);
					const bool bProgress = Move.IsSet() ? Match.Play(Seat, Move->HandIndex, Move->Side) : Match.Pass(Seat);
					if (!TestTrue(TEXT("Each seat can make progress"), bProgress)) return false;
				}
				TestEqual(TEXT("Tiles remain conserved"), Match.GetHand(0).Num() + Match.GetHand(1).Num()
					+ FFixture::GetStock(Match).Num() + Match.GetBoard().GetPlayedTileCount(), FDominoSet::TotalTiles);
			}
			if (!TestTrue(TEXT("Seeded match reaches its target"), Match.GetMatchWinner() != INDEX_NONE)) return false;
			TestTrue(TEXT("Winner has enough points"), Match.GetScore(Match.GetMatchWinner()) >= Match.GetTarget());
		}
	}
	return true;
}
#endif
