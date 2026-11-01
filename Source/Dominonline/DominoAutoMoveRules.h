// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoTurnState.h"
#include "DominoTieCarryState.h"
#include "Math/RandomStream.h"

/** Why an auto-move operation failed. */
enum class EDominoAutoMoveFailure : uint8
{
	None = 0,
	InvalidPlayerIndex,
	NotCurrentPlayer,
	InvalidHandCount,
	InvalidTileCount,
	InvalidTileInHand,
	TimeoutNotExpired,
	NoLegalMoves,
	TurnPlayFailed,
};

/** Explicit result of an auto-move evaluation and execution. */
struct DOMINONLINE_API FDominoAutoMoveResult
{
	EDominoAutoMoveFailure Failure = EDominoAutoMoveFailure::None;

	/** True if the player is the current player and has at least one legal move. */
	bool bTimeoutEligible = false;

	/** Total number of distinct legal move options available. */
	int32 LegalMoveOptionCount = 0;

	/** The index of the selected tile in the player's hand. */
	int32 SelectedTileIndex = INDEX_NONE;

	/** The side of the board the tile was played on. */
	EDominoBoardSide SelectedSide = EDominoBoardSide::Left;

	/** The player who executed the move. */
	int32 PlayerBeforeMove = INDEX_NONE;

	/** The next player to act. */
	int32 PlayerAfterMove = INDEX_NONE;

	/** True if the move was successfully played and the turn advanced. */
	bool bExecutionSucceeded = false;

	bool IsSuccess() const
	{
		return Failure == EDominoAutoMoveFailure::None;
	}
};

/**
 * Pure-domain evaluator and executor for the timeout auto-move rule.
 *
 * This enforces the normal turn timeout when a player has legal moves.
 * It randomly selects from all valid options (distinguishing tile and side)
 * using a caller-provided deterministic random stream.
 */
struct DOMINONLINE_API FDominoAutoMoveRules
{
	/**
	 * Evaluate eligibility and optionally execute a random auto-move.
	 *
	 * @param TurnState             The current turn state (mutated only on success).
	 * @param Board                 The current board state (mutated only on success).
	 * @param AllHands              All player hands (mutated only on success).
	 * @param ActingPlayerIndex     The player attempting the auto-move.
	 * @param bNormalTimeoutExpired True if the normal turn timer has expired.
	 * @param RandomStream          Deterministic RNG for selecting the move.
	 */
	static FDominoAutoMoveResult Execute(
		FDominoTurnState& TurnState,
		FDominoBoard& Board,
		TArray<TArray<FDominoTile>>& AllHands,
		int32 ActingPlayerIndex,
		bool bNormalTimeoutExpired,
		const FRandomStream& RandomStream);

	/**
	 * Execute a timeout move while filtering candidates through the active
	 * tie-carry immediate-lock rule. The caller's authoritative gate remains in
	 * place after selection as a final validation.
	 */
	static FDominoAutoMoveResult Execute(
		FDominoTurnState& TurnState,
		FDominoBoard& Board,
		TArray<TArray<FDominoTile>>& AllHands,
		int32 ActingPlayerIndex,
		bool bNormalTimeoutExpired,
		const FRandomStream& RandomStream,
		const FDominoTieCarryState& TieCarryState);
};
