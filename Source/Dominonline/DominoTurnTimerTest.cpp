// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoTurnTimerRules.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoTurnTimerTest,
	"Dominonline.DominoTurnTimer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace DominoTurnTimerTestPrivate
{
	// Build a board that already has one tile (5|5).
	FDominoBoard MakeBoard(int32 OpenPip)
	{
		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(OpenPip, OpenPip));
		return Board;
	}

	// Build 4 empty hands.
	TArray<TArray<FDominoTile>> MakeEmptyHands()
	{
		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(FDominoTurnTimerRules::PlayerCount);
		return Hands;
	}

	// Helper to populate a hand with valid tiles.
	// We will give them all unplayable tiles first, then optionally add a playable one.
	void PopulateHand(TArray<FDominoTile>& Hand, int32 Count, bool bIncludePlayable)
	{
		Hand.Empty();
		// Playable tile (assuming board pip = 5)
		const FDominoTile PlayableTile(5, 3);
		// Unplayable tile (assuming board pip = 5)
		const FDominoTile UnplayableTile(2, 4);

		if (Count <= 0) return;

		int32 StartIndex = 0;
		if (bIncludePlayable)
		{
			Hand.Add(PlayableTile);
			StartIndex = 1;
		}

		for (int32 i = StartIndex; i < Count; ++i)
		{
			// Safe unique unplayable tiles could be created, but just repeating (2,4) is fine for rules evaluation.
			Hand.Add(UnplayableTile);
		}
	}
}

