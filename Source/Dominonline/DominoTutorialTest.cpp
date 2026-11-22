// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "DominoTutorial.h"
#include "DominoTelemetry.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoTutorialUnitTest,
	"Dominonline.Tutorial.Unit.ScriptedRulesAndPersistence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDominoTutorialUnitTest::RunTest(const FString& Parameters)
{
	const FString TempDir = FPaths::ProjectSavedDir() / TEXT("TestTutorial") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
	IFileManager::Get().MakeDirectory(*TempDir, true);
	const FString IniA = TempDir / TEXT("RunA.ini");
	const FString IniB = TempDir / TEXT("RunB.ini");
	const FString IniSkip = TempDir / TEXT("Skip.ini");

	// 1. Fresh install should auto-open tutorial.
	TestTrue(TEXT("Fresh config should auto-open tutorial"), DominoTutorial::ShouldAutoOpenOnFirstLaunch(IniA));
	TestFalse(TEXT("Fresh config is not marked completed"), DominoTutorial::IsCompleted(IniA));

	// 2. Deterministic scripted playthrough across two runs.
	auto RunFullPlaythrough = [this](const FString& IniPath, TArray<int32>& OutScores, TArray<int32>& OutBoardCounts) -> bool
	{
		DominoTelemetry::ResetForTest();
		FDominoTutorialSession Session;
		Session.Start(IniPath);

		TestFalse(TEXT("Tutorial never awards coins"), Session.AwardsCoins());
		TestEqual(TEXT("Step 1 is PlaceOpeningTile"), Session.GetCurrentStep(), EDominoTutorialStep::PlaceOpeningTile);

		// Wrong tile on step 1 is rejected.
		TestFalse(TEXT("Wrong tile rejected on step 1"), Session.TryPlayTile(1, EDominoBoardSide::Left));
		// Play 1|1 on step 1.
		TestTrue(TEXT("1|1 accepted on step 1"), Session.TryPlayTile(0, EDominoBoardSide::Left));
		OutBoardCounts.Add(Session.GetBoard().GetPlayedTileCount());

		// Step 2: Match open end (1|4 on Left).
		TestEqual(TEXT("Step 2 is MatchOpenEnd"), Session.GetCurrentStep(), EDominoTutorialStep::MatchOpenEnd);
		TestFalse(TEXT("Wrong side rejected on step 2"), Session.TryPlayTile(0, EDominoBoardSide::Right));
		TestTrue(TEXT("1|4 on Left accepted on step 2"), Session.TryPlayTile(0, EDominoBoardSide::Left));
		OutBoardCounts.Add(Session.GetBoard().GetPlayedTileCount());

		// Step 3: Pass (no boneyard, no legal move).
		TestEqual(TEXT("Step 3 is PassNoBoneyard"), Session.GetCurrentStep(), EDominoTutorialStep::PassNoBoneyard);
		TestFalse(TEXT("Step 3 genuinely has no legal moves"), Session.GetBoard().HasAnyLegalMove(Session.GetPlayerHand()));
		TestTrue(TEXT("Pass accepted on step 3"), Session.TryPass());

		// Step 4: Scoring & Initial 13 rule (awards 16 >= 13).
		TestEqual(TEXT("Step 4 is ScoringAndInitial13"), Session.GetCurrentStep(), EDominoTutorialStep::ScoringAndInitial13);
		TestTrue(TEXT("5|2 accepted on step 4"), Session.TryPlayTile(0, EDominoBoardSide::Left));
		TestTrue(TEXT("Initial 13 threshold committed (>=13)"), Session.GetTeamAScore() >= FDominoInitial13PointRule::Threshold);
		OutScores.Add(Session.GetTeamAScore());

		// Step 5: Locked hand ("balıq") adds lock award (18).
		TestEqual(TEXT("Step 5 is LockedHandFish"), Session.GetCurrentStep(), EDominoTutorialStep::LockedHandFish);
		TestEqual(TEXT("Locked hand award is 18"), Session.GetLastHandAward(), 18);
		OutScores.Add(Session.GetTeamAScore());
		TestTrue(TEXT("Continue accepted on step 5"), Session.TryContinue());

		// Step 6: Match end at 101 points.
		TestEqual(TEXT("Step 6 is MatchEnd101"), Session.GetCurrentStep(), EDominoTutorialStep::MatchEnd101);
		TestTrue(TEXT("Score reached 101 target"), Session.GetTeamAScore() >= FDominoSetScoreState::TargetScore);
		OutScores.Add(Session.GetTeamAScore());
		TestTrue(TEXT("Finish accepted on step 6"), Session.TryContinue());

		TestTrue(TEXT("Session marked finished"), Session.IsFinished());
		TestTrue(TEXT("Session marked completed"), Session.WasCompleted());
		TestFalse(TEXT("Session not marked skipped"), Session.WasSkipped());
		return true;
	};

	TArray<int32> ScoresA, ScoresB, BoardsA, BoardsB;
	RunFullPlaythrough(IniA, ScoresA, BoardsA);
	const TArray<FString> EventsAfterComplete = DominoTelemetry::GetSnapshotForTest().Events;
	RunFullPlaythrough(IniB, ScoresB, BoardsB);

	TestEqual(TEXT("Deterministic scores across runs"), ScoresA, ScoresB);
	TestEqual(TEXT("Deterministic board counts across runs"), BoardsA, BoardsB);
	TestTrue(TEXT("Completed flag written to INI"), DominoTutorial::IsCompleted(IniA));
	TestFalse(TEXT("Second launch does NOT auto-open after completion"), DominoTutorial::ShouldAutoOpenOnFirstLaunch(IniA));

	// Verify analytics events for complete playthrough.
	TestTrue(TEXT("tutorial_start logged"), EventsAfterComplete.ContainsByPredicate([](const FString& E) { return E.StartsWith(TEXT("tutorial_start:")); }));
	TestTrue(TEXT("tutorial_step 1 logged"), EventsAfterComplete.ContainsByPredicate([](const FString& E) { return E.Contains(TEXT("tutorial_step:step=1")); }));
	TestTrue(TEXT("tutorial_step 6 logged"), EventsAfterComplete.ContainsByPredicate([](const FString& E) { return E.Contains(TEXT("tutorial_step:step=6")); }));
	TestTrue(TEXT("tutorial_complete logged"), EventsAfterComplete.ContainsByPredicate([](const FString& E) { return E.StartsWith(TEXT("tutorial_complete:")); }));

	// 3. Skip path writes flag, logs tutorial_skip, and suppresses second launch.
	DominoTelemetry::ResetForTest();
	FDominoTutorialSession SkipSession;
	SkipSession.Start(IniSkip);
	SkipSession.Skip();
	TestTrue(TEXT("Skipped session is finished"), SkipSession.IsFinished());
	TestTrue(TEXT("Skipped flag set"), SkipSession.WasSkipped());
	TestTrue(TEXT("Skip writes Completed flag"), DominoTutorial::IsCompleted(IniSkip));
	TestFalse(TEXT("Second launch does NOT auto-open after skip"), DominoTutorial::ShouldAutoOpenOnFirstLaunch(IniSkip));

	const TArray<FString> SkipEvents = DominoTelemetry::GetSnapshotForTest().Events;
	TestTrue(TEXT("tutorial_skip logged"), SkipEvents.ContainsByPredicate([](const FString& E) { return E.StartsWith(TEXT("tutorial_skip:")); }));

	// Cleanup temp files.
	if (GConfig)
	{
		GConfig->UnloadFile(IniA);
		GConfig->UnloadFile(IniB);
		GConfig->UnloadFile(IniSkip);
	}
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
