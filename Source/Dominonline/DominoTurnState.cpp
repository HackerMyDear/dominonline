// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoTurnState.h"

FDominoTurnInitializationResult FDominoTurnState::Initialize(int32 StartingPlayerIndex)
{
	FDominoTurnInitializationResult Result;
	if (!IsValidPlayerIndex(StartingPlayerIndex))
	{
		Result.Failure = EDominoTurnInitializationFailure::InvalidStartingPlayer;
		return Result;
	}

	bInitialized = true;
	CurrentPlayerIndex = StartingPlayerIndex;
	return Result;
}

bool FDominoTurnState::IsInitialized() const
{
	return bInitialized;
}

int32 FDominoTurnState::GetCurrentPlayerIndex() const
{
	return CurrentPlayerIndex;
}

bool FDominoTurnState::CanCurrentPlayerPass(
	const TArray<FDominoTile>& CurrentPlayerHand,
	const FDominoBoard& Board) const
{
	return bInitialized && !Board.HasAnyLegalMove(CurrentPlayerHand);
}

FDominoTurnActionResult FDominoTurnState::TryPlayTile(
	int32 ActingPlayerIndex,
	int32 HandTileIndex,
	const FDominoTile& ExpectedTile,
	TArray<FDominoTile>& CurrentPlayerHand,
	FDominoBoard& Board,
	EDominoBoardSide Side)
{
	if (const EDominoTurnActionFailure PlayerFailure = ValidateActingPlayer(ActingPlayerIndex);
		PlayerFailure != EDominoTurnActionFailure::None)
	{
		return MakeFailure(PlayerFailure);
	}
	if (const EDominoTurnActionFailure TileFailure =
			ValidateOwnedTile(HandTileIndex, ExpectedTile, CurrentPlayerHand);
		TileFailure != EDominoTurnActionFailure::None)
	{
		return MakeFailure(TileFailure);
	}
	if (Board.IsEmpty())
	{
		return MakeFailure(EDominoTurnActionFailure::BoardEmpty);
	}

	const FDominoTile& OwnedTile = CurrentPlayerHand[HandTileIndex];
	if (!Board.CanPlace(OwnedTile, Side))
	{
		return MakeFailure(EDominoTurnActionFailure::IllegalBoardPlacement);
	}

	const FDominoBoardPlacementResult PlacementResult = Board.PlaceTile(OwnedTile, Side);
	if (!PlacementResult.IsSuccess())
	{
		return MakeFailure(EDominoTurnActionFailure::IllegalBoardPlacement);
	}

	CurrentPlayerHand.RemoveAt(HandTileIndex);
	return CompleteSuccessfulAction(ActingPlayerIndex);
}

FDominoTurnActionResult FDominoTurnState::TryPlayFirstTile(
	int32 ActingPlayerIndex,
	int32 HandTileIndex,
	const FDominoTile& ExpectedTile,
	TArray<FDominoTile>& CurrentPlayerHand,
	FDominoBoard& Board)
{
	if (const EDominoTurnActionFailure PlayerFailure = ValidateActingPlayer(ActingPlayerIndex);
		PlayerFailure != EDominoTurnActionFailure::None)
	{
		return MakeFailure(PlayerFailure);
	}
	if (const EDominoTurnActionFailure TileFailure =
			ValidateOwnedTile(HandTileIndex, ExpectedTile, CurrentPlayerHand);
		TileFailure != EDominoTurnActionFailure::None)
	{
		return MakeFailure(TileFailure);
	}
	if (!Board.IsEmpty())
	{
		return MakeFailure(EDominoTurnActionFailure::BoardAlreadyStarted);
	}

	const FDominoBoardPlacementResult PlacementResult =
		Board.PlaceFirstTile(CurrentPlayerHand[HandTileIndex]);
	if (!PlacementResult.IsSuccess())
	{
		return MakeFailure(
			PlacementResult.Failure == EDominoBoardPlacementFailure::InvalidTile
				? EDominoTurnActionFailure::InvalidTile
				: EDominoTurnActionFailure::IllegalBoardPlacement);
	}

	CurrentPlayerHand.RemoveAt(HandTileIndex);
	return CompleteSuccessfulAction(ActingPlayerIndex);
}

FDominoTurnActionResult FDominoTurnState::TryPass(
	int32 ActingPlayerIndex,
	const TArray<FDominoTile>& CurrentPlayerHand,
	const FDominoBoard& Board)
{
	if (const EDominoTurnActionFailure PlayerFailure = ValidateActingPlayer(ActingPlayerIndex);
		PlayerFailure != EDominoTurnActionFailure::None)
	{
		return MakeFailure(PlayerFailure);
	}
	if (Board.HasAnyLegalMove(CurrentPlayerHand))
	{
		return MakeFailure(EDominoTurnActionFailure::LegalMoveAvailable);
	}

	return CompleteSuccessfulAction(ActingPlayerIndex);
}

bool FDominoTurnState::IsValidPlayerIndex(int32 PlayerIndex)
{
	return PlayerIndex >= 0 && PlayerIndex < PlayerCount;
}

EDominoTurnActionFailure FDominoTurnState::ValidateActingPlayer(int32 ActingPlayerIndex) const
{
	if (!bInitialized)
	{
		return EDominoTurnActionFailure::NotInitialized;
	}
	if (!IsValidPlayerIndex(ActingPlayerIndex))
	{
		return EDominoTurnActionFailure::InvalidPlayerIndex;
	}
	if (ActingPlayerIndex != CurrentPlayerIndex)
	{
		return EDominoTurnActionFailure::NotCurrentPlayer;
	}
	return EDominoTurnActionFailure::None;
}

EDominoTurnActionFailure FDominoTurnState::ValidateOwnedTile(
	int32 HandTileIndex,
	const FDominoTile& ExpectedTile,
	const TArray<FDominoTile>& CurrentPlayerHand) const
{
	if (!CurrentPlayerHand.IsValidIndex(HandTileIndex))
	{
		return EDominoTurnActionFailure::InvalidTileIndex;
	}
	if (CurrentPlayerHand[HandTileIndex] != ExpectedTile)
	{
		return EDominoTurnActionFailure::TileNotOwnedAtIndex;
	}
	if (!CurrentPlayerHand[HandTileIndex].IsValid())
	{
		return EDominoTurnActionFailure::InvalidTile;
	}
	return EDominoTurnActionFailure::None;
}

FDominoTurnActionResult FDominoTurnState::MakeFailure(EDominoTurnActionFailure Failure) const
{
	FDominoTurnActionResult Result;
	Result.Failure = Failure;
	Result.PlayerBeforeAction = CurrentPlayerIndex;
	Result.PlayerAfterAction = CurrentPlayerIndex;
	return Result;
}

FDominoTurnActionResult FDominoTurnState::CompleteSuccessfulAction(int32 ActingPlayerIndex)
{
	FDominoTurnActionResult Result;
	Result.PlayerBeforeAction = ActingPlayerIndex;
	AdvanceToNextPlayer();
	Result.PlayerAfterAction = CurrentPlayerIndex;
	return Result;
}

void FDominoTurnState::AdvanceToNextPlayer()
{
	CurrentPlayerIndex = (CurrentPlayerIndex + 1) % PlayerCount;
}
