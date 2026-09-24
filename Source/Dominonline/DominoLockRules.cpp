// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoLockRules.h"

FDominoResidualScoreResult FDominoLockRules::CalculateHandScore(
	const TArray<FDominoTile>& Hand)
{
	FDominoResidualScoreResult Result;
	for (const FDominoTile& Tile : Hand)
	{
		if (!Tile.IsValid())
		{
			Result.Failure = EDominoResidualScoreFailure::InvalidTile;
			Result.Score = 0;
			return Result;
		}
	}

	if (Hand.Num() == 1 && Hand[0] == FDominoTile(0, 0))
	{
		Result.Score = 10;
		return Result;
	}

	for (const FDominoTile& Tile : Hand)
	{
		Result.Score += Tile.GetTotalPips();
	}
	return Result;
}

FDominoResidualScoreResult FDominoLockRules::CalculateTeamScore(
	const TArray<TArray<FDominoTile>>& PlayerHands,
	EDominoTeam Team)
{
	FDominoResidualScoreResult Result;
	if (PlayerHands.Num() != PlayerCount)
	{
		Result.Failure = EDominoResidualScoreFailure::InvalidPlayerHandCount;
		return Result;
	}

	int32 FirstPlayer = INDEX_NONE;
	int32 SecondPlayer = INDEX_NONE;
	switch (Team)
	{
	case EDominoTeam::TeamA:
		FirstPlayer = TeamAFirstPlayer;
		SecondPlayer = TeamASecondPlayer;
		break;
	case EDominoTeam::TeamB:
		FirstPlayer = TeamBFirstPlayer;
		SecondPlayer = TeamBSecondPlayer;
		break;
	default:
		Result.Failure = EDominoResidualScoreFailure::InvalidTeam;
		return Result;
	}

	const FDominoResidualScoreResult FirstScore = CalculateHandScore(PlayerHands[FirstPlayer]);
	if (!FirstScore.IsSuccess())
	{
		return FirstScore;
	}
	const FDominoResidualScoreResult SecondScore = CalculateHandScore(PlayerHands[SecondPlayer]);
	if (!SecondScore.IsSuccess())
	{
		return SecondScore;
	}

	Result.Score = FirstScore.Score + SecondScore.Score;
	return Result;
}

FDominoLockResult FDominoLockRules::EvaluateLock(
	const FDominoBoard& Board,
	const TArray<TArray<FDominoTile>>& PlayerHands)
{
	FDominoLockResult Result;
	if (Board.IsEmpty())
	{
		Result.Failure = EDominoLockEvaluationFailure::BoardEmpty;
		return Result;
	}
	if (PlayerHands.Num() != PlayerCount)
	{
		Result.Failure = EDominoLockEvaluationFailure::InvalidPlayerHandCount;
		return Result;
	}

	const FDominoResidualScoreResult TeamA =
		CalculateTeamScore(PlayerHands, EDominoTeam::TeamA);
	const FDominoResidualScoreResult TeamB =
		CalculateTeamScore(PlayerHands, EDominoTeam::TeamB);
	if (!TeamA.IsSuccess() || !TeamB.IsSuccess())
	{
		Result.Failure = EDominoLockEvaluationFailure::InvalidTile;
		return Result;
	}

	Result.TeamAScore = TeamA.Score;
	Result.TeamBScore = TeamB.Score;

	for (const TArray<FDominoTile>& Hand : PlayerHands)
	{
		if (Board.HasAnyLegalMove(Hand))
		{
			// Scores remain available, but an open hand has no lock outcome,
			// award, or tie-pool candidate.
			return Result;
		}
	}

	Result.bIsLocked = true;
	if (Result.TeamAScore < Result.TeamBScore)
	{
		Result.Outcome = EDominoLockOutcome::TeamAWins;
		Result.AwardedPoints = Result.TeamBScore;
	}
	else if (Result.TeamBScore < Result.TeamAScore)
	{
		Result.Outcome = EDominoLockOutcome::TeamBWins;
		Result.AwardedPoints = Result.TeamAScore;
	}
	else
	{
		Result.Outcome = EDominoLockOutcome::Tie;
		Result.TiePoolCandidate = Result.TeamAScore + Result.TeamBScore;
	}

	return Result;
}
