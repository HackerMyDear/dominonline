// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoBoard.h"

bool FDominoBoard::IsEmpty() const
{
	return PlayedTiles.IsEmpty();
}

int32 FDominoBoard::GetLeftOpenPip() const
{
	return LeftOpenPip;
}

int32 FDominoBoard::GetRightOpenPip() const
{
	return RightOpenPip;
}

int32 FDominoBoard::GetPlayedTileCount() const
{
	return PlayedTiles.Num();
}

const TArray<FDominoBoardTile>& FDominoBoard::GetPlayedTiles() const
{
	return PlayedTiles;
}

bool FDominoBoard::CanPlace(const FDominoTile& Tile, EDominoBoardSide Side) const
{
	if (IsEmpty() || !Tile.IsValid())
	{
		return false;
	}

	const int32 RequiredPip =
		Side == EDominoBoardSide::Left ? LeftOpenPip : RightOpenPip;
	return Tile.Contains(RequiredPip);
}

TArray<EDominoBoardSide> FDominoBoard::GetLegalPlacements(const FDominoTile& Tile) const
{
	TArray<EDominoBoardSide> LegalPlacements;
	LegalPlacements.Reserve(2);
	if (CanPlace(Tile, EDominoBoardSide::Left))
	{
		LegalPlacements.Add(EDominoBoardSide::Left);
	}
	if (CanPlace(Tile, EDominoBoardSide::Right))
	{
		LegalPlacements.Add(EDominoBoardSide::Right);
	}
	return LegalPlacements;
}

bool FDominoBoard::HasAnyLegalMove(const TArray<FDominoTile>& Hand) const
{
	for (const FDominoTile& Tile : Hand)
	{
		if (IsEmpty())
		{
			if (Tile.IsValid())
			{
				return true;
			}
		}
		else if (CanPlace(Tile, EDominoBoardSide::Left) ||
			CanPlace(Tile, EDominoBoardSide::Right))
		{
			return true;
		}
	}
	return false;
}

FDominoBoardPlacementResult FDominoBoard::PlaceFirstTile(const FDominoTile& Tile)
{
	FDominoBoardPlacementResult Result;
	if (!Tile.IsValid())
	{
		Result.Failure = EDominoBoardPlacementFailure::InvalidTile;
		return Result;
	}
	if (!IsEmpty())
	{
		Result.Failure = EDominoBoardPlacementFailure::BoardAlreadyStarted;
		return Result;
	}

	FDominoBoardTile BoardTile;
	BoardTile.PhysicalTile = Tile;
	BoardTile.PlacementSequence = PlayedTiles.Num();
	BoardTile.OrientedLeft = Tile.Left;
	BoardTile.OrientedRight = Tile.Right;
	PlayedTiles.Add(BoardTile);
	LeftOpenPip = BoardTile.OrientedLeft;
	RightOpenPip = BoardTile.OrientedRight;

	Result.OrientedLeft = BoardTile.OrientedLeft;
	Result.OrientedRight = BoardTile.OrientedRight;
	return Result;
}

FDominoBoardPlacementResult FDominoBoard::PlaceTile(
	const FDominoTile& Tile,
	EDominoBoardSide Side)
{
	FDominoBoardPlacementResult Result;
	if (!Tile.IsValid())
	{
		Result.Failure = EDominoBoardPlacementFailure::InvalidTile;
		return Result;
	}
	if (IsEmpty())
	{
		Result.Failure = EDominoBoardPlacementFailure::BoardEmpty;
		return Result;
	}
	if (!CanPlace(Tile, Side))
	{
		Result.Failure = EDominoBoardPlacementFailure::DoesNotMatchChosenSide;
		return Result;
	}

	FDominoBoardTile BoardTile;
	BoardTile.PhysicalTile = Tile;
	BoardTile.PlacementSequence = PlayedTiles.Num();
	BoardTile.PlacementSide = static_cast<int32>(Side);

	if (Side == EDominoBoardSide::Left)
	{
		// The tile's right-oriented pip connects to the current left end.
		if (Tile.Right == LeftOpenPip)
		{
			BoardTile.OrientedLeft = Tile.Left;
			BoardTile.OrientedRight = Tile.Right;
		}
		else
		{
			BoardTile.OrientedLeft = Tile.Right;
			BoardTile.OrientedRight = Tile.Left;
		}

		PlayedTiles.Insert(BoardTile, 0);
		LeftOpenPip = BoardTile.OrientedLeft;
	}
	else
	{
		// The tile's left-oriented pip connects to the current right end.
		if (Tile.Left == RightOpenPip)
		{
			BoardTile.OrientedLeft = Tile.Left;
			BoardTile.OrientedRight = Tile.Right;
		}
		else
		{
			BoardTile.OrientedLeft = Tile.Right;
			BoardTile.OrientedRight = Tile.Left;
		}

		PlayedTiles.Add(BoardTile);
		RightOpenPip = BoardTile.OrientedRight;
	}

	Result.OrientedLeft = BoardTile.OrientedLeft;
	Result.OrientedRight = BoardTile.OrientedRight;
	return Result;
}
