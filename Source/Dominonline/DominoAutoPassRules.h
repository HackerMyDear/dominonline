// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoTurnState.h"
#include "DominoTurnTimerRules.h"

/** Why an auto-pass operation failed. */
enum class EDominoAutoPassFailure : uint8
{
	None = 0,
	InvalidPlayerIndex,
	NotCurrentPlayer,
	InvalidHandCount,
	InvalidTileCount,
	InvalidTileInHand,
	LegalMoveExists,
	TimeoutNotExpired,
	TurnPassFailed,
};

/** Explicit result of an auto-pass evaluation and execution. */
struct DOMINONLINE_API FDominoAutoPassResult
{
	EDominoAutoPassFailure Failure = EDominoAutoPassFailure::None;

	/** True if the player has no legal moves and is eligible for auto-pass. */
	bool bTimeoutEligible = false;

	/** True if the pass timeout expired and the pass was successfully executed. */
	bool bAutoPassExecuted = false;

	/** The acting player whose turn was passed. */
	int32 PlayerBeforePass = INDEX_NONE;

	/** The next player whose turn it is now (usually PlayerBeforePass + 1 % 4). */
	int32 PlayerAfterPass = INDEX_NONE;

	bool IsSuccess() const
	{
		return Failure == EDominoAutoPassFailure::None;
	}
};

/**
 * Pure-domain evaluator and executor for the auto-pass rule.
 *
 * This enforces the 5-second pass timeout. It only executes a pass if the
 * acting player is the current player, they have NO legal move, and the
 * caller confirms the 5-second pass timeout has expired.
 * Reuses FDominoTurnTimerRules for validation and FDominoTurnState for execution.
 */
struct DOMINONLINE_API FDominoAutoPassRules
{
	/**
	 * Evaluate eligibility and optionally execute an auto-pass.
	 * 
	 * @param TurnState           The current turn state (mutated only on success).
	 * @param Board               The current board state (read-only).
	 * @param AllHands            All player hands (read-only).
	 * @param ActingPlayerIndex   The player index attempting to auto-pass.
	 * @param bPassTimeoutExpired True if the 5-second pass timeout has expired.
	 */
	static FDominoAutoPassResult Execute(
		FDominoTurnState& TurnState,
		const FDominoBoard& Board,
		const TArray<TArray<FDominoTile>>& AllHands,
		int32 ActingPlayerIndex,
		bool bPassTimeoutExpired);
};
