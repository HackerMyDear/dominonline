#include "DominoHandReplay.h"

int32 DominoHandReplay::VisibleTiles(int32 Total, double Elapsed)
{
	if (Total <= 0) return 0;
	return FMath::Clamp(FMath::FloorToInt(FMath::Max(0., Elapsed) / StepSeconds) + 1, 1, Total);
}

bool DominoHandReplay::IsFinished(int32 Total, double Elapsed)
{
	return Elapsed >= FMath::Max(0, Total - 1) * StepSeconds + HoldSeconds;
}

TArray<FDominoPublicBoardTile> DominoHandReplay::Prefix(const TArray<FDominoPublicBoardTile>& Final, int32 Count)
{
	TArray<FDominoPublicBoardTile> Ordered = Final;
	Ordered.Sort([](const FDominoPublicBoardTile& A, const FDominoPublicBoardTile& B) { return A.PlacementSequence < B.PlacementSequence; });
	if (Count < Ordered.Num()) Ordered.SetNum(FMath::Max(0, Count));
	return Ordered;
}
