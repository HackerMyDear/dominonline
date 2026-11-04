// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoTile.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoTileTest,
	"Dominonline.DominoTile",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoTileTest::RunTest(const FString& Parameters)
{
	// 1. Default tile is 0|0
	{
		const FDominoTile DefaultTile;
		TestEqual(TEXT("Default tile Left is 0"), DefaultTile.Left, 0);
		TestEqual(TEXT("Default tile Right is 0"), DefaultTile.Right, 0);
		TestTrue(TEXT("Default tile IsDouble() is true"), DefaultTile.IsDouble());
		TestEqual(TEXT("Default tile GetTotalPips() is 0"), DefaultTile.GetTotalPips(), 0);
		TestTrue(TEXT("Default tile IsValid() is true"), DefaultTile.IsValid());
	}

	// 2. IsDouble()
	{
		const FDominoTile DoubleSix(6, 6);
		TestTrue(TEXT("6|6 IsDouble() is true"), DoubleSix.IsDouble());

		const FDominoTile SixFive(6, 5);
		TestFalse(TEXT("6|5 IsDouble() is false"), SixFive.IsDouble());
	}

	// 3. GetTotalPips()
	{
		const FDominoTile SixFive(6, 5);
		TestEqual(TEXT("6|5 GetTotalPips() is 11"), SixFive.GetTotalPips(), 11);
	}

	// 4. Contains()
	{
		const FDominoTile TwoFive(2, 5);
		TestTrue(TEXT("2|5 contains 2"), TwoFive.Contains(2));
		TestTrue(TEXT("2|5 contains 5"), TwoFive.Contains(5));
		TestFalse(TEXT("2|5 does not contain 6"), TwoFive.Contains(6));
	}

	// 5. GetOtherSide()
	{
		const FDominoTile TwoFive(2, 5);

		int32 OtherSide = -1;
		TestTrue(TEXT("2|5 query 2 succeeds"), TwoFive.GetOtherSide(2, OtherSide));
		TestEqual(TEXT("2|5 query 2 returns 5"), OtherSide, 5);

		OtherSide = -1;
		TestTrue(TEXT("2|5 query 5 succeeds"), TwoFive.GetOtherSide(5, OtherSide));
		TestEqual(TEXT("2|5 query 5 returns 2"), OtherSide, 2);

		OtherSide = -1;
		TestFalse(TEXT("2|5 query missing pip 3 fails"), TwoFive.GetOtherSide(3, OtherSide));
		TestEqual(TEXT("OutOtherSide unchanged on missing pip query"), OtherSide, -1);

		OtherSide = -1;
		const FDominoTile FourFour(4, 4);
		TestTrue(TEXT("4|4 query 4 succeeds"), FourFour.GetOtherSide(4, OtherSide));
		TestEqual(TEXT("4|4 query 4 returns 4"), OtherSide, 4);

		OtherSide = -1;
		TestFalse(TEXT("4|4 query missing pip 2 fails"), FourFour.GetOtherSide(2, OtherSide));
		TestEqual(TEXT("OutOtherSide unchanged on missing pip for double"), OtherSide, -1);
	}

	// 6. Validation
	{
		const FDominoTile ZeroZero(0, 0);
		TestTrue(TEXT("0|0 boundary tile IsValid() is true"), ZeroZero.IsValid());

		const FDominoTile SixSix(6, 6);
		TestTrue(TEXT("6|6 boundary tile IsValid() is true"), SixSix.IsValid());

		// Test invalid inputs via TryCreate() to avoid asserting constructor
		FDominoTile RejectedTile;
		TestFalse(TEXT("TryCreate rejects Left < 0"), FDominoTile::TryCreate(-1, 3, RejectedTile));
		TestFalse(TEXT("TryCreate rejects Right < 0"), FDominoTile::TryCreate(3, -1, RejectedTile));
		TestFalse(TEXT("TryCreate rejects Left > 6"), FDominoTile::TryCreate(7, 3, RejectedTile));
		TestFalse(TEXT("TryCreate rejects Right > 6"), FDominoTile::TryCreate(3, 7, RejectedTile));

		// Successful TryCreate() produces the requested tile
		FDominoTile CreatedTile;
		TestTrue(TEXT("TryCreate succeeds for valid pips 2|4"), FDominoTile::TryCreate(2, 4, CreatedTile));
		TestEqual(TEXT("CreatedTile Left is 2"), CreatedTile.Left, 2);
		TestEqual(TEXT("CreatedTile Right is 4"), CreatedTile.Right, 4);
		TestTrue(TEXT("CreatedTile IsValid() is true"), CreatedTile.IsValid());
	}

	// 7. Equality
	{
		const FDominoTile ThreeFiveA(3, 5);
		const FDominoTile ThreeFiveB(3, 5);
		const FDominoTile FiveThree(5, 3);
		const FDominoTile ThreeSix(3, 6);

		TestTrue(TEXT("3|5 == 3|5"), ThreeFiveA == ThreeFiveB);
		TestTrue(TEXT("3|5 == 5|3 (orientation-independent)"), ThreeFiveA == FiveThree);
		TestTrue(TEXT("3|5 != 3|6"), ThreeFiveA != ThreeSix);
		TestFalse(TEXT("3|5 == 3|6 is false"), ThreeFiveA == ThreeSix);
	}

	// 8. Hash
	{
		const FDominoTile ThreeFive(3, 5);
		const FDominoTile FiveThree(5, 3);
		TestEqual(
			TEXT("GetTypeHash(3|5) == GetTypeHash(5|3)"),
			GetTypeHash(ThreeFive),
			GetTypeHash(FiveThree)
		);
	}

	return true;
}
#endif
