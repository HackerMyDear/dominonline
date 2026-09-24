// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoTile.h"

/** Why a starting player could not be resolved from a set of dealt hands. */
enum class EDominoStartResolutionFailure : uint8
{
	None = 0,
	InvalidPlayerCount,
	InvalidHandSize,
	MissingRequiredTile,
	DuplicateRequiredTile,
	InvalidTile,
	DuplicateTile,
};

/** Explicit result of locating the owner of the mandatory starting double. */
struct DOMINONLINE_API FDominoStartResolution
{
	/** Owning player in [0..3] on success; INDEX_NONE on failure. */
	int32 PlayerIndex = INDEX_NONE;

	/** Explicit failure reason, or None on success. */
	EDominoStartResolutionFailure Failure = EDominoStartResolutionFailure::None;

	bool IsSuccess() const
	{
		return Failure == EDominoStartResolutionFailure::None;
	}
};

/**
 * Pure-domain state for the mandatory starting-double cycle in a 101 game.
 *
 * The cycle is 1|1 through 6|6, then 0|0, then back to 1|1. Resolving
 * ownership is read-only; only an explicit Advance() changes the state.
 */
struct DOMINONLINE_API FDominoStartRule
{
	static constexpr int32 PlayerCount = 4;
	static constexpr int32 TilesPerPlayer = 7;

	/** A new game starts with 1|1. */
	FDominoStartRule() = default;

	/** Return the currently required starting double. */
	FDominoTile GetRequiredTile() const;

	/** Advance once through the seven-step mandatory-double cycle. */
	void Advance();

	/**
	 * Find the unique player who owns the currently required starting double.
	 * The input must be four seven-tile hands with valid, unique physical tiles.
	 */
	FDominoStartResolution ResolveStartingPlayer(
		const TArray<TArray<FDominoTile>>& Hands) const;

private:
	int32 RequiredDoublePip = 1;
};
