// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoTile.h"
#include "DominoHandRules.generated.h"

/**
 * EDominoHandRedeelReason
 *
 * Identifies which specific redeal rule triggered, or None if the hand is valid.
 * Multiple rules can theoretically fire on the same hand; the validator reports the
 * first one it finds (in A → B → C order), but all fired reasons are also available
 * via CheckAllReasons().
 */
UENUM(BlueprintType)
enum class EDominoHandRedealReason : uint8
{
	/** Hand is valid — no redeal required. */
	None = 0,

	/**
	 * Rule A: Exactly 5 tiles contain the same pip AND that group does NOT include
	 * that pip's double tile.
	 */
	FiveSamePipWithoutDouble,

	/**
	 * Rule B: 6 or 7 tiles contain the same pip (regardless of whether the double
	 * is present).
	 */
	SixOrMoreSamePip,

	/**
	 * Rule C: 5, 6, or 7 doubles in the initial hand.
	 */
	FiveOrMoreDoubles,
};

/**
 * FDominoHandValidationResult
 *
 * The outcome of validating a single player's initial hand.
 */
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominoHandValidationResult
{
	GENERATED_BODY()

	/** True when the hand must be redealt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Domino")
	bool bRequiresRedeal = false;

	/** Primary reason for the redeal (None when bRequiresRedeal == false). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Domino")
	EDominoHandRedealReason PrimaryReason = EDominoHandRedealReason::None;

	/**
	 * All reasons that fired (may contain more than one if multiple rules apply
	 * to the same hand). Empty when bRequiresRedeal == false.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Domino")
	TArray<EDominoHandRedealReason> AllReasons;

	/** Convenience: constructs a valid (no-redeal) result. */
	static FDominoHandValidationResult Valid()
	{
		return FDominoHandValidationResult{};
	}

	/** Convenience: constructs a redeal result with a primary and any extra reasons. */
	static FDominoHandValidationResult Redeal(EDominoHandRedealReason InPrimary,
	                                           TArray<EDominoHandRedealReason> InAllReasons)
	{
		FDominoHandValidationResult R;
		R.bRequiresRedeal  = true;
		R.PrimaryReason    = InPrimary;
		R.AllReasons       = MoveTemp(InAllReasons);
		return R;
	}
};

