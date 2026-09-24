// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoFirstResponseRules.h"

bool FDominoFirstResponseRules::IsValidPlayerIndex(int32 PlayerIndex)
{
	return PlayerIndex >= 0 && PlayerIndex < PlayerCount;
}

int32 FDominoFirstResponseRules::GetNextPlayer(int32 PlayerIndex)
{
	return (PlayerIndex + 1) % PlayerCount;
}

int32 FDominoFirstResponseRules::GetTeammate(int32 PlayerIndex)
{
	// Team A = {0, 2}, Team B = {1, 3}
	// Teammate is always 2 seats away in a 4-player game.
	return (PlayerIndex + 2) % PlayerCount;
}

FDominoFirstResponseResult FDominoFirstResponseRules::Evaluate(
	const FDominoBoard& Board,
	const TArray<TArray<FDominoTile>>& Hands,
	int32 OpeningPlayer,
	const FDominoHandStartState& HandStartState)
{
	FDominoFirstResponseResult Result;

	// Reject empty board — the opening tile must already be placed.
	if (Board.IsEmpty())
	{
		Result.Failure = EDominoFirstResponseFailure::BoardEmpty;
		return Result;
	}

	// Reject invalid opening player index.
	if (!IsValidPlayerIndex(OpeningPlayer))
	{
		Result.Failure = EDominoFirstResponseFailure::InvalidOpeningPlayer;
		return Result;
	}

	// Reject wrong hand count.
	if (Hands.Num() != PlayerCount)
	{
		Result.Failure = EDominoFirstResponseFailure::InvalidHandCount;
		return Result;
	}

	// Validate each tile in every hand (no invalid/sentinel tiles allowed).
	for (const TArray<FDominoTile>& Hand : Hands)
	{
		for (const FDominoTile& Tile : Hand)
		{
			if (!Tile.IsValid())
			{
				Result.Failure = EDominoFirstResponseFailure::InvalidTileInHand;
				return Result;
			}
		}
	}

	// Derive next player and teammate.
	const int32 NextPlayer = GetNextPlayer(OpeningPlayer);
	const int32 Teammate   = GetTeammate(NextPlayer);

	if (!IsValidPlayerIndex(NextPlayer) || !IsValidPlayerIndex(Teammate))
	{
		Result.Failure = EDominoFirstResponseFailure::InvalidNextPlayer;
		return Result;
	}

	Result.NextPlayerIndex    = NextPlayer;
	Result.TeammatePlayerIndex = Teammate;

	// Check legal moves (read-only; Board.HasAnyLegalMove does not mutate).
	Result.bNextPlayerHasLegalMove = Board.HasAnyLegalMove(Hands[NextPlayer]);
	Result.bTeammateHasLegalMove   = Board.HasAnyLegalMove(Hands[Teammate]);

	// If either can respond, no redeal is needed.
	if (Result.bNextPlayerHasLegalMove || Result.bTeammateHasLegalMove)
	{
		Result.bSpecialRedealRequired = false;
		return Result;
	}

	// Both are blocked. Check mandatory-start exception:
	// This is the first hand of the set AND it started with the mandatory double.
	if (HandStartState.IsFirstHandOfSet())
	{
		Result.bMandatoryStartExceptionApplied = true;
		Result.bSpecialRedealRequired = false;
		return Result;
	}

	// No exception — special redeal is required.
	Result.bSpecialRedealRequired = true;
	return Result;
}
