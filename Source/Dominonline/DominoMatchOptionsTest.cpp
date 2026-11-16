#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "DominoMatchOptions.h"
#include "DominoMatchState.h"
#include "DominoTurnTimerRules.h"
#include "DominoComputerLevels.h"
#include "DominoText.h"
#include "DominoPrototypeHUDWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMatchOptionsTest, "Dominonline.MatchOptions",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoMatchOptionsTest::RunTest(const FString&)
{
    const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/MatchOptions") /
        FString::Printf(TEXT("Options-%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
    FFileHelper::SaveStringToFile(TEXT("[Dominonline.MatchOptions]\n"), *Path);
    GConfig->LoadFile(Path);
    TestEqual(TEXT("A new player gets the standard three-set match"), DominoMatchOptions::LoadSetTarget(Path), DominoMatchOptions::StandardSetTarget);
    TestFalse(TEXT("Blitz starts off"), DominoMatchOptions::LoadBlitz(Path));
    DominoMatchOptions::SaveSetTarget(DominoMatchOptions::QuickSetTarget, Path);
    DominoMatchOptions::SaveBlitz(true, Path);
    TestEqual(TEXT("The quick one-set match is remembered"), DominoMatchOptions::LoadSetTarget(Path), DominoMatchOptions::QuickSetTarget);
    TestTrue(TEXT("Blitz is remembered"), DominoMatchOptions::LoadBlitz(Path));
    GConfig->SetInt(TEXT("Dominonline.MatchOptions"), TEXT("SetTarget"), 7, Path);
    TestEqual(TEXT("A tampered set count falls back to the standard match"), DominoMatchOptions::LoadSetTarget(Path), DominoMatchOptions::StandardSetTarget);
    GConfig->UnloadFile(Path);
    TestFalse(TEXT("Tests never address the owner's real settings"), Path == GGameUserSettingsIni);
    for (const int32 Target : {DominoMatchOptions::QuickSetTarget, DominoMatchOptions::StandardSetTarget})
    {
        FDominoMatchState Rules;
        TestTrue(*FString::Printf(TEXT("The match rules accept the %d-set menu option"), Target), Rules.Reset(Target).IsSuccess());
    }

    FDominoTurnTimerResult Move;
    Move.bHasLegalMove = Move.bNormalTimerApplies = true;
    Move.DurationSeconds = FDominoTurnTimerRules::DurationNormalSlow;
    TestEqual(TEXT("Blitz shortens a move to 8 s"), FDominoTurnTimerRules::ApplyBlitz(Move).DurationSeconds, FDominoTurnTimerRules::DurationBlitzMove);
    FDominoTurnTimerResult Pass;
    Pass.bPassTimerApplies = true;
    Pass.DurationSeconds = FDominoTurnTimerRules::DurationPass;
    TestEqual(TEXT("Blitz shortens a pass to 3 s"), FDominoTurnTimerRules::ApplyBlitz(Pass).DurationSeconds, FDominoTurnTimerRules::DurationBlitzPass);
    FDominoTurnTimerResult Failed;
    Failed.Failure = EDominoTurnTimerFailure::InvalidPlayerIndex;
    TestEqual(TEXT("A failed decision is left alone"), FDominoTurnTimerRules::ApplyBlitz(Failed).DurationSeconds, 0);

    TSet<FString> Venues;
    for (int32 Level = 1; Level <= DominoComputerLevels::Count; ++Level)
    {
        TestTrue(FString::Printf(TEXT("Level %d venue is translated"), Level), DominoText::HasTranslation(DominoComputerLevels::Venue(Level)));
        TestTrue(FString::Printf(TEXT("Level %d opponents are translated"), Level), DominoText::HasTranslation(DominoComputerLevels::Opponents(Level)));
        Venues.Add(DominoComputerLevels::Venue(Level));
    }
    TestEqual(TEXT("Every level has its own venue"), Venues.Num(), DominoComputerLevels::Count);

    FDominoPresentationState Waiting;
    Waiting.GameplayPhase = EDominoGameplayPhase::WaitingForPlayers;
    TestFalse(TEXT("A computer match shuffling before its start does not ask for four players"), UDominoPrototypeHUDWidget::IsWaitingForRoomPlayers(Waiting));
    Waiting.bSeatSelectionLobby = true;
    TestTrue(TEXT("A friend room still waits for four players"), UDominoPrototypeHUDWidget::IsWaitingForRoomPlayers(Waiting));
    Waiting.bSeatSelectionLobby = false; Waiting.bCloudflare = true;
    TestTrue(TEXT("An online room still waits for four players"), UDominoPrototypeHUDWidget::IsWaitingForRoomPlayers(Waiting));
    Waiting.GameplayPhase = EDominoGameplayPhase::TurnInProgress;
    TestFalse(TEXT("A started match is never a waiting room"), UDominoPrototypeHUDWidget::IsWaitingForRoomPlayers(Waiting));
    TestTrue(TEXT("Preparing text is translated"), DominoText::HasTranslation(TEXT("PREPARING MATCH")) && DominoText::HasTranslation(TEXT("Shuffling the tiles")));
    return true;
}
#endif