/**
 * FDominoHandRules
 *
 * Pure-domain, stateless utility that applies initial-hand redeal rules.
 *
 * Rules (per 101 Domino gameplay spec §§21–25):
 *
 *   Rule A — Exactly 5 tiles contain the same pip AND the pip's own double is absent
 *             → REDEAL required.
 *             If the five matching tiles include the pip's double → valid from this rule.
 *
 *   Rule B — 6 or 7 tiles contain the same pip (double presence is irrelevant)
 *             → REDEAL required.
 *
 *   Rule C — 5, 6, or 7 doubles in the initial hand
 *             → REDEAL required.
 *
 * This type operates only on FDominoTile values. It does not shuffle, deal, or
 * mutate the hand. It carries no state.
 */
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominoHandRules
{
	GENERATED_BODY()

	// -------------------------------------------------------------------------
	// Constants
	// -------------------------------------------------------------------------

	/** Expected number of tiles in a standard initial hand. */
	static constexpr int32 HandSize = 7;

	/** Rule A fires when exactly this many tiles share a pip and the double is absent. */
	static constexpr int32 RuleA_ExactCount = 5;

	/** Rule B fires when at least this many tiles share a pip. */
	static constexpr int32 RuleB_MinCount = 6;

	/** Rule C fires when at least this many doubles are in the hand. */
	static constexpr int32 RuleC_MinDoubles = 5;

	// -------------------------------------------------------------------------
	// Main API
	// -------------------------------------------------------------------------

	/**
	 * Validates a single player's initial hand for redeal conditions.
	 *
	 * @param Hand  Exactly 7 FDominoTile values representing the player's initial hand.
	 *              Passing a hand of a different size is a programming error and will
	 *              trigger an ensureMsgf in development builds; the function returns
	 *              Valid() in that case to avoid cascading failures.
	 * @return      FDominoHandValidationResult describing whether a redeal is required
	 *              and which rule(s) fired.
	 */
	static FDominoHandValidationResult ValidateHand(const TArray<FDominoTile>& Hand)
	{
		if (!ensureMsgf(Hand.Num() == HandSize,
		                TEXT("FDominoHandRules::ValidateHand expects exactly %d tiles, got %d."),
		                HandSize, Hand.Num()))
		{
			return FDominoHandValidationResult::Valid();
		}

		TArray<EDominoHandRedealReason> FiredReasons;

		// ----- Rule B and Rule A: count tiles per pip -------------------------
		// For each pip value 0..6, count how many tiles in the hand contain it.
		// Also track whether the pip's own double is present in the hand.
		for (int32 Pip = FDominoTile::MinPipValue; Pip <= FDominoTile::MaxPipValue; ++Pip)
		{
			int32 MatchCount = 0;
			bool bDoublePresent = false;

			for (const FDominoTile& Tile : Hand)
			{
				if (Tile.Contains(Pip))
				{
					++MatchCount;
					if (Tile.IsDouble())
					{
						bDoublePresent = true;
					}
				}
			}

			// Rule B: 6 or 7 tiles containing the same pip → always redeal.
			if (MatchCount >= RuleB_MinCount)
			{
				FiredReasons.AddUnique(EDominoHandRedealReason::SixOrMoreSamePip);
			}
			// Rule A: exactly 5 tiles containing the same pip WITHOUT the double.
			else if (MatchCount == RuleA_ExactCount && !bDoublePresent)
			{
				FiredReasons.AddUnique(EDominoHandRedealReason::FiveSamePipWithoutDouble);
			}
		}

		// ----- Rule C: count doubles in hand ----------------------------------
		int32 DoubleCount = 0;
		for (const FDominoTile& Tile : Hand)
		{
			if (Tile.IsDouble())
			{
				++DoubleCount;
			}
		}

		if (DoubleCount >= RuleC_MinDoubles)
		{
			FiredReasons.AddUnique(EDominoHandRedealReason::FiveOrMoreDoubles);
		}

		// ----- Build result ---------------------------------------------------
		if (FiredReasons.Num() == 0)
		{
			return FDominoHandValidationResult::Valid();
		}

		// Primary reason: pick in rule-priority order A → B → C (B is enumerated
		// before A because B is higher-count; however the enum values encode
		// A before B — we pick by enum value order for determinism).
		// Actual priority: FiveSamePipWithoutDouble < SixOrMoreSamePip < FiveOrMoreDoubles
		// We want A first in the spec sense; since B and A are mutually exclusive
		// per pip (can't have exactly 5 AND 6+ for the same pip), we pick the
		// lowest enum value present.
		EDominoHandRedealReason Primary = FiredReasons[0];
		for (EDominoHandRedealReason R : FiredReasons)
		{
			if (static_cast<uint8>(R) < static_cast<uint8>(Primary))
			{
				Primary = R;
			}
		}

		return FDominoHandValidationResult::Redeal(Primary, FiredReasons);
	}

	// -------------------------------------------------------------------------
	// Per-rule helpers (usable independently)
	// -------------------------------------------------------------------------

	/**
	 * Rule A check only.
	 * Returns true if exactly 5 tiles share any pip AND that pip's double is absent.
	 */
	static bool TriggersRuleA(const TArray<FDominoTile>& Hand)
	{
		for (int32 Pip = FDominoTile::MinPipValue; Pip <= FDominoTile::MaxPipValue; ++Pip)
		{
			int32 MatchCount = 0;
			bool bDoublePresent = false;

			for (const FDominoTile& Tile : Hand)
			{
				if (Tile.Contains(Pip))
				{
					++MatchCount;
					if (Tile.IsDouble())
					{
						bDoublePresent = true;
					}
				}
			}

			if (MatchCount == RuleA_ExactCount && !bDoublePresent)
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * Rule B check only.
	 * Returns true if 6 or more tiles share any pip.
	 */
	static bool TriggersRuleB(const TArray<FDominoTile>& Hand)
	{
		for (int32 Pip = FDominoTile::MinPipValue; Pip <= FDominoTile::MaxPipValue; ++Pip)
		{
			int32 MatchCount = 0;
			for (const FDominoTile& Tile : Hand)
			{
				if (Tile.Contains(Pip))
				{
					++MatchCount;
				}
			}
			if (MatchCount >= RuleB_MinCount)
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * Rule C check only.
	 * Returns true if 5 or more tiles in the hand are doubles.
	 */
	static bool TriggersRuleC(const TArray<FDominoTile>& Hand)
	{
		int32 DoubleCount = 0;
		for (const FDominoTile& Tile : Hand)
		{
			if (Tile.IsDouble())
			{
				++DoubleCount;
			}
		}
		return DoubleCount >= RuleC_MinDoubles;
	}
};
