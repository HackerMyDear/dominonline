// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoImmediateLockRules.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoImmediateLockTest,
	"Dominonline.DominoImmediateLock",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace DominoImmediateLockTestPrivate
{
	// Build a board that already has one tile so CanPlace works.
	// Open pip on both sides = OpenPip (a double).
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
		Hands.SetNum(FDominoImmediateLockRules::PlayerCount);
		return Hands;
	}

	// Build an inactive (zero) tie carry.
	FDominoTieCarryState MakeInactiveCarry()
	{
		FDominoTieCarryState State;
		return State; // PendingTiePoints == 0
	}

	// Build an active (non-zero) tie carry.
	FDominoTieCarryState MakeActiveCarry(int32 Points = 10)
	{
		FDominoTieCarryState State;
		State.ApplyTieCandidate(Points);
		return State;
	}
}

bool FDominoImmediateLockTest::RunTest(const FString& Parameters)
{
	using namespace DominoImmediateLockTestPrivate;

	// Board open pip = 5. Tiles matching pip 5 are playable.
	// Tile that CAN play on pip 5:    (5, 3)
	// Tile that CANNOT play on pip 5: (2, 4)
	const FDominoTile PlayableTile(5, 3);
	const FDominoTile UnplayableTile(2, 4);

	// -------------------------------------------------------------------------
	// Test 1: Pending inactive → normally legal candidate allowed regardless
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeEmptyHands();
		Hands[0].Add(PlayableTile);

		FDominoImmediateLockCandidate Cand;
		Cand.HandTileIndex = 0;
		Cand.Side = EDominoBoardSide::Left;

		const FDominoTieCarryState Carry = MakeInactiveCarry();
		const FDominoImmediateLockMoveResult R =
			FDominoImmediateLockRules::Evaluate(Board, Hands, 0, Cand, Carry);

		TestTrue(TEXT("InactiveCarry: succeeds"), R.IsSuccess());
		TestTrue(TEXT("InactiveCarry: candidate legal on board"), R.bCandidateLegalOnBoard);
		TestTrue(TEXT("InactiveCarry: candidate allowed"), R.bCandidateAllowed);
	}

	// -------------------------------------------------------------------------
	// Test 2: Active carry + candidate does not lock → allowed
	// -------------------------------------------------------------------------
	{
		// Board open pip = 5. Current player (0) has (5,3).
		// After playing, player 1 still has (5,2) → board not locked.
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeEmptyHands();
		Hands[0].Add(PlayableTile); // (5,3): after play open pip = 3 on that side
		Hands[1].Add(FDominoTile(3, 2)); // can play on pip 3

		FDominoImmediateLockCandidate Cand;
		Cand.HandTileIndex = 0;
		Cand.Side = EDominoBoardSide::Left;

		const FDominoTieCarryState Carry = MakeActiveCarry();
		const FDominoImmediateLockMoveResult R =
			FDominoImmediateLockRules::Evaluate(Board, Hands, 0, Cand, Carry);

		TestTrue(TEXT("ActiveNoLock: succeeds"), R.IsSuccess());
		TestTrue(TEXT("ActiveNoLock: candidate legal"), R.bCandidateLegalOnBoard);
		TestFalse(TEXT("ActiveNoLock: does not immediately lock"), R.bCandidateImmediatelyLocks);
		TestTrue(TEXT("ActiveNoLock: candidate allowed"), R.bCandidateAllowed);
	}

	// -------------------------------------------------------------------------
	// Test 3: Active carry + candidate locks + non-locking alternative exists → forbidden
	// -------------------------------------------------------------------------
	{
		// Board: left pip=1, right pip=6 (PlaceFirstTile(1,6)).
		// Player 0 has (1,3) [idx 0] and (1,5) [idx 1].
		// Play (1,3) Left → pips become {3, 6}. Player 0 has (1,5) remaining.
		//   (1,5) does NOT match pip 3 or pip 6. Players 1-3 empty. → LOCKED.
		// Play (1,5) Left → pips become {5, 6}. Player 1 has (5,4) → matches pip 5. → NOT locked.
		// Candidate index 0 (locks) should be FORBIDDEN.
		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(1, 6));
		auto Hands = MakeEmptyHands();
		Hands[0].Add(FDominoTile(1, 3)); // index 0 — locks
		Hands[0].Add(FDominoTile(1, 5)); // index 1 — does NOT lock
		Hands[1].Add(FDominoTile(5, 4)); // matches pip 5 after index 1 played Left

		FDominoImmediateLockCandidate Cand;
		Cand.HandTileIndex = 0;
		Cand.Side = EDominoBoardSide::Left;

		const FDominoTieCarryState Carry = MakeActiveCarry();
		const FDominoImmediateLockMoveResult R =
			FDominoImmediateLockRules::Evaluate(Board, Hands, 0, Cand, Carry);

		TestTrue(TEXT("Forbidden: succeeds"), R.IsSuccess());
		TestTrue(TEXT("Forbidden: candidate legal"), R.bCandidateLegalOnBoard);
		TestTrue(TEXT("Forbidden: candidate locks"), R.bCandidateImmediatelyLocks);
		TestTrue(TEXT("Forbidden: non-locking alternative exists"), R.bNonLockingAlternativeExists);
		TestFalse(TEXT("Forbidden: candidate NOT allowed"), R.bCandidateAllowed);
		TestFalse(TEXT("Forbidden: not mandatory"), R.bMandatoryLock);
	}

	// -------------------------------------------------------------------------
	// Test 4: Active carry + candidate locks + ALL alternatives also lock → mandatory, allowed
	// -------------------------------------------------------------------------
	{
		// Board: left pip=1, right pip=6 (PlaceFirstTile(1,6)).
		// Player 0 has (1,3) [idx 0] and (1,4) [idx 1].
		// Play (1,3) Left → pips {3,6}. Player 0 has (1,4). No match for 3 or 6. Others empty. LOCKED.
		// Play (1,4) Left → pips {4,6}. Player 0 has (1,3). No match for 4 or 6. Others empty. LOCKED.
		// Right side for either tile: right is pip 6; (1,3) and (1,4) don't match 6 → illegal.
		// → All legal moves lock → mandatory lock.
		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(1, 6));
		auto Hands = MakeEmptyHands();
		Hands[0].Add(FDominoTile(1, 3)); // index 0 — locks
		Hands[0].Add(FDominoTile(1, 4)); // index 1 — also locks

		FDominoImmediateLockCandidate Cand;
		Cand.HandTileIndex = 0;
		Cand.Side = EDominoBoardSide::Left;

		const FDominoTieCarryState Carry = MakeActiveCarry();
		const FDominoImmediateLockMoveResult R =
			FDominoImmediateLockRules::Evaluate(Board, Hands, 0, Cand, Carry);

		TestTrue(TEXT("MandatoryLock: succeeds"), R.IsSuccess());
		TestTrue(TEXT("MandatoryLock: candidate locks"), R.bCandidateImmediatelyLocks);
		TestFalse(TEXT("MandatoryLock: no non-locking alternative"), R.bNonLockingAlternativeExists);
		TestTrue(TEXT("MandatoryLock: mandatory lock"), R.bMandatoryLock);
		TestTrue(TEXT("MandatoryLock: candidate allowed"), R.bCandidateAllowed);
	}

	// -------------------------------------------------------------------------
	// Test 5: Illegal candidate (pip mismatch) → TileNotLegalOnBoard failure
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeEmptyHands();
		Hands[0].Add(UnplayableTile); // (2,4) — doesn't match pip 5

		FDominoImmediateLockCandidate Cand;
		Cand.HandTileIndex = 0;
		Cand.Side = EDominoBoardSide::Left;

		const FDominoTieCarryState Carry = MakeActiveCarry();
		const FDominoImmediateLockMoveResult R =
			FDominoImmediateLockRules::Evaluate(Board, Hands, 0, Cand, Carry);

		TestFalse(TEXT("IllegalTile: fails"), R.IsSuccess());
		TestEqual(TEXT("IllegalTile: correct failure reason"),
			R.Failure, EDominoImmediateLockFailure::TileNotLegalOnBoard);
		TestFalse(TEXT("IllegalTile: not allowed"), R.bCandidateAllowed);
	}

	// -------------------------------------------------------------------------
	// Test 6: Both Left and Right sides handled correctly
	// -------------------------------------------------------------------------
	{
		// Board has pip 5 on both sides (opened with 5|5).
		// Player 0 has (5,3). Left side: after play pip 3 on left, 5 on right.
		// Right side: after play pip 5 on left, 3 on right.
		// Player 1 has (5,2) → can play on pip 5 but not pip 3.
		// So Left placement locks immediately (only pip 3 open + nobody has pip 3).
		// Right placement does NOT lock (pip 5 still open, player 1 can play).
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeEmptyHands();
		Hands[0].Add(FDominoTile(5, 3));
		Hands[1].Add(FDominoTile(5, 2)); // matches pip 5 (right side after placing (5,3) on Left)

		// Candidate: play (5,3) on Left → exposes pip 3 on left, pip 5 on right
		//   Player 1 can play (5,2) on right → NOT locked.
		FDominoImmediateLockCandidate CandLeft;
		CandLeft.HandTileIndex = 0;
		CandLeft.Side = EDominoBoardSide::Left;

		const FDominoTieCarryState Carry = MakeActiveCarry();
		const FDominoImmediateLockMoveResult RL =
			FDominoImmediateLockRules::Evaluate(Board, Hands, 0, CandLeft, Carry);
		TestTrue(TEXT("SideL: succeeds"), RL.IsSuccess());
		TestFalse(TEXT("SideL: does not lock (pip 5 still open for player 1)"), RL.bCandidateImmediatelyLocks);
		TestTrue(TEXT("SideL: allowed"), RL.bCandidateAllowed);

		// Candidate: play (5,3) on Right → exposes pip 5 on left, pip 3 on right
		//   Player 1 has (5,2) → can play on pip 5 (left side) → NOT locked.
		FDominoImmediateLockCandidate CandRight;
		CandRight.HandTileIndex = 0;
		CandRight.Side = EDominoBoardSide::Right;

		const FDominoImmediateLockMoveResult RR =
			FDominoImmediateLockRules::Evaluate(Board, Hands, 0, CandRight, Carry);
		TestTrue(TEXT("SideR: succeeds"), RR.IsSuccess());
		TestFalse(TEXT("SideR: does not lock"), RR.bCandidateImmediatelyLocks);
		TestTrue(TEXT("SideR: allowed"), RR.bCandidateAllowed);
	}

	// -------------------------------------------------------------------------
	// Test 7: Evaluation only checks immediate lock (not future turns)
	// -------------------------------------------------------------------------
	{
		// After the candidate is placed, another player has exactly ONE tile that
		// matches. That move would itself lock the board on the next turn, but
		// this evaluator only checks the immediate result.
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeEmptyHands();
		Hands[0].Add(FDominoTile(5, 3)); // player 0 plays this
		// Player 1's only tile matches the resulting pip 3.
		// After player 1 plays (3,4), nobody can play on pip 4 → locks on turn 2.
		Hands[1].Add(FDominoTile(3, 4));

		FDominoImmediateLockCandidate Cand;
		Cand.HandTileIndex = 0;
		Cand.Side = EDominoBoardSide::Left;

		const FDominoTieCarryState Carry = MakeActiveCarry();
		const FDominoImmediateLockMoveResult R =
			FDominoImmediateLockRules::Evaluate(Board, Hands, 0, Cand, Carry);

		// Immediately after placing (5,3), player 1 can still play → NOT locked.
		TestTrue(TEXT("ImmediateOnly: succeeds"), R.IsSuccess());
		TestFalse(TEXT("ImmediateOnly: does not immediately lock"), R.bCandidateImmediatelyLocks);
		TestTrue(TEXT("ImmediateOnly: candidate allowed"), R.bCandidateAllowed);
	}

	// -------------------------------------------------------------------------
	// Test 8: Hands, board, and tie carry unchanged after evaluation
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeEmptyHands();
		Hands[0].Add(PlayableTile);
		Hands[1].Add(FDominoTile(3, 2));

		const int32 BoardCountBefore = Board.GetPlayedTileCount();
		const int32 LeftPipBefore    = Board.GetLeftOpenPip();
		const int32 RightPipBefore   = Board.GetRightOpenPip();
		const TArray<FDominoTile> Hand0Before = Hands[0];
		const TArray<FDominoTile> Hand1Before = Hands[1];

		FDominoTieCarryState Carry = MakeActiveCarry(15);
		const int32 CarryBefore = Carry.GetPendingTiePoints();

		FDominoImmediateLockCandidate Cand;
		Cand.HandTileIndex = 0;
		Cand.Side = EDominoBoardSide::Left;

		FDominoImmediateLockRules::Evaluate(Board, Hands, 0, Cand, Carry);

		TestEqual(TEXT("Mutation: board tile count unchanged"), Board.GetPlayedTileCount(), BoardCountBefore);
		TestEqual(TEXT("Mutation: board left pip unchanged"),  Board.GetLeftOpenPip(), LeftPipBefore);
		TestEqual(TEXT("Mutation: board right pip unchanged"), Board.GetRightOpenPip(), RightPipBefore);
		TestTrue(TEXT("Mutation: hand 0 unchanged"), Hands[0] == Hand0Before);
		TestTrue(TEXT("Mutation: hand 1 unchanged"), Hands[1] == Hand1Before);
		TestEqual(TEXT("Mutation: tie carry unchanged"), Carry.GetPendingTiePoints(), CarryBefore);
	}

	// -------------------------------------------------------------------------
	// Test 9: Malformed player index rejected
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeEmptyHands();
		FDominoImmediateLockCandidate Cand;
		Cand.HandTileIndex = 0;
		Cand.Side = EDominoBoardSide::Left;
		const FDominoTieCarryState Carry = MakeActiveCarry();

		const FDominoImmediateLockMoveResult R =
			FDominoImmediateLockRules::Evaluate(Board, Hands, 7, Cand, Carry);
		TestFalse(TEXT("BadPlayer: fails"), R.IsSuccess());
		TestEqual(TEXT("BadPlayer: correct reason"), R.Failure, EDominoImmediateLockFailure::InvalidPlayerIndex);
	}

	// -------------------------------------------------------------------------
	// Test 10: Invalid tile index rejected
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		auto Hands = MakeEmptyHands();
		// Hand is empty; index 0 is out of range.
		FDominoImmediateLockCandidate Cand;
		Cand.HandTileIndex = 0;
		Cand.Side = EDominoBoardSide::Left;
		const FDominoTieCarryState Carry = MakeActiveCarry();

		const FDominoImmediateLockMoveResult R =
			FDominoImmediateLockRules::Evaluate(Board, Hands, 0, Cand, Carry);
		TestFalse(TEXT("BadTileIdx: fails"), R.IsSuccess());
		TestEqual(TEXT("BadTileIdx: correct reason"), R.Failure, EDominoImmediateLockFailure::InvalidTileIndex);
	}

	// -------------------------------------------------------------------------
	// Test 11: Invalid hand count rejected
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeBoard(5);
		TArray<TArray<FDominoTile>> BadHands;
		BadHands.SetNum(3); // wrong count
		FDominoImmediateLockCandidate Cand;
		Cand.HandTileIndex = 0;
		Cand.Side = EDominoBoardSide::Left;
		const FDominoTieCarryState Carry = MakeActiveCarry();

		const FDominoImmediateLockMoveResult R =
			FDominoImmediateLockRules::Evaluate(Board, BadHands, 0, Cand, Carry);
		TestFalse(TEXT("BadHandCount: fails"), R.IsSuccess());
		TestEqual(TEXT("BadHandCount: correct reason"), R.Failure, EDominoImmediateLockFailure::InvalidHandCount);
	}

	return true;
}
#endif
