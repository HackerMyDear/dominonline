// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoNormalHandRules.h"

FDominoNormalHandResult FDominoNormalHandRules::Evaluate(
	const TArray<TArray<FDominoTile>>& PlayerHands,
	int32 FinishingPlayerIndex)
{
	FDominoNormalHandResult Result;
	if (PlayerHands.Num() != PlayerCount)
	{
		Result.Failure = EDominoNormalHandFailure::InvalidPlayerHandCount;
		return Result;
	}
	if (FinishingPlayerIndex < 0 || FinishingPlayerIndex >= PlayerCount)
	{
		Result.Failure = EDominoNormalHandFailure::InvalidFinishingPlayer;
		return Result;
	}

	Result.FinishingPlayerIndex = FinishingPlayerIndex;
	for (const TArray<FDominoTile>& Hand : PlayerHands)
	{
		if (!FDominoLockRules::CalculateHandScore(Hand).IsSuccess())
		{
			Result.Failure = EDominoNormalHandFailure::InvalidTile;
			return Result;
		}
	}

	if (!PlayerHands[FinishingPlayerIndex].IsEmpty())
	{
		return Result;
	}

	const EDominoTeam Winner = FinishingPlayerIndex % 2 == 0
		? EDominoTeam::TeamA
		: EDominoTeam::TeamB;
	const EDominoTeam Loser = Winner == EDominoTeam::TeamA
		? EDominoTeam::TeamB
		: EDominoTeam::TeamA;
	const FDominoResidualScoreResult LosingScore =
		FDominoLockRules::CalculateTeamScore(PlayerHands, Loser);
	if (!LosingScore.IsSuccess())
	{
		Result.Failure = EDominoNormalHandFailure::InvalidTile;
		return Result;
	}

	Result.bIsComplete = true;
	Result.WinningTeam = Winner;
	Result.LosingTeamResidualScore = LosingScore.Score;
	Result.BaseAward = LosingScore.Score;
	return Result;
}
