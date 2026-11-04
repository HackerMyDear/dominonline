// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoAutoMoveRules.h"
#include "DominoImmediateLockRules.h"
#include "Misc/AutomationTest.h"
#include "Math/RandomStream.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoAutoMoveTest,
	"Dominonline.DominoAutoMove",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace DominoAutoMoveTestPrivate
{
	FDominoBoard MakeBoard(int32 OpenPip)
	{
		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(OpenPip, OpenPip));
		return Board;
	}

	TArray<TArray<FDominoTile>> MakeHands(bool bPlayer0HasLegalMoves, bool bAddMultipleOptions = false)
	{
		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(FDominoTurnState::PlayerCount);

		// Board pip is 5.
		const FDominoTile UnplayableTile(2, 4);

		if (bPlayer0HasLegalMoves)
		{
			if (bAddMultipleOptions)
			{
				// (5,3) can be played Left or Right.
				Hands[0].Add(FDominoTile(5, 3));
				// (5,4) can be played Left or Right.
				Hands[0].Add(FDominoTile(5, 4));
			}
			else
			{
				Hands[0].Add(FDominoTile(5, 3));
			}
		}
		else
		{
			Hands[0].Add(UnplayableTile);
		}

		Hands[1].Add(UnplayableTile);
		Hands[2].Add(UnplayableTile);
		Hands[3].Add(UnplayableTile);

		return Hands;
	}
}

