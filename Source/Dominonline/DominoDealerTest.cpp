// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoDealer.h"

#include "DominoHandRules.h"
#include "DominoSet.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoDealerTest,
	"Dominonline.DominoDealer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace
{
	bool DealsAreIdentical(const FDominoDealResult& A, const FDominoDealResult& B)
	{
		if (A.Failure != B.Failure ||
			A.AttemptCount != B.AttemptCount ||
			A.RedealCount != B.RedealCount ||
			A.Hands.Num() != B.Hands.Num())
		{
			return false;
		}

		for (int32 HandIndex = 0; HandIndex < A.Hands.Num(); ++HandIndex)
		{
			if (A.Hands[HandIndex].Num() != B.Hands[HandIndex].Num())
			{
				return false;
			}
			for (int32 TileIndex = 0; TileIndex < A.Hands[HandIndex].Num(); ++TileIndex)
			{
				if (A.Hands[HandIndex][TileIndex] != B.Hands[HandIndex][TileIndex])
				{
					return false;
				}
			}
		}

		return true;
	}
}

bool FDominoDealerTest::RunTest(const FString& Parameters)
{
	// A fixed seed makes this complete validation reproducible.
	FRandomStream PrimaryStream(12345);
	const FDominoDealResult PrimaryDeal = FDominoDealer::DealStandardSet(PrimaryStream);
	TestTrue(TEXT("Standard deal succeeds"), PrimaryDeal.IsSuccess());
	TestEqual(TEXT("Successful deal contains exactly four hands"),
		PrimaryDeal.Hands.Num(), FDominoDealer::PlayerCount);

	TSet<FDominoTile> DealtTiles;
	int32 TotalDealtTiles = 0;
	bool bAllHandsHaveSevenTiles = true;
	bool bAllTilesAreValid = true;
	bool bAllHandsPassRules = true;
	bool bNoDuplicates = true;

	for (const TArray<FDominoTile>& Hand : PrimaryDeal.Hands)
	{
		bAllHandsHaveSevenTiles &= Hand.Num() == FDominoDealer::TilesPerPlayer;
		TotalDealtTiles += Hand.Num();
		bAllHandsPassRules &= !FDominoHandRules::ValidateHand(Hand).bRequiresRedeal;

		for (const FDominoTile& Tile : Hand)
		{
			bAllTilesAreValid &= Tile.IsValid();
			if (DealtTiles.Contains(Tile))
			{
				bNoDuplicates = false;
			}
			DealtTiles.Add(Tile);
		}
	}

	TestTrue(TEXT("Every hand contains exactly seven tiles"), bAllHandsHaveSevenTiles);
	TestEqual(TEXT("Total tiles across all hands is 28"), TotalDealtTiles, FDominoSet::TotalTiles);
	TestTrue(TEXT("Every dealt tile is valid"), bAllTilesAreValid);
	TestTrue(TEXT("No physical tile is duplicated"), bNoDuplicates);
	TestEqual(TEXT("All 28 physical tiles are unique"), DealtTiles.Num(), FDominoSet::TotalTiles);
	TestTrue(TEXT("Every returned hand passes FDominoHandRules"), bAllHandsPassRules);

	const TArray<FDominoTile> StandardTiles = FDominoSet::CreateStandardSet();
	bool bUnionEqualsStandardSet = DealtTiles.Num() == StandardTiles.Num();
	for (const FDominoTile& StandardTile : StandardTiles)
	{
		bUnionEqualsStandardSet &= DealtTiles.Contains(StandardTile);
	}
	TestTrue(TEXT("No tile is lost"), bUnionEqualsStandardSet);
	TestTrue(TEXT("Union of four hands equals the standard FDominoSet"), bUnionEqualsStandardSet);

	// The same seed must reproduce tiles, hand order, and attempt metadata.
	FRandomStream RepeatStreamA(987654);
	FRandomStream RepeatStreamB(987654);
	const FDominoDealResult RepeatDealA = FDominoDealer::DealStandardSet(RepeatStreamA);
	const FDominoDealResult RepeatDealB = FDominoDealer::DealStandardSet(RepeatStreamB);
	TestTrue(TEXT("Same deterministic seed produces identical deal and result"),
		DealsAreIdentical(RepeatDealA, RepeatDealB));

	// Find another deterministic, successful seed whose valid deal differs.
	bool bDifferentSeedProducedDifferentDeal = false;
	for (int32 Seed = 987655; Seed < 987783; ++Seed)
	{
		FRandomStream CandidateStream(Seed);
		const FDominoDealResult Candidate = FDominoDealer::DealStandardSet(CandidateStream);
		if (Candidate.IsSuccess() && !DealsAreIdentical(RepeatDealA, Candidate))
		{
			bDifferentSeedProducedDifferentDeal = true;
			break;
		}
	}
	TestTrue(TEXT("Different suitable seeds can produce different valid deals"),
		bDifferentSeedProducedDifferentDeal);

	// Locate a deterministic seed whose first complete deal is rejected. This
	// verifies both the cap failure and the real full-set redeal path without
	// exposing test-only hooks or weakening hand validation.
	int32 RedealSeed = INDEX_NONE;
	for (int32 Seed = 0; Seed < 10000; ++Seed)
	{
		FRandomStream OneAttemptStream(Seed);
		const FDominoDealResult OneAttempt =
			FDominoDealer::DealStandardSet(OneAttemptStream, 1);
		if (OneAttempt.Failure == EDominoDealFailure::MaxAttemptsExceeded)
		{
			RedealSeed = Seed;
			TestFalse(TEXT("Guard failure does not silently return invalid hands"),
				OneAttempt.Hands.Num() > 0);
			TestEqual(TEXT("Guard failure records one attempted deal"), OneAttempt.AttemptCount, 1);
			break;
		}
	}
	TestTrue(TEXT("A deterministic first-deal rejection seed was found"), RedealSeed != INDEX_NONE);

	if (RedealSeed != INDEX_NONE)
	{
		FRandomStream RedealStream(RedealSeed);
		const FDominoDealResult RedealtDeal =
			FDominoDealer::DealStandardSet(RedealStream, FDominoDealer::DefaultMaxAttempts);
		TestTrue(TEXT("Dealer succeeds after rejecting the invalid first deal"), RedealtDeal.IsSuccess());
		TestTrue(TEXT("Redeal path performs more than one complete deal attempt"),
			RedealtDeal.AttemptCount > 1);
		TestEqual(TEXT("Redeal count equals attempt count minus one"),
			RedealtDeal.RedealCount, RedealtDeal.AttemptCount - 1);
		for (const TArray<FDominoTile>& Hand : RedealtDeal.Hands)
		{
			TestFalse(TEXT("Every hand after an exercised redeal passes FDominoHandRules"),
				FDominoHandRules::ValidateHand(Hand).bRequiresRedeal);
		}
	}

	FRandomStream ZeroAttemptStream(42);
	const FDominoDealResult ZeroAttemptResult =
		FDominoDealer::DealStandardSet(ZeroAttemptStream, 0);
	TestFalse(TEXT("Zero maximum attempts returns explicit failure"), ZeroAttemptResult.IsSuccess());
	TestEqual(TEXT("Zero maximum attempts reports MaxAttemptsExceeded"),
		ZeroAttemptResult.Failure, EDominoDealFailure::MaxAttemptsExceeded);
	TestEqual(TEXT("Zero maximum attempts performs no deals"), ZeroAttemptResult.AttemptCount, 0);
	TestEqual(TEXT("Failed zero-attempt result contains no hands"), ZeroAttemptResult.Hands.Num(), 0);

	return true;
}
#endif
