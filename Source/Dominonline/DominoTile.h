// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoTile.generated.h"

/**
 * FDominoTile
 *
 * Represents a single domino tile as a lightweight, pure-data struct.
 * This type is intentionally isolated from all gameplay, networking,
 * and rendering concerns. It carries only the two pip values and the
 * rules that are intrinsic to a single tile.
 *
 * Pip range for this game: 0..6 (double-six set, 28 tiles total).
 * Tile identity is unordered: [3|5] and [5|3] are the same physical tile.
 */
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominoTile
{
	GENERATED_BODY()

	// -------------------------------------------------------------------------
	// Constants
	// -------------------------------------------------------------------------

	/** Minimum pip value supported by this ruleset (inclusive). */
	static constexpr int32 MinPipValue = 0;

	/** Maximum pip value supported by this ruleset (inclusive). */
	static constexpr int32 MaxPipValue = 6;

	// -------------------------------------------------------------------------
	// Data
	// -------------------------------------------------------------------------

	/** Pip count on the left (or "first") side. Range: 0..MaxPipValue. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Domino",
		meta = (ClampMin = "0", ClampMax = "6"))
	int32 Left = 0;

	/** Pip count on the right (or "second") side. Range: 0..MaxPipValue. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Domino",
		meta = (ClampMin = "0", ClampMax = "6"))
	int32 Right = 0;

	// -------------------------------------------------------------------------
	// Constructors
	// -------------------------------------------------------------------------

	/** Default constructor — produces the valid [0|0] tile. */
	FDominoTile() = default;

	/**
	 * Construct from two pip values.
	 * Does not silently clamp invalid inputs, preserving true identity so invalid states
	 * are detectable. Triggers an ensureMsgf in development builds if values are out of range.
	 */
	FORCEINLINE FDominoTile(int32 InLeft, int32 InRight)
		: Left(InLeft)
		, Right(InRight)
	{
		ensureMsgf(IsValid(), TEXT("Invalid pip values for FDominoTile: [%d|%d]. Expected range: [%d..%d]."),
			InLeft, InRight, MinPipValue, MaxPipValue);
	}

	// -------------------------------------------------------------------------
	// Validation
	// -------------------------------------------------------------------------

	/** Returns true if the given pip value is within the legal range [0..MaxPipValue]. */
	static FORCEINLINE bool IsValidPip(int32 Pip)
	{
		return Pip >= MinPipValue && Pip <= MaxPipValue;
	}

	/** Returns true if both Left and Right pip values are valid for this ruleset. */
	FORCEINLINE bool IsValid() const
	{
		return IsValidPip(Left) && IsValidPip(Right);
	}

	/**
	 * Safe creation without triggering assertions.
	 * Returns true and writes OutTile if both pips are valid; otherwise returns false.
	 */
	static FORCEINLINE bool TryCreate(int32 InLeft, int32 InRight, FDominoTile& OutTile)
	{
		if (!IsValidPip(InLeft) || !IsValidPip(InRight))
		{
			return false;
		}
		OutTile = FDominoTile(InLeft, InRight);
		return true;
	}

	// -------------------------------------------------------------------------
	// Queries
	// -------------------------------------------------------------------------

	/** Returns true if both sides have the same pip count. */
	FORCEINLINE bool IsDouble() const
	{
		return Left == Right;
	}

	/** Returns the sum of both sides' pip counts. */
	FORCEINLINE int32 GetTotalPips() const
	{
		return Left + Right;
	}

	/**
	 * Returns true if either side matches the given pip value.
	 * An invalid pip (outside 0..MaxPipValue) always returns false.
	 */
	FORCEINLINE bool Contains(int32 Pip) const
	{
		if (!IsValidPip(Pip))
		{
			return false;
		}
		return Left == Pip || Right == Pip;
	}

	/**
	 * Given one side's pip value, returns the pip value of the OTHER side.
	 *
	 * Returns true on success; OutOtherSide is set to the opposing side's value.
	 * Returns false if Pip does not appear on this tile or is out of range; OutOtherSide is left unchanged.
	 *
	 * On a double [Pip|Pip] (e.g. [4|4]), querying Pip returns true and OutOtherSide is set to Pip (4).
	 */
	FORCEINLINE bool GetOtherSide(int32 Pip, int32& OutOtherSide) const
	{
		if (!IsValidPip(Pip))
		{
			return false;
		}

		if (Left == Pip)
		{
			OutOtherSide = Right;
			return true;
		}
		if (Right == Pip)
		{
			OutOtherSide = Left;
			return true;
		}
		return false;
	}

	// -------------------------------------------------------------------------
	// Comparison
	// -------------------------------------------------------------------------

	/**
	 * Tiles are equal when their pip sets are equal regardless of orientation.
	 * [3|5] == [5|3] because they are the same physical tile.
	 */
	FORCEINLINE bool operator==(const FDominoTile& Other) const
	{
		return (Left == Other.Left  && Right == Other.Right)
			|| (Left == Other.Right && Right == Other.Left);
	}

	FORCEINLINE bool operator!=(const FDominoTile& Other) const
	{
		return !(*this == Other);
	}

	// -------------------------------------------------------------------------
	// Debug / Display
	// -------------------------------------------------------------------------

	/** Returns a human-readable string e.g. "[3|5]". Useful for log output. */
	FORCEINLINE FString ToString() const
	{
		return FString::Printf(TEXT("[%d|%d]"), Left, Right);
	}
};

/**
 * GetTypeHash overload — required for FDominoTile to be usable as a TSet/TMap key.
 * Uses the canonical (min|max) orientation so that [3|5] and [5|3] hash identically.
 */
FORCEINLINE uint32 GetTypeHash(const FDominoTile& Tile)
{
	const int32 Lo = FMath::Min(Tile.Left, Tile.Right);
	const int32 Hi = FMath::Max(Tile.Left, Tile.Right);
	// Pack into a single 8-bit pair; Hi fits in 3 bits (0..6), Lo in 3 bits.
	return GetTypeHash(static_cast<uint8>((Hi << 3) | Lo));
}
