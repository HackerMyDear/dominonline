// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoBoard.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoBoardTest,
	"Dominonline.DominoBoard",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoBoardTest::RunTest(const FString& Parameters)
{
	// Empty board behavior and explicit first-tile placement.
	FDominoBoard Board;
	TestTrue(TEXT("New board is empty"), Board.IsEmpty());
	TestEqual(TEXT("Empty board has no left open pip"), Board.GetLeftOpenPip(), INDEX_NONE);
	TestEqual(TEXT("Empty board has no right open pip"), Board.GetRightOpenPip(), INDEX_NONE);
	TestEqual(TEXT("Empty board has no played tiles"), Board.GetPlayedTileCount(), 0);
	TestFalse(TEXT("Side placement is not legal before first tile"),
		Board.CanPlace(FDominoTile(1, 2), EDominoBoardSide::Left));
	TestEqual(TEXT("Empty board exposes no side choices"),
		Board.GetLegalPlacements(FDominoTile(1, 2)).Num(), 0);

	FDominoTile InvalidTile;
	InvalidTile.Left = FDominoTile::MaxPipValue + 1;
	const FDominoBoardPlacementResult InvalidFirstResult = Board.PlaceFirstTile(InvalidTile);
	TestFalse(TEXT("Invalid first tile is rejected"), InvalidFirstResult.IsSuccess());
	TestEqual(TEXT("Invalid first tile reports InvalidTile"),
		InvalidFirstResult.Failure, EDominoBoardPlacementFailure::InvalidTile);
	TestTrue(TEXT("Rejected invalid first tile leaves board empty"), Board.IsEmpty());

	const FDominoBoardPlacementResult FirstResult = Board.PlaceFirstTile(FDominoTile(2, 5));
	TestTrue(TEXT("First valid tile placement succeeds"), FirstResult.IsSuccess());
	TestFalse(TEXT("Board is non-empty after first placement"), Board.IsEmpty());
	TestEqual(TEXT("First tile sets left open pip from Tile.Left"), Board.GetLeftOpenPip(), 2);
	TestEqual(TEXT("First tile sets right open pip from Tile.Right"), Board.GetRightOpenPip(), 5);
	TestEqual(TEXT("First tile increments played count"), Board.GetPlayedTileCount(), 1);

	const FDominoTile LeftOnlyTile(4, 2);
	TestTrue(TEXT("Left-only tile can be placed left"),
		Board.CanPlace(LeftOnlyTile, EDominoBoardSide::Left));
	TestFalse(TEXT("Left-only tile cannot be placed right"),
		Board.CanPlace(LeftOnlyTile, EDominoBoardSide::Right));
	const TArray<EDominoBoardSide> LeftOnlyChoices = Board.GetLegalPlacements(LeftOnlyTile);
	TestEqual(TEXT("Left-only tile exposes one choice"), LeftOnlyChoices.Num(), 1);
	TestTrue(TEXT("Left-only choice is Left"), LeftOnlyChoices.Contains(EDominoBoardSide::Left));

	const FDominoTile RightOnlyTile(5, 3);
	TestFalse(TEXT("Right-only tile cannot be placed left"),
		Board.CanPlace(RightOnlyTile, EDominoBoardSide::Left));
	TestTrue(TEXT("Right-only tile can be placed right"),
		Board.CanPlace(RightOnlyTile, EDominoBoardSide::Right));
	const TArray<EDominoBoardSide> RightOnlyChoices = Board.GetLegalPlacements(RightOnlyTile);
	TestEqual(TEXT("Right-only tile exposes one choice"), RightOnlyChoices.Num(), 1);
	TestTrue(TEXT("Right-only choice is Right"), RightOnlyChoices.Contains(EDominoBoardSide::Right));

	// Explicit left placement updates only the left end and records orientation.
	FDominoBoard LeftBoard;
	LeftBoard.PlaceFirstTile(FDominoTile(2, 5));
	const FDominoBoardPlacementResult LeftResult =
		LeftBoard.PlaceTile(FDominoTile(2, 4), EDominoBoardSide::Left);
	TestTrue(TEXT("Explicit left placement succeeds"), LeftResult.IsSuccess());
	TestEqual(TEXT("Left placement exposes non-matching pip on the left"),
		LeftBoard.GetLeftOpenPip(), 4);
	TestEqual(TEXT("Left placement does not change right open pip"),
		LeftBoard.GetRightOpenPip(), 5);
	TestEqual(TEXT("Left placement oriented left pip"), LeftResult.OrientedLeft, 4);
	TestEqual(TEXT("Left placement oriented connected right pip"), LeftResult.OrientedRight, 2);
	TestEqual(TEXT("Left placement is inserted in logical board order"),
		LeftBoard.GetPlayedTiles()[0].OrientedLeft, 4);

	// Reversed physical representation must produce the same right-side result.
	FDominoBoard RightBoardA;
	RightBoardA.PlaceFirstTile(FDominoTile(2, 5));
	const FDominoBoardPlacementResult RightResultA =
		RightBoardA.PlaceTile(FDominoTile(5, 3), EDominoBoardSide::Right);
	FDominoBoard RightBoardB;
	RightBoardB.PlaceFirstTile(FDominoTile(2, 5));
	const FDominoBoardPlacementResult RightResultB =
		RightBoardB.PlaceTile(FDominoTile(3, 5), EDominoBoardSide::Right);
	TestTrue(TEXT("Explicit right placement succeeds"), RightResultA.IsSuccess());
	TestTrue(TEXT("Reversed representation right placement succeeds"), RightResultB.IsSuccess());
	TestEqual(TEXT("Right placement does not change left open pip"),
		RightBoardA.GetLeftOpenPip(), 2);
	TestEqual(TEXT("Right placement exposes non-matching pip on the right"),
		RightBoardA.GetRightOpenPip(), 3);
	TestEqual(TEXT("Reversed representation produces same right open pip"),
		RightBoardB.GetRightOpenPip(), RightBoardA.GetRightOpenPip());
	TestEqual(TEXT("Reversed representation produces same oriented left pip"),
		RightResultB.OrientedLeft, RightResultA.OrientedLeft);
	TestEqual(TEXT("Reversed representation produces same oriented right pip"),
		RightResultB.OrientedRight, RightResultA.OrientedRight);

	// Equal board ends still expose distinct Left and Right choices.
	FDominoBoard BothEndsBoard;
	BothEndsBoard.PlaceFirstTile(FDominoTile(2, 5));
	BothEndsBoard.PlaceTile(FDominoTile(2, 3), EDominoBoardSide::Left);
	BothEndsBoard.PlaceTile(FDominoTile(5, 3), EDominoBoardSide::Right);
	TestEqual(TEXT("Setup produces equal open ends on pip 3"),
		BothEndsBoard.GetLeftOpenPip(), BothEndsBoard.GetRightOpenPip());
	const FDominoTile BothEndsTile(3, 6);
	const TArray<EDominoBoardSide> BothChoices =
		BothEndsBoard.GetLegalPlacements(BothEndsTile);
	TestEqual(TEXT("Tile matching both ends exposes two legal choices"), BothChoices.Num(), 2);
	TestTrue(TEXT("Both-end match includes Left"), BothChoices.Contains(EDominoBoardSide::Left));
	TestTrue(TEXT("Both-end match includes Right"), BothChoices.Contains(EDominoBoardSide::Right));

	// Doubles preserve their pip regardless of chosen orientation.
	FDominoBoard DoubleBoard;
	DoubleBoard.PlaceFirstTile(FDominoTile(2, 5));
	const FDominoBoardPlacementResult DoubleResult =
		DoubleBoard.PlaceTile(FDominoTile(5, 5), EDominoBoardSide::Right);
	TestTrue(TEXT("Matching double placement succeeds"), DoubleResult.IsSuccess());
	TestEqual(TEXT("Double keeps right open pip at its value"), DoubleBoard.GetRightOpenPip(), 5);
	TestEqual(TEXT("Double oriented left pip is correct"), DoubleResult.OrientedLeft, 5);
	TestEqual(TEXT("Double oriented right pip is correct"), DoubleResult.OrientedRight, 5);

	// Illegal placement must be a strict no-op.
	FDominoBoard SafeBoard;
	SafeBoard.PlaceFirstTile(FDominoTile(2, 5));
	const int32 LeftBefore = SafeBoard.GetLeftOpenPip();
	const int32 RightBefore = SafeBoard.GetRightOpenPip();
	const int32 CountBefore = SafeBoard.GetPlayedTileCount();
	const FDominoBoardTile FirstRecordBefore = SafeBoard.GetPlayedTiles()[0];
	const FDominoBoardPlacementResult IllegalResult =
		SafeBoard.PlaceTile(FDominoTile(1, 3), EDominoBoardSide::Left);
	TestFalse(TEXT("Nonmatching tile cannot be placed"), IllegalResult.IsSuccess());
	TestEqual(TEXT("Nonmatching tile reports chosen-side mismatch"),
		IllegalResult.Failure, EDominoBoardPlacementFailure::DoesNotMatchChosenSide);
	TestEqual(TEXT("Illegal placement preserves left open pip"), SafeBoard.GetLeftOpenPip(), LeftBefore);
	TestEqual(TEXT("Illegal placement preserves right open pip"), SafeBoard.GetRightOpenPip(), RightBefore);
	TestEqual(TEXT("Illegal placement preserves played count"), SafeBoard.GetPlayedTileCount(), CountBefore);
	TestEqual(TEXT("Illegal placement preserves first record physical tile"),
		SafeBoard.GetPlayedTiles()[0].PhysicalTile, FirstRecordBefore.PhysicalTile);
	TestEqual(TEXT("Illegal placement preserves first record orientation left"),
		SafeBoard.GetPlayedTiles()[0].OrientedLeft, FirstRecordBefore.OrientedLeft);
	TestEqual(TEXT("Illegal placement preserves first record orientation right"),
		SafeBoard.GetPlayedTiles()[0].OrientedRight, FirstRecordBefore.OrientedRight);

	// Read-only hand queries detect playable and blocked hands without mutation.
	const TArray<FDominoTile> PlayableHand = {
		FDominoTile(0, 1), FDominoTile(3, 5), FDominoTile(3, 4)};
	const TArray<FDominoTile> BlockedHand = {
		FDominoTile(0, 1), FDominoTile(3, 4), FDominoTile(4, 6)};
	const int32 QueryLeftBefore = SafeBoard.GetLeftOpenPip();
	const int32 QueryRightBefore = SafeBoard.GetRightOpenPip();
	const int32 QueryCountBefore = SafeBoard.GetPlayedTileCount();
	TestTrue(TEXT("HasAnyLegalMove is true when a hand tile is playable"),
		SafeBoard.HasAnyLegalMove(PlayableHand));
	TestFalse(TEXT("HasAnyLegalMove is false when no hand tile is playable"),
		SafeBoard.HasAnyLegalMove(BlockedHand));
	SafeBoard.GetLegalPlacements(FDominoTile(2, 6));
	TestEqual(TEXT("Legal-move queries preserve left open pip"),
		SafeBoard.GetLeftOpenPip(), QueryLeftBefore);
	TestEqual(TEXT("Legal-move queries preserve right open pip"),
		SafeBoard.GetRightOpenPip(), QueryRightBefore);
	TestEqual(TEXT("Legal-move queries preserve played count"),
		SafeBoard.GetPlayedTileCount(), QueryCountBefore);

	return true;
}
#endif
