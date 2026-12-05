#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "DominoDailyTasks.h"
#include "DominoText.h"
#include "DominonlineDailySubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoDailyProtocolTest, "Dominonline.Daily.Protocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoDailyProtocolTest::RunTest(const FString&)
{
    FDominonlineDailyStatus Status;
    TestTrue(TEXT("A server status parses"), DominonlineDailyProtocol::ParseStatus(TEXT(R"({"day":"2026-11-04","claimed_today":false,"streak_day":4,
        "ladder":[20,30,40,50,60,80,150],"tasks":[{"key":"win_hands","target":5,"coins":25,"claimed":false},{"key":"fish","target":1,"coins":40,"claimed":true}],
        "achievements_claimed":["legend"]})"), Status));
    TestEqual(TEXT("Streak day is read"), Status.StreakDay, 4);
    TestEqual(TEXT("Seven ladder steps"), Status.Ladder.Num(), 7);
    TestEqual(TEXT("Day 7 pays the most"), Status.Ladder[6], int64(150));
    TestEqual(TEXT("Two tasks"), Status.Tasks.Num(), 2);
    TestTrue(TEXT("Claimed task is marked"), Status.Tasks[1].bClaimed);
    TestTrue(TEXT("Claimed badge is known"), Status.AchievementsClaimed.Contains(TEXT("legend")));
    TestFalse(TEXT("An auth error is not a status"), DominonlineDailyProtocol::ParseStatus(TEXT(R"({"error":"daily_auth_required"})"), Status));
    TestFalse(TEXT("A short ladder is rejected"), DominonlineDailyProtocol::ParseStatus(TEXT(R"({"day":"2026-11-04","ladder":[20]})"), Status));

    int64 Coins = 0; bool bReplay = false; FString Error;
    TestTrue(TEXT("A new claim parses"), DominonlineDailyProtocol::ParseClaim(TEXT(R"({"claimed":true,"coins":50,"coin_balance":70})"), Coins, bReplay, Error));
    TestEqual(TEXT("Claim coins are read"), Coins, int64(50));
    TestTrue(TEXT("A replay is accepted as a replay"), DominonlineDailyProtocol::ParseClaim(TEXT(R"({"already_claimed":true})"), Coins, bReplay, Error) && bReplay);
    TestFalse(TEXT("A claim error fails"), DominonlineDailyProtocol::ParseClaim(TEXT(R"({"error":"daily_task_not_today"})"), Coins, bReplay, Error));
    TestEqual(TEXT("The error code is kept"), Error, FString(TEXT("daily_task_not_today")));

    bool bGraceUsed = false;
    TestTrue(TEXT("A grace claim parses"), DominonlineDailyProtocol::ParseClaim(
        TEXT(R"({"claimed":true,"streak_day":7,"coins":150,"coin_balance":150,"grace_used":true})"), Coins, bReplay, Error, &bGraceUsed));
    TestTrue(TEXT("Grace use is read from the receipt"), bGraceUsed);
    TestEqual(TEXT("Grace claim keeps its reward"), Coins, int64(150));
    TestFalse(TEXT("A grace claim is not a replay"), bReplay);
    TestTrue(TEXT("A receipt without grace still parses"), DominonlineDailyProtocol::ParseClaim(
        TEXT(R"({"claimed":true,"coins":20})"), Coins, bReplay, Error, &bGraceUsed));
    TestFalse(TEXT("Missing grace resets a previous true output"), bGraceUsed);
    bGraceUsed = true;
    TestTrue(TEXT("Explicit false grace parses"), DominonlineDailyProtocol::ParseClaim(
        TEXT(R"({"claimed":true,"coins":20,"grace_used":false})"), Coins, bReplay, Error, &bGraceUsed));
    TestFalse(TEXT("Explicit false grace is preserved"), bGraceUsed);
    bGraceUsed = true;
    TestTrue(TEXT("A replay without grace parses"), DominonlineDailyProtocol::ParseClaim(
        TEXT(R"({"already_claimed":true,"streak_day":7,"coins":150})"), Coins, bReplay, Error, &bGraceUsed));
    TestFalse(TEXT("A replay does not reuse a previous grace output"), bGraceUsed);
    bGraceUsed = true;
    TestFalse(TEXT("Malformed JSON is rejected with grace output"), DominonlineDailyProtocol::ParseClaim(
        TEXT("invalid"), Coins, bReplay, Error, &bGraceUsed));
    TestFalse(TEXT("A failed parse clears grace output"), bGraceUsed);
    TestTrue(TEXT("The grace line is translated"), DominoText::HasTranslation(TEXT("You missed a day, but your streak was kept!")));
    TestTrue(TEXT("The complete two-line grace receipt is translated"), DominoText::HasTranslation(
        TEXT("Daily bonus collected!\nYou missed a day, but your streak was kept!")));

    const FString AchOnlineMsg = DominonlineDailyProtocol::FormatClaimError(
        TEXT(R"({"error":"achievement_not_earned","matches":0,"matches_needed":10,"wins":0,"wins_needed":0,"online_only":true})"));
    TestTrue(TEXT("Online-only achievement error mentions online matç and counts"),
        AchOnlineMsg.Contains(TEXT("online matç")) && AchOnlineMsg.Contains(TEXT("0/10")));
    TestFalse(TEXT("Raw achievement_not_earned code not exposed"), AchOnlineMsg.Contains(TEXT("achievement_not_earned")));

    const FString AchMixedMsg = DominonlineDailyProtocol::FormatClaimError(
        TEXT(R"({"error":"achievement_not_earned","matches":1,"matches_needed":3,"wins":0,"wins_needed":1,"online_only":false})"));
    TestTrue(TEXT("Offline-eligible achievement error mentions matç and qələbə"),
        AchMixedMsg.Contains(TEXT("1/3")) && AchMixedMsg.Contains(TEXT("0/1")) && AchMixedMsg.Contains(TEXT("qələbə")));
    TestFalse(TEXT("Offline-eligible achievement error does not say online"), AchMixedMsg.Contains(TEXT("online")));

    const FString DailyOnlineMsg = DominonlineDailyProtocol::FormatClaimError(
        TEXT(R"({"error":"daily_task_not_earned","matches_today":0,"matches_needed":2,"wins_today":0,"wins_needed":0,"online_only":true})"));
    TestTrue(TEXT("Online-only daily task error mentions online matç and counts"),
        DailyOnlineMsg.Contains(TEXT("online matç")) && DailyOnlineMsg.Contains(TEXT("0/2")));
    TestFalse(TEXT("Raw daily_task_not_earned code not exposed"), DailyOnlineMsg.Contains(TEXT("daily_task_not_earned")));

    const FString DailyWinMsg = DominonlineDailyProtocol::FormatClaimError(
        TEXT(R"({"error":"daily_task_not_earned","matches_today":1,"matches_needed":1,"wins_today":0,"wins_needed":1,"online_only":false})"));
    TestTrue(TEXT("Daily win task error mentions qələbə and counts"),
        DailyWinMsg.Contains(TEXT("qələbə")) && DailyWinMsg.Contains(TEXT("0/1")));
    TestFalse(TEXT("Daily offline-eligible win task does not say online"), DailyWinMsg.Contains(TEXT("online")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoDailyTasksTest, "Dominonline.Daily.Tasks",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoDailyTasksTest::RunTest(const FString&)
{
    // Keys match public.daily_task_definitions in the daily-rewards migration.
    for (const TCHAR* Key : {TEXT("play_matches"), TEXT("win_match"), TEXT("win_hands"), TEXT("close_hands"), TEXT("fish"), TEXT("play_online")})
    {
        TestNotEqual(FString::Printf(TEXT("%s has a counter"), Key), DominoDailyTasks::Counter(Key, FDominoPlayerStats()), int32(INDEX_NONE));
        TestTrue(FString::Printf(TEXT("%s is translated"), Key), DominoText::HasTranslation(DominoDailyTasks::Description(Key)));
    }
    TestEqual(TEXT("An unknown key has no counter"), DominoDailyTasks::Counter(TEXT("made_up"), FDominoPlayerStats()), int32(INDEX_NONE));

    const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/Daily") /
        FString::Printf(TEXT("Daily-%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
    FFileHelper::SaveStringToFile(TEXT("[Dominonline.DailyTasks]\n"), *Path);
    GConfig->LoadFile(Path);
    FDominoPlayerStats Stats;
    Stats.HandsWon = 10;
    TestEqual(TEXT("No baseline means no progress"), DominoDailyTasks::Progress(TEXT("2026-11-04"), TEXT("win_hands"), Stats, Path), 0);
    DominoDailyTasks::RememberBaseline(TEXT("2026-11-04"), {TEXT("win_hands")}, Stats, Path);
    Stats.HandsWon = 13;
    TestEqual(TEXT("Progress counts from the first sighting"), DominoDailyTasks::Progress(TEXT("2026-11-04"), TEXT("win_hands"), Stats, Path), 3);
    DominoDailyTasks::RememberBaseline(TEXT("2026-11-04"), {TEXT("win_hands")}, Stats, Path);
    TestEqual(TEXT("A second sighting the same day keeps the baseline"), DominoDailyTasks::Progress(TEXT("2026-11-04"), TEXT("win_hands"), Stats, Path), 3);
    DominoDailyTasks::RememberBaseline(TEXT("2026-11-05"), {TEXT("win_hands")}, Stats, Path);
    TestEqual(TEXT("A new day starts from zero"), DominoDailyTasks::Progress(TEXT("2026-11-05"), TEXT("win_hands"), Stats, Path), 0);
    TestEqual(TEXT("Yesterday's progress is gone"), DominoDailyTasks::Progress(TEXT("2026-11-04"), TEXT("win_hands"), Stats, Path), 0);
    GConfig->UnloadFile(Path);
    return true;
}
#endif
