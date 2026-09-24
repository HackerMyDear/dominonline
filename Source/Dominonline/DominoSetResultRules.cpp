// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoSetResultRules.h"

FDominoSetResult FDominoSetResultRules::Resolve(
	const FDominoSetScoreState& SetScoreState)
{
	return Resolve(
		SetScoreState.GetTeamAScore(),
		SetScoreState.GetTeamBScore(),
		SetScoreState.IsSetComplete(),
		SetScoreState.GetWinningTeam());
}

FDominoSetResult FDominoSetResultRules::Resolve(
	int32 TeamAScore,
	int32 TeamBScore,
	bool bIsSetComplete,
	TOptional<EDominoTeam> WinningTeam)
{
	FDominoSetResult Result;
	Result.bIsSetComplete = bIsSetComplete;
	Result.WinningTeam = WinningTeam;
	Result.TeamAScore = TeamAScore;
	Result.TeamBScore = TeamBScore;

	if (TeamAScore < 0 || TeamBScore < 0)
	{
		Result.Failure = EDominoSetResultFailure::NegativeScore;
		return Result;
	}
	if (!bIsSetComplete)
	{
		Result.Failure = EDominoSetResultFailure::SetIncomplete;
		return Result;
	}
	if (!WinningTeam.IsSet())
	{
		Result.Failure = EDominoSetResultFailure::MissingWinningTeam;
		return Result;
	}

	int32 WinningScore = 0;
	int32 LosingScore = 0;
	switch (WinningTeam.GetValue())
	{
	case EDominoTeam::TeamA:
		WinningScore = TeamAScore;
		LosingScore = TeamBScore;
		break;
	case EDominoTeam::TeamB:
		WinningScore = TeamBScore;
		LosingScore = TeamAScore;
		break;
	default:
		Result.Failure = EDominoSetResultFailure::InvalidWinningTeam;
		return Result;
	}

	if (TeamAScore >= FDominoSetScoreState::TargetScore
		&& TeamBScore >= FDominoSetScoreState::TargetScore)
	{
		Result.Failure = EDominoSetResultFailure::BothTeamsReachedTarget;
		return Result;
	}
	if (WinningScore < FDominoSetScoreState::TargetScore)
	{
		Result.Failure = EDominoSetResultFailure::WinningTeamBelowTarget;
		return Result;
	}

	Result.bIsSpecial101To0 = LosingScore == 0;
	Result.MatchWinsAwarded = Result.bIsSpecial101To0 ? 2 : 1;
	return Result;
}
