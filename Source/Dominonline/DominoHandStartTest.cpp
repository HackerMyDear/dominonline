// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoHandStartRules.h"

#include "DominoSet.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoHandStartTest,
	"Dominonline.DominoHandStart",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace DominoHandStartTestPrivate
{
	TArray<TArray<FDominoTile>> MakeCanonicalHandsWithRequiredTileAtPlayer(
		int32 TargetPlayerIndex,
		const FDominoTile& RequiredTile)
	{
		TArray<FDominoTile> Tiles = FDominoSet::CreateStandardSet();
		const int32 TargetTileIndex = TargetPlayerIndex * FDominoStartRule::TilesPerPlayer;
		const int32 RequiredTileIndex = Tiles.IndexOfByKey(RequiredTile);
		if (RequiredTileIndex != INDEX_NONE && TargetTileIndex < Tiles.Num())
		{
			Tiles.Swap(TargetTileIndex, RequiredTileIndex);
		}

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

bool FDominoHandStartTest::RunTest(const FString& Parameters)
{
	using namespace DominoHandStartTestPrivate;

	FDominoHandStartState State;
	
	// Test 1: First hand of first 101 set requires 1|1
	TArray<TArray<FDominoTile>> Hands1 = MakeCanonicalHandsWithRequiredTileAtPlayer(2, FDominoTile(1, 1));
	const TArray<TArray<FDominoTile>> HandsBefore = Hands1;
	const FDominoHandStartResult FirstHandResult = FDominoHandStartRules::ResolveStart(State, Hands1);
	
	TestTrue(TEXT("First hand of set evaluates successfully"), FirstHandResult.IsSuccess());
	TestTrue(TEXT("First hand requires mandatory starting double"), FirstHandResult.bMandatoryStartingDouble);
	TestTrue(TEXT("First hand identifies as first hand of set"), FirstHandResult.bIsFirstHandOfSet);
	TestTrue(TEXT("First hand requires 1|1"), FirstHandResult.RequiredStartingDouble.IsSet() && FirstHandResult.RequiredStartingDouble.GetValue() == FDominoTile(1, 1));
	TestEqual(TEXT("First hand correct owner starts"), FirstHandResult.StartingPlayerIndex, 2);
	TestTrue(TEXT("State evaluation does not mutate hands"), Hands1 == HandsBefore);
	TestFalse(TEXT("First hand has no previous winner"), FirstHandResult.PreviousHandWinner.IsSet());

	// Test 2: Redeal does not advance required double
	State.PrepareRedeal();
	const FDominoHandStartResult RedealResult = FDominoHandStartRules::ResolveStart(State, Hands1);
	TestTrue(TEXT("Redeal keeps bIsFirstHandOfSet true"), RedealResult.bIsFirstHandOfSet);
	TestTrue(TEXT("Redeal requires 1|1"), RedealResult.RequiredStartingDouble.IsSet() && RedealResult.RequiredStartingDouble.GetValue() == FDominoTile(1, 1));

	// Test 3: Subsequent hand uses previous hand winner, no mandatory double
	State.PrepareNextHand(1);
	const FDominoHandStartResult SecondHandResult = FDominoHandStartRules::ResolveStart(State, Hands1);
	TestTrue(TEXT("Subsequent hand evaluates successfully"), SecondHandResult.IsSuccess());
	TestFalse(TEXT("Subsequent hand is not first of set"), SecondHandResult.bIsFirstHandOfSet);
	TestFalse(TEXT("Subsequent hand has no mandatory double"), SecondHandResult.bMandatoryStartingDouble);
	TestFalse(TEXT("Subsequent hand has no required starting double"), SecondHandResult.RequiredStartingDouble.IsSet());
	TestEqual(TEXT("Subsequent hand starting player is previous winner"), SecondHandResult.StartingPlayerIndex, 1);
	
	// Test 4: Players 0/1/2/3 can each be previous winner and start correctly
	for (int32 PlayerIndex = 0; PlayerIndex < FDominoStartRule::PlayerCount; ++PlayerIndex)
	{
		State.PrepareNextHand(PlayerIndex);
		const FDominoHandStartResult SubsequentResult = FDominoHandStartRules::ResolveStart(State, Hands1);
		TestTrue(TEXT("Subsequent hand evaluates successfully for all players"), SubsequentResult.IsSuccess());
		TestEqual(TEXT("Subsequent hand assigns correct starting player"), SubsequentResult.StartingPlayerIndex, PlayerIndex);
	}

	// Test 5: Invalid previous winner rejected
	State.PrepareNextHand(5);
	const FDominoHandStartResult InvalidWinnerResult = FDominoHandStartRules::ResolveStart(State, Hands1);
	TestFalse(TEXT("Invalid previous winner fails evaluation"), InvalidWinnerResult.IsSuccess());
	TestEqual(TEXT("Invalid previous winner produces explicit failure"), InvalidWinnerResult.Failure, EDominoHandStartFailure::InvalidPreviousWinner);

	State.PrepareNextHand(-1);
	const FDominoHandStartResult InvalidWinnerResult2 = FDominoHandStartRules::ResolveStart(State, Hands1);
	TestFalse(TEXT("Negative previous winner fails evaluation"), InvalidWinnerResult2.IsSuccess());

	// Test 6: First hand of next 101 set requires 2|2
	State.PrepareNewSet();
	TArray<TArray<FDominoTile>> Hands2 = MakeCanonicalHandsWithRequiredTileAtPlayer(3, FDominoTile(2, 2));
	const FDominoHandStartResult SecondSetResult = FDominoHandStartRules::ResolveStart(State, Hands2);
	TestTrue(TEXT("Second set evaluates successfully"), SecondSetResult.IsSuccess());
	TestTrue(TEXT("Second set requires mandatory starting double"), SecondSetResult.bMandatoryStartingDouble);
	TestTrue(TEXT("Second set requires 2|2"), SecondSetResult.RequiredStartingDouble.IsSet() && SecondSetResult.RequiredStartingDouble.GetValue() == FDominoTile(2, 2));
	TestEqual(TEXT("Second set correct owner starts"), SecondSetResult.StartingPlayerIndex, 3);

	// Test 7: Cycle through to 7th set (0|0) and 8th set (1|1)
	for (int32 SetCount = 3; SetCount <= 6; ++SetCount)
	{
		State.PrepareNewSet(); // 3|3, 4|4, 5|5, 6|6
	}
	
	// 7th set -> 0|0
	State.PrepareNewSet();
	TArray<TArray<FDominoTile>> Hands0 = MakeCanonicalHandsWithRequiredTileAtPlayer(0, FDominoTile(0, 0));
	const FDominoHandStartResult SeventhSetResult = FDominoHandStartRules::ResolveStart(State, Hands0);
	TestTrue(TEXT("7th set evaluates successfully"), SeventhSetResult.IsSuccess());
	TestTrue(TEXT("7th set requires 0|0"), SeventhSetResult.RequiredStartingDouble.IsSet() && SeventhSetResult.RequiredStartingDouble.GetValue() == FDominoTile(0, 0));
	
	// 8th set -> 1|1
	State.PrepareNewSet();
	const FDominoHandStartResult EighthSetResult = FDominoHandStartRules::ResolveStart(State, Hands1);
	TestTrue(TEXT("8th set evaluates successfully"), EighthSetResult.IsSuccess());
	TestTrue(TEXT("8th set requires 1|1"), EighthSetResult.RequiredStartingDouble.IsSet() && EighthSetResult.RequiredStartingDouble.GetValue() == FDominoTile(1, 1));

	// Test 8: Invalid/malformed first-hand deal rejected
	TArray<TArray<FDominoTile>> MalformedHandsCount = Hands1;
	MalformedHandsCount.RemoveAt(0);
	const FDominoHandStartResult MalformedCountResult = FDominoHandStartRules::ResolveStart(State, MalformedHandsCount);
	TestFalse(TEXT("Malformed hand count fails"), MalformedCountResult.IsSuccess());
	TestEqual(TEXT("Malformed hand count fails explicitly"), MalformedCountResult.Failure, EDominoHandStartFailure::MalformedHands);

	TArray<TArray<FDominoTile>> MalformedTileCount = Hands1;
	MalformedTileCount[1].RemoveAt(0);
	const FDominoHandStartResult MalformedTilesResult = FDominoHandStartRules::ResolveStart(State, MalformedTileCount);
	TestFalse(TEXT("Malformed tile count per hand fails"), MalformedTilesResult.IsSuccess());
	TestEqual(TEXT("Malformed tile count per hand fails explicitly"), MalformedTilesResult.Failure, EDominoHandStartFailure::MalformedHands);
	
	// Test 9: Start rule resolution failure bubbles up
	TArray<TArray<FDominoTile>> MissingRequiredTileHands = Hands1;
	MissingRequiredTileHands[2][0] = FDominoTile(0, 0); // Replace 1|1 with something else
	const FDominoHandStartResult MissingTileResult = FDominoHandStartRules::ResolveStart(State, MissingRequiredTileHands);
	TestFalse(TEXT("Missing required tile fails"), MissingTileResult.IsSuccess());
	TestEqual(TEXT("Missing required tile fails with resolution error"), MissingTileResult.Failure, EDominoHandStartFailure::StartRuleResolutionFailed);
	TestEqual(TEXT("Underlying start rule failure is preserved"), MissingTileResult.StartRuleFailure, EDominoStartResolutionFailure::MissingRequiredTile);

	return true;
}
#endif
