// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoHandOutcomeRules.h"

FDominoHandOutcome FDominoHandOutcomeRules::Resolve(
	const FDominoBoard& Board,
	const TArray<TArray<FDominoTile>>& PlayerHands,
	int32 FinishingPlayerIndex,
	FDominoTieCarryState& TieCarryState)
{
	FDominoHandOutcome Outcome;
	Outcome.PendingTiePointsBeforeResolution = TieCarryState.GetPendingTiePoints();
	Outcome.PendingTiePointsAfterResolution = Outcome.PendingTiePointsBeforeResolution;

	const FDominoNormalHandResult NormalResult =
		FDominoNormalHandRules::Evaluate(PlayerHands, FinishingPlayerIndex);
	if (!NormalResult.IsSuccess())
	{
		Outcome.Failure = EDominoHandOutcomeFailure::NormalHandEvaluationFailed;
		Outcome.NormalHandFailure = NormalResult.Failure;
		return Outcome;
	}

	if (NormalResult.bIsComplete)
	{
		const FDominoWinnerSettlementResult Settlement =
			TieCarryState.SettleWinnerAward(NormalResult.BaseAward);
		if (!Settlement.IsSuccess())
		{
			Outcome.Failure = EDominoHandOutcomeFailure::TieCarryOperationFailed;
			Outcome.TieCarryFailure = Settlement.Failure;
			return Outcome;
		}

		Outcome.Type = EDominoHandOutcomeType::NormalWin;
		Outcome.WinningTeam = NormalResult.WinningTeam;
		Outcome.BaseAward = NormalResult.BaseAward;
		Outcome.FinalAwardedPoints = Settlement.AwardedPoints;
		Outcome.PendingTiePointsAfterResolution = TieCarryState.GetPendingTiePoints();
		return Outcome;
	}

	const FDominoLockResult LockResult =
		FDominoLockRules::EvaluateLock(Board, PlayerHands);
	if (!LockResult.IsSuccess())
	{
		Outcome.Failure = EDominoHandOutcomeFailure::LockEvaluationFailed;
		Outcome.LockFailure = LockResult.Failure;
		return Outcome;
	}

	if (!LockResult.bIsLocked)
	{
		return Outcome;
	}

	if (LockResult.Outcome == EDominoLockOutcome::Tie)
	{
		const FDominoTieCandidateResult TieApply =
			TieCarryState.ApplyTieCandidate(LockResult.TiePoolCandidate);
		if (!TieApply.IsSuccess())
		{
			Outcome.Failure = EDominoHandOutcomeFailure::TieCarryOperationFailed;
			Outcome.TieCarryFailure = TieApply.Failure;
			return Outcome;
		}

		Outcome.Type = EDominoHandOutcomeType::LockedTie;
		Outcome.TieCandidate = LockResult.TiePoolCandidate;
		Outcome.PendingTiePointsAfterResolution = TieApply.PendingTiePoints;
		return Outcome;
	}

	EDominoTeam WinningTeam;
	if (LockResult.Outcome == EDominoLockOutcome::TeamAWins)
	{
		WinningTeam = EDominoTeam::TeamA;
	}
	else
	{
		WinningTeam = EDominoTeam::TeamB;
	}

	const FDominoWinnerSettlementResult Settlement =
		TieCarryState.SettleWinnerAward(LockResult.AwardedPoints);
	if (!Settlement.IsSuccess())
	{
		Outcome.Failure = EDominoHandOutcomeFailure::TieCarryOperationFailed;
		Outcome.TieCarryFailure = Settlement.Failure;
		return Outcome;
	}

	Outcome.Type = EDominoHandOutcomeType::LockedWin;
	Outcome.WinningTeam = WinningTeam;
	Outcome.BaseAward = LockResult.AwardedPoints;
	Outcome.FinalAwardedPoints = Settlement.AwardedPoints;
	Outcome.PendingTiePointsAfterResolution = TieCarryState.GetPendingTiePoints();
	return Outcome;
}
