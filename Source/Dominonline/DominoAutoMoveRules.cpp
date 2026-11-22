// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoAutoMoveRules.h"
#include "DominoTurnTimerRules.h"
#include "DominoImmediateLockRules.h"

FDominoAutoMoveResult FDominoAutoMoveRules::Execute(
	FDominoTurnState& TurnState,
	FDominoBoard& Board,
	TArray<TArray<FDominoTile>>& AllHands,
	int32 ActingPlayerIndex,
	bool bNormalTimeoutExpired,
	const FRandomStream& RandomStream)
{
	const FDominoTieCarryState InactiveCarry;
	return Execute(TurnState, Board, AllHands, ActingPlayerIndex, bNormalTimeoutExpired, RandomStream, InactiveCarry);
}

FDominoAutoMoveResult FDominoAutoMoveRules::Execute(
	FDominoTurnState& TurnState,
	FDominoBoard& Board,
	TArray<TArray<FDominoTile>>& AllHands,
	int32 ActingPlayerIndex,
	bool bNormalTimeoutExpired,
	const FRandomStream& RandomStream,
	const FDominoTieCarryState& TieCarryState)
{
	FDominoAutoMoveResult Result;

	// 1. Validation reusing TurnTimerRules
	const FDominoTurnTimerResult TimerResult = FDominoTurnTimerRules::Evaluate(Board, AllHands, ActingPlayerIndex);
	if (!TimerResult.IsSuccess())
	{
		switch (TimerResult.Failure)
		{
			case EDominoTurnTimerFailure::InvalidPlayerIndex: Result.Failure = EDominoAutoMoveFailure::InvalidPlayerIndex; break;
			case EDominoTurnTimerFailure::InvalidHandCount: Result.Failure = EDominoAutoMoveFailure::InvalidHandCount; break;
			case EDominoTurnTimerFailure::InvalidTileCount: Result.Failure = EDominoAutoMoveFailure::InvalidTileCount; break;
			case EDominoTurnTimerFailure::InvalidTileInHand: Result.Failure = EDominoAutoMoveFailure::InvalidTileInHand; break;
			default: Result.Failure = EDominoAutoMoveFailure::InvalidHandCount; break;
		}
		return Result;
	}

	if (TurnState.GetCurrentPlayerIndex() != ActingPlayerIndex)
	{
		Result.Failure = EDominoAutoMoveFailure::NotCurrentPlayer;
		return Result;
	}

	if (!TimerResult.bHasLegalMove)
	{
		Result.Failure = EDominoAutoMoveFailure::NoLegalMoves;
		return Result;
	}

	Result.bTimeoutEligible = true;

	if (!bNormalTimeoutExpired)
	{
		Result.Failure = EDominoAutoMoveFailure::TimeoutNotExpired;
		return Result;
	}

	// 2. Enumerate legal move options (distinct by tile AND side)
	struct FMoveOption
	{
		int32 TileIndex;
		EDominoBoardSide Side;
	};
	TArray<FMoveOption> Options;

	const TArray<FDominoTile>& Hand = AllHands[ActingPlayerIndex];
	
	if (Board.IsEmpty())
	{
		// On an empty board, any valid tile can be placed. The side doesn't matter,
		// but we arbitrarily use Left to satisfy the execution signature.
		for (int32 i = 0; i < Hand.Num(); ++i)
		{
			if (Hand[i].IsValid())
			{
				Options.Add({i, EDominoBoardSide::Left});
			}
		}
	}
	else
	{
		// Non-empty board: check explicit left and right placements.
		for (int32 i = 0; i < Hand.Num(); ++i)
		{
			const FDominoTile& Tile = Hand[i];
			if (!Tile.IsValid())
			{
				continue;
			}

			if (Board.CanPlace(Tile, EDominoBoardSide::Left))
			{
				Options.Add({i, EDominoBoardSide::Left});
			}
			if (Board.CanPlace(Tile, EDominoBoardSide::Right))
			{
				Options.Add({i, EDominoBoardSide::Right});
			}
		}
	}

	// A timeout is a one-shot server callback. Select only candidates permitted
	// by the same carry rule used for player-submitted moves, avoiding a
	// forbidden lock that would otherwise leave the turn without a retry timer.
	if (!Board.IsEmpty() && TieCarryState.IsCarryActive())
	{
		TArray<FMoveOption> AllowedOptions;
		for (const FMoveOption& Option : Options)
		{
			FDominoImmediateLockCandidate Candidate;
			Candidate.HandTileIndex = Option.TileIndex;
			Candidate.Side = Option.Side;
			const FDominoImmediateLockMoveResult Gate = FDominoImmediateLockRules::Evaluate(
				Board, AllHands, ActingPlayerIndex, Candidate, TieCarryState);
			if (Gate.IsSuccess() && Gate.bCandidateAllowed) AllowedOptions.Add(Option);
		}
		Options = MoveTemp(AllowedOptions);
	}

	Result.LegalMoveOptionCount = Options.Num();

	if (Options.IsEmpty())
	{
		// Should be impossible given TimerResult.bHasLegalMove was true, but gracefully fail.
		Result.Failure = EDominoAutoMoveFailure::NoLegalMoves;
		return Result;
	}

	// 3. Rank filtered options: highest pip sum, double, canonical tile id, side.
	// Keep the RNG argument for existing callers, but never consume it for selection.
	const auto TileId = [](const FDominoTile& Tile)
	{
		return FMath::Min(Tile.Left, Tile.Right) * 7 + FMath::Max(Tile.Left, Tile.Right);
	};
	int32 SelectedIdx = 0;
	for (int32 i = 1; i < Options.Num(); ++i)
	{
		const FDominoTile& Candidate = Hand[Options[i].TileIndex];
		const FDominoTile& Best = Hand[Options[SelectedIdx].TileIndex];
		const bool bBetter = Candidate.GetTotalPips() != Best.GetTotalPips()
			? Candidate.GetTotalPips() > Best.GetTotalPips()
			: Candidate.IsDouble() != Best.IsDouble()
				? Candidate.IsDouble()
				: TileId(Candidate) != TileId(Best)
					? TileId(Candidate) < TileId(Best)
					: static_cast<uint8>(Options[i].Side) < static_cast<uint8>(Options[SelectedIdx].Side);
		if (bBetter) SelectedIdx = i;
	}
	const FMoveOption& SelectedOption = Options[SelectedIdx];

	Result.SelectedTileIndex = SelectedOption.TileIndex;
	Result.SelectedSide = SelectedOption.Side;

	// 4. Safely delegate execution to FDominoTurnState
	FDominoTurnActionResult TurnResult;
	if (Board.IsEmpty())
	{
		TurnResult = TurnState.TryPlayFirstTile(
			ActingPlayerIndex,
			Result.SelectedTileIndex,
			Hand[Result.SelectedTileIndex],
			AllHands[ActingPlayerIndex],
			Board);
	}
	else
	{
		TurnResult = TurnState.TryPlayTile(
			ActingPlayerIndex,
			Result.SelectedTileIndex,
			Hand[Result.SelectedTileIndex],
			AllHands[ActingPlayerIndex],
			Board,
			Result.SelectedSide);
	}

	if (!TurnResult.IsSuccess())
	{
		Result.Failure = EDominoAutoMoveFailure::TurnPlayFailed;
		return Result;
	}

	Result.bExecutionSucceeded = true;
	Result.PlayerBeforeMove = TurnResult.PlayerBeforeAction;
	Result.PlayerAfterMove = TurnResult.PlayerAfterAction;

	return Result;
}
