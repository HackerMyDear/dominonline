// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoBoard.h"

/** Why a turn timer evaluation failed. */
enum class EDominoTurnTimerFailure : uint8
{
	None = 0,
	InvalidPlayerIndex,
	InvalidHandCount,
	InvalidTileCount,
	InvalidTileInHand,
};

/**
 * Result of evaluating the turn timer rules for a player.
 */
struct DOMINONLINE_API FDominoTurnTimerResult
{
	EDominoTurnTimerFailure Failure = EDominoTurnTimerFailure::None;

	/** Whether the player has any legal move on the current board. */
	bool bHasLegalMove = false;

	/** True if the normal turn timer (15s or 30s) applies. */
	bool bNormalTimerApplies = false;

	/** True if the fast pass timer (5s) applies due to having no legal move. */
	bool bPassTimerApplies = false;

	/** Resolved timer duration in seconds. */
	int32 DurationSeconds = 0;

	bool IsSuccess() const
	{
		return Failure == EDominoTurnTimerFailure::None;
	}
};

/**
 * Pure-domain stateless evaluator for turn timer duration.
 *
 * This evaluator only decides the length of the timer (15s, 30s, or 5s)
 * based on hand size and whether the player has a legal move. It does NOT
 * execute the timer or perform auto-passes.
 */
struct DOMINONLINE_API FDominoTurnTimerRules
{
	static constexpr int32 PlayerCount = 4;
	static constexpr int32 MaxHandSize = 7;

	static constexpr int32 DurationNormalFast = 15;
	static constexpr int32 DurationNormalSlow = 30;
	static constexpr int32 DurationPass = 5;
	static constexpr int32 DurationBlitzMove = 8;
	static constexpr int32 DurationBlitzPass = 3;

	/**
	 * Evaluate the required turn timer duration for the current player.
	 * 
	 * @param Board         Current board state.
	 * @param AllHands      All player hands (exactly 4 hands expected).
	 * @param CurrentPlayer The active player's index [0..3].
	 */
	static FDominoTurnTimerResult Evaluate(
		const FDominoBoard& Board,
		const TArray<TArray<FDominoTile>>& AllHands,
		int32 CurrentPlayer);

	/** Blitz (offline only): shortens a successful decision to 8 s for a move and 3 s for a pass. */
	static FDominoTurnTimerResult ApplyBlitz(const FDominoTurnTimerResult& Decision);
};
