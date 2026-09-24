// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoHandStartRules.h"

void FDominoHandStartState::PrepareNewSet()
{
	SetStartRule.Advance();
	bIsFirstHandOfSet = true;
	PreviousHandWinner.Reset();
}

void FDominoHandStartState::PrepareNextHand(int32 WinnerIndex)
{
	bIsFirstHandOfSet = false;
	PreviousHandWinner = WinnerIndex;
}

void FDominoHandStartState::PrepareRedeal()
{
	// Redeal does not advance the double cycle and preserves the previous winner state.
}

FDominoHandStartResult FDominoHandStartRules::ResolveStart(
	const FDominoHandStartState& State,
	const TArray<TArray<FDominoTile>>& Hands)
{
	FDominoHandStartResult Result;
	Result.bIsFirstHandOfSet = State.IsFirstHandOfSet();
	Result.PreviousHandWinner = State.GetPreviousHandWinner();

	// Validate hands structure
	if (Hands.Num() != FDominoStartRule::PlayerCount)
	{
		Result.Failure = EDominoHandStartFailure::MalformedHands;
		return Result;
	}

	for (const TArray<FDominoTile>& Hand : Hands)
	{
		if (Hand.Num() != FDominoStartRule::TilesPerPlayer)
        {
			Result.Failure = EDominoHandStartFailure::MalformedHands;
			return Result;
		}
	}

	if (State.IsFirstHandOfSet())
	{
		Result.bMandatoryStartingDouble = true;
		Result.RequiredStartingDouble = State.GetStartRule().GetRequiredTile();

		const FDominoStartResolution StartResolution = State.GetStartRule().ResolveStartingPlayer(Hands);
		if (!StartResolution.IsSuccess())
		{
			Result.Failure = EDominoHandStartFailure::StartRuleResolutionFailed;
			Result.StartRuleFailure = StartResolution.Failure;
			return Result;
		}

		Result.StartingPlayerIndex = StartResolution.PlayerIndex;
	}
	else
	{
		Result.bMandatoryStartingDouble = false;

		if (!State.GetPreviousHandWinner().IsSet())
		{
			Result.Failure = EDominoHandStartFailure::InvalidPreviousWinner;
			return Result;
		}

		const int32 WinnerIndex = State.GetPreviousHandWinner().GetValue();
		if (WinnerIndex < 0 || WinnerIndex >= FDominoStartRule::PlayerCount)
		{
			Result.Failure = EDominoHandStartFailure::InvalidPreviousWinner;
			return Result;
		}

		Result.StartingPlayerIndex = WinnerIndex;
	}

	return Result;
}