bool FDominoTurnTimerTest::RunTest(const FString& Parameters)
{
	using namespace DominoTurnTimerTestPrivate;

	const FDominoBoard Board = MakeBoard(5);

	// -------------------------------------------------------------------------
	// Legal move: 7 tiles remaining => 15 sec
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 7, true);

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestTrue(TEXT("Legal 7 tiles: Success"), R.IsSuccess());
		TestTrue(TEXT("Legal 7 tiles: Has legal move"), R.bHasLegalMove);
		TestTrue(TEXT("Legal 7 tiles: Normal timer applies"), R.bNormalTimerApplies);
		TestFalse(TEXT("Legal 7 tiles: Pass timer does not apply"), R.bPassTimerApplies);
		TestEqual(TEXT("Legal 7 tiles: 15 seconds"), R.DurationSeconds, 15);
	}

	// -------------------------------------------------------------------------
	// Legal move: 4 tiles remaining => 15 sec
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 4, true);

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestTrue(TEXT("Legal 4 tiles: Success"), R.IsSuccess());
		TestEqual(TEXT("Legal 4 tiles: 15 seconds"), R.DurationSeconds, 15);
	}

	// -------------------------------------------------------------------------
	// Legal move: 3 tiles remaining => 30 sec
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 3, true);

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestTrue(TEXT("Legal 3 tiles: Success"), R.IsSuccess());
		TestEqual(TEXT("Legal 3 tiles: 30 seconds"), R.DurationSeconds, 30);
	}

	// -------------------------------------------------------------------------
	// Legal move: 2 tiles remaining => 30 sec
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 2, true);

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestTrue(TEXT("Legal 2 tiles: Success"), R.IsSuccess());
		TestEqual(TEXT("Legal 2 tiles: 30 seconds"), R.DurationSeconds, 30);
	}

	// -------------------------------------------------------------------------
	// Legal move: 1 tile remaining => 30 sec
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 1, true);

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestTrue(TEXT("Legal 1 tile: Success"), R.IsSuccess());
		TestEqual(TEXT("Legal 1 tile: 30 seconds"), R.DurationSeconds, 30);
	}

	// -------------------------------------------------------------------------
	// No legal move: defaults to 5 sec pass timer
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 4, false); // 4 tiles, none playable

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestTrue(TEXT("No legal move: Success"), R.IsSuccess());
		TestFalse(TEXT("No legal move: No legal move"), R.bHasLegalMove);
		TestFalse(TEXT("No legal move: Normal timer doesn't apply"), R.bNormalTimerApplies);
		TestTrue(TEXT("No legal move: Pass timer applies"), R.bPassTimerApplies);
		TestEqual(TEXT("No legal move: 5 seconds"), R.DurationSeconds, 5);
	}

	// -------------------------------------------------------------------------
	// No legal move: 7 tiles still => 5 sec
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 7, false);

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestTrue(TEXT("No legal move (7 tiles): Success"), R.IsSuccess());
		TestEqual(TEXT("No legal move (7 tiles): 5 seconds"), R.DurationSeconds, 5);
	}

	// -------------------------------------------------------------------------
	// No legal move: 1 tile still => 5 sec
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 1, false);

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestTrue(TEXT("No legal move (1 tile): Success"), R.IsSuccess());
		TestEqual(TEXT("No legal move (1 tile): 5 seconds"), R.DurationSeconds, 5);
	}

	// -------------------------------------------------------------------------
	// Empty hand rejected
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		// Hand is explicitly empty
		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestFalse(TEXT("Empty hand: Fails"), R.IsSuccess());
		TestEqual(TEXT("Empty hand: Correct reason"), R.Failure, EDominoTurnTimerFailure::InvalidTileCount);
	}

	// -------------------------------------------------------------------------
	// Greater than 7 tiles rejected
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 8, true);

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestFalse(TEXT(">7 tiles: Fails"), R.IsSuccess());
		TestEqual(TEXT(">7 tiles: Correct reason"), R.Failure, EDominoTurnTimerFailure::InvalidTileCount);
	}

	// -------------------------------------------------------------------------
	// Invalid tile rejected
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		Hands[0].Add(FDominoTile(5, 3));
		// Direct member assignment to bypass constructor ensureMsgf which would crash the test
		FDominoTile InvalidTile;
		InvalidTile.Left = -1;
		InvalidTile.Right = -1;
		Hands[0].Add(InvalidTile);

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, 0);
		TestFalse(TEXT("Invalid tile: Fails"), R.IsSuccess());
		TestEqual(TEXT("Invalid tile: Correct reason"), R.Failure, EDominoTurnTimerFailure::InvalidTileInHand);
	}

	// -------------------------------------------------------------------------
	// Board and Hands unchanged
	// -------------------------------------------------------------------------
	{
		FDominoBoard TestBoard = MakeBoard(5);
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 4, true);

		const int32 CountBefore = TestBoard.GetPlayedTileCount();
		const TArray<FDominoTile> HandBefore = Hands[0];

		FDominoTurnTimerRules::Evaluate(TestBoard, Hands, 0);

		TestEqual(TEXT("Mutation: Board count unchanged"), TestBoard.GetPlayedTileCount(), CountBefore);
		TestTrue(TEXT("Mutation: Hand unchanged"), Hands[0] == HandBefore);
	}

	// -------------------------------------------------------------------------
	// Malformed player index rejected
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeEmptyHands();
		PopulateHand(Hands[0], 4, true);

		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, Hands, -1);
		TestFalse(TEXT("Bad player index: Fails"), R.IsSuccess());
		TestEqual(TEXT("Bad player index: Correct reason"), R.Failure, EDominoTurnTimerFailure::InvalidPlayerIndex);
	}

	// -------------------------------------------------------------------------
	// Incorrect hand count rejected
	// -------------------------------------------------------------------------
	{
		TArray<TArray<FDominoTile>> BadHands;
		BadHands.SetNum(3);
		
		const FDominoTurnTimerResult R = FDominoTurnTimerRules::Evaluate(Board, BadHands, 0);
		TestFalse(TEXT("Bad hand count: Fails"), R.IsSuccess());
		TestEqual(TEXT("Bad hand count: Correct reason"), R.Failure, EDominoTurnTimerFailure::InvalidHandCount);
	}

	return true;
}
#endif
