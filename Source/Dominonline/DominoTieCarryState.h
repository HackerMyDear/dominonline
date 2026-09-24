// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** Why a tie-carry operation failed. */
enum class EDominoTieCarryFailure : uint8
{
	None = 0,
	NegativePoints,
	IntegerOverflow,
};

/** Explicit result of applying a tied-lock candidate. */
struct DOMINONLINE_API FDominoTieCandidateResult
{
	EDominoTieCarryFailure Failure = EDominoTieCarryFailure::None;
	int32 PendingTiePoints = 0;

	bool IsSuccess() const
	{
		return Failure == EDominoTieCarryFailure::None;
	}
};

/** Explicit result of settling a later winner's base award. */
struct DOMINONLINE_API FDominoWinnerSettlementResult
{
	EDominoTieCarryFailure Failure = EDominoTieCarryFailure::None;
	int32 AwardedPoints = 0;

	bool IsSuccess() const
	{
		return Failure == EDominoTieCarryFailure::None;
	}
};

/**
 * Pure-domain pending tie-points state.
 *
 * Tied-lock candidates retain the greatest pending value. A successful winner
 * settlement adds that value to a caller-provided base award, then clears it.
 * This type does not own hand evaluation, set totals, match state, or gameplay
 * objects.
 */
struct DOMINONLINE_API FDominoTieCarryState
{
	int32 GetPendingTiePoints() const;
	bool IsCarryActive() const;

	/** Apply a non-negative candidate using Max(CurrentPending, NewCandidate). */
	FDominoTieCandidateResult ApplyTieCandidate(int32 NewCandidate);

	/** Add pending points to a non-negative base award and clear on success only. */
	FDominoWinnerSettlementResult SettleWinnerAward(int32 BaseAward);

	/** Clear all pending tie points. */
	void Reset();

private:
	int32 PendingTiePoints = 0;
};
