#pragma once

#include "CoreMinimal.h"
#include "DominoGameState.h"

/** Replays a finished hand on the table: the final chain is rebuilt tile by tile in play order. Presentation only. */
namespace DominoHandReplay
{
	constexpr double StepSeconds = .4;
	constexpr double HoldSeconds = 1.;
	/** Tiles on the table after Elapsed seconds; the first tile is there from the start. */
	DOMINONLINE_API int32 VisibleTiles(int32 Total, double Elapsed);
	DOMINONLINE_API bool IsFinished(int32 Total, double Elapsed);
	/** The first Count tiles in play order. */
	DOMINONLINE_API TArray<FDominoPublicBoardTile> Prefix(const TArray<FDominoPublicBoardTile>& Final, int32 Count);
}
