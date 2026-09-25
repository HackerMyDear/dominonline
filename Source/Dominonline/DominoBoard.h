// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoTile.h"

/** Explicit end of a non-empty domino board. */
enum class EDominoBoardSide : uint8
{
	Left = 0,
	Right,
};

/** Why a requested board placement failed. */
enum class EDominoBoardPlacementFailure : uint8
{
	None = 0,
	InvalidTile,
	BoardAlreadyStarted,
	BoardEmpty,
	DoesNotMatchChosenSide,
};

/**
 * One tile as it appears in the board's logical left-to-right order.
 * PhysicalTile keeps orientation-independent identity; OrientedLeft and
 * OrientedRight describe how that tile connects on the board.
 */
struct DOMINONLINE_API FDominoBoardTile
{
	FDominoTile PhysicalTile;

	/** Presentation metadata only; never used by legality or scoring. */
	int32 PlacementSequence = INDEX_NONE;
	int32 PlacementSide = INDEX_NONE;
	int32 OrientedLeft = 0;
	int32 OrientedRight = 0;
};

/** Explicit result of a board mutation request. */
struct DOMINONLINE_API FDominoBoardPlacementResult
{
	EDominoBoardPlacementFailure Failure = EDominoBoardPlacementFailure::None;
	int32 OrientedLeft = INDEX_NONE;
	int32 OrientedRight = INDEX_NONE;

	bool IsSuccess() const
	{
		return Failure == EDominoBoardPlacementFailure::None;
	}
};

/**
 * Pure-domain domino board and legal-placement primitive.
 *
 * This type knows only tile connectivity. It intentionally does not enforce
 * the mandatory starting double, remove tiles from hands, advance turns,
 * detect passes/locks, or calculate scores.
 */
struct DOMINONLINE_API FDominoBoard
{
	/** True until the first valid tile is placed. */
	bool IsEmpty() const;

	/** INDEX_NONE while empty; otherwise the board's current left open pip. */
	int32 GetLeftOpenPip() const;

	/** INDEX_NONE while empty; otherwise the board's current right open pip. */
	int32 GetRightOpenPip() const;

	/** Number of successfully played tiles. */
	int32 GetPlayedTileCount() const;

	/** Played tiles in current logical left-to-right board order. */
	const TArray<FDominoBoardTile>& GetPlayedTiles() const;

	/**
	 * Read-only side-specific query for a non-empty board.
	 * Returns false for invalid tiles and while the board is empty.
	 */
	bool CanPlace(const FDominoTile& Tile, EDominoBoardSide Side) const;

	/**
	 * Return every legal side choice for a tile on a non-empty board.
	 * Left and Right are both returned when both are legal, even if the two
	 * open pip values are equal.
	 */
	TArray<EDominoBoardSide> GetLegalPlacements(const FDominoTile& Tile) const;

	/**
	 * True if at least one tile can be played. On an empty board, any valid tile
	 * counts because the caller supplies/authorizes the starting tile.
	 */
	bool HasAnyLegalMove(const TArray<FDominoTile>& Hand) const;

	/** Place the caller-approved first tile without applying start-rule policy. */
	FDominoBoardPlacementResult PlaceFirstTile(const FDominoTile& Tile);

	/** Place a tile on an explicitly selected end of a non-empty board. */
	FDominoBoardPlacementResult PlaceTile(
		const FDominoTile& Tile,
		EDominoBoardSide Side);

private:
	int32 LeftOpenPip = INDEX_NONE;
	int32 RightOpenPip = INDEX_NONE;
	TArray<FDominoBoardTile> PlayedTiles;
};
