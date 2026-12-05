#include "DominoSaveMigration.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Paths.h"

namespace
{
	const TCHAR* MarkerSection = TEXT("Dominonline.SaveMigration");
	const TCHAR* BackupSection = TEXT("Dominonline.SaveBackup");
	const TCHAR* GamePrefix = TEXT("Dominonline.");

	/** Copies plain Key=Value lines of "Dominonline.*" sections (except the markers) into TargetIni. */
	int32 CopyGameSections(const TArray<FString>& Lines, const FString& TargetIni)
	{
		TSet<FString> Copied;
		FString Section;
		for (FString Line : Lines)
		{
			Line.TrimStartAndEndInline();
			if (Line.IsEmpty() || Line.StartsWith(TEXT(";"))) continue;
			if (Line.StartsWith(TEXT("[")) && Line.EndsWith(TEXT("]")))
			{
				Section = Line.Mid(1, Line.Len() - 2);
				continue;
			}
			if (!Section.StartsWith(GamePrefix) || Section == MarkerSection || Section == BackupSection) continue;
			if (Line.StartsWith(TEXT("+")) || Line.StartsWith(TEXT("-")) || Line.StartsWith(TEXT("!"))) continue;
			FString Key, Value;
			if (!Line.Split(TEXT("="), &Key, &Value) || Key.IsEmpty()) continue;
			GConfig->SetString(*Section, *Key, *Value, TargetIni);
			Copied.Add(Section);
		}
		return Copied.Num();
	}
}

FString DominoSaveMigration::DefaultBackupFile()
{
	return FPaths::ProjectPersistentDownloadDir() / TEXT("DominoUserSettingsBackup.ini");
}

int32 DominoSaveMigration::RestoreUserSettingsFromBackup(const FString& BackupFile, const FString& TargetIni)
{
	if (!GConfig || TargetIni.IsEmpty()) return 0;
	bool bPresent = false;
	GConfig->GetBool(BackupSection, TEXT("Present"), bPresent, TargetIni);
	if (bPresent) return 0;
	int32 Restored = 0;
	TArray<FString> Lines;
	if (IFileManager::Get().FileExists(*BackupFile) && FFileHelper::LoadFileToStringArray(Lines, *BackupFile))
		Restored = CopyGameSections(Lines, TargetIni);
	// The marker travels with every later save, so its absence means the settings file was lost.
	GConfig->SetBool(BackupSection, TEXT("Present"), true, TargetIni);
	GConfig->Flush(false, TargetIni);
	UE_LOG(LogTemp, Display, TEXT("DOMINO_SETTINGS_BACKUP restored=%d from=%s"), Restored, *BackupFile);
	return Restored;
}

void DominoSaveMigration::InstallUserSettingsBackup(const FString& BackupFile)
{
	static bool bInstalled = false;
	if (bInstalled || BackupFile.IsEmpty()) return;
	bInstalled = true;
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(BackupFile), true);
	FCoreDelegates::TSPreSaveConfigFileDelegate().AddLambda([BackupFile](const TCHAR* IniFilename, const FString& Contents, int32&)
	{
		// Only the player's own settings file; never count as a responder so the normal save still runs.
		if (!IniFilename || FPaths::GetBaseFilename(IniFilename) != TEXT("GameUserSettings")) return;
		if (!Contents.Contains(GamePrefix)) return;
		FFileHelper::SaveStringToFile(Contents, *BackupFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	});
}

int32 DominoSaveMigration::MigrateUserSettings(const FString& LegacyFile, const FString& TargetIni)
{
	if (!GConfig || TargetIni.IsEmpty()) return 0;
	bool bDone = false;
	GConfig->GetBool(MarkerSection, TEXT("LegacyCopied"), bDone, TargetIni);
	if (bDone) return 0;

	auto MarkDone = [&TargetIni]()
	{
		GConfig->SetBool(MarkerSection, TEXT("LegacyCopied"), true, TargetIni);
		GConfig->Flush(false, TargetIni);
	};

	// Progress already exists here: the new location is the truth, never overwrite it.
	int32 Existing = 0;
	if (GConfig->GetInt(TEXT("Dominonline.ComputerLevels"), TEXT("Unlocked"), Existing, TargetIni)
		|| GConfig->GetInt(TEXT("Dominonline.ComputerLevels"), TEXT("Selected"), Existing, TargetIni)
		|| GConfig->GetInt(TEXT("Dominonline.ComputerLevels"), TEXT("Beaten"), Existing, TargetIni))
	{
		MarkDone();
		return 0;
	}

	TArray<FString> Lines;
	if (!IFileManager::Get().FileExists(*LegacyFile) || !FFileHelper::LoadFileToStringArray(Lines, *LegacyFile))
	{
		// Unreadable now may become readable later (e.g. storage not mounted yet), so do not mark done.
		return 0;
	}

	const int32 Copied = CopyGameSections(Lines, TargetIni);
	MarkDone();
	UE_LOG(LogTemp, Display, TEXT("DOMINO_SAVE_MIGRATION copied=%d from=%s"), Copied, *LegacyFile);
	return Copied;
}

#if PLATFORM_ANDROID
void DominoSaveMigration::MigrateLegacyAndroidUserSettings()
{
	const FString Project = FApp::GetProjectName();
	const FString Legacy = FString::Printf(
		TEXT("/storage/emulated/0/UnrealGame/%s/%s/Saved/Config/Android/GameUserSettings.ini"), *Project, *Project);
	MigrateUserSettings(Legacy, GGameUserSettingsIni);
}
#endif
