// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
#include "DominoBoardLayout.h"
#include "DominoBoard.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FDominoBoardLayoutTest, "Dominonline.BoardLayout",
 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

void FDominoBoardLayoutTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
 const TCHAR* Cases[] = {TEXT("SingleTile"), TEXT("TwoConnected"), TEXT("LeftExtension"),
  TEXT("RightExtension"), TEXT("DoubleOrientation"), TEXT("SequentialTiles"),
  TEXT("FirstBoundaryTurn"), TEXT("AfterTurn"), TEXT("NoOverlap"), TEXT("Determinism"),
  TEXT("PublicHistory"), TEXT("FullSetStress"), TEXT("MalformedHistory")};
 for (const TCHAR* Name : Cases) { Names.Add(Name); Commands.Add(Name); }
}

namespace
{
 TArray<FDominoPublicBoardTile> Project(const FDominoBoard& Board)
 {
  TArray<FDominoPublicBoardTile> Result;
  for (const auto& T : Board.GetPlayedTiles())
   Result.Add({T.PhysicalTile.Left, T.PhysicalTile.Right, T.OrientedLeft, T.OrientedRight,
    T.PlacementSequence, T.PlacementSide});
  return Result;
 }
 TArray<FDominoPublicBoardTile> LongHistory(int32 Side, int32 Count, int32 DoubleMask = 0)
 {
  TArray<FDominoPublicBoardTile> H;
  H.Add({6, 6, 6, 6, 0, INDEX_NONE});
  for (int32 I = 1; I < Count; ++I)
  {
   const bool D = (DoubleMask & (1 << (I % 28))) != 0;
   H.Add({6, D ? 6 : 5, 6, D ? 6 : 5, I, Side == 2 ? I % 2 : Side});
  }
  return H;
 }
}

