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
	return true;
}
#endif
