#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "DominoComputerLevels.h"
#include "DominoDealer.h"
#include "DominoOfflineBotRules.h"

namespace
{
    int32 PipTotal(const TArray<FDominoTile>& Hand)
    {
        int32 Total = 0;
        for (const FDominoTile& Tile : Hand) Total += Tile.Left + Tile.Right;
        return Total;
    }

    /** Plays bounded public-information hands between two profiles; returns points scored by each team. */
    FIntPoint PlayHands(const FDominoOfflineBotProfile& TeamA, const FDominoOfflineBotProfile& TeamB, int32 HandCount, int32 Seed)
    {
        FRandomStream Random(Seed);
        FIntPoint Points(0, 0);
        for (int32 Hand = 0; Hand < HandCount; ++Hand)
        {
            FDominoDealResult Deal = FDominoDealer::DealStandardSet(Random);
            if (!Deal.IsSuccess()) continue;
            TArray<TArray<FDominoTile>>& Hands = Deal.Hands;
            FDominoBoard Board;
            uint8 Passed[4] = {};
            int32 Seat = Hand % 4, Passes = 0, Winner = INDEX_NONE;
            while (Winner == INDEX_NONE)
            {
                FDominoOfflineBotContext Context;
                Context.ActingSeat = Seat;
                for (const TArray<FDominoTile>& Each : Hands) Context.PublicHandCounts.Add(Each.Num());
                Context.PublicPassedPipMasks.Append(Passed, 4);
                const FDominoOfflineBotChoice Choice = FDominoOfflineBotRules::ChooseMove(
                    Board, Hands[Seat], Context, Seat % 2 == 0 ? TeamA : TeamB, Random);
                if (!Choice.bHasMove)
                {
                    Passed[Seat] |= (1 << Board.GetLeftOpenPip()) | (1 << Board.GetRightOpenPip());
                    if (++Passes == 4)
                    {
                        // Blocked: the lighter team takes the hand.
                        const int32 A = PipTotal(Hands[0]) + PipTotal(Hands[2]), B = PipTotal(Hands[1]) + PipTotal(Hands[3]);
                        Winner = A == B ? 4 : (A < B ? 0 : 1);
                    }
                }
                else
                {
                    const FDominoTile Tile = Hands[Seat][Choice.HandTileIndex];
                    if (Board.IsEmpty()) Board.PlaceFirstTile(Tile); else Board.PlaceTile(Tile, Choice.Side);
                    Hands[Seat].RemoveAt(Choice.HandTileIndex);
                    Passes = 0;
                    if (Hands[Seat].IsEmpty()) Winner = Seat % 2;
                }
                Seat = (Seat + 1) % 4;
            }
            if (Winner == 0) Points.X += PipTotal(Hands[1]) + PipTotal(Hands[3]);
            if (Winner == 1) Points.Y += PipTotal(Hands[0]) + PipTotal(Hands[2]);
        }
        return Points;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoComputerLevelStrengthTest, "Dominonline.OfflineBot.Levels",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoComputerLevelStrengthTest::RunTest(const FString&)
{
    for (int32 Level = 2; Level <= DominoComputerLevels::Count; ++Level)
        TestTrue(FString::Printf(TEXT("Level %d blunders no more than level %d"), Level, Level - 1),
            FDominoOfflineBotProfile::ForLevel(Level).BlunderChance <= FDominoOfflineBotProfile::ForLevel(Level - 1).BlunderChance);
    TestEqual(TEXT("Level 1 plays any legal tile"), FDominoOfflineBotProfile::ForLevel(1).BlunderChance, 1.f);

    // Both moves are equal on pips and flexibility; only the opponents' public passes on 2 separate them.
    FDominoBoard Board;
    Board.PlaceFirstTile(FDominoTile(1, 2));
    const TArray<FDominoTile> Hand = {FDominoTile(1, 5), FDominoTile(2, 5)};
    FDominoOfflineBotContext Context;
    Context.ActingSeat = 0;
    Context.PublicHandCounts = {2, 5, 6, 5};
    Context.PublicPassedPipMasks = {0, 1 << 2, 0, 1 << 2};
    const FDominoOfflineBotChoice Legend = FDominoOfflineBotRules::ChooseMove(
        Board, Hand, Context, FDominoOfflineBotProfile::ForLevel(7), FRandomStream(4));
    TestTrue(TEXT("Level 7 keeps open the pip both opponents passed on"),
        Legend.bHasMove && Hand[Legend.HandTileIndex] == FDominoTile(1, 5) && Legend.Side == EDominoBoardSide::Left);

    // Self-play over identical deals: every step up the ladder should outscore the bottom rung.
    constexpr int32 Hands = 1200;
    const FIntPoint MiddleVsBottom = PlayHands(FDominoOfflineBotProfile::ForLevel(4), FDominoOfflineBotProfile::ForLevel(1), Hands, 20261101);
    const FIntPoint TopVsBottom = PlayHands(FDominoOfflineBotProfile::ForLevel(7), FDominoOfflineBotProfile::ForLevel(1), Hands, 20261101);
    const FIntPoint TopVsMiddle = PlayHands(FDominoOfflineBotProfile::ForLevel(7), FDominoOfflineBotProfile::ForLevel(4), Hands, 20261101);
    AddInfo(FString::Printf(TEXT("Points over %d hands: L4 %d vs L1 %d, L7 %d vs L1 %d, L7 %d vs L4 %d"), Hands,
        MiddleVsBottom.X, MiddleVsBottom.Y, TopVsBottom.X, TopVsBottom.Y, TopVsMiddle.X, TopVsMiddle.Y));
    TestTrue(TEXT("Level 4 outscores level 1"), MiddleVsBottom.X > MiddleVsBottom.Y);
    TestTrue(TEXT("Level 7 outscores level 1"), TopVsBottom.X > TopVsBottom.Y);
    TestTrue(TEXT("Level 7 outscores level 4"), TopVsMiddle.X > TopVsMiddle.Y);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoComputerLevelProgressTest, "Dominonline.OfflineBot.LevelProgress",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoComputerLevelProgressTest::RunTest(const FString&)
{
    const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/ComputerLevels") /
        FString::Printf(TEXT("Levels-%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
    FFileHelper::SaveStringToFile(TEXT("[Dominonline.ComputerLevels]\n"), *Path);
    GConfig->LoadFile(Path);
    TestEqual(TEXT("A new player starts with level 1 only"), DominoComputerLevels::LoadUnlocked(Path), 1);
    TestFalse(TEXT("A locked level cannot be chosen"), DominoComputerLevels::Select(2, Path));
    TestEqual(TEXT("A lost match unlocks nothing"), DominoComputerLevels::LoadUnlocked(Path), 1);
    TestEqual(TEXT("Winning level 1 unlocks level 2"), DominoComputerLevels::RecordWin(1, Path), 2);
    TestEqual(TEXT("Winning level 1 again unlocks nothing new"), DominoComputerLevels::RecordWin(1, Path), static_cast<int32>(INDEX_NONE));
    TestEqual(TEXT("A win on a locked level is ignored"), DominoComputerLevels::RecordWin(4, Path), static_cast<int32>(INDEX_NONE));
    TestTrue(TEXT("The unlocked level can be chosen"), DominoComputerLevels::Select(2, Path));
    GConfig->UnloadFile(Path); GConfig->LoadFile(Path);
    TestEqual(TEXT("Progress survives a fresh config read"), DominoComputerLevels::LoadUnlocked(Path), 2);
    TestEqual(TEXT("The chosen level survives a fresh config read"), DominoComputerLevels::LoadSelected(Path), 2);
    TestEqual(TEXT("Level 1 is recorded as beaten"), DominoComputerLevels::LoadBeaten(Path), 1);
    for (int32 Level = 2; Level < DominoComputerLevels::Count; ++Level) DominoComputerLevels::RecordWin(Level, Path);
    TestEqual(TEXT("Climbing the ladder opens level 7"), DominoComputerLevels::LoadUnlocked(Path), DominoComputerLevels::Count);
    TestEqual(TEXT("Beating level 7 unlocks nothing further"), DominoComputerLevels::RecordWin(DominoComputerLevels::Count, Path), static_cast<int32>(INDEX_NONE));
    TestEqual(TEXT("Beating level 7 marks the whole ladder beaten"), DominoComputerLevels::LoadBeaten(Path), DominoComputerLevels::Count);
    GConfig->SetInt(TEXT("Dominonline.ComputerLevels"), TEXT("Unlocked"), 99, Path);
    TestEqual(TEXT("A tampered value stays within the ladder"), DominoComputerLevels::LoadUnlocked(Path), DominoComputerLevels::Count);
    GConfig->UnloadFile(Path);
    TestFalse(TEXT("Tests never address the owner's real progress"), Path == GGameUserSettingsIni);
    return true;
}
#endif
