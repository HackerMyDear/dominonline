// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoImmediateLockRules.h"

bool FDominoImmediateLockRules::IsValidPlayerIndex(int32 PlayerIndex)
{
	return PlayerIndex >= 0 && PlayerIndex < PlayerCount;
}

bool FDominoImmediateLockRules::WouldImmediatelyLock(
	const FDominoBoard& Board,
	const TArray<TArray<FDominoTile>>& AllHands,
	int32 CurrentPlayer,
	int32 HandTileIndex,
	EDominoBoardSide Side)
{
	// Work on copies — never mutate the caller's state.
	FDominoBoard BoardCopy = Board;
	TArray<TArray<FDominoTile>> HandsCopy = AllHands;

	// Place the candidate tile on the board copy.
	const FDominoTile CandidateTile = HandsCopy[CurrentPlayer][HandTileIndex];
	const FDominoBoardPlacementResult PlaceResult = BoardCopy.PlaceTile(CandidateTile, Side);
	if (!PlaceResult.IsSuccess())
	{
		// Should not happen when called after legality is confirmed, but be safe.
		return false;
	}

	// Remove the played tile from the current player's hand copy.
	HandsCopy[CurrentPlayer].RemoveAt(HandTileIndex);

	// Playing the last tile ends the hand as a normal win, never a lock.
	if (HandsCopy[CurrentPlayer].IsEmpty())
	{
		return false;
	}

	// A board is immediately locked when NO player has any legal move on it.
	for (int32 PlayerIdx = 0; PlayerIdx < PlayerCount; ++PlayerIdx)
	{
		if (BoardCopy.HasAnyLegalMove(HandsCopy[PlayerIdx]))
		{
			return false; // At least one player can still move.
		}
	}
	return true;
}

FDominoImmediateLockMoveResult FDominoImmediateLockRules::Evaluate(
	const FDominoBoard& Board,
	const TArray<TArray<FDominoTile>>& AllHands,
	int32 CurrentPlayer,
	const FDominoImmediateLockCandidate& Candidate,
	const FDominoTieCarryState& TieCarryState)
{
	FDominoImmediateLockMoveResult Result;

	// --- Validation ---
	if (!IsValidPlayerIndex(CurrentPlayer))
	{
		Result.Failure = EDominoImmediateLockFailure::InvalidPlayerIndex;
		return Result;
	}

	if (AllHands.Num() != PlayerCount)
	{
		Result.Failure = EDominoImmediateLockFailure::InvalidHandCount;
		return Result;
	}

	const TArray<FDominoTile>& CurrentHand = AllHands[CurrentPlayer];

	if (Candidate.HandTileIndex < 0 || Candidate.HandTileIndex >= CurrentHand.Num())
	{
		Result.Failure = EDominoImmediateLockFailure::InvalidTileIndex;
		return Result;
	}

	const FDominoTile CandidateTile = CurrentHand[Candidate.HandTileIndex];

	// Check normal board legality (read-only).
	if (!Board.CanPlace(CandidateTile, Candidate.Side))
	{
		Result.Failure = EDominoImmediateLockFailure::TileNotLegalOnBoard;
		return Result;
	}
	Result.bCandidateLegalOnBoard = true;

	// --- Pending-carry gate ---
	// When tie carry is inactive the rule never restricts any move.
	if (!TieCarryState.IsCarryActive())
	{
		Result.bCandidateAllowed = true;
		return Result;
	}

	// --- Candidate simulation ---
	Result.bCandidateImmediatelyLocks = WouldImmediatelyLock(
		Board, AllHands, CurrentPlayer, Candidate.HandTileIndex, Candidate.Side);

	if (!Result.bCandidateImmediatelyLocks)
	{
		// Candidate does not lock — always allowed.
		Result.bCandidateAllowed = true;
		return Result;
	}

	// --- Non-locking alternative detection ---
	// Iterate every tile in the current player's hand and every possible side
	// to find a legal move that does NOT immediately lock the board.
	bool bFoundNonLocking = false;

	const TArray<EDominoBoardSide> Sides = {EDominoBoardSide::Left, EDominoBoardSide::Right};

	for (int32 TileIdx = 0; TileIdx < CurrentHand.Num() && !bFoundNonLocking; ++TileIdx)
	{
		const FDominoTile& Tile = CurrentHand[TileIdx];
		for (EDominoBoardSide TestSide : Sides)
		{
			if (!Board.CanPlace(Tile, TestSide))
			{
				continue;
			}

			// Skip the candidate itself (same tile index AND same side).
			if (TileIdx == Candidate.HandTileIndex && TestSide == Candidate.Side)
			{
				continue;
			}

			// Legal alternative found. Does it lock immediately?
			if (!WouldImmediatelyLock(Board, AllHands, CurrentPlayer, TileIdx, TestSide))
			{
				bFoundNonLocking = true;
				break;
			}
		}
	}

	Result.bNonLockingAlternativeExists = bFoundNonLocking;

	if (bFoundNonLocking)
	{
		// Candidate locks and a non-locking alternative exists → forbidden.
		Result.bCandidateAllowed = false;
	}
	else
	{
		// Every legal move locks immediately → mandatory lock, candidate allowed.
		Result.bMandatoryLock = true;
		Result.bCandidateAllowed = true;
	}

	return Result;
}