bool FDominoBoardLayoutTest::RunTest(const FString& Parameters)
{
 TArray<FDominoBoardTileLayout> L;
 const FDominoBoardLayoutSettings S;
 auto Check = [&](const TArray<FDominoPublicBoardTile>& H)
 {
  if (!TestTrue(TEXT("Layout fits"), FDominoBoardLayout::Calculate(H, L))) return false;
  TestEqual(TEXT("Every played tile has a transform"), L.Num(), H.Num());
  for (int32 I = 0; I < L.Num(); ++I)
  {
   TestTrue(TEXT("Inside safe tabletop X"), FMath::Abs(L[I].Position.X) + L[I].HalfExtent.X <= S.SafeXExtent);
   TestTrue(TEXT("Inside safe tabletop Y"), FMath::Abs(L[I].Position.Y) + L[I].HalfExtent.Y <= S.SafeYExtent);
   TestEqual(TEXT("Flat tile sits on table"), L[I].Position.Z, double(S.TileHeight * .5f));
   TestTrue(TEXT("Board rotation never tilts a tile upright"),
    FMath::IsNearlyZero(L[I].Rotation.Pitch) && FMath::IsNearlyZero(L[I].Rotation.Roll));
   TestTrue(TEXT("Heading stays on a cardinal table axis"),
    FMath::IsNearlyZero(FMath::Sin(FMath::DegreesToRadians(L[I].Rotation.Yaw * 2.f)), 1.e-4f));
   if (L[I].bDouble)
    TestTrue(TEXT("Every double is perpendicular to its branch"),
     FMath::IsNearlyZero(FVector2D(L[I].Rotation.Vector().X, L[I].Rotation.Vector().Y) | L[I].Direction, 1.e-4f));
   for (int32 J = 0; J < I; ++J) TestFalse(TEXT("No pair intersects"), FDominoBoardLayout::Overlaps(L[I], L[J]));
  }
  return true;
 };
 if (Parameters == TEXT("FullSetStress"))
 {
  // Include pathological distributions beyond legal double-six play: all doubles,
  // all normals, every double position, alternating sides, and one-sided 28-tile chains.
  FRandomStream Random(4129);
  for (int32 Run = 0; Run < 2000; ++Run)
  {
   const int32 Mask = Run == 0 ? 0 : Run == 1 ? 0x0fffffff : Random.RandRange(0, 0x0fffffff);
   for (int32 Side = 0; Side < 3; ++Side)
    if (!Check(LongHistory(Side, 28, Mask)))
    { AddError(FString::Printf(TEXT("Stress run=%d side=%d mask=%d"), Run, Side, Mask)); return false; }
  }
  return true;
 }
 if (Parameters == TEXT("MalformedHistory"))
 {
  auto H = LongHistory(1, 2); H[1].PlacementSequence = 0;
  TestFalse(TEXT("Duplicate sequence rejected"), FDominoBoardLayout::Calculate(H, L));
  H[1].PlacementSequence = 1; H[1].PlacementSide = INDEX_NONE;
  TestFalse(TEXT("Missing side never guessed from pips"), FDominoBoardLayout::Calculate(H, L));
  auto Tiny = S; Tiny.SafeXExtent = 1;
  TestFalse(TEXT("Impossible configuration fails without partial transforms"), FDominoBoardLayout::Calculate(LongHistory(1, 28), L, Tiny));
  TestTrue(TEXT("No partial layout"), L.IsEmpty());
  return true;
 }
 if (Parameters == TEXT("PublicHistory"))
 {
  FDominoBoard Board;
  Board.PlaceFirstTile(FDominoTile(3, 3));
  Board.PlaceTile(FDominoTile(3, 5), EDominoBoardSide::Left);
  Board.PlaceTile(FDominoTile(3, 5), EDominoBoardSide::Right);
  // Both ends now equal: values cannot reveal the next selected side.
  Board.PlaceTile(FDominoTile(5, 2), EDominoBoardSide::Left);
  const auto H = Project(Board);
  TestEqual(TEXT("Latest left tile is first in logical order"), H[0].PlacementSequence, 3);
  TestEqual(TEXT("Exact ambiguous side preserved"), H[0].PlacementSide, 0);
  TestEqual(TEXT("Orientation preserved"), H[0].OrientedLeft, 2);
  if (!Check(H)) return false;
  TestEqual(TEXT("Chronological opening reconstructed"), L[0].PublicTileIndex, 2);
  TestTrue(TEXT("Chosen left end extends left"), L[3].Position.Y < L[1].Position.Y);
  TestEqual(TEXT("Left matching half faces inward"), L[3].NegativeAxisPip, 5);
  const auto Before = Project(Board);
  TestFalse(TEXT("Rejected move"), Board.PlaceTile(FDominoTile(0, 0), EDominoBoardSide::Right).IsSuccess());
  TestTrue(TEXT("Rejected move adds no visual metadata"), Before == Project(Board));
  Board = FDominoBoard{}; Board.PlaceFirstTile(FDominoTile(1, 1));
  TestEqual(TEXT("New hand restarts sequence"), Board.GetPlayedTiles()[0].PlacementSequence, 0);
  return true;
 }
 if (Parameters == TEXT("SingleTile"))
 {
  if (!Check(LongHistory(1, 1))) return false;
  TestTrue(TEXT("First tile centered"), FVector2D(L[0].Position.X, L[0].Position.Y).IsNearlyZero());
  return true;
 }
 if (Parameters == TEXT("TwoConnected") || Parameters == TEXT("LeftExtension") || Parameters == TEXT("RightExtension"))
 {
  const bool Left = Parameters == TEXT("LeftExtension");
  FDominoBoard Board; Board.PlaceFirstTile(FDominoTile(2, 3));
  Board.PlaceTile(Left ? FDominoTile(5, 2) : FDominoTile(5, 3), Left ? EDominoBoardSide::Left : EDominoBoardSide::Right);
  if (!Check(Project(Board))) return false;
  TestEqual(TEXT("Connected spacing"), FMath::Abs(L[1].Position.Y), double(S.TileLength + S.NormalGap));
  TestTrue(TEXT("Correct growing side"), Left ? L[1].Position.Y < 0 : L[1].Position.Y > 0);
  TestEqual(TEXT("Matching half nearest previous end"), L[1].NegativeAxisPip, Left ? 2 : 3);
  TestEqual(TEXT("Open half faces outward"), L[1].PositiveAxisPip, 5);
  return true;
 }
 if (Parameters == TEXT("DoubleOrientation"))
 {
  auto H = LongHistory(1, 3, 1 << 2);
  if (!Check(H)) return false;
  TestTrue(TEXT("Double identified"), L[2].bDouble);
  TestTrue(TEXT("Double long axis perpendicular to growth"),
   FMath::IsNearlyZero(FVector2D(L[2].Rotation.Vector().X, L[2].Rotation.Vector().Y) | L[2].Direction));
  TestEqual(TEXT("Double consumes width along chain"), L[2].Position.Y - L[1].Position.Y,
   double((S.TileLength + S.TileWidth) * .5f + S.DoubleGap));
  return true;
 }
 auto H = LongHistory(1, 28);
 if (!Check(H)) return false;
 int32 FirstTurn = INDEX_NONE, Turns = 0;
 for (int32 I = 0; I < L.Num(); ++I) if (L[I].bTurn) { if (FirstTurn == INDEX_NONE) FirstTurn = I; ++Turns; }
 if (Parameters == TEXT("FirstBoundaryTurn") || Parameters == TEXT("AfterTurn"))
 {
  TestTrue(TEXT("Multiple boundary turns supported"), Turns >= 3);
  if (!TestTrue(TEXT("First turn found"), FirstTurn > 0)) return false;
  TestTrue(TEXT("Turn is 90 degrees"), FMath::IsNearlyZero(L[FirstTurn].Direction | L[FirstTurn-1].Direction));
  TestTrue(TEXT("First turn near configured boundary"), L[FirstTurn-1].Position.Y > S.SafeYExtent - S.TurnMargin - S.TileLength * 2);
  TestTrue(TEXT("After turn continues in new direction"), L[FirstTurn+1].Direction == L[FirstTurn].Direction);
 }
 if (Parameters == TEXT("Determinism") || Parameters == TEXT("SequentialTiles"))
 {
  TArray<FDominoBoardTileLayout> Again;
  FDominoBoardLayout::Calculate(H, Again);
  for (int32 I = 0; I < L.Num(); ++I)
  {
   TestTrue(TEXT("Identical history identical location"), L[I].Position == Again[I].Position);
   TestTrue(TEXT("Identical history identical rotation"), L[I].Rotation == Again[I].Rotation);
  }
  H.Pop(); FDominoBoardLayout::Calculate(H, Again);
  for (int32 I = 0; I < Again.Num(); ++I) TestTrue(TEXT("Appending does not shift earlier tiles"), Again[I].Position == L[I].Position);
 }
 return true;
}
#endif
