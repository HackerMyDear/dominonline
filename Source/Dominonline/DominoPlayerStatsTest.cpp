#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "DominoPlayerStats.h"
#include "DominoAchievements.h"
#include "DominoHandEndSummary.h"
#include "DominoText.h"

namespace
{
    FString FreshStatsConfig(const TCHAR* Name)
    {
        const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/Stats") /
            FString::Printf(TEXT("%s-%s.ini"), Name, *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
        FFileHelper::SaveStringToFile(TEXT("[Dominonline.Stats]\n"), *Path);
        GConfig->LoadFile(Path);
        return Path;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoPlayerStatsTest, "Dominonline.Stats.Record",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoPlayerStatsTest::RunTest(const FString&)
{
    FDominoHandEndSummary Summary;
    Summary.bValid = true;
    Summary.Reason = EDominoHandEndReason::NormalFinish;
    Summary.WinningTeam = 1; Summary.LosingTeam = 0;
    Summary.ResolvingSeat = 3;
    Summary.AwardedPoints = 64;
    Summary.bSetComplete = true; Summary.Team0SetScore = 0; Summary.Team1SetScore = 112;
    Summary.bMatchComplete = true; Summary.Team0MatchWins = 0; Summary.Team1MatchWins = 1;

    const FDominoHandFacts Closer = DominoPlayerStats::ReadHand(Summary, 3);
    TestTrue(TEXT("The seat that played its last tile closed the hand"), Closer.bClosedByMe && Closer.bWon);
    TestTrue(TEXT("Opponents at zero make a dry set"), Closer.bDrySetWin);
    TestTrue(TEXT("The finished match is won"), Closer.bMatchComplete && Closer.bMatchWon);
    TestEqual(TEXT("A won hand keeps its points"), Closer.Points, 64);
    const FDominoHandFacts Partner = DominoPlayerStats::ReadHand(Summary, 1);
    TestTrue(TEXT("The partner wins without closing"), Partner.bWon && !Partner.bClosedByMe);
    const FDominoHandFacts Opponent = DominoPlayerStats::ReadHand(Summary, 0);
    TestTrue(TEXT("An opponent loses and scores nothing"), !Opponent.bWon && Opponent.Points == 0 && !Opponent.bMatchWon);
    TestFalse(TEXT("No seat means no facts"), DominoPlayerStats::ReadHand(Summary, INDEX_NONE).bValid);
    Summary.Reason = EDominoHandEndReason::BlockedWin;
    TestTrue(TEXT("A blocked hand won by the team is a fish"), DominoPlayerStats::ReadHand(Summary, 1).bBlockedWin);
    TestFalse(TEXT("A blocked hand is nobody's close"), DominoPlayerStats::ReadHand(Summary, 3).bClosedByMe);

    FDominoPlayerStats Stats;
    DominoPlayerStats::RecordHand(Stats, Closer);
    DominoPlayerStats::RecordMatch(Stats, true, EDominoStatsMode::Computer, 7, true);
    DominoPlayerStats::RecordMatch(Stats, true, EDominoStatsMode::Online, 0, false);
    DominoPlayerStats::RecordMatch(Stats, false, EDominoStatsMode::Online, 0, false);
    TestEqual(TEXT("Three matches played"), Stats.MatchesPlayed, 3);
    TestEqual(TEXT("A loss resets the streak"), Stats.CurrentStreak, 0);
    TestEqual(TEXT("The best streak survives a loss"), Stats.BestStreak, 2);
    TestEqual(TEXT("Online matches are counted apart"), Stats.OnlinePlayed, 2);
    TestEqual(TEXT("Level 7 win is kept"), Stats.LevelWins[6], 1);
    TestEqual(TEXT("Blitz win is kept"), Stats.BlitzWins, 1);
    TestEqual(TEXT("Win rate rounds"), Stats.WinPercent(), 67);

    const FString Path = FreshStatsConfig(TEXT("Stats"));
    DominoPlayerStats::Save(Stats, Path);
    const FDominoPlayerStats Loaded = DominoPlayerStats::Load(Path);
    TestEqual(TEXT("Saved hands load back"), Loaded.HandsPlayed, 1);
    TestEqual(TEXT("Saved level wins load back"), Loaded.LevelWins[6], 1);
    TestEqual(TEXT("Saved best hand loads back"), Loaded.BestHandPoints, 64);
    GConfig->UnloadFile(Path);
    TestFalse(TEXT("Tests never address the owner's real record"), Path == GGameUserSettingsIni);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoAchievementsTest, "Dominonline.Stats.Achievements",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAchievementsTest::RunTest(const FString&)
{
    TSet<FString> Keys;
    for (int32 Index = 0; Index < DominoAchievements::Count(); ++Index)
    {
        const FDominoAchievement& Badge = DominoAchievements::Get(Index);
        TestFalse(FString::Printf(TEXT("%s has a unique key"), Badge.Key), Keys.Contains(Badge.Key));
        Keys.Add(Badge.Key);
        TestTrue(FString::Printf(TEXT("%s title is translated"), Badge.Key), DominoText::HasTranslation(Badge.Title));
        TestTrue(FString::Printf(TEXT("%s description is translated"), Badge.Key), DominoText::HasTranslation(Badge.Description));
        TestTrue(FString::Printf(TEXT("%s pays coins"), Badge.Key), Badge.Coins > 0 && Badge.Target > 0);
        TestEqual(FString::Printf(TEXT("%s is found by key"), Badge.Key), DominoAchievements::FindByKey(Badge.Key), Index);
    }

    const FString Path = FreshStatsConfig(TEXT("Achievements"));
    FDominoPlayerStats Stats;
    TestEqual(TEXT("A new player has earned nothing"), DominoAchievements::UnlockReached(Stats, Path).Num(), 0);
    Stats.MatchesPlayed = Stats.MatchesWon = 1; Stats.BestStreak = 1;
    const TArray<int32> First = DominoAchievements::UnlockReached(Stats, Path);
    TestEqual(TEXT("One win earns exactly the first-win badge"), First.Num(), 1);
    TestTrue(TEXT("The first-win badge is stored"), DominoAchievements::IsUnlocked(DominoAchievements::FindByKey(TEXT("first_win")), Path));
    TestEqual(TEXT("A badge unlocks once"), DominoAchievements::UnlockReached(Stats, Path).Num(), 0);
    Stats.BestHandPoints = 120;
    TestEqual(TEXT("Progress is capped at the target"), DominoAchievements::ProgressOf(DominoAchievements::FindByKey(TEXT("big_hand")), Stats), 50);
    GConfig->UnloadFile(Path);
    return true;
}
#endif
