// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoNormalHandRules.h"
#include "DominoTieCarryState.h"

/** The resolved state of a hand after one successful play or pass. */
enum class EDominoHandOutcomeType : uint8
{
	NotFinished = 0,
	NormalWin,
	LockedWin,
	LockedTie,
};

/** Which resolver stage rejected its input or could not settle its result. */
enum class EDominoHandOutcomeFailure : uint8
{
	None = 0,
	NormalHandEvaluationFailed,
	LockEvaluationFailed,
	TieCarryOperationFailed,
};

/**
 * Complete pure-domain hand outcome and tie-carry settlement snapshot.
 *
 * WinningTeam is set only for NormalWin and LockedWin. BaseAward is the
 * current hand's award before carry, while FinalAwardedPoints includes carry.
 * LockedTie awards nothing immediately and exposes the applied TieCandidate.
 */
struct DOMINONLINE_API FDominoHandOutcome
{
	EDominoHandOutcomeType Type = EDominoHandOutcomeType::NotFinished;
	EDominoHandOutcomeFailure Failure = EDominoHandOutcomeFailure::None;
	EDominoNormalHandFailure NormalHandFailure = EDominoNormalHandFailure::None;
	EDominoLockEvaluationFailure LockFailure = EDominoLockEvaluationFailure::None;
	EDominoTieCarryFailure TieCarryFailure = EDominoTieCarryFailure::None;
	TOptional<EDominoTeam> WinningTeam;
	int32 BaseAward = 0;
	int32 PendingTiePointsBeforeResolution = 0;
	int32 FinalAwardedPoints = 0;
	int32 PendingTiePointsAfterResolution = 0;
	int32 TieCandidate = 0;

	bool IsSuccess() const
	{
		return Failure == EDominoHandOutcomeFailure::None;
	}

	bool IsFinished() const
	{
		return Type != EDominoHandOutcomeType::NotFinished;
	}
};

/**
 * Pure-domain hand outcome resolver.
 *
 * Resolution priority is normal win, then locked hand, then not finished.
 * Board and hands are read-only. Only TieCarryState may change, and its own
 * transactional operations preserve pending points when settlement fails.
 */
struct DOMINONLINE_API FDominoHandOutcomeRules
{
	static FDominoHandOutcome Resolve(
		const FDominoBoard& Board,
		const TArray<TArray<FDominoTile>>& PlayerHands,
		int32 FinishingPlayerIndex,
		FDominoTieCarryState& TieCarryState);
};
