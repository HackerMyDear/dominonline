// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoTieCarryState.h"

int32 FDominoTieCarryState::GetPendingTiePoints() const
{
	return PendingTiePoints;
}

bool FDominoTieCarryState::IsCarryActive() const
{
	return PendingTiePoints > 0;
}

FDominoTieCandidateResult FDominoTieCarryState::ApplyTieCandidate(int32 NewCandidate)
{
	FDominoTieCandidateResult Result;
	Result.PendingTiePoints = PendingTiePoints;
	if (NewCandidate < 0)
	{
		Result.Failure = EDominoTieCarryFailure::NegativePoints;
		return Result;
	}

	PendingTiePoints = FMath::Max(PendingTiePoints, NewCandidate);
	Result.PendingTiePoints = PendingTiePoints;
	return Result;
}

FDominoWinnerSettlementResult FDominoTieCarryState::SettleWinnerAward(int32 BaseAward)
{
	FDominoWinnerSettlementResult Result;
	if (BaseAward < 0)
	{
		Result.Failure = EDominoTieCarryFailure::NegativePoints;
		return Result;
	}

	const int64 TotalAward = static_cast<int64>(BaseAward) + PendingTiePoints;
	if (TotalAward > TNumericLimits<int32>::Max())
	{
		Result.Failure = EDominoTieCarryFailure::IntegerOverflow;
		return Result;
	}

	Result.AwardedPoints = static_cast<int32>(TotalAward);
	Reset();
	return Result;
}

void FDominoTieCarryState::Reset()
{
	PendingTiePoints = 0;
}
