// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoSet.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoSetTest,
	"Dominonline.DominoSet",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoSetTest::RunTest(const FString& Parameters)
{
	// 1. Generation and Count Verification
	const TArray<FDominoTile> StandardSet = FDominoSet::CreateStandardSet();

	TestEqual(TEXT("Generated tile count is exactly 28"), StandardSet.Num(), 28);
	TestEqual(TEXT("Generated count matches FDominoSet::TotalTiles"), StandardSet.Num(), FDominoSet::TotalTiles);

	if (StandardSet.Num() != 28)
	{
		AddError(FString::Printf(TEXT("Expected 28 tiles, but generated %d"), StandardSet.Num()));
		return false;
	}

	// 2. Validity and Bounds for every tile
	for (int32 Index = 0; Index < StandardSet.Num(); ++Index)
	{
		const FDominoTile& Tile = StandardSet[Index];

		TestTrue(
			FString::Printf(TEXT("Tile [%d] %s IsValid() is true"), Index, *Tile.ToString()),
			Tile.IsValid()
		);

		TestTrue(
			FString::Printf(TEXT("Tile [%d] %s Left pip within [0..6]"), Index, *Tile.ToString()),
			Tile.Left >= FDominoTile::MinPipValue && Tile.Left <= FDominoTile::MaxPipValue
		);

		TestTrue(
			FString::Printf(TEXT("Tile [%d] %s Right pip within [0..6]"), Index, *Tile.ToString()),
			Tile.Right >= FDominoTile::MinPipValue && Tile.Right <= FDominoTile::MaxPipValue
		);
	}

	// 3. Deterministic Canonical Ordering
	// First tile must be [0|0]
	TestEqual(TEXT("First tile Left pip is 0"), StandardSet[0].Left, 0);
	TestEqual(TEXT("First tile Right pip is 0"), StandardSet[0].Right, 0);
	TestEqual(TEXT("First tile equals [0|0]"), StandardSet[0], FDominoTile(0, 0));

	// Last tile must be [6|6]
	TestEqual(TEXT("Last tile Left pip is 6"), StandardSet.Last().Left, 6);
	TestEqual(TEXT("Last tile Right pip is 6"), StandardSet.Last().Right, 6);
	TestEqual(TEXT("Last tile equals [6|6]"), StandardSet.Last(), FDominoTile(6, 6));

	// Every generated tile must have Left <= Right
	for (int32 Index = 0; Index < StandardSet.Num(); ++Index)
	{
		TestTrue(
			FString::Printf(TEXT("Tile [%d] %s has Left <= Right"), Index, *StandardSet[Index].ToString()),
			StandardSet[Index].Left <= StandardSet[Index].Right
		);
	}

	// 4. Physical Uniqueness and No Duplicate Physical Tiles
	TSet<FDominoTile> UniqueTiles;
	for (int32 Index = 0; Index < StandardSet.Num(); ++Index)
	{
		const FDominoTile& Tile = StandardSet[Index];
		bool bAlreadyInSet = false;
		UniqueTiles.Add(Tile, &bAlreadyInSet);

		TestFalse(
			FString::Printf(TEXT("Tile %s at index %d is not a duplicate"), *Tile.ToString(), Index),
			bAlreadyInSet
		);
	}

	TestEqual(TEXT("Total unique tile count in TSet is exactly 28"), UniqueTiles.Num(), 28);

	// 5. Orientation Duplicates Must Not Occur
	// For instance, since [2|5] is generated, adding [5|2] should be recognized as the same tile
	TestTrue(TEXT("Set contains [2|5]"), UniqueTiles.Contains(FDominoTile(2, 5)));
	TestTrue(TEXT("Set recognizes reversed [5|2] as matching existing tile"), UniqueTiles.Contains(FDominoTile(5, 2)));

	const int32 UniqueCountBeforeReversedAdd = UniqueTiles.Num();
	UniqueTiles.Add(FDominoTile(5, 2));
	TestEqual(TEXT("Adding reversed [5|2] does not increase set count"), UniqueTiles.Num(), UniqueCountBeforeReversedAdd);

	UniqueTiles.Add(FDominoTile(6, 0));
	TestEqual(TEXT("Adding reversed [6|0] does not increase set count"), UniqueTiles.Num(), UniqueCountBeforeReversedAdd);

	// 6. All 7 Doubles Exist: [0|0] ... [6|6]
	int32 DoublesFound = 0;
	for (int32 Pip = FDominoTile::MinPipValue; Pip <= FDominoTile::MaxPipValue; ++Pip)
	{
		const FDominoTile ExpectedDouble(Pip, Pip);
		const bool bHasDouble = StandardSet.Contains(ExpectedDouble);

		TestTrue(
			FString::Printf(TEXT("Double [%d|%d] exists in generated set"), Pip, Pip),
			bHasDouble
		);

		if (bHasDouble)
		{
			DoublesFound++;
		}
	}
	TestEqual(TEXT("All 7 doubles exist"), DoublesFound, 7);
	TestEqual(TEXT("Doubles count matches FDominoSet::DoubleCount"), DoublesFound, FDominoSet::DoubleCount);

	// 7. Specific Key Tiles Exist
	TestTrue(TEXT("Tile [0|0] exists in set"), StandardSet.Contains(FDominoTile(0, 0)));
	TestTrue(TEXT("Tile [0|6] exists in set"), StandardSet.Contains(FDominoTile(0, 6)));
	TestTrue(TEXT("Tile [3|5] exists in set"), StandardSet.Contains(FDominoTile(3, 5)));
	TestTrue(TEXT("Tile [6|6] exists in set"), StandardSet.Contains(FDominoTile(6, 6)));

	return true;
}
#endif
