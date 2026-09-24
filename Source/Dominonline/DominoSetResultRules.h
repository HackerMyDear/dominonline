// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoSetScoreState.h"

/** Why a completed 101-set result could not be classified. */
enum class EDominoSetResultFailure : uint8
{
	None = 0,
	SetIncomplete,
	NegativeScore,
	MissingWinningTeam,
	InvalidWinningTeam,
	WinningTeamBelowTarget,
	BothTeamsReachedTarget,
};

/** Immutable classification of one completed 101 set. */
struct DOMINONLINE_API FDominoSetResult
{
	EDominoSetResultFailure Failure = EDominoSetResultFailure::None;
	bool bIsSetComplete = false;
	TOptional<EDominoTeam> WinningTeam;
	int32 TeamAScore = 0;
	int32 TeamBScore = 0;
	bool bIsSpecial101To0 = false;
	int32 MatchWinsAwarded = 0;

	bool IsSuccess() const
	{
		return Failure == EDominoSetResultFailure::None;
	}
};

/**
 * Pure-domain classifier for the completed result of one 101 set.
 *
 * This reads set-score data only. It does not mutate score state, award a
 * persistent match score, or advance any subsequent-set policy.
 */
struct DOMINONLINE_API FDominoSetResultRules
{
	/** Classify the current immutable state of one 101 set. */
	static FDominoSetResult Resolve(const FDominoSetScoreState& SetScoreState);

	/**
	 * Classify an explicit read-only score-state snapshot.
	 *
	 * This overload permits callers handling deserialized state to validate all
	 * invariants before treating it as a completed result.
	 */
	static FDominoSetResult Resolve(
		int32 TeamAScore,
		int32 TeamBScore,
		bool bIsSetComplete,
		TOptional<EDominoTeam> WinningTeam);
};
