// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoSetResultRules.h"

/** Why a set result could not be applied to the current match. */
enum class EDominoMatchStateFailure : uint8
{
	None = 0,
	MatchAlreadyComplete,
	SetResultNotSuccessful,
	MissingWinningTeam,
	InvalidWinningTeam,
	InvalidMatchWinsAwarded,
};

/** Why a Reset() call was rejected. */
enum class EDominoMatchResetFailure : uint8
{
	None = 0,
	InvalidTarget,
};

/** Why an accepted match-extension request was rejected. */
enum class EDominoMatchExtensionFailure : uint8
{
	None = 0,
	ExtensionNotEligible,
	TargetOverflow,
};

/** Explicit result snapshot returned after ApplySetResult(). */
struct DOMINONLINE_API FDominoMatchApplicationResult
{
	EDominoMatchStateFailure Failure = EDominoMatchStateFailure::None;
	bool bWinsApplied = false;
	int32 TeamAMatchWins = 0;
	int32 TeamBMatchWins = 0;
	bool bMatchComplete = false;
	TOptional<EDominoTeam> WinningTeam;

	bool IsSuccess() const
	{
		return Failure == EDominoMatchStateFailure::None;
	}
};

/** Explicit result returned by Reset(). */
struct DOMINONLINE_API FDominoMatchResetResult
{
	EDominoMatchResetFailure Failure = EDominoMatchResetFailure::None;

	bool IsSuccess() const
	{
		return Failure == EDominoMatchResetFailure::None;
	}
};

/** Explicit result returned by ExtendTargetByOne(). */
struct DOMINONLINE_API FDominoMatchExtensionResult
{
	EDominoMatchExtensionFailure Failure = EDominoMatchExtensionFailure::None;
	bool bTargetChanged = false;
	int32 TargetMatchWins = 0;

	bool IsSuccess() const
	{
		return Failure == EDominoMatchExtensionFailure::None;
	}
};

/**
 * Pure-domain persistent match score state for one 101 Domino match.
 *
 * Tracks Team A and Team B match-win counts, the target number of match wins
 * required to win the match, whether the match is complete, and which team
 * won. Initial/reset target values are limited to 3, 5, and 6. The default
 * target is 6. An active match at the exact tied near-target score can be
 * extended by one without resetting its score.
 *
 * Match wins accumulate via ApplySetResult(), which consumes a completed
 * FDominoSetResult. Normal set wins award 1 match win; the 101-to-0 special
 * win awards 2. Match wins are clamped so that neither team ever exceeds the
 * target. The match ends immediately when a team reaches the target.
 *
 * This type does not own set-score state, hand evaluation, networking, UI,
 * timers, turn management, extension voting, or next-set orchestration.
 */
struct DOMINONLINE_API FDominoMatchState
{
	/** Valid target match-win values. 1 is the computer menu's quick one-set match (DominoMatchOptions). */
	static constexpr int32 ValidTargets[] = {1, 3, 5, 6};

	/** Default target match wins when constructed without an explicit target. */
	static constexpr int32 DefaultTarget = 6;

	// -------------------------------------------------------------------------
	// Accessors
	// -------------------------------------------------------------------------

	int32 GetTeamAMatchWins() const;
	int32 GetTeamBMatchWins() const;
	int32 GetTargetMatchWins() const;
	bool IsMatchComplete() const;
	TOptional<EDominoTeam> GetWinningTeam() const;

	// -------------------------------------------------------------------------
	// Mutation
	// -------------------------------------------------------------------------

	/**
	 * Apply a completed, successful FDominoSetResult to this match.
	 *
	 * The set result must be successful and must carry a valid winning team and
	 * a MatchWinsAwarded value of exactly 1 or 2. Match wins are added only to
	 * the winning team and are clamped to the target. Returns a snapshot of the
	 * match state after the operation. The input FDominoSetResult is not mutated.
	 */
	FDominoMatchApplicationResult ApplySetResult(const FDominoSetResult& SetResult);

	/**
	 * Reset this match state and set a new target.
	 *
	 * Clears all match wins, the winning team, and the completion flag, then
	 * installs the requested target. Rejects invalid targets without mutation.
	 */
	FDominoMatchResetResult Reset(int32 NewTarget = DefaultTarget);

	/** Whether the active score is tied at exactly one win below the target. */
	bool CanExtendTargetByOne() const;

	/**
	 * Increase the active target by exactly one at an eligible near-target tie.
	 * Existing match wins are preserved. Invalid requests do not mutate state.
	 */
	FDominoMatchExtensionResult ExtendTargetByOne();

private:
	int32 TeamAMatchWins = 0;
	int32 TeamBMatchWins = 0;
	int32 TargetMatchWins = DefaultTarget;
	bool bMatchComplete = false;
	TOptional<EDominoTeam> WinningTeam;

	static bool IsValidTarget(int32 Target);

	FDominoMatchApplicationResult MakeApplicationResult(
		EDominoMatchStateFailure Failure,
		bool bWinsApplied = false) const;
};
