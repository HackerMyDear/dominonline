#pragma once

#include "CoreMinimal.h"
#include "DominoGameState.h"

/** World units. The cube mesh's long axis is local X; its top is local +Z. */
struct DOMINONLINE_API FDominoBoardLayoutSettings
{
	// Tuned for top-down gameplay camera.
	// Dominoes are 2x larger than the previous 40x20 scale to ensure 28 tiles fit.
	float TileLength = 80.f;
	float TileWidth = 40.f;
	float TileHeight = 10.f;
	float NormalGap = 4.f;
	float DoubleGap = 8.f;
	float SafeXExtent = 480.f;
	float SafeYExtent = 480.f;
	float TurnMargin = 40.f;
	float RowSpacing = 120.f;
	// V1 keeps its opening-tile anchor. Compact V2 tables center the complete
	// footprint so a one-sided chain does not occupy just one half of the felt.
	bool bCenterFootprint = false;
};

struct DOMINONLINE_API FDominoBoardTileLayout
{
	FVector Position = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	FVector2D HalfExtent = FVector2D::ZeroVector;
	FVector2D Direction = FVector2D::ZeroVector;
	bool bDouble = false;
	bool bTurn = false;
	int32 NegativeAxisPip = INDEX_NONE;
	int32 PositiveAxisPip = INDEX_NONE;
	int32 PublicTileIndex = INDEX_NONE;
};

/** Pure presentation calculation. Output is chronological; input is logical board order.
 * Returns false (and no partial output) for malformed metadata or insufficient configured space.
 */
struct DOMINONLINE_API FDominoBoardLayout
{
	static bool Calculate(const TArray<FDominoPublicBoardTile>& History,
		TArray<FDominoBoardTileLayout>& Out, const FDominoBoardLayoutSettings& Settings = {});
	static bool Overlaps(const FDominoBoardTileLayout& A, const FDominoBoardTileLayout& B);
};
