#include "DominoBoardLayout.h"

bool FDominoBoardLayout::Overlaps(const FDominoBoardTileLayout& A, const FDominoBoardTileLayout& B)
{
	return FMath::Abs(A.Position.X - B.Position.X) < A.HalfExtent.X + B.HalfExtent.X - KINDA_SMALL_NUMBER &&
		FMath::Abs(A.Position.Y - B.Position.Y) < A.HalfExtent.Y + B.HalfExtent.Y - KINDA_SMALL_NUMBER;
}

bool FDominoBoardLayout::Calculate(const TArray<FDominoPublicBoardTile>& History,
	TArray<FDominoBoardTileLayout>& Out, const FDominoBoardLayoutSettings& S)
{
	Out.Reset();
	if (History.IsEmpty()) return true;
	if (S.TileLength < S.TileWidth || S.TileWidth <= 0 || S.TileHeight <= 0 ||
		S.NormalGap < 0 || S.DoubleGap < 0 || S.TurnMargin < 0 || S.RowSpacing < S.TileLength + S.NormalGap)
		return false;

	TArray<int32> Order;
	Order.Init(INDEX_NONE, History.Num());
	for (int32 I = 0; I < History.Num(); ++I)
	{
		const auto& Tile = History[I];
		if (!Order.IsValidIndex(Tile.PlacementSequence) || Order[Tile.PlacementSequence] != INDEX_NONE ||
			(Tile.PlacementSequence == 0 ? Tile.PlacementSide != INDEX_NONE :
				(Tile.PlacementSide != 0 && Tile.PlacementSide != 1))) return false;
		Order[Tile.PlacementSequence] = I;
	}

	auto MakeTile = [&](int32 Index, FVector2D Center, FVector2D Direction, bool bTurn)
	{
		const auto& Tile = History[Index];
		FDominoBoardTileLayout Result;
		Result.PublicTileIndex = Index;
		Result.bDouble = Tile.LeftPip == Tile.RightPip;
		Result.bTurn = bTurn;
		Result.Direction = Direction;
		Result.Position = FVector(Center.X, Center.Y, S.TileHeight * .5f);
		// Local -X is the matching half on a right extension, +X on a left extension.
		Result.NegativeAxisPip = Tile.PlacementSide == 0 ? Tile.OrientedRight : Tile.OrientedLeft;
		Result.PositiveAxisPip = Tile.PlacementSide == 0 ? Tile.OrientedLeft : Tile.OrientedRight;

		// Explicit transform composition
		const float BoardHeadingYaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
		const float DoubleOrientationOffset = Result.bDouble ? 90.0f : 0.0f;
		Result.Rotation = FRotator(0.0f, BoardHeadingYaw + DoubleOrientationOffset, 0.0f);

		const FVector2D Axis = Result.bDouble ? FVector2D(-Direction.Y, Direction.X) : Direction;
		Result.HalfExtent = FVector2D(FMath::Abs(Axis.X) * S.TileLength + FMath::Abs(Axis.Y) * S.TileWidth,
			FMath::Abs(Axis.Y) * S.TileLength + FMath::Abs(Axis.X) * S.TileWidth) * .5f;
		return Result;
	};
	auto Fits = [&](const FDominoBoardTileLayout& Tile)
	{
		if (S.bCenterFootprint)
		{
			// Test the centered footprint, not a one-sided branch's distance from
			// the opening. The latter rejects usable rows before recentering.
			FVector2D Min(Tile.Position.X - Tile.HalfExtent.X, Tile.Position.Y - Tile.HalfExtent.Y);
			FVector2D Max(Tile.Position.X + Tile.HalfExtent.X, Tile.Position.Y + Tile.HalfExtent.Y);
			for (const auto& Existing : Out)
			{
				Min.X = FMath::Min(Min.X, Existing.Position.X - Existing.HalfExtent.X);
				Min.Y = FMath::Min(Min.Y, Existing.Position.Y - Existing.HalfExtent.Y);
				Max.X = FMath::Max(Max.X, Existing.Position.X + Existing.HalfExtent.X);
				Max.Y = FMath::Max(Max.Y, Existing.Position.Y + Existing.HalfExtent.Y);
			}
			if (Max.X-Min.X > 2.f*(S.SafeXExtent-S.TurnMargin) + KINDA_SMALL_NUMBER ||
				Max.Y-Min.Y > 2.f*(S.SafeYExtent-S.TurnMargin) + KINDA_SMALL_NUMBER) return false;
		}
		else if (FMath::Abs(Tile.Position.X) + Tile.HalfExtent.X > S.SafeXExtent - S.TurnMargin ||
			FMath::Abs(Tile.Position.Y) + Tile.HalfExtent.Y > S.SafeYExtent - S.TurnMargin) return false;
		for (const auto& Existing : Out) if (Overlaps(Tile, Existing)) return false;
		return true;
	};
	const auto First = MakeTile(Order[0], FVector2D::ZeroVector, FVector2D(0, 1), false);
	if (!Fits(First)) return false;
	Out.Add(First);
	struct FEndpoint
	{
		int32 Tile = 0;
		FVector2D Direction;
		float RowStartX = 0;
		float HorizontalSign;
	};
	// Opposite half-planes reserve separate lanes for independently growing branches.
	FEndpoint Ends[2] = {{0, FVector2D(0, -1), 0, -1}, {0, FVector2D(0, 1), 0, 1}};
	for (int32 Sequence = 1; Sequence < Order.Num(); ++Sequence)
	{
		const int32 Index = Order[Sequence];
		auto& End = Ends[History[Index].PlacementSide];
		const auto Previous = Out[End.Tile];
		const FVector2D Center(Previous.Position.X, Previous.Position.Y);
		const bool bDouble = History[Index].LeftPip == History[Index].RightPip;
		const float Along = (bDouble ? S.TileWidth : S.TileLength) * .5f;
		const float PreviousAlong = (Previous.bDouble ? S.TileWidth : S.TileLength) * .5f;
		const float Gap = bDouble || Previous.bDouble ? S.DoubleGap : S.NormalGap;
		const bool bVertical = End.Direction.X != 0;
		const FVector2D TurnDirection = bVertical ? FVector2D(0, -End.HorizontalSign) :
			FVector2D(History[Index].PlacementSide == 0 ? -1 : 1, 0);
		// An elbow touches the SIDE of the previous terminal pip half. No diagonal jumps.
		const float TerminalOffset = Previous.bDouble ? 0 : (S.TileLength - S.TileWidth) * .5f;
		const float PreviousAcross = (Previous.bDouble ? S.TileLength : S.TileWidth) * .5f;
		auto Straight = MakeTile(Index, Center + End.Direction * (PreviousAlong + Along + Gap), End.Direction, false);
		auto Turn = MakeTile(Index, Center + End.Direction * TerminalOffset +
			TurnDirection * (PreviousAcross + Along + Gap), TurnDirection, true);
		const bool bRowClear = bVertical && FMath::Abs(Turn.Position.X - End.RowStartX) >= S.RowSpacing;
		// Reserve the worst-case corner footprint, including a double on the next move.
		const bool bApproachingEdge = !bVertical && FMath::Abs(Straight.Position.Y) +
			S.TileLength * .5f + (S.TileLength - S.TileWidth) * .5f > S.SafeYExtent - S.TurnMargin;
		const bool bTakeTurn = bRowClear || bApproachingEdge || !Fits(Straight);
		FDominoBoardTileLayout Next;
		if (bTakeTurn && Fits(Turn))
		{
			Next = Turn;
			if (bVertical) End.HorizontalSign = TurnDirection.Y;
			else End.RowStartX = Center.X;
			End.Direction = TurnDirection;
		}
		else if (Fits(Straight)) Next = Straight;
		else { Out.Reset(); return false; }
		End.Tile = Out.Add(Next);
	}
	if (S.bCenterFootprint)
	{
		FBox Bounds(ForceInit);
		for (const auto& Tile : Out)
		{
			const FVector Extent(Tile.HalfExtent.X, Tile.HalfExtent.Y, 0.f);
			Bounds += Tile.Position - Extent;
			Bounds += Tile.Position + Extent;
		}
		const FVector Center(Bounds.GetCenter().X, Bounds.GetCenter().Y, 0.f);
		for (auto& Tile : Out) Tile.Position -= Center;
	}
	return true;
}
