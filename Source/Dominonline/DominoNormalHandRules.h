// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoLockRules.h"

/** Why normal-hand evaluation could not produce a valid result. */
enum class EDominoNormalHandFailure : uint8
{
	None = 0,
	InvalidPlayerHandCount,
	InvalidFinishingPlayer,
	InvalidTile,
};

/** Complete pure-domain result after a caller has successfully played a tile. */
struct DOMINONLINE_API FDominoNormalHandResult
{
	EDominoNormalHandFailure Failure = EDominoNormalHandFailure::None;
	bool bIsComplete = false;
	int32 FinishingPlayerIndex = INDEX_NONE;
	TOptional<EDominoTeam> WinningTeam;
	int32 LosingTeamResidualScore = 0;
	int32 BaseAward = 0;

	bool IsSuccess() const
	{
		return Failure == EDominoNormalHandFailure::None;
	}
};

/**
 * Pure-domain normal hand completion and base-award evaluation.
 *
 * The caller invokes this after a successful play has already removed the
 * played tile. This evaluator only reads the supplied hands and owns no board,
 * turn, tie-carry, accumulated score, or gameplay-object state.
 */
struct DOMINONLINE_API FDominoNormalHandRules
{
	static constexpr int32 PlayerCount = FDominoLockRules::PlayerCount;

	/** Evaluate whether the supplied player just emptied their hand. */
	static FDominoNormalHandResult Evaluate(
		const TArray<TArray<FDominoTile>>& PlayerHands,
		int32 FinishingPlayerIndex);
};
