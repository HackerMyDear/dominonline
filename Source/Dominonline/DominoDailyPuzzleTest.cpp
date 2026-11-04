#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "DominoDailyPuzzle.h"

namespace
{
    /** Plays the puzzle out with a depth-first search; true when every tile was placed. */
    bool SolveByPlaying(FDominoPuzzleState& State)
    {
        if (State.IsSolved()) return true;
        for (int32 Index = 0; Index < State.Hand.Num(); ++Index)
            for (const bool bLeft : {true, false})
            {
                FDominoPuzzleState Next = State;
                if (DominoDailyPuzzle::Play(Next, Index, bLeft) && SolveByPlaying(Next)) { State = Next; return true; }
            }
        return false;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoDailyPuzzleTest, "Dominonline.Daily.Puzzle",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoDailyPuzzleTest::RunTest(const FString&)
{
    int32 WithTrap = 0, Days = 0;
    for (int32 Month = 1; Month <= 12; ++Month)
        for (int32 Day = 1; Day <= 28; Day += 3)
        {
            ++Days;
            const int32 Seed = DominoDailyPuzzle::SeedForDate(2026, Month, Day);
            const FDominoPuzzleState Puzzle = DominoDailyPuzzle::Generate(Seed);
            const FString Label = FString::Printf(TEXT("2026-%02d-%02d"), Month, Day);
            if (!TestEqual(Label + TEXT(" has a full hand"), Puzzle.Hand.Num(), DominoDailyPuzzle::HandSize)) continue;
            TestEqual(Label + TEXT(" starts on a double"), Puzzle.LeftEnd, Puzzle.RightEnd);
            TSet<int32> Seen;
            for (const FDominoTile& Tile : Puzzle.Hand)
            {
                const int32 Id = FMath::Min(Tile.Left, Tile.Right) * 7 + FMath::Max(Tile.Left, Tile.Right);
                TestFalse(Label + TEXT(" never repeats a tile"), Seen.Contains(Id));
                Seen.Add(Id);
                TestFalse(Label + TEXT(" does not hand out the table double"), Tile == FDominoTile(Puzzle.LeftEnd, Puzzle.LeftEnd));
            }
            FDominoPuzzleState Played = Puzzle;
            TestTrue(Label + TEXT(" can be played out"), SolveByPlaying(Played) && Played.IsSolved());
            WithTrap += DominoDailyPuzzle::CanReachDeadEnd(Puzzle);
            TestTrue(Label + TEXT(" is the same for everyone"), DominoDailyPuzzle::Generate(Seed).Hand == Puzzle.Hand);
        }
    TestTrue(TEXT("Most days can be lost by a careless order"), WithTrap * 10 >= Days * 9);

    FDominoPuzzleState Stuck;
    Stuck.LeftEnd = 1; Stuck.RightEnd = 2; Stuck.Hand = {FDominoTile(5, 6)};
    TestTrue(TEXT("No fitting tile is a dead end"), DominoDailyPuzzle::IsStuck(Stuck));
    TestFalse(TEXT("A tile that does not fit is refused"), DominoDailyPuzzle::Play(Stuck, 0, true));
    FDominoPuzzleState Double;
    Double.LeftEnd = 3; Double.RightEnd = 4; Double.Hand = {FDominoTile(3, 3), FDominoTile(3, 5)};
    TestTrue(TEXT("A double keeps its end open"), DominoDailyPuzzle::Play(Double, 0, true) && Double.LeftEnd == 3);
    TestTrue(TEXT("The next tile still fits"), DominoDailyPuzzle::Play(Double, 0, true) && Double.LeftEnd == 5 && Double.IsSolved());

    const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/Puzzle") /
        FString::Printf(TEXT("Puzzle-%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
    FFileHelper::SaveStringToFile(TEXT("[Dominonline.Puzzle]\n"), *Path);
    GConfig->LoadFile(Path);
    TestEqual(TEXT("The first solve starts a streak"), DominoDailyPuzzle::RecordSolved(TEXT("2026-11-04"), TEXT("2026-11-03"), Path), 1);
    TestEqual(TEXT("Solving again the same day changes nothing"), DominoDailyPuzzle::RecordSolved(TEXT("2026-11-04"), TEXT("2026-11-03"), Path), 1);
    TestEqual(TEXT("The next day continues the streak"), DominoDailyPuzzle::RecordSolved(TEXT("2026-11-05"), TEXT("2026-11-04"), Path), 2);
    TestEqual(TEXT("A missed day ends the shown streak"), DominoDailyPuzzle::LoadStreak(TEXT("2026-11-07"), TEXT("2026-11-06"), Path), 0);
    TestEqual(TEXT("A solve after a gap starts again"), DominoDailyPuzzle::RecordSolved(TEXT("2026-11-07"), TEXT("2026-11-06"), Path), 1);
    GConfig->UnloadFile(Path);
    return true;
}
#endif
