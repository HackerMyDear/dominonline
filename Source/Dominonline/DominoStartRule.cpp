// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoStartRule.h"

FDominoTile FDominoStartRule::GetRequiredTile() const
{
	return FDominoTile(RequiredDoublePip, RequiredDoublePip);
}

void FDominoStartRule::Advance()
{
	if (RequiredDoublePip == FDominoTile::MaxPipValue)
	{
		RequiredDoublePip = FDominoTile::MinPipValue;
	}
	else if (RequiredDoublePip == FDominoTile::MinPipValue)
	{
		RequiredDoublePip = 1;
	}
	else
	{
		++RequiredDoublePip;
	}
}

FDominoStartResolution FDominoStartRule::ResolveStartingPlayer(
	const TArray<TArray<FDominoTile>>& Hands) const
{
	FDominoStartResolution Result;

	if (Hands.Num() != PlayerCount)
	{
		Result.Failure = EDominoStartResolutionFailure::InvalidPlayerCount;
		return Result;
	}

	for (const TArray<FDominoTile>& Hand : Hands)
	{
		if (Hand.Num() != TilesPerPlayer)
		{
			Result.Failure = EDominoStartResolutionFailure::InvalidHandSize;
			return Result;
		}
	}

	const FDominoTile RequiredTile = GetRequiredTile();
	int32 RequiredTileCount = 0;
	int32 OwningPlayerIndex = INDEX_NONE;
	for (int32 PlayerIndex = 0; PlayerIndex < Hands.Num(); ++PlayerIndex)
	{
		for (const FDominoTile& Tile : Hands[PlayerIndex])
		{
			if (Tile == RequiredTile)
			{
				++RequiredTileCount;
				OwningPlayerIndex = PlayerIndex;
			}
		}
	}

	if (RequiredTileCount == 0)
	{
		Result.Failure = EDominoStartResolutionFailure::MissingRequiredTile;
		return Result;
	}
	if (RequiredTileCount > 1)
	{
		Result.Failure = EDominoStartResolutionFailure::DuplicateRequiredTile;
		return Result;
	}

	TSet<FDominoTile> SeenTiles;
	SeenTiles.Reserve(PlayerCount * TilesPerPlayer);
	for (const TArray<FDominoTile>& Hand : Hands)
	{
		for (const FDominoTile& Tile : Hand)
		{
			if (!Tile.IsValid())
			{
				Result.Failure = EDominoStartResolutionFailure::InvalidTile;
				return Result;
			}
			if (SeenTiles.Contains(Tile))
			{
				Result.Failure = EDominoStartResolutionFailure::DuplicateTile;
				return Result;
			}
			SeenTiles.Add(Tile);
		}
	}

	Result.PlayerIndex = OwningPlayerIndex;
	return Result;
}
