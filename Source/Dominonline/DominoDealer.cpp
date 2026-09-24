// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoDealer.h"

#include "DominoHandRules.h"
#include "DominoSet.h"

FDominoDealResult FDominoDealer::DealStandardSet(FRandomStream& RandomStream, int32 MaxAttempts)
{
	return Deal(FDominoSet::CreateStandardSet(), RandomStream, MaxAttempts);
}

FDominoDealResult FDominoDealer::Deal(
	const TArray<FDominoTile>& SourceTiles,
	FRandomStream& RandomStream,
	int32 MaxAttempts)
{
	FDominoDealResult Result;

	if (!IsStandardSet(SourceTiles))
	{
		Result.Failure = EDominoDealFailure::InvalidSourceSet;
		return Result;
	}

	if (MaxAttempts <= 0)
	{
		Result.Failure = EDominoDealFailure::MaxAttemptsExceeded;
		return Result;
	}

	for (int32 Attempt = 1; Attempt <= MaxAttempts; ++Attempt)
	{
		TArray<FDominoTile> ShuffledTiles = SourceTiles;
		Shuffle(ShuffledTiles, RandomStream);

		TArray<TArray<FDominoTile>> CandidateHands;
		CandidateHands.SetNum(PlayerCount);
		for (int32 PlayerIndex = 0; PlayerIndex < PlayerCount; ++PlayerIndex)
		{
			TArray<FDominoTile>& Hand = CandidateHands[PlayerIndex];
			Hand.Reserve(TilesPerPlayer);
			const int32 FirstTileIndex = PlayerIndex * TilesPerPlayer;
			for (int32 TileOffset = 0; TileOffset < TilesPerPlayer; ++TileOffset)
			{
				Hand.Add(ShuffledTiles[FirstTileIndex + TileOffset]);
			}
		}

		bool bAnyHandRequiresRedeal = false;
		for (const TArray<FDominoTile>& Hand : CandidateHands)
		{
			if (FDominoHandRules::ValidateHand(Hand).bRequiresRedeal)
			{
				bAnyHandRequiresRedeal = true;
				break;
			}
		}

		if (!bAnyHandRequiresRedeal)
		{
			Result.Hands = MoveTemp(CandidateHands);
			Result.AttemptCount = Attempt;
			Result.RedealCount = Attempt - 1;
			return Result;
		}
	}

	Result.AttemptCount = MaxAttempts;
	Result.RedealCount = MaxAttempts;
	Result.Failure = EDominoDealFailure::MaxAttemptsExceeded;
	return Result;
}

bool FDominoDealer::IsStandardSet(const TArray<FDominoTile>& SourceTiles)
{
	if (SourceTiles.Num() != FDominoSet::TotalTiles)
	{
		return false;
	}

	const TSet<FDominoTile> ExpectedTiles(FDominoSet::CreateStandardSet());
	TSet<FDominoTile> SeenTiles;
	SeenTiles.Reserve(FDominoSet::TotalTiles);

	for (const FDominoTile& Tile : SourceTiles)
	{
		if (!Tile.IsValid() || !ExpectedTiles.Contains(Tile) || SeenTiles.Contains(Tile))
		{
			return false;
		}
		SeenTiles.Add(Tile);
	}

	return SeenTiles.Num() == ExpectedTiles.Num();
}

void FDominoDealer::Shuffle(TArray<FDominoTile>& Tiles, FRandomStream& RandomStream)
{
	// Fisher-Yates shuffle with the caller's stream; no global RNG is touched.
	for (int32 Index = Tiles.Num() - 1; Index > 0; --Index)
	{
		const int32 SwapIndex = RandomStream.RandRange(0, Index);
		if (SwapIndex != Index)
		{
			Tiles.Swap(Index, SwapIndex);
		}
	}
}
