// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoTurnTimerRules.h"

FDominoTurnTimerResult FDominoTurnTimerRules::Evaluate(
	const FDominoBoard& Board,
	const TArray<TArray<FDominoTile>>& AllHands,
	int32 CurrentPlayer)
{
	FDominoTurnTimerResult Result;

	if (CurrentPlayer < 0 || CurrentPlayer >= PlayerCount)
	{
		Result.Failure = EDominoTurnTimerFailure::InvalidPlayerIndex;
		return Result;
	}

	if (AllHands.Num() != PlayerCount)
	{
		Result.Failure = EDominoTurnTimerFailure::InvalidHandCount;
		return Result;
	}

	const TArray<FDominoTile>& Hand = AllHands[CurrentPlayer];
	const int32 TileCount = Hand.Num();

	if (TileCount == 0 || TileCount > MaxHandSize)
	{
		Result.Failure = EDominoTurnTimerFailure::InvalidTileCount;
		return Result;
	}

	for (const FDominoTile& Tile : Hand)
	{
		if (!Tile.IsValid())
		{
			Result.Failure = EDominoTurnTimerFailure::InvalidTileInHand;
			return Result;
		}
	}

	Result.bHasLegalMove = Board.HasAnyLegalMove(Hand);

	if (Result.bHasLegalMove)
	{
		Result.bNormalTimerApplies = true;
		Result.bPassTimerApplies = false;

		if (TileCount >= 4)
		{
			Result.DurationSeconds = DurationNormalFast;
		}
		else
		{
			Result.DurationSeconds = DurationNormalSlow;
		}
	}
	else
	{
		Result.bNormalTimerApplies = false;
		Result.bPassTimerApplies = true;
		Result.DurationSeconds = DurationPass;
	}

	return Result;
}

FDominoTurnTimerResult FDominoTurnTimerRules::ApplyBlitz(const FDominoTurnTimerResult& Decision)
{
	FDominoTurnTimerResult Result = Decision;
	if (!Result.IsSuccess()) return Result;
	if (Result.bPassTimerApplies) Result.DurationSeconds = DurationBlitzPass;
	else if (Result.bNormalTimerApplies) Result.DurationSeconds = DurationBlitzMove;
	return Result;
}
