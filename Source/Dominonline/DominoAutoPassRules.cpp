// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoAutoPassRules.h"

FDominoAutoPassResult FDominoAutoPassRules::Execute(
	FDominoTurnState& TurnState,
	const FDominoBoard& Board,
	const TArray<TArray<FDominoTile>>& AllHands,
	int32 ActingPlayerIndex,
	bool bPassTimeoutExpired)
{
	FDominoAutoPassResult Result;

	// Reuse FDominoTurnTimerRules to cleanly validate hands and legal moves without duplication.
	const FDominoTurnTimerResult TimerResult = FDominoTurnTimerRules::Evaluate(Board, AllHands, ActingPlayerIndex);

	if (!TimerResult.IsSuccess())
	{
		// Map the validation failure directly.
		switch (TimerResult.Failure)
		{
			case EDominoTurnTimerFailure::InvalidPlayerIndex:
				Result.Failure = EDominoAutoPassFailure::InvalidPlayerIndex;
				break;
			case EDominoTurnTimerFailure::InvalidHandCount:
				Result.Failure = EDominoAutoPassFailure::InvalidHandCount;
				break;
			case EDominoTurnTimerFailure::InvalidTileCount:
				Result.Failure = EDominoAutoPassFailure::InvalidTileCount;
				break;
			case EDominoTurnTimerFailure::InvalidTileInHand:
				Result.Failure = EDominoAutoPassFailure::InvalidTileInHand;
				break;
			default:
				Result.Failure = EDominoAutoPassFailure::InvalidHandCount;
				break;
		}
		return Result;
	}

	// Must be the current player's turn to auto-pass.
	if (TurnState.GetCurrentPlayerIndex() != ActingPlayerIndex)
	{
		Result.Failure = EDominoAutoPassFailure::NotCurrentPlayer;
		return Result;
	}

	// Must have NO legal move.
	if (TimerResult.bHasLegalMove)
	{
		Result.Failure = EDominoAutoPassFailure::LegalMoveExists;
		return Result;
	}

	// Player is fully eligible for the pass timeout rule.
	Result.bTimeoutEligible = true;

	// Must have actually expired the timer.
	if (!bPassTimeoutExpired)
	{
		Result.Failure = EDominoAutoPassFailure::TimeoutNotExpired;
		return Result;
	}

	// Safely delegate execution to FDominoTurnState to guarantee centralized advancement behavior.
	const FDominoTurnActionResult TurnResult = TurnState.TryPass(ActingPlayerIndex, AllHands[ActingPlayerIndex], Board);

	if (!TurnResult.IsSuccess())
	{
		Result.Failure = EDominoAutoPassFailure::TurnPassFailed;
		return Result;
	}

	// Success!
	Result.bAutoPassExecuted = true;
	Result.PlayerBeforePass = TurnResult.PlayerBeforeAction;
	Result.PlayerAfterPass = TurnResult.PlayerAfterAction;

	return Result;
}
