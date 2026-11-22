// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoOfflineBotRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoOfflineBotRulesTest,
	"Dominonline.OfflineBot.DecisionRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoOfflineBotRulesTest::RunTest(const FString&)
{
	FDominoBoard Board;
	Board.PlaceFirstTile(FDominoTile(4, 4));
	TArray<FDominoTile> Hand = {FDominoTile(2, 4), FDominoTile(3, 4)};
	FDominoOfflineBotContext Context;
	Context.ActingSeat = 0;
	Context.PublicHandCounts = {2, 4, 5, 4};
	const FDominoOfflineBotChoice Easy = FDominoOfflineBotRules::ChooseMove(
		Board, Hand, Context, EDominoOfflineBotDifficulty::Easy, FRandomStream(73));
	TestTrue(TEXT("Easy chooses a legal move from the acting seat's hand"), Easy.bHasMove && Hand.IsValidIndex(Easy.HandTileIndex));
	TestTrue(TEXT("The chosen side is legal"), Board.CanPlace(Hand[Easy.HandTileIndex], Easy.Side));
	TestTrue(TEXT("The selector remains bounded to the board option count"), Easy.EvaluatedOptionCount <= Hand.Num() * 2);

	const FDominoOfflineBotChoice SeedA = FDominoOfflineBotRules::ChooseMove(
		Board, Hand, Context, EDominoOfflineBotDifficulty::Easy, FRandomStream(991));
	const FDominoOfflineBotChoice SeedB = FDominoOfflineBotRules::ChooseMove(
		Board, Hand, Context, EDominoOfflineBotDifficulty::Easy, FRandomStream(991));
	TestEqual(TEXT("Easy is repeatable for an identical seed"), SeedA.HandTileIndex, SeedB.HandTileIndex);
	TestEqual(TEXT("Easy side is repeatable for an identical seed"), SeedA.Side, SeedB.Side);

	const FDominoOfflineBotChoice Medium = FDominoOfflineBotRules::ChooseMove(
		Board, Hand, Context, EDominoOfflineBotDifficulty::Medium, FRandomStream(3));
	const FDominoOfflineBotChoice Hard = FDominoOfflineBotRules::ChooseMove(
		Board, Hand, Context, EDominoOfflineBotDifficulty::Hard, FRandomStream(3));
	TestTrue(TEXT("Medium chooses a scored legal move"), Medium.bHasMove && Board.CanPlace(Hand[Medium.HandTileIndex], Medium.Side));
	TestTrue(TEXT("Hard chooses a scored legal move"), Hard.bHasMove && Board.CanPlace(Hand[Hard.HandTileIndex], Hard.Side));
	TestTrue(TEXT("Hard's visible-information evaluation is bounded"), Hard.EvaluatedOptionCount <= 56);

	FDominoOfflineBotContext LowPartner = Context;
	LowPartner.PublicHandCounts[2] = 1;
	const FDominoOfflineBotChoice TeamAware = FDominoOfflineBotRules::ChooseMove(
		Board, Hand, LowPartner, EDominoOfflineBotDifficulty::Medium, FRandomStream(3));
	TestTrue(TEXT("Public teammate hand count participates in evaluation"), TeamAware.BestScore != Medium.BestScore);

	FDominoBoard Blocked;
	Blocked.PlaceFirstTile(FDominoTile(6, 6));
	TArray<FDominoTile> Unplayable = {FDominoTile(1, 2)};
	const FDominoOfflineBotChoice Pass = FDominoOfflineBotRules::ChooseMove(
		Blocked, Unplayable, Context, EDominoOfflineBotDifficulty::Hard, FRandomStream(5));
	TestFalse(TEXT("No legal move is returned as a PASS decision for authoritative handling"), Pass.bHasMove);
	TestEqual(TEXT("PASS decision evaluates no candidate options"), Pass.EvaluatedOptionCount, 0);

	FDominoOfflineBotContext Opening = Context;
	Opening.RequiredOpeningDoubleId = 48;
	TArray<FDominoTile> OpeningHand = {FDominoTile(1, 2), FDominoTile(6, 6)};
	FDominoBoard Empty;
	const FDominoOfflineBotChoice OpeningMove = FDominoOfflineBotRules::ChooseMove(
		Empty, OpeningHand, Opening, EDominoOfflineBotDifficulty::Hard, FRandomStream(8));
	TestTrue(TEXT("Mandatory opening selects the required double only"), OpeningMove.bHasMove && OpeningHand[OpeningMove.HandTileIndex] == FDominoTile(6, 6));

	// G5: PassMemoryWeight is NOT double-counted when both open ends have the same pip.
	{
		FDominoOfflineBotProfile PassOnly;
		PassOnly.bWeighPips = false;
		PassOnly.bWeighFlexibility = false;
		PassOnly.bWeighPartner = false;
		PassOnly.DoubleBonus = 0;
		PassOnly.EndpointRiskWeight = 0;
		PassOnly.PassMemoryWeight = 14;
		FDominoOfflineBotContext NoPassCtx;
		NoPassCtx.ActingSeat = 0;
		NoPassCtx.PublicHandCounts = {1, 4, 4, 4};
		NoPassCtx.PublicPassedPipMasks = {0, 0, 0, 0};
		FDominoOfflineBotContext OppPassed3Ctx = NoPassCtx;
		OppPassed3Ctx.PublicPassedPipMasks[1] = (1 << 3);

		FDominoBoard BoardFor33;
		BoardFor33.PlaceFirstTile(FDominoTile(3, 4));
		TArray<FDominoTile> HandFor33 = {FDominoTile(4, 3)}; // placing on right leaves ends 3 and 3
		const FDominoOfflineBotChoice Base = FDominoOfflineBotRules::ChooseMove(
			BoardFor33, HandFor33, NoPassCtx, PassOnly, FRandomStream(1));
		const FDominoOfflineBotChoice WithPass = FDominoOfflineBotRules::ChooseMove(
			BoardFor33, HandFor33, OppPassed3Ctx, PassOnly, FRandomStream(1));
		TestEqual(TEXT("Same-pip ends count PassMemoryWeight once (not twice)"), WithPass.BestScore - Base.BestScore, 14);
	}

	// G5: UnseenPipTiles counts 7 tiles per pip (double counts as 1 tile, not 2).
	{
		FDominoOfflineBotProfile RiskOnly;
		RiskOnly.bWeighPips = false;
		RiskOnly.bWeighFlexibility = false;
		RiskOnly.bWeighPartner = false;
		RiskOnly.DoubleBonus = 0;
		RiskOnly.EndpointRiskWeight = 100;
		FDominoOfflineBotContext RiskCtx;
		RiskCtx.ActingSeat = 0;
		RiskCtx.PublicHandCounts = {6, 1, 0, 0};

		FDominoBoard Board66;
		Board66.PlaceFirstTile(FDominoTile(6, 6));
		TArray<FDominoTile> HandLeavingOnlyDouble2 = {
			FDominoTile(6, 2), FDominoTile(2, 0), FDominoTile(2, 1),
			FDominoTile(2, 3), FDominoTile(2, 4), FDominoTile(2, 5)
		};
		// Playing (6,2) on Board66 leaves ends 6 and 2.
		// Unseen tiles = 28 - 2 (board) - 5 (remaining hand) = 21.
		// Unseen pip-2 tiles = 1 (only (2,2)). With 1 opponent tile, risk(2) = 1/21.
		// Unseen pip-6 tiles = 5 ((6,0),(6,1),(6,3),(6,4),(6,5)). With 1 opponent tile, risk(6) = 5/21.
		// Total risk = 6/21 = 0.2857 -> RoundToInt(28.57) = 29 -> Score = -29.
		// (With the old bug UnseenPipTiles=8: risk(2)=2/21, risk(6)=5/21 -> 7/21 = 33.33 -> Score = -33.)
		const FDominoOfflineBotChoice RiskChoice = FDominoOfflineBotRules::ChooseMove(
			Board66, HandLeavingOnlyDouble2, RiskCtx, RiskOnly, FRandomStream(1));
		TestEqual(TEXT("Double-6 unseen pip count uses 7 tiles per pip (score -29, not -33)"), RiskChoice.BestScore, -29);
	}
	return true;
}
#endif
