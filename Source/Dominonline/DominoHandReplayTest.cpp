#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoHandReplay.h"
#include "DominoBoardLayout.h"
#include "DominoText.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoHandReplayTest, "Dominonline.HandReplay",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoHandReplayTest::RunTest(const FString&)
{
    using namespace DominoHandReplay;
    TestEqual(TEXT("The first tile is down at once"), VisibleTiles(5, 0.), 1);
    TestEqual(TEXT("One tile per step"), VisibleTiles(5, StepSeconds * 2.5), 3);
    TestEqual(TEXT("Never more than the hand had"), VisibleTiles(5, 60.), 5);
    TestEqual(TEXT("An empty board shows nothing"), VisibleTiles(0, 1.), 0);
    TestFalse(TEXT("The finished chain is held for a moment"), IsFinished(5, StepSeconds * 4 + HoldSeconds * .5));
    TestTrue(TEXT("Then the replay ends"), IsFinished(5, StepSeconds * 4 + HoldSeconds));

    // A chain stored out of play order: [6|6] first, then [6|3] on the right, then [2|6] on the left.
    auto Tile = [](int32 Left, int32 Right, int32 Sequence, int32 Side)
    {
        FDominoPublicBoardTile Out;
        Out.LeftPip = Out.OrientedLeft = Left; Out.RightPip = Out.OrientedRight = Right;
        Out.PlacementSequence = Sequence; Out.PlacementSide = Side;
        return Out;
    };
    const TArray<FDominoPublicBoardTile> Final = {Tile(2, 6, 2, 0), Tile(6, 6, 0, INDEX_NONE), Tile(6, 3, 1, 1)};
    const TArray<FDominoPublicBoardTile> Two = Prefix(Final, 2);
    TestEqual(TEXT("Prefix keeps two tiles"), Two.Num(), 2);
    TestEqual(TEXT("Play order starts with the double"), Two[0].PlacementSequence, 0);
    TestEqual(TEXT("Then the second tile played"), Two[1].PlacementSequence, 1);
    TArray<FDominoBoardTileLayout> Layout;
    TestTrue(TEXT("Every replay step is a valid board"), FDominoBoardLayout::Calculate(Two, Layout, FDominoBoardLayoutSettings()));
    TestEqual(TEXT("The whole hand comes back"), Prefix(Final, 99).Num(), 3);
    TestTrue(TEXT("The button is translated"), DominoText::HasTranslation(TEXT("REPLAY")));
    return true;
}
#endif
