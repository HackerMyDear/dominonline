#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominoUstaCoach.h"
#include "DominoText.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/ConfigCacheIni.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoUstaCoachTest, "Dominonline.Usta.Coach",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoUstaCoachTest::RunTest(const FString&)
{
	for (int32 Id = 0; Id < DominoUsta::LessonCount; ++Id)
	{
		const FDominoUstaLesson Lesson = DominoUsta::BuildLesson(Id);
		const FDominoUstaLesson Again = DominoUsta::BuildLesson(Id);
		TestEqual(TEXT("Lesson is deterministic"), Again.Seed, Lesson.Seed);
		TestTrue(*FString::Printf(TEXT("Lesson %d has at least 3 decisions"), Id), Lesson.Decisions.Num() >= 3);
		TestTrue(TEXT("Lesson title translated"), DominoText::HasTranslation(DominoUsta::LessonTitle(Id)));
		for (const FDominoUstaDecision& Decision : Lesson.Decisions)
		{
			TestTrue(TEXT("At least two moves"), Decision.Options.Num() >= 2);
			const int32 Best = DominoUsta::BestOption(Decision.Options);
			TestEqual(TEXT("Master move is the best move"), Decision.Options[Decision.MasterOption].Score.Total, Decision.Options[Best].Score.Total);
			TestTrue(TEXT("Decision is instructive"), Decision.Gap > 0);
			if (Lesson.Mode == EDominoUstaMode::KlassikPairs)
			{
				// Parity: in Klassik the master is exactly the Legend computer.
				const FDominoOfflineBotChoice Bot = FDominoOfflineBotRules::ChooseMove(Decision.Board, Decision.Hand, Decision.Context,
					DominoUsta::MasterProfile(), FRandomStream(1));
				TestEqual(TEXT("Same score as the level 7 computer"), Bot.BestScore, Decision.Options[Decision.MasterOption].Score.Total);
			}
			TestEqual(TEXT("Master's move is exact"), DominoUsta::Judge(Decision, Decision.MasterOption).Points, DominoUsta::PointsExact);
			for (int32 Option = 0; Option < Decision.Options.Num(); ++Option)
			{
				TestFalse(TEXT("Explanation present"), DominoUsta::Explain(Decision, Option).IsEmpty());
				TestTrue(TEXT("Reason translated"), DominoText::HasTranslation(DominoUsta::ReasonTemplate(DominoUsta::Reason(Decision, Option))));
				const FDominoUstaOption& Chosen = Decision.Options[Option];
				TestEqual(TEXT("FindOption round trip"), DominoUsta::Judge(Decision, DominoUsta::FindOption(Decision, Chosen.HandIndex, Chosen.Side)).Points,
					DominoUsta::Judge(Decision, Option).Points);
			}
		}
	}

	FDominoBoard Board;
	Board.PlaceFirstTile(FDominoTile(5, 5));
	TestEqual(TEXT("Lone [5|5] scores 10"), DominoUsta::FivesPoints(Board), 10);
	Board.PlaceTile(FDominoTile(5, 0), EDominoBoardSide::Right);
	TestEqual(TEXT("Double end counts twice: 5+5+0"), DominoUsta::FivesPoints(Board), 10);

	TestEqual(TEXT("Three stars"), DominoUsta::Stars(18, 18), 3);
	TestEqual(TEXT("No stars"), DominoUsta::Stars(1, 18), 0);

	// Same pattern as the puzzle test: GConfig only writes to a file it has loaded.
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/Usta") /
		FString::Printf(TEXT("Usta-%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	FFileHelper::SaveStringToFile(TEXT("[Dominonline.Usta]\n"), *Path);
	GConfig->LoadFile(Path);
	TestTrue(TEXT("First 3-star run earns a stamp"), DominoUsta::RecordLesson(2, 12, 12, Path));
	TestFalse(TEXT("No second stamp"), DominoUsta::RecordLesson(2, 3, 12, Path));
	TestEqual(TEXT("Best kept"), DominoUsta::LoadBest(2, Path), 12);
	TestEqual(TEXT("One stamp"), DominoUsta::StampCount(Path), 1);
	TestEqual(TEXT("Day one streak"), DominoUsta::RecordDaily(TEXT("2026-12-01"), TEXT("2026-11-30"), 3, Path), 1);
	TestEqual(TEXT("Answer once a day"), DominoUsta::RecordDaily(TEXT("2026-12-01"), TEXT("2026-11-30"), 0, Path), 1);
	TestEqual(TEXT("Points kept"), DominoUsta::DailyPoints(TEXT("2026-12-01"), Path), 3);
	TestEqual(TEXT("Next day continues"), DominoUsta::RecordDaily(TEXT("2026-12-02"), TEXT("2026-12-01"), 1, Path), 2);
	GConfig->UnloadFile(Path);
	IFileManager::Get().Delete(*Path);

	const FDominoUstaLesson Daily = DominoUsta::DailyQuestion(2026, 12, 1);
	TestEqual(TEXT("Daily has one decision"), Daily.Decisions.Num(), 1);
	TestEqual(TEXT("Daily is the same all day"), DominoUsta::DailyQuestion(2026, 12, 1).Seed, Daily.Seed);
	TestTrue(TEXT("Share text has score"), DominoUsta::ShareLessonText(0, 7, 9).Contains(TEXT("7")));
	return true;
}
#endif
