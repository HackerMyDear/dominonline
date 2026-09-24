// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoTile.h"
#include "DominoSet.generated.h"

/**
 * FDominoSet
 *
 * Lightweight pure-domain utility for managing a collection of domino tiles,
 * specifically generating a standard Double-Six domino set.
 *
 * A standard Double-Six set contains exactly 28 unique physical tiles:
 * [0|0] ... [0|6]
 * [1|1] ... [1|6]
 * ...
 * [6|6]
 *
 * Generation follows a deterministic canonical order where every tile satisfies Left <= Right.
 */
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominoSet
{
	GENERATED_BODY()

	// -------------------------------------------------------------------------
	// Constants
	// -------------------------------------------------------------------------

	/**
	 * Total number of unique tiles in a standard set:
	 * (N + 1) * (N + 2) / 2 where N = (MaxPipValue - MinPipValue).
	 * For a double-six set (0..6), this is exactly 28 tiles.
	 */
	static constexpr int32 TotalTiles =
		((FDominoTile::MaxPipValue - FDominoTile::MinPipValue + 1) *
		 (FDominoTile::MaxPipValue - FDominoTile::MinPipValue + 2)) / 2;

	/** Total number of double tiles [0|0]..[6|6], exactly 7 for double-six. */
	static constexpr int32 DoubleCount =
		FDominoTile::MaxPipValue - FDominoTile::MinPipValue + 1;

	// -------------------------------------------------------------------------
	// Data
	// -------------------------------------------------------------------------

	/** Tiles contained in this set instance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Domino")
	TArray<FDominoTile> Tiles;

	// -------------------------------------------------------------------------
	// Constructors
	// -------------------------------------------------------------------------

	/** Default constructor — creates an empty set instance. */
	FDominoSet() = default;

	// -------------------------------------------------------------------------
	// Generation
	// -------------------------------------------------------------------------

	/**
	 * Generates the standard 28-tile Double-Six domino set into the given array.
	 *
	 * Guarantees:
	 * - Exactly 28 tiles
	 * - Every pip within [MinPipValue..MaxPipValue] (0..6)
	 * - Every physical tile combination appears exactly once
	 * - No orientation duplicates (e.g. [2|5] exists, [5|2] is not generated)
	 * - All 7 doubles included ([0|0] through [6|6])
	 * - Deterministic canonical order: first tile is [0|0], last is [6|6], and Left <= Right for all tiles
	 */
	static void GenerateStandardSet(TArray<FDominoTile>& OutTiles)
	{
		OutTiles.Reset(TotalTiles);
		for (int32 Left = FDominoTile::MinPipValue; Left <= FDominoTile::MaxPipValue; ++Left)
		{
			for (int32 Right = Left; Right <= FDominoTile::MaxPipValue; ++Right)
			{
				OutTiles.Emplace(Left, Right);
			}
		}
	}

	/**
	 * Creates and returns a new standard 28-tile Double-Six domino set in canonical order.
	 */
	static TArray<FDominoTile> CreateStandardSet()
	{
		TArray<FDominoTile> SetTiles;
		GenerateStandardSet(SetTiles);
		return SetTiles;
	}

	/**
	 * Factory: creates an FDominoSet instance populated with the standard 28 tiles.
	 */
	static FDominoSet CreatePopulatedSet()
	{
		FDominoSet Set;
		GenerateStandardSet(Set.Tiles);
		return Set;
	}
};
