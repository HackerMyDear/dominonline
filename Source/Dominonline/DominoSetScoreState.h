// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoHandOutcomeRules.h"

/** Why a hand outcome could not be applied to the current 101 set. */
enum class EDominoSetScoreFailure : uint8
{
	None = 0,
	SetAlreadyComplete,
	InvalidHandOutcome,
	InvalidOutcomeType,
	MissingWinningTeam,
	UnexpectedWinningTeam,
	UnexpectedAward,
	NegativeAward,
	NonPositiveWinningAward,
	InvalidWinningTeam,
	IntegerOverflow,
};

/** Explicit result and post-operation snapshot for one score application. */
struct DOMINONLINE_API FDominoSetScoreApplicationResult
{
	EDominoSetScoreFailure Failure = EDominoSetScoreFailure::None;
	bool bScoreApplied = false;
	int32 TeamAScore = 0;
	int32 TeamBScore = 0;
	bool bSetComplete = false;
	TOptional<EDominoTeam> WinningTeam;

	bool IsSuccess() const
	{
		return Failure == EDominoSetScoreFailure::None;
	}
};

/**
 * Pure-domain score state for one first-to-101 domino set.
 *
 * Only completed winning hand outcomes add points. This state intentionally
 * owns no tie carry, match wins, 101-0 rule, next-set flow, or start policy.
 */
struct DOMINONLINE_API FDominoSetScoreState
{
	static constexpr int32 TargetScore = 101;

	int32 GetTeamAScore() const;
	int32 GetTeamBScore() const;
	bool IsSetComplete() const;
	TOptional<EDominoTeam> GetWinningTeam() const;

	/** Validate and apply one immutable hand outcome. */
	FDominoSetScoreApplicationResult ApplyHandOutcome(
		const FDominoHandOutcome& HandOutcome);

	/** Restore only this set-score state to its initial values. */
	void Reset();

private:
	int32 TeamAScore = 0;
	int32 TeamBScore = 0;
	bool bSetComplete = false;
	TOptional<EDominoTeam> WinningTeam;

	FDominoSetScoreApplicationResult MakeResult(
		EDominoSetScoreFailure Failure,
		bool bScoreApplied = false) const;
};