bool FDominoAutoMoveTest::RunTest(const FString& Parameters)
{
	using namespace DominoAutoMoveTestPrivate;

	// -------------------------------------------------------------------------
	// legal move + timeout expired => auto-move succeeds
	// successful auto-move removes exactly one tile
	// successful auto-move advances turn exactly once
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeHands(true);
		FDominoTurnState TurnState;
		TurnState.Initialize(0);

		FRandomStream RandomStream(42);

		const int32 TilesBefore = Hands[0].Num();

		const FDominoAutoMoveResult R = FDominoAutoMoveRules::Execute(TurnState, Board, Hands, 0, true, RandomStream);

		TestTrue(TEXT("Valid AutoMove: Success"), R.IsSuccess());
		TestTrue(TEXT("Valid AutoMove: Timeout eligible"), R.bTimeoutEligible);
		TestTrue(TEXT("Valid AutoMove: Executed"), R.bExecutionSucceeded);
		TestEqual(TEXT("Valid AutoMove: Player before was 0"), R.PlayerBeforeMove, 0);
		TestEqual(TEXT("Valid AutoMove: Player after is 1"), R.PlayerAfterMove, 1);
		TestEqual(TEXT("Valid AutoMove: Removes exactly one tile"), Hands[0].Num(), TilesBefore - 1);
		TestEqual(TEXT("Valid AutoMove: TurnState reflects next player"), TurnState.GetCurrentPlayerIndex(), 1);
		// Selected move is legal on 5|5 board.
		TestTrue(TEXT("Valid AutoMove: Selected move is left or right"), R.SelectedSide == EDominoBoardSide::Left || R.SelectedSide == EDominoBoardSide::Right);
	}

	// -------------------------------------------------------------------------
	// wrap 3 -> 0
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeHands(true);
		// Swap hand 0 to hand 3
		Hands[3] = Hands[0];
		Hands[0].Empty();
		Hands[0].Add(FDominoTile(2, 4));

		FDominoTurnState TurnState;
		TurnState.Initialize(3);

		FRandomStream RandomStream(42);

		const FDominoAutoMoveResult R = FDominoAutoMoveRules::Execute(TurnState, Board, Hands, 3, true, RandomStream);

		TestTrue(TEXT("Wrap AutoMove: Success"), R.IsSuccess());
		TestEqual(TEXT("Wrap AutoMove: Player before was 3"), R.PlayerBeforeMove, 3);
		TestEqual(TEXT("Wrap AutoMove: Player after is 0"), R.PlayerAfterMove, 0);
	}

	// -------------------------------------------------------------------------
	// timeout not expired => rejected/no mutation
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeHands(true);
		FDominoTurnState TurnState;
		TurnState.Initialize(0);

		FRandomStream RandomStream(42);
		const int32 BoardTilesBefore = Board.GetPlayedTileCount();

		// Timeout NOT expired
		const FDominoAutoMoveResult R = FDominoAutoMoveRules::Execute(TurnState, Board, Hands, 0, false, RandomStream);

		TestFalse(TEXT("TimeoutNotExpired: Fails"), R.IsSuccess());
		TestEqual(TEXT("TimeoutNotExpired: Reason"), R.Failure, EDominoAutoMoveFailure::TimeoutNotExpired);
		TestFalse(TEXT("TimeoutNotExpired: Not executed"), R.bExecutionSucceeded);
		TestEqual(TEXT("TimeoutNotExpired: Board unchanged"), Board.GetPlayedTileCount(), BoardTilesBefore);
		TestEqual(TEXT("TimeoutNotExpired: Turn unchanged"), TurnState.GetCurrentPlayerIndex(), 0);
	}

	// -------------------------------------------------------------------------
	// no legal moves => rejected/no mutation
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeHands(false); // No legal moves
		FDominoTurnState TurnState;
		TurnState.Initialize(0);

		FRandomStream RandomStream(42);
		const int32 BoardTilesBefore = Board.GetPlayedTileCount();

		const FDominoAutoMoveResult R = FDominoAutoMoveRules::Execute(TurnState, Board, Hands, 0, true, RandomStream);

		TestFalse(TEXT("NoLegalMoves: Fails"), R.IsSuccess());
		TestEqual(TEXT("NoLegalMoves: Reason"), R.Failure, EDominoAutoMoveFailure::NoLegalMoves);
		TestFalse(TEXT("NoLegalMoves: Not executed"), R.bExecutionSucceeded);
		TestEqual(TEXT("NoLegalMoves: Board unchanged"), Board.GetPlayedTileCount(), BoardTilesBefore);
	}

	// -------------------------------------------------------------------------
	// non-current player => rejected/no mutation
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeHands(true);
		FDominoTurnState TurnState;
		TurnState.Initialize(1); // Turn is Player 1

		FRandomStream RandomStream(42);
		const int32 BoardTilesBefore = Board.GetPlayedTileCount();

		// Player 0 tries
		const FDominoAutoMoveResult R = FDominoAutoMoveRules::Execute(TurnState, Board, Hands, 0, true, RandomStream);

		TestFalse(TEXT("NonCurrentPlayer: Fails"), R.IsSuccess());
		TestEqual(TEXT("NonCurrentPlayer: Reason"), R.Failure, EDominoAutoMoveFailure::NotCurrentPlayer);
		TestFalse(TEXT("NonCurrentPlayer: Not executed"), R.bExecutionSucceeded);
		TestEqual(TEXT("NonCurrentPlayer: Board unchanged"), Board.GetPlayedTileCount(), BoardTilesBefore);
	}

	// -------------------------------------------------------------------------
	// Random Selection Tests
	// two or more legal tiles are eligible
	// same tile legal on both sides produces two distinct options
	// deterministic seed -> deterministic option
	// different seeds -> different options
	// -------------------------------------------------------------------------
	{
		// Board 5|5. Hand has (5,3) and (5,4).
		// (5,3) Left, (5,3) Right, (5,4) Left, (5,4) Right => 4 distinct options.
		
		int32 Tile0LeftCount = 0;
		int32 Tile0RightCount = 0;
		int32 Tile1LeftCount = 0;
		int32 Tile1RightCount = 0;

		// We will test 10 different seeds and accumulate hits to prove it uses the RNG
		// to select from all 4 options, without bias/heuristics masking options.
		for (int32 Seed = 0; Seed < 20; ++Seed)
		{
			FDominoBoard Board = MakeBoard(5);
			auto Hands = MakeHands(true, true);
			FDominoTurnState TurnState;
			TurnState.Initialize(0);

			FRandomStream RandomStream(Seed);

			const FDominoAutoMoveResult R = FDominoAutoMoveRules::Execute(TurnState, Board, Hands, 0, true, RandomStream);

			if (R.IsSuccess())
			{
				// The result returns the selected tile index *before* removal, so it matches Hands[0] original index.
				if (R.SelectedTileIndex == 0 && R.SelectedSide == EDominoBoardSide::Left) Tile0LeftCount++;
				if (R.SelectedTileIndex == 0 && R.SelectedSide == EDominoBoardSide::Right) Tile0RightCount++;
				if (R.SelectedTileIndex == 1 && R.SelectedSide == EDominoBoardSide::Left) Tile1LeftCount++;
				if (R.SelectedTileIndex == 1 && R.SelectedSide == EDominoBoardSide::Right) Tile1RightCount++;
			}
		}

		// At least one of each should have been selected over 20 random seeds if it's truly uniform.
		TestTrue(TEXT("RandomSelection: (5,3) Left was selected"), Tile0LeftCount > 0);
		TestTrue(TEXT("RandomSelection: (5,3) Right was selected"), Tile0RightCount > 0);
		TestTrue(TEXT("RandomSelection: (5,4) Left was selected"), Tile1LeftCount > 0);
		TestTrue(TEXT("RandomSelection: (5,4) Right was selected"), Tile1RightCount > 0);

		// Test deterministic behavior explicitly.
		{
			FDominoBoard BoardA = MakeBoard(5);
			auto HandsA = MakeHands(true, true);
			FDominoTurnState TurnStateA;
			TurnStateA.Initialize(0);
			FRandomStream RandomStreamA(999);
			const FDominoAutoMoveResult RA = FDominoAutoMoveRules::Execute(TurnStateA, BoardA, HandsA, 0, true, RandomStreamA);

			FDominoBoard BoardB = MakeBoard(5);
			auto HandsB = MakeHands(true, true);
			FDominoTurnState TurnStateB;
			TurnStateB.Initialize(0);
			FRandomStream RandomStreamB(999);
			const FDominoAutoMoveResult RB = FDominoAutoMoveRules::Execute(TurnStateB, BoardB, HandsB, 0, true, RandomStreamB);

			TestTrue(TEXT("Deterministic: Same seed produces same execution result"), RA.IsSuccess() && RB.IsSuccess());
			TestEqual(TEXT("Deterministic: Same seed produces same tile"), RA.SelectedTileIndex, RB.SelectedTileIndex);
			TestEqual(TEXT("Deterministic: Same seed produces same side"), RA.SelectedSide, RB.SelectedSide);
		}
	}

	// -------------------------------------------------------------------------
	// invalid tile rejected
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeHands(false);
		// Force an invalid tile
		FDominoTile InvalidTile;
		InvalidTile.Left = -1;
		InvalidTile.Right = -1;
		Hands[0][0] = InvalidTile;

		FDominoTurnState TurnState;
		TurnState.Initialize(0);

		FRandomStream RandomStream(42);

		const FDominoAutoMoveResult R = FDominoAutoMoveRules::Execute(TurnState, Board, Hands, 0, true, RandomStream);

		TestFalse(TEXT("InvalidTile: Fails"), R.IsSuccess());
		TestEqual(TEXT("InvalidTile: Reason"), R.Failure, EDominoAutoMoveFailure::InvalidTileInHand);
	}

	// -------------------------------------------------------------------------
	// active tie carry filters a forbidden locking timeout choice
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(1, 2));
		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(FDominoTurnState::PlayerCount);
		Hands[0] = {FDominoTile(1, 3), FDominoTile(1, 4)};
		Hands[1].Add(FDominoTile(3, 5));
		Hands[2].Add(FDominoTile(5, 6));
		Hands[3].Add(FDominoTile(0, 0));
		FDominoTieCarryState Carry;
		Carry.ApplyTieCandidate(12);
		FDominoTurnState TurnState;
		TurnState.Initialize(0);
		FRandomStream RandomStream(0);

		const FDominoAutoMoveResult R = FDominoAutoMoveRules::Execute(
			TurnState, Board, Hands, 0, true, RandomStream, Carry);
		TestTrue(TEXT("Tie-carry timeout chooses a permitted move"), R.IsSuccess());
		TestEqual(TEXT("Only the non-locking tile remains eligible"), R.LegalMoveOptionCount, 1);
		TestEqual(TEXT("The locking alternative is filtered out"), R.SelectedTileIndex, 0);
		FDominoImmediateLockCandidate Candidate;
		Candidate.HandTileIndex = R.SelectedTileIndex;
		Candidate.Side = R.SelectedSide;
		FDominoBoard GateBoard;
		GateBoard.PlaceFirstTile(FDominoTile(1, 2));
		TArray<TArray<FDominoTile>> GateHands;
		GateHands.SetNum(FDominoTurnState::PlayerCount);
		GateHands[0] = {FDominoTile(1, 3), FDominoTile(1, 4)};
		GateHands[1].Add(FDominoTile(3, 5));
		GateHands[2].Add(FDominoTile(5, 6));
		GateHands[3].Add(FDominoTile(0, 0));
		const FDominoImmediateLockMoveResult Gate = FDominoImmediateLockRules::Evaluate(
			GateBoard, GateHands, 0, Candidate, Carry);
		TestTrue(TEXT("Selected timeout move passes authoritative tie gate"), Gate.IsSuccess() && Gate.bCandidateAllowed);
		FDominoImmediateLockCandidate ForbiddenCandidate;
		ForbiddenCandidate.HandTileIndex = 1;
		ForbiddenCandidate.Side = EDominoBoardSide::Left;
		const FDominoImmediateLockMoveResult Forbidden = FDominoImmediateLockRules::Evaluate(
			GateBoard, GateHands, 0, ForbiddenCandidate, Carry);
		TestTrue(TEXT("Fixture reproduces an unnecessary immediate lock"), Forbidden.IsSuccess() && Forbidden.bCandidateImmediatelyLocks);
		TestFalse(TEXT("Existing non-locking move makes that timeout choice forbidden"), Forbidden.bCandidateAllowed);
	}

	return true;
}
#endif
