// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoBoard.h"
#include "DominoTieCarryState.h"

/** Why an immediate-lock evaluation failed. */
enum class EDominoImmediateLockFailure : uint8
{
	None = 0,
	InvalidPlayerIndex,
	InvalidTileIndex,
	TileNotLegalOnBoard,
	InvalidHandCount,
};

/**
 * A candidate move: a tile in the current player's hand and the side to place it on.
 */
struct DOMINONLINE_API FDominoImmediateLockCandidate
{
	/** Index into CurrentPlayerHand. */
	int32 HandTileIndex = INDEX_NONE;

	/** Which side of the board to place on. */
	EDominoBoardSide Side = EDominoBoardSide::Left;
};

/**
 * Result of evaluating one candidate move against the immediate-lock prevention rule.
 *
 * When pending tie carry is inactive this rule never forbids any move. When it is
 * active, placing a tile that would immediately lock the board is forbidden unless
 * every other legal move would also immediately lock the board (mandatory lock).
 */
struct DOMINONLINE_API FDominoImmediateLockMoveResult
{
	EDominoImmediateLockFailure Failure = EDominoImmediateLockFailure::None;

	/** True when the candidate tile+side is legal under normal board rules. */
	bool bCandidateLegalOnBoard = false;

	/** True when placing the candidate tile immediately locks the board. */
	bool bCandidateImmediatelyLocks = false;

	/**
	 * True when at least one other legal move exists that does NOT immediately
	 * lock the board. Only meaningful when bCandidateImmediatelyLocks == true.
	 */
	bool bNonLockingAlternativeExists = false;

	/**
	 * True when every legal move for the current player immediately locks the board.
	 * In this case the candidate is allowed even though it locks.
	 */
	bool bMandatoryLock = false;

	/**
	 * Whether the candidate move is allowed under the immediate-lock prevention rule.
	 * A move is forbidden only when:
	 *   - pending tie carry is active, AND
	 *   - the candidate immediately locks, AND
	 *   - a non-locking alternative exists.
	 */
	bool bCandidateAllowed = false;

	bool IsSuccess() const
	{
		return Failure == EDominoImmediateLockFailure::None;
	}
};

/**
 * Pure-domain stateless evaluator for the immediate-lock prevention rule.
 *
 * This evaluator operates on a temporary copy of the board to simulate the
 * immediate effect of placing a candidate tile. It never mutates the caller's
 * board, hands, or tie-carry state.
 */
struct DOMINONLINE_API FDominoImmediateLockRules
{
	static constexpr int32 PlayerCount = 4;

	/**
	 * Evaluate whether a candidate move is allowed under the immediate-lock
	 * prevention rule.
	 *
	 * @param Board            The current board (non-empty; candidate tile not yet placed).
	 * @param AllHands         All four player hands. The current player's hand must still
	 *                         contain the candidate tile.
	 * @param CurrentPlayer    Player index in [0..3].
	 * @param Candidate        The tile index and placement side being evaluated.
	 * @param TieCarryState    Current tie-carry state (read-only).
	 */
	static FDominoImmediateLockMoveResult Evaluate(
		const FDominoBoard& Board,
		const TArray<TArray<FDominoTile>>& AllHands,
		int32 CurrentPlayer,
		const FDominoImmediateLockCandidate& Candidate,
		const FDominoTieCarryState& TieCarryState);

private:
	static bool IsValidPlayerIndex(int32 PlayerIndex);

	/**
	 * Simulate placing Tile on Side of a copy of Board, then test whether the
	 * resulting board is immediately locked for ALL four players (given AllHands
	 * with the candidate tile already removed from CurrentPlayer's hand copy).
	 */
	static bool WouldImmediatelyLock(
		const FDominoBoard& Board,
		const TArray<TArray<FDominoTile>>& AllHands,
		int32 CurrentPlayer,
		int32 HandTileIndex,
		EDominoBoardSide Side);
};
