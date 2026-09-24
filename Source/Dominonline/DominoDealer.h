// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoTile.h"

/** Why a domino deal could not be produced. */
enum class EDominoDealFailure : uint8
{
	None = 0,
	InvalidSourceSet,
	MaxAttemptsExceeded,
};

/** Pure-domain result of dealing the complete Double-Six set to four players. */
struct DOMINONLINE_API FDominoDealResult
{
	/** Four seven-tile hands on success; empty on failure. */
	TArray<TArray<FDominoTile>> Hands;

	/** Number of complete deal attempts made. */
	int32 AttemptCount = 0;

	/** Number of rejected deals before the returned result. */
	int32 RedealCount = 0;

	/** Explicit failure reason, or None on success. */
	EDominoDealFailure Failure = EDominoDealFailure::None;

	bool IsSuccess() const
	{
		return Failure == EDominoDealFailure::None;
	}
};

/**
 * Stateless, pure-domain shuffle/deal/redeal utility.
 *
 * Randomness is caller-owned. Tests can pass a deterministically seeded
 * FRandomStream; production callers can seed their stream from an appropriate
 * varying source without the dealer relying on hidden global random state.
 */
struct DOMINONLINE_API FDominoDealer
{
	static constexpr int32 PlayerCount = 4;
	static constexpr int32 TilesPerPlayer = 7;
	static constexpr int32 DefaultMaxAttempts = 100;

	/** Create, shuffle, and deal the standard 28-tile Double-Six set. */
	static FDominoDealResult DealStandardSet(
		FRandomStream& RandomStream,
		int32 MaxAttempts = DefaultMaxAttempts);

	/**
	 * Shuffle and deal a supplied standard Double-Six set.
	 *
	 * The source must contain exactly the 28 unique physical tiles in a standard
	 * set. Every rejected attempt is discarded in full and the original complete
	 * set is reshuffled before dealing all four hands again.
	 */
	static FDominoDealResult Deal(
		const TArray<FDominoTile>& SourceTiles,
		FRandomStream& RandomStream,
		int32 MaxAttempts = DefaultMaxAttempts);

private:
	static bool IsStandardSet(const TArray<FDominoTile>& SourceTiles);
	static void Shuffle(TArray<FDominoTile>& Tiles, FRandomStream& RandomStream);
};
