// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoBoard.h"
#include "DominoHandStartRules.h"

/** Why evaluation of the first-response redeal check failed. */
enum class EDominoFirstResponseFailure : uint8
{
	None = 0,
	BoardEmpty,
	InvalidOpeningPlayer,
	InvalidNextPlayer,
	InvalidHandCount,
	InvalidTileInHand,
};

/**
 * Explicit, immutable result of evaluating the special first-response redeal rule.
 *
 * The evaluator only answers whether a special redeal is required after the
 * opening tile has been played. It never mutates board, hands, or turn state.
 */
struct DOMINONLINE_API FDominoFirstResponseResult
{
	EDominoFirstResponseFailure Failure = EDominoFirstResponseFailure::None;

	/** Index in [0..3] of the player who must respond next. */
	int32 NextPlayerIndex = INDEX_NONE;

	/** Index in [0..3] of the next player's teammate. */
	int32 TeammatePlayerIndex = INDEX_NONE;

	/** Whether the next player has at least one legal move on the current board. */
	bool bNextPlayerHasLegalMove = false;

	/** Whether the teammate has at least one legal move on the current board. */
	bool bTeammateHasLegalMove = false;

	/**
	 * True when the mandatory-start exception suppressed what would otherwise
	 * be a special redeal (first hand of set started with mandatory double,
	 * and both next player and teammate are blocked).
	 */
	bool bMandatoryStartExceptionApplied = false;

	/** True when both the next player and teammate are blocked AND no exception applies. */
	bool bSpecialRedealRequired = false;

	bool IsSuccess() const
	{
		return Failure == EDominoFirstResponseFailure::None;
	}
};

/**
 * Pure-domain stateless evaluator for the special first-response redeal rule.
 *
 * After the opening tile of a hand is played the next player in turn order must
 * respond. If that player has no legal move, their teammate is also inspected.
 * Only when BOTH have no legal move is a special redeal required — except when
 * this is the first hand of a 101 set that started with the mandatory double,
 * in which case normal pass rules always continue.
 *
 * This type never mutates any of its inputs.
 */
struct DOMINONLINE_API FDominoFirstResponseRules
{
	static constexpr int32 PlayerCount = 4;

	/**
	 * Evaluate whether a special first-response redeal is required.
	 *
	 * @param Board          Board AFTER the opening tile has been placed (must be non-empty).
	 * @param Hands          Exactly 4 hands for players 0–3. The opening player's hand
	 *                       should already have the opening tile removed.
	 * @param OpeningPlayer  Index of the player who played the opening tile (0–3).
	 * @param HandStartState Current hand-start state (used to detect mandatory-double exception).
	 */
	static FDominoFirstResponseResult Evaluate(
		const FDominoBoard& Board,
		const TArray<TArray<FDominoTile>>& Hands,
		int32 OpeningPlayer,
		const FDominoHandStartState& HandStartState);

	/** Return the teammate index for a given player. Team A = {0,2}, Team B = {1,3}. */
	static int32 GetTeammate(int32 PlayerIndex);

	/** Return the next player index in clockwise turn order (wraps 3→0). */
	static int32 GetNextPlayer(int32 PlayerIndex);

private:
	static bool IsValidPlayerIndex(int32 PlayerIndex);
};
