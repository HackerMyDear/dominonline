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
    TestEqual(TEXT("A new player has every level open"), DominoComputerLevels::LoadUnlocked(Path), DominoComputerLevels::Count);
    TestEqual(TEXT("A new player starts on level 1"), DominoComputerLevels::LoadSelected(Path), 1);
    TestTrue(TEXT("The strongest level can be chosen straight away"), DominoComputerLevels::Select(DominoComputerLevels::Count, Path));
    TestFalse(TEXT("A level outside the ladder cannot be chosen"), DominoComputerLevels::Select(DominoComputerLevels::Count + 1, Path));
    TestEqual(TEXT("A win unlocks nothing: everything is already open"), DominoComputerLevels::RecordWin(3, Path), static_cast<int32>(INDEX_NONE));
    TestEqual(TEXT("A win outside the ladder is ignored"), DominoComputerLevels::RecordWin(9, Path), static_cast<int32>(INDEX_NONE));
    GConfig->UnloadFile(Path); GConfig->LoadFile(Path);
    TestEqual(TEXT("The chosen level survives a fresh config read"), DominoComputerLevels::LoadSelected(Path), DominoComputerLevels::Count);
    TestEqual(TEXT("The beaten level survives a fresh config read"), DominoComputerLevels::LoadBeaten(Path), 3);
    GConfig->SetInt(TEXT("Dominonline.ComputerLevels"), TEXT("Unlocked"), 1, Path);
    TestEqual(TEXT("An old save with only level 1 unlocked still sees every level"), DominoComputerLevels::LoadSelected(Path), DominoComputerLevels::Count);
    TestEqual(TEXT("Weakest pair"), FString(DominoComputerLevels::Opponents(1)), FString(TEXT("Ceyhun & Abbas")));
    TestEqual(TEXT("Strongest pair"), FString(DominoComputerLevels::Opponents(7)), FString(TEXT("Sənan & Aydın")));
    TestEqual(TEXT("Left opponent"), DominoComputerLevels::OpponentName(7, 0), FString(TEXT("Sənan")));
    TestEqual(TEXT("Right opponent"), DominoComputerLevels::OpponentName(7, 1), FString(TEXT("Aydın")));
    for (int32 Level = 2; Level <= DominoComputerLevels::Count; ++Level)
    {
        TestTrue(TEXT("A harder level pays more coins"), DominoComputerLevels::WinCoins(Level) > DominoComputerLevels::WinCoins(Level - 1));
        TestTrue(TEXT("A harder level pays more XP"), DominoComputerLevels::WinXp(Level) > DominoComputerLevels::WinXp(Level - 1));
    }
    GConfig->UnloadFile(Path);
    TestFalse(TEXT("Tests never address the owner's real progress"), Path == GGameUserSettingsIni);
    return true;
}
#endif
