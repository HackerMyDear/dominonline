// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoBoard.h"

/** Fixed team mapping for the four-player game. */
enum class EDominoTeam : uint8
{
	TeamA = 0,
	TeamB,
};

/** Why a hand or team residual-score calculation failed. */
enum class EDominoResidualScoreFailure : uint8
{
	None = 0,
	InvalidPlayerHandCount,
	InvalidTeam,
	InvalidTile,
};

/** Explicit residual-score calculation result. */
struct DOMINONLINE_API FDominoResidualScoreResult
{
	EDominoResidualScoreFailure Failure = EDominoResidualScoreFailure::None;
	int32 Score = 0;

	bool IsSuccess() const
	{
		return Failure == EDominoResidualScoreFailure::None;
	}
};

/** Valid outcomes of evaluating a non-empty board and four hands. */
enum class EDominoLockOutcome : uint8
{
	NotLocked = 0,
	TeamAWins,
	TeamBWins,
	Tie,
};

/** Why lock evaluation could not produce a valid result. */
enum class EDominoLockEvaluationFailure : uint8
{
	None = 0,
	BoardEmpty,
	InvalidPlayerHandCount,
	InvalidTile,
};

/** Complete pure-domain result for one lock evaluation. */
struct DOMINONLINE_API FDominoLockResult
{
	EDominoLockEvaluationFailure Failure = EDominoLockEvaluationFailure::None;
	bool bIsLocked = false;
	int32 TeamAScore = 0;
	int32 TeamBScore = 0;
	EDominoLockOutcome Outcome = EDominoLockOutcome::NotLocked;
	int32 AwardedPoints = 0;
	int32 TiePoolCandidate = 0;

	bool IsSuccess() const
	{
		return Failure == EDominoLockEvaluationFailure::None;
	}
};

/**
 * Pure-domain residual scoring and locked-hand evaluation.
 *
 * Team A is always players 0 and 2. Team B is always players 1 and 3.
 * This utility has no turn state, pass counter, accumulated set score,
 * pending tie points, networking, or gameplay-object dependencies.
 */
struct DOMINONLINE_API FDominoLockRules
{
	static constexpr int32 PlayerCount = 4;
	static constexpr int32 TeamAFirstPlayer = 0;
	static constexpr int32 TeamASecondPlayer = 2;
	static constexpr int32 TeamBFirstPlayer = 1;
	static constexpr int32 TeamBSecondPlayer = 3;

	/** Calculate one player's residual hand score, including the lone 0|0 rule. */
	static FDominoResidualScoreResult CalculateHandScore(
		const TArray<FDominoTile>& Hand);

	/** Calculate one team's residual score using the fixed player mapping. */
	static FDominoResidualScoreResult CalculateTeamScore(
		const TArray<TArray<FDominoTile>>& PlayerHands,
		EDominoTeam Team);

	/**
	 * Evaluate lock state and this hand's residual outcome.
	 * Requires a non-empty board and exactly four player hands.
	 */
	static FDominoLockResult EvaluateLock(
		const FDominoBoard& Board,
		const TArray<TArray<FDominoTile>>& PlayerHands);
};
