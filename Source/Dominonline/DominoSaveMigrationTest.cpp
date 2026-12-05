#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "DominoSaveMigration.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSaveMigrationTest, "Dominonline.SaveMigration.LegacyUserSettings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FDominoSaveMigrationTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Automation/SaveMigration");
	const FString Legacy = Dir / TEXT("LegacyGameUserSettings.ini");
	const FString Target = FPaths::ConvertRelativePathToFull(Dir / TEXT("TargetGameUserSettings.ini"));
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	IFileManager::Get().MakeDirectory(*Dir, true);
	auto ResetTarget = [&]()
	{
		GConfig->Remove(Target);
		IFileManager::Get().Delete(*Target);
		FFileHelper::SaveStringToFile(TEXT(""), *Target);
		GConfig->LoadFile(Target);
	};

	FFileHelper::SaveStringToFile(TEXT(
		"[/Script/Engine.GameUserSettings]\nResolutionSizeX=1\n"
		"[Dominonline.ComputerLevels]\nUnlocked=7\nSelected=6\nBeaten=6\n"
		"[Dominonline.Achievements]\nWins=12\n"), *Legacy);

	// Fresh target: game sections are copied, engine section is not.
	ResetTarget();
	TestEqual(TEXT("copies two game sections"), DominoSaveMigration::MigrateUserSettings(Legacy, Target), 2);
	int32 Unlocked = 0, Wins = 0, ResX = 0;
	GConfig->GetInt(TEXT("Dominonline.ComputerLevels"), TEXT("Unlocked"), Unlocked, Target);
	GConfig->GetInt(TEXT("Dominonline.Achievements"), TEXT("Wins"), Wins, Target);
	TestEqual(TEXT("level progress kept"), Unlocked, 7);
	TestEqual(TEXT("achievements kept"), Wins, 12);
	TestFalse(TEXT("engine settings not copied"),
		GConfig->GetInt(TEXT("/Script/Engine.GameUserSettings"), TEXT("ResolutionSizeX"), ResX, Target));
	TestEqual(TEXT("second run is a no-op"), DominoSaveMigration::MigrateUserSettings(Legacy, Target), 0);

	// Target already has progress: never overwritten.
	ResetTarget();
	GConfig->SetInt(TEXT("Dominonline.ComputerLevels"), TEXT("Unlocked"), 3, Target);
	TestEqual(TEXT("existing progress wins"), DominoSaveMigration::MigrateUserSettings(Legacy, Target), 0);
	GConfig->GetInt(TEXT("Dominonline.ComputerLevels"), TEXT("Unlocked"), Unlocked, Target);
	TestEqual(TEXT("existing value untouched"), Unlocked, 3);

	// Missing legacy file: nothing copied, and not marked done so a later start can retry.
	ResetTarget();
	TestEqual(TEXT("missing legacy"), DominoSaveMigration::MigrateUserSettings(Dir / TEXT("Nope.ini"), Target), 0);
	bool bDone = false;
	GConfig->GetBool(TEXT("Dominonline.SaveMigration"), TEXT("LegacyCopied"), bDone, Target);
	TestFalse(TEXT("not marked done"), bDone);

	// Settings file lost on the phone: everything comes back from the mirrored backup once.
	const FString Backup = Dir / TEXT("Backup.ini");
	FFileHelper::SaveStringToFile(TEXT(
		";METADATA=(Diff=true, UseCommands=true)\n"
		"[Dominonline.SaveBackup]\nPresent=True\n"
		"[Dominonline.TableCloth]\nCloth=Cherry\n"
		"[Dominonline.ComputerLevels]\nSelected=5\nBeaten=4\n"
		"[/Script/Engine.GameUserSettings]\nResolutionSizeX=1\n"), *Backup);
	ResetTarget();
	TestEqual(TEXT("lost settings restored from backup"), DominoSaveMigration::RestoreUserSettingsFromBackup(Backup, Target), 2);
	FString Cloth;
	int32 Selected = 0;
	GConfig->GetString(TEXT("Dominonline.TableCloth"), TEXT("Cloth"), Cloth, Target);
	GConfig->GetInt(TEXT("Dominonline.ComputerLevels"), TEXT("Selected"), Selected, Target);
	TestEqual(TEXT("table cloth restored"), Cloth, FString(TEXT("Cherry")));
	TestEqual(TEXT("chosen level restored"), Selected, 5);
	TestFalse(TEXT("engine settings never restored"),
		GConfig->GetInt(TEXT("/Script/Engine.GameUserSettings"), TEXT("ResolutionSizeX"), ResX, Target));
	GConfig->SetString(TEXT("Dominonline.TableCloth"), TEXT("Cloth"), TEXT("Green"), Target);
	TestEqual(TEXT("a healthy settings file is never overwritten"), DominoSaveMigration::RestoreUserSettingsFromBackup(Backup, Target), 0);
	GConfig->GetString(TEXT("Dominonline.TableCloth"), TEXT("Cloth"), Cloth, Target);
	TestEqual(TEXT("newer choice kept"), Cloth, FString(TEXT("Green")));
	ResetTarget();
	TestEqual(TEXT("no backup yet: nothing restored"), DominoSaveMigration::RestoreUserSettingsFromBackup(Dir / TEXT("Nope.ini"), Target), 0);
	bool bPresent = false;
	GConfig->GetBool(TEXT("Dominonline.SaveBackup"), TEXT("Present"), bPresent, Target);
	TestTrue(TEXT("marker written so later saves carry it"), bPresent);

	GConfig->Remove(Target);
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}
#endif
