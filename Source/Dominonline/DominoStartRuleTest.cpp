// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoStartRule.h"

#include "DominoDealer.h"
#include "DominoSet.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoStartRuleTest,
	"Dominonline.DominoStartRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace
{
	TArray<TArray<FDominoTile>> MakeCanonicalHandsWithRequiredTileAtPlayer(int32 TargetPlayerIndex)
	{
		TArray<FDominoTile> Tiles = FDominoSet::CreateStandardSet();
		const FDominoTile RequiredTile(1, 1);
		const int32 TargetTileIndex = TargetPlayerIndex * FDominoStartRule::TilesPerPlayer;
		const int32 RequiredTileIndex = Tiles.IndexOfByKey(RequiredTile);
		Tiles.Swap(TargetTileIndex, RequiredTileIndex);

		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(FDominoStartRule::PlayerCount);
		for (int32 PlayerIndex = 0; PlayerIndex < FDominoStartRule::PlayerCount; ++PlayerIndex)
		{
			for (int32 TileOffset = 0; TileOffset < FDominoStartRule::TilesPerPlayer; ++TileOffset)
			{
				Hands[PlayerIndex].Add(
					Tiles[PlayerIndex * FDominoStartRule::TilesPerPlayer + TileOffset]);
			}
		}
		return Hands;
	}
}

bool FDominoStartRuleTest::RunTest(const FString& Parameters)
{
	FDominoStartRule Rule;
	TestEqual(TEXT("New 101 game requires 1|1"), Rule.GetRequiredTile(), FDominoTile(1, 1));

	const int32 ExpectedPips[] = {1, 2, 3, 4, 5, 6, 0, 1};
	for (int32 SequenceIndex = 0; SequenceIndex < UE_ARRAY_COUNT(ExpectedPips); ++SequenceIndex)
	{
		const FDominoTile RequiredTile = Rule.GetRequiredTile();
		TestEqual(
			*FString::Printf(TEXT("Cycle step %d has expected double"), SequenceIndex),
			RequiredTile,
			FDominoTile(ExpectedPips[SequenceIndex], ExpectedPips[SequenceIndex]));
		TestTrue(
			*FString::Printf(TEXT("Cycle step %d tile is valid"), SequenceIndex),
			RequiredTile.IsValid());
		TestTrue(
			*FString::Printf(TEXT("Cycle step %d tile is a double"), SequenceIndex),
			RequiredTile.IsDouble());

		if (SequenceIndex + 1 < UE_ARRAY_COUNT(ExpectedPips))
		{
			Rule.Advance();
		}
	}

	// A deterministic production dealer result resolves to its actual owner.
	FDominoStartRule DealerRule;
	FRandomStream DealerStream(24680);
	const FDominoDealResult Deal = FDominoDealer::DealStandardSet(DealerStream);
	TestTrue(TEXT("Deterministic dealer result succeeds"), Deal.IsSuccess());
	const FDominoStartResolution DealerResolution =
		DealerRule.ResolveStartingPlayer(Deal.Hands);
	TestTrue(TEXT("Starting player resolves from deterministic dealer result"),
		DealerResolution.IsSuccess());
	if (DealerResolution.IsSuccess())
	{
		TestTrue(TEXT("Resolved dealer player index is in [0..3]"),
			DealerResolution.PlayerIndex >= 0 &&
			DealerResolution.PlayerIndex < FDominoStartRule::PlayerCount);
		TestTrue(TEXT("Resolved dealer hand owns the required starting tile"),
			Deal.Hands[DealerResolution.PlayerIndex].Contains(DealerRule.GetRequiredTile()));
	}

	// Complete standard-set hands can place 1|1 at each player index.
	for (int32 PlayerIndex = 0; PlayerIndex < FDominoStartRule::PlayerCount; ++PlayerIndex)
	{
		const FDominoStartResolution Resolution = DealerRule.ResolveStartingPlayer(
			MakeCanonicalHandsWithRequiredTileAtPlayer(PlayerIndex));
		TestTrue(
			*FString::Printf(TEXT("Resolution succeeds for player %d"), PlayerIndex),
			Resolution.IsSuccess());
		TestEqual(
			*FString::Printf(TEXT("Resolution returns player %d"), PlayerIndex),
			Resolution.PlayerIndex,
			PlayerIndex);
	}

	TArray<TArray<FDominoTile>> MissingHands = MakeCanonicalHandsWithRequiredTileAtPlayer(0);
	MissingHands[0][0] = MissingHands[0][1];
	const FDominoStartResolution MissingResult =
		DealerRule.ResolveStartingPlayer(MissingHands);
	TestFalse(TEXT("Missing required tile fails explicitly"), MissingResult.IsSuccess());
	TestEqual(TEXT("Missing required tile has the specific failure reason"),
		MissingResult.Failure, EDominoStartResolutionFailure::MissingRequiredTile);
	TestEqual(TEXT("Missing required tile never selects a player"),
		MissingResult.PlayerIndex, INDEX_NONE);

	TArray<TArray<FDominoTile>> DuplicateHands = MakeCanonicalHandsWithRequiredTileAtPlayer(0);
	DuplicateHands[1][0] = DealerRule.GetRequiredTile();
	const FDominoStartResolution DuplicateResult =
		DealerRule.ResolveStartingPlayer(DuplicateHands);
	TestFalse(TEXT("Duplicate required tile fails explicitly"), DuplicateResult.IsSuccess());
	TestEqual(TEXT("Duplicate required tile has the specific failure reason"),
		DuplicateResult.Failure, EDominoStartResolutionFailure::DuplicateRequiredTile);
	TestEqual(TEXT("Duplicate required tile never selects a player"),
		DuplicateResult.PlayerIndex, INDEX_NONE);

	// Find a deterministic dealer run that performs at least one redeal, then
	// prove that resolving it cannot mutate or advance the start-rule state.
	FDominoDealResult RedealtDeal;
	bool bFoundRedealtDeal = false;
	for (int32 Seed = 0; Seed < 10000 && !bFoundRedealtDeal; ++Seed)
	{
		FRandomStream RedealStream(Seed);
		const FDominoDealResult Candidate = FDominoDealer::DealStandardSet(RedealStream);
		if (Candidate.IsSuccess() && Candidate.RedealCount > 0)
		{
			RedealtDeal = Candidate;
			bFoundRedealtDeal = true;
		}
	}
	TestTrue(TEXT("Deterministic deal exercising redeal path was found"),
		bFoundRedealtDeal);
	const FDominoTile RequiredBeforeResolution = DealerRule.GetRequiredTile();
	if (bFoundRedealtDeal)
	{
		const FDominoStartResolution RedealResolution =
			DealerRule.ResolveStartingPlayer(RedealtDeal.Hands);
		TestTrue(TEXT("Final valid hands after a redeal resolve successfully"),
			RedealResolution.IsSuccess());
	}
	TestEqual(TEXT("Checking/resolving a redeal does not advance start-rule state"),
		DealerRule.GetRequiredTile(), RequiredBeforeResolution);

	return true;
}
#endif
