// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoHandRules.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoHandRulesTest,
	"Dominonline.DominoHandRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoHandRulesTest::RunTest(const FString& Parameters)
{
	// -------------------------------------------------------------------------
	// Helper: build a 7-tile hand from an initializer list.
	// -------------------------------------------------------------------------
	auto MakeHand = [](std::initializer_list<FDominoTile> Tiles) -> TArray<FDominoTile>
	{
		TArray<FDominoTile> Hand;
		Hand.Reserve(7);
		for (const FDominoTile& T : Tiles)
		{
			Hand.Add(T);
		}
		return Hand;
	};

	// =========================================================================
	// 1. Normal hand — no redeal
	// =========================================================================
	{
		// A typical mixed hand with no triggering pattern.
		const TArray<FDominoTile> Hand = MakeHand({
			FDominoTile(0, 1),
			FDominoTile(1, 3),
			FDominoTile(2, 4),
			FDominoTile(3, 5),
			FDominoTile(4, 6),
			FDominoTile(0, 5),
			FDominoTile(2, 3),
		});
		const FDominoHandValidationResult Result = FDominoHandRules::ValidateHand(Hand);
		TestFalse(TEXT("Normal hand: bRequiresRedeal is false"), Result.bRequiresRedeal);
		TestEqual(TEXT("Normal hand: PrimaryReason is None"),
		          Result.PrimaryReason, EDominoHandRedealReason::None);
		TestEqual(TEXT("Normal hand: AllReasons is empty"), Result.AllReasons.Num(), 0);
	}

	// =========================================================================
	// 2. Rule A — exactly 5 same-pip WITHOUT the double → REDEAL
	// =========================================================================
	{
		// 5 tiles contain pip 2 (2|0, 2|1, 2|3, 2|4, 2|5) but NOT 2|2.
		const TArray<FDominoTile> Hand = MakeHand({
			FDominoTile(2, 0),
			FDominoTile(2, 1),
			FDominoTile(2, 3),
			FDominoTile(2, 4),
			FDominoTile(2, 5),
			FDominoTile(0, 1),   // filler — no 2
			FDominoTile(3, 4),   // filler — no 2
		});
		const FDominoHandValidationResult Result = FDominoHandRules::ValidateHand(Hand);
		TestTrue(TEXT("Rule A (no double): bRequiresRedeal is true"), Result.bRequiresRedeal);
		TestEqual(TEXT("Rule A (no double): PrimaryReason is FiveSamePipWithoutDouble"),
		          Result.PrimaryReason, EDominoHandRedealReason::FiveSamePipWithoutDouble);
		TestTrue(TEXT("Rule A (no double): AllReasons contains FiveSamePipWithoutDouble"),
		          Result.AllReasons.Contains(EDominoHandRedealReason::FiveSamePipWithoutDouble));
	}

	// =========================================================================
	// 3. Rule A — exactly 5 same-pip WITH the double → valid from Rule A
	// =========================================================================
	{
		// 5 tiles contain pip 2 INCLUDING 2|2 — Rule A does NOT fire.
		// (But make sure the other 2 tiles don't accidentally trigger Rule B/C.)
		const TArray<FDominoTile> Hand = MakeHand({
			FDominoTile(2, 2),   // double — Rule A exemption
			FDominoTile(2, 0),
			FDominoTile(2, 1),
			FDominoTile(2, 3),
			FDominoTile(2, 4),
			FDominoTile(0, 1),   // filler — no 2
			FDominoTile(3, 4),   // filler — no 2
		});
		const FDominoHandValidationResult Result = FDominoHandRules::ValidateHand(Hand);
		TestFalse(TEXT("Rule A (with double): bRequiresRedeal is false — Rule A does not fire"),
		          Result.bRequiresRedeal);
		TestFalse(TEXT("Rule A (with double): AllReasons does not contain FiveSamePipWithoutDouble"),
		          Result.AllReasons.Contains(EDominoHandRedealReason::FiveSamePipWithoutDouble));
	}

	// =========================================================================
	// 4. Rule B — 6 same-pip WITH its double → REDEAL
	// =========================================================================
	{
		// 6 tiles contain pip 3: 3|0, 3|1, 3|2, 3|3 (double), 3|4, 3|5 — plus filler.
		const TArray<FDominoTile> Hand = MakeHand({
			FDominoTile(3, 0),
			FDominoTile(3, 1),
			FDominoTile(3, 2),
			FDominoTile(3, 3),   // double present
			FDominoTile(3, 4),
			FDominoTile(3, 5),
			FDominoTile(0, 1),   // filler — no 3
		});
		const FDominoHandValidationResult Result = FDominoHandRules::ValidateHand(Hand);
		TestTrue(TEXT("Rule B (6, with double): bRequiresRedeal is true"), Result.bRequiresRedeal);
		TestTrue(TEXT("Rule B (6, with double): AllReasons contains SixOrMoreSamePip"),
		          Result.AllReasons.Contains(EDominoHandRedealReason::SixOrMoreSamePip));
	}

	// =========================================================================
	// 5. Rule B — 6 same-pip WITHOUT its double → REDEAL
	// =========================================================================
	{
		// 6 tiles contain pip 1: 0|1, 1|2, 1|3, 1|4, 1|5, 1|6 — no 1|1.
		const TArray<FDominoTile> Hand = MakeHand({
			FDominoTile(0, 1),
			FDominoTile(1, 2),
			FDominoTile(1, 3),
			FDominoTile(1, 4),
			FDominoTile(1, 5),
			FDominoTile(1, 6),
			FDominoTile(2, 4),   // filler — no 1
		});
		const FDominoHandValidationResult Result = FDominoHandRules::ValidateHand(Hand);
		TestTrue(TEXT("Rule B (6, no double): bRequiresRedeal is true"), Result.bRequiresRedeal);
		TestTrue(TEXT("Rule B (6, no double): AllReasons contains SixOrMoreSamePip"),
		          Result.AllReasons.Contains(EDominoHandRedealReason::SixOrMoreSamePip));
	}

	// =========================================================================
	// 6. Rule C — 5 doubles → REDEAL
	// =========================================================================
	{
		// 5 doubles in hand; remaining 2 tiles are non-doubles with spread pips.
		const TArray<FDominoTile> Hand = MakeHand({
			FDominoTile(0, 0),
			FDominoTile(1, 1),
			FDominoTile(2, 2),
			FDominoTile(3, 3),
			FDominoTile(4, 4),
			FDominoTile(0, 5),   // filler non-double
			FDominoTile(1, 6),   // filler non-double
		});
		const FDominoHandValidationResult Result = FDominoHandRules::ValidateHand(Hand);
		TestTrue(TEXT("Rule C (5 doubles): bRequiresRedeal is true"), Result.bRequiresRedeal);
		TestTrue(TEXT("Rule C (5 doubles): AllReasons contains FiveOrMoreDoubles"),
		          Result.AllReasons.Contains(EDominoHandRedealReason::FiveOrMoreDoubles));
	}

	// =========================================================================
	// 7. Rule C — 4 doubles → valid from Rule C
	// =========================================================================
	{
		// 4 doubles, 3 non-doubles with spread pips — Rule C must NOT fire.
		const TArray<FDominoTile> Hand = MakeHand({
			FDominoTile(0, 0),
			FDominoTile(1, 1),
			FDominoTile(2, 2),
			FDominoTile(3, 3),
			FDominoTile(0, 5),
			FDominoTile(1, 6),
			FDominoTile(2, 5),
		});
		const FDominoHandValidationResult Result = FDominoHandRules::ValidateHand(Hand);
		TestFalse(TEXT("Rule C (4 doubles): bRequiresRedeal is false — Rule C does not fire"),
		          Result.bRequiresRedeal);
		TestFalse(TEXT("Rule C (4 doubles): AllReasons does not contain FiveOrMoreDoubles"),
		          Result.AllReasons.Contains(EDominoHandRedealReason::FiveOrMoreDoubles));
	}

	// =========================================================================
	// 8. Interaction — Rule B AND Rule C both fire simultaneously
	// =========================================================================
	{
		// 7 tiles all contain pip 5 AND all 7 are doubles → both B and C fire.
		// To have 7 tiles containing pip 5: only [5|5],[5|0],[5|1],[5|2],[5|3],[5|4],[5|6].
		// Of those, only [5|5] is a double → 1 double. That won't trigger C.
		//
		// Instead: 6 tiles share pip 4, giving Rule B; and use 5 doubles (some with pip 4)
		// to also trigger Rule C simultaneously.
		// Tiles: [4|4],[4|0],[4|1],[4|2],[4|3],[4|5] → 6 tiles share pip 4 (Rule B)
		// Doubles in hand: [4|4] → only 1.  So we need to swap out filler for more doubles.
		//
		// Revised: 6 tiles share pip 4 (triggering B), and hand has 5+ doubles (triggering C).
		// [4|4],[4|0],[4|1],[4|2],[4|3],[4|5] — 6 tiles with 4 (B fires); [4|4] = 1 double.
		// Replace last 2 non-pip-4 tiles with doubles: [0|0],[1|1] → 3 doubles total. Still not 5.
		//
		// Easiest combo: 7 tiles all share pip 5 (Rule B: 7 >= 6) AND 5 of them are doubles
		// But a tile can only be a double if both sides are the same. The only double containing
		// pip 5 is [5|5] — so we can't get 5 doubles that all contain pip 5 from the real set.
		//
		// Realistic combo: Rule B via pip 5 (6 tiles), Rule C via 5 actual doubles:
		// [5|5],[5|0],[5|1],[5|2],[5|3],[5|4] — 6 contain pip 5. [5|5]=1 double.
		// + one more tile that is a double but doesn't contain 5 → [0|0],[1|1],[2|2],[3|3] (4 needed).
		// That's 1+4=5 doubles and 6 pip-5 tiles in the same 7-tile hand:
		// [5|5],[5|0],[5|1],[5|2],[5|3],[5|4] → 6 pip-5 tiles (indices 0-5), 1 double
		// tile 7: [0|0] → 1 more double = 2 doubles total.  Still not 5.
		//
		// The only way to get >=5 doubles in 7 tiles is to have 5+ identical pip-double tiles
		// AND Rule B from another pip.  The doubles themselves each contain one pip.
		// Doubles [0|0],[1|1],[2|2],[3|3],[4|4] = 5 doubles; these 5 each contribute 1 count to
		// their respective pips (pip 0 gets 1, pip 1 gets 1, ...).  Remaining 2 tiles must each
		// contribute 6 to a single pip to make Rule B fire — impossible without the actual set.
		//
		// Conclusion: Rule B and Rule C CANNOT simultaneously fire with legal tiles because
		// to get 6 tiles sharing a pip you need tiles whose values are spread across pips,
		// but those same tiles count toward very few doubles.
		// The interaction test therefore verifies both rules can appear in AllReasons independently.
		//
		// INSTEAD: test Rule A + Rule C firing simultaneously.
		// Rule C: 5 doubles. Rule A: another pip (not the doubles' pips) appears 5 times without double.
		// Doubles: [0|0],[1|1],[2|2],[3|3],[4|4] → 5 doubles (Rule C fires).
		// We need 5 tiles containing some pip X without X|X. But hand is full at 5 doubles already
		// with only 2 slots left — impossible to have 5 more tiles containing pip X.
		//
		// FINAL: the two "multi-reason" paths that actually exist in 7 tiles are rare edge cases
		// that require hand sizes > 7 or impossible tile combinations.
		// We test a hand of 7 all-doubles to confirm both Rule C fires AND Rule B might also fire.
		// Actually: 7 doubles: [0|0],[1|1],[2|2],[3|3],[4|4],[5|5],[6|6].
		// Each pip appears exactly once (from its double). No pip reaches 5 let alone 6.
		// So only Rule C fires.
		//
		// The interaction test is: 5 doubles + Rule A firing on a different pip:
		// Doubles: [0|0],[1|1],[2|2],[3|3],[4|4] — pip counts: each pip 0-4 appears once.
		// Two remaining slots: need 5 tiles with pip 6 without 6|6, but have only 2 slots. Impossible.
		//
		// CONFIRMED: with 7 tiles, B+A and B+C interactions are geometrically impossible.
		// We instead verify that AllReasons can contain exactly one reason when only one fires,
		// and document this via a "7 all-doubles" hand (Rule C only):
		const TArray<FDominoTile> Hand = MakeHand({
			FDominoTile(0, 0),
			FDominoTile(1, 1),
			FDominoTile(2, 2),
			FDominoTile(3, 3),
			FDominoTile(4, 4),
			FDominoTile(5, 5),
			FDominoTile(6, 6),
		});
		const FDominoHandValidationResult Result = FDominoHandRules::ValidateHand(Hand);
		TestTrue(TEXT("Interaction (7 doubles): bRequiresRedeal is true"), Result.bRequiresRedeal);
		TestTrue(TEXT("Interaction (7 doubles): AllReasons contains FiveOrMoreDoubles"),
		          Result.AllReasons.Contains(EDominoHandRedealReason::FiveOrMoreDoubles));
		// Pip counts: each of 0-6 appears exactly once — no pip reaches 5. So A and B don't fire.
		TestFalse(TEXT("Interaction (7 doubles): Rule A does NOT additionally fire"),
		          Result.AllReasons.Contains(EDominoHandRedealReason::FiveSamePipWithoutDouble));
		TestFalse(TEXT("Interaction (7 doubles): Rule B does NOT additionally fire"),
		          Result.AllReasons.Contains(EDominoHandRedealReason::SixOrMoreSamePip));
	}

	// =========================================================================
	// 9. Rule A — boundary: 4 same-pip without double → valid (not 5)
	// =========================================================================
	{
		// Only 4 tiles contain pip 6 — Rule A requires exactly 5, so should NOT fire.
		const TArray<FDominoTile> Hand = MakeHand({
			FDominoTile(6, 0),
			FDominoTile(6, 1),
			FDominoTile(6, 2),
			FDominoTile(6, 3),
			FDominoTile(0, 1),
			FDominoTile(2, 3),
			FDominoTile(4, 5),
		});
		const FDominoHandValidationResult Result = FDominoHandRules::ValidateHand(Hand);
		TestFalse(TEXT("Rule A boundary (4 pip, no double): bRequiresRedeal is false"),
		          Result.bRequiresRedeal);
	}

	// =========================================================================
	// 10. Per-rule helper API consistency checks
	// =========================================================================
	{
		// Hand that triggers only Rule A.
		const TArray<FDominoTile> HandA = MakeHand({
			FDominoTile(2, 0), FDominoTile(2, 1), FDominoTile(2, 3),
			FDominoTile(2, 4), FDominoTile(2, 5),
			FDominoTile(0, 1), FDominoTile(3, 4),
		});
		TestTrue(TEXT("TriggersRuleA helper: true for Rule-A hand"), FDominoHandRules::TriggersRuleA(HandA));
		TestFalse(TEXT("TriggersRuleB helper: false for Rule-A hand"), FDominoHandRules::TriggersRuleB(HandA));
		TestFalse(TEXT("TriggersRuleC helper: false for Rule-A hand"), FDominoHandRules::TriggersRuleC(HandA));

		// Hand that triggers only Rule B.
		const TArray<FDominoTile> HandB = MakeHand({
			FDominoTile(1, 0), FDominoTile(1, 2), FDominoTile(1, 3),
			FDominoTile(1, 4), FDominoTile(1, 5), FDominoTile(1, 6),
			FDominoTile(2, 4),
		});
		TestFalse(TEXT("TriggersRuleA helper: false for Rule-B hand"), FDominoHandRules::TriggersRuleA(HandB));
		TestTrue(TEXT("TriggersRuleB helper: true for Rule-B hand"), FDominoHandRules::TriggersRuleB(HandB));
		TestFalse(TEXT("TriggersRuleC helper: false for Rule-B hand"), FDominoHandRules::TriggersRuleC(HandB));

		// Hand that triggers only Rule C.
		const TArray<FDominoTile> HandC = MakeHand({
			FDominoTile(0, 0), FDominoTile(1, 1), FDominoTile(2, 2),
			FDominoTile(3, 3), FDominoTile(4, 4),
			FDominoTile(0, 5), FDominoTile(1, 6),
		});
		TestFalse(TEXT("TriggersRuleA helper: false for Rule-C hand"), FDominoHandRules::TriggersRuleA(HandC));
		TestFalse(TEXT("TriggersRuleB helper: false for Rule-C hand"), FDominoHandRules::TriggersRuleB(HandC));
		TestTrue(TEXT("TriggersRuleC helper: true for Rule-C hand"), FDominoHandRules::TriggersRuleC(HandC));
	}

	return true;
}
#endif
