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
	// Deterministic ranking is independent of seed, tile orientation and hand order.
	// -------------------------------------------------------------------------
	{
		struct FCase
		{
			FDominoTile BoardTile;
			bool bEmptyBoard;
			TArray<FDominoTile> Hand;
			int32 ExpectedIndex;
			EDominoBoardSide ExpectedSide;
		};
		const TArray<FCase> Cases = {
			{FDominoTile(1, 1), false, {FDominoTile(1, 2), FDominoTile(1, 3)}, 1, EDominoBoardSide::Left},
			{FDominoTile(0, 0), true, {FDominoTile(1, 5), FDominoTile(3, 3)}, 1, EDominoBoardSide::Left},
			{FDominoTile(1, 2), false, {FDominoTile(2, 5), FDominoTile(6, 1)}, 1, EDominoBoardSide::Left},
			{FDominoTile(0, 0), true, {FDominoTile(3, 3), FDominoTile(2, 6)}, 1, EDominoBoardSide::Left},
			{FDominoTile(1, 2), false, {FDominoTile(6, 6), FDominoTile(0, 1), FDominoTile(2, 6)}, 2, EDominoBoardSide::Right},
		};
		for (const FCase& Case : Cases)
		{
			for (int32 Seed = 0; Seed < 20; ++Seed)
			{
				for (int32 Reverse = 0; Reverse < 2; ++Reverse)
				{
					FDominoBoard Board;
					if (!Case.bEmptyBoard) Board.PlaceFirstTile(Case.BoardTile);
					TArray<TArray<FDominoTile>> Hands;
					Hands.SetNum(FDominoTurnState::PlayerCount);
					Hands[0] = Case.Hand;
					if (Reverse) Hands[0].Swap(0, Hands[0].Num() - 1);
					const FDominoTile ExpectedTile = Case.Hand[Case.ExpectedIndex];
					const int32 ExpectedIndex = Hands[0].IndexOfByKey(ExpectedTile);
					Hands[1].Add(FDominoTile(3, 4));
					Hands[2].Add(FDominoTile(4, 5));
					Hands[3].Add(FDominoTile(5, 6));
					FDominoTurnState TurnState;
					TurnState.Initialize(0);
					FRandomStream RandomStream(Seed);
					const int32 SeedBefore = RandomStream.GetCurrentSeed();
					const FDominoAutoMoveResult R = FDominoAutoMoveRules::Execute(TurnState, Board, Hands, 0, true, RandomStream);
					TestTrue(TEXT("Ranked timeout succeeds"), R.IsSuccess());
					TestEqual(TEXT("Ranked timeout selects expected tile"), R.SelectedTileIndex, ExpectedIndex);
					TestEqual(TEXT("Ranked timeout selects first legal side"), R.SelectedSide, Case.ExpectedSide);
					TestEqual(TEXT("Ranked timeout does not consume RNG"), RandomStream.GetCurrentSeed(), SeedBefore);
				}
			}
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
