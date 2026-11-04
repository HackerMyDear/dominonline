// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoNormalHandRules.h"

#include "DominoTieCarryState.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoNormalHandRulesTest,
	"Dominonline.DominoNormalHand",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace
{
	TArray<TArray<FDominoTile>> MakeHandsWithEmptyPlayer(int32 EmptyPlayerIndex)
	{
		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(FDominoNormalHandRules::PlayerCount);
		for (TArray<FDominoTile>& Hand : Hands)
		{
			Hand = {FDominoTile(1, 2)};
		}
		Hands[EmptyPlayerIndex].Reset();
		return Hands;
	}
}

bool FDominoNormalHandRulesTest::RunTest(const FString& Parameters)
{
	const FDominoNormalHandResult Player0Result =
		FDominoNormalHandRules::Evaluate(MakeHandsWithEmptyPlayer(0), 0);
	TestTrue(TEXT("Empty player 0 completes the hand"), Player0Result.bIsComplete);
	TestTrue(TEXT("Player 0 result exposes a winning team"), Player0Result.WinningTeam.IsSet());
	TestEqual(TEXT("Player 0 maps to Team A"),
		Player0Result.WinningTeam.GetValue(), EDominoTeam::TeamA);

	const FDominoNormalHandResult Player2Result =
		FDominoNormalHandRules::Evaluate(MakeHandsWithEmptyPlayer(2), 2);
	TestTrue(TEXT("Empty player 2 completes the hand"), Player2Result.bIsComplete);
	TestEqual(TEXT("Player 2 maps to Team A"),
		Player2Result.WinningTeam.GetValue(), EDominoTeam::TeamA);

	const FDominoNormalHandResult Player1Result =
		FDominoNormalHandRules::Evaluate(MakeHandsWithEmptyPlayer(1), 1);
	TestTrue(TEXT("Empty player 1 completes the hand"), Player1Result.bIsComplete);
	TestEqual(TEXT("Player 1 maps to Team B"),
		Player1Result.WinningTeam.GetValue(), EDominoTeam::TeamB);

	const FDominoNormalHandResult Player3Result =
		FDominoNormalHandRules::Evaluate(MakeHandsWithEmptyPlayer(3), 3);
	TestTrue(TEXT("Empty player 3 completes the hand"), Player3Result.bIsComplete);
	TestEqual(TEXT("Player 3 maps to Team B"),
		Player3Result.WinningTeam.GetValue(), EDominoTeam::TeamB);

	TArray<TArray<FDominoTile>> ScoringHands;
	ScoringHands.SetNum(FDominoNormalHandRules::PlayerCount);
	ScoringHands[0] = {};
	ScoringHands[1] = {FDominoTile(6, 6)}; // Losing Team B: 12
	ScoringHands[2] = {FDominoTile(6, 6), FDominoTile(5, 5)}; // Ignored Team A: 22
	ScoringHands[3] = {FDominoTile(5, 5), FDominoTile(2, 4)}; // Losing Team B: 16
	const TArray<TArray<FDominoTile>> ScoringHandsBefore = ScoringHands;
	const FDominoNormalHandResult ScoringResult =
		FDominoNormalHandRules::Evaluate(ScoringHands, 0);
	TestTrue(TEXT("Normal scoring evaluation succeeds"), ScoringResult.IsSuccess());
	TestTrue(TEXT("Finisher's non-empty teammate does not prevent completion"),
		ScoringResult.bIsComplete);
	TestEqual(TEXT("Result preserves finishing player index"),
		ScoringResult.FinishingPlayerIndex, 0);
	TestEqual(TEXT("Only losing players 1 and 3 contribute 12 + 16"),
		ScoringResult.LosingTeamResidualScore, 28);
	TestEqual(TEXT("Normal-hand base award equals losing-team residual score"),
		ScoringResult.BaseAward, 28);
	TestTrue(TEXT("Evaluation does not mutate any player hand"),
		ScoringHands == ScoringHandsBefore);

	TArray<TArray<FDominoTile>> LoneBlankHands = MakeHandsWithEmptyPlayer(0);
	LoneBlankHands[1] = {FDominoTile(0, 0)}; // Special-case 10
	LoneBlankHands[3] = {FDominoTile(1, 2)}; // 3
	const FDominoNormalHandResult LoneBlankResult =
		FDominoNormalHandRules::Evaluate(LoneBlankHands, 0);
	TestEqual(TEXT("Lone 0|0 on losing player contributes 10"),
		LoneBlankResult.BaseAward, 13);

	TArray<TArray<FDominoTile>> BlankWithTileHands = MakeHandsWithEmptyPlayer(0);
	BlankWithTileHands[1] = {FDominoTile(0, 0), FDominoTile(0, 3)}; // 0 + 3
	BlankWithTileHands[3] = {FDominoTile(0, 2)}; // 2
	const FDominoNormalHandResult BlankWithTileResult =
		FDominoNormalHandRules::Evaluate(BlankWithTileHands, 0);
	TestEqual(TEXT("0|0 with another tile contributes zero normally"),
		BlankWithTileResult.BaseAward, 5);

	TArray<TArray<FDominoTile>> IncompleteHands = MakeHandsWithEmptyPlayer(2);
	IncompleteHands[0] = {FDominoTile(0, 1)};
	const TArray<TArray<FDominoTile>> IncompleteHandsBefore = IncompleteHands;
	const FDominoNormalHandResult IncompleteResult =
		FDominoNormalHandRules::Evaluate(IncompleteHands, 0);
	TestTrue(TEXT("Valid incomplete evaluation succeeds"), IncompleteResult.IsSuccess());
	TestFalse(TEXT("Non-empty finishing-player hand is not complete"),
		IncompleteResult.bIsComplete);
	TestEqual(TEXT("Incomplete result preserves finishing player index"),
		IncompleteResult.FinishingPlayerIndex, 0);
	TestFalse(TEXT("Incomplete hand does not invent a winner"),
		IncompleteResult.WinningTeam.IsSet());
	TestEqual(TEXT("Incomplete hand has no losing-team residual score"),
		IncompleteResult.LosingTeamResidualScore, 0);
	TestEqual(TEXT("Incomplete hand awards no base points"), IncompleteResult.BaseAward, 0);
	TestTrue(TEXT("Incomplete evaluation does not mutate hands"),
		IncompleteHands == IncompleteHandsBefore);

	TArray<TArray<FDominoTile>> TooFewHands;
	TooFewHands.SetNum(FDominoNormalHandRules::PlayerCount - 1);
	const FDominoNormalHandResult BadCountResult =
		FDominoNormalHandRules::Evaluate(TooFewHands, 0);
	TestFalse(TEXT("Malformed hand count is rejected"), BadCountResult.IsSuccess());
	TestEqual(TEXT("Malformed hand count reports InvalidPlayerHandCount"),
		BadCountResult.Failure, EDominoNormalHandFailure::InvalidPlayerHandCount);

	const TArray<TArray<FDominoTile>> ValidHands = MakeHandsWithEmptyPlayer(0);
	for (const int32 InvalidPlayer : {-1, FDominoNormalHandRules::PlayerCount})
	{
		const FDominoNormalHandResult InvalidPlayerResult =
			FDominoNormalHandRules::Evaluate(ValidHands, InvalidPlayer);
		TestFalse(TEXT("Invalid finishing player is rejected"),
			InvalidPlayerResult.IsSuccess());
		TestEqual(TEXT("Invalid finishing player reports InvalidFinishingPlayer"),
			InvalidPlayerResult.Failure, EDominoNormalHandFailure::InvalidFinishingPlayer);
	}

	TArray<TArray<FDominoTile>> InvalidTileHands = MakeHandsWithEmptyPlayer(0);
	FDominoTile InvalidTile;
	InvalidTile.Right = FDominoTile::MaxPipValue + 1;
	InvalidTileHands[2] = {InvalidTile}; // Invalid even on the winning team.
	const TArray<TArray<FDominoTile>> InvalidTileHandsBefore = InvalidTileHands;
	const FDominoNormalHandResult InvalidTileResult =
		FDominoNormalHandRules::Evaluate(InvalidTileHands, 0);
	TestFalse(TEXT("Invalid tile is rejected"), InvalidTileResult.IsSuccess());
	TestEqual(TEXT("Invalid tile reports InvalidTile"),
		InvalidTileResult.Failure, EDominoNormalHandFailure::InvalidTile);
	TestFalse(TEXT("Invalid tile result does not complete the hand"),
		InvalidTileResult.bIsComplete);
	TestEqual(TEXT("Invalid tile result awards no points"), InvalidTileResult.BaseAward, 0);
	TestTrue(TEXT("Invalid evaluation does not mutate hands"),
		InvalidTileHands == InvalidTileHandsBefore);

	FDominoTieCarryState TieCarry;
	TieCarry.ApplyTieCandidate(24);
	const FDominoNormalHandResult CarryBaseResult =
		FDominoNormalHandRules::Evaluate(ScoringHands, 0);
	TestEqual(TEXT("Evaluation leaves external pending tie points untouched"),
		TieCarry.GetPendingTiePoints(), 24);
	const FDominoWinnerSettlementResult CarrySettlement =
		TieCarry.SettleWinnerAward(CarryBaseResult.BaseAward);
	TestTrue(TEXT("Normal base award settles through tie carry"), CarrySettlement.IsSuccess());
	TestEqual(TEXT("Normal base 28 plus pending 24 awards 52"),
		CarrySettlement.AwardedPoints, 52);
	TestEqual(TEXT("Successful integrated settlement clears pending tie points"),
		TieCarry.GetPendingTiePoints(), 0);

	return true;
}
#endif
