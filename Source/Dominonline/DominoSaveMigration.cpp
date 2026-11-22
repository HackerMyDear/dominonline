#include "DominoSaveMigration.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

namespace
{
	const TCHAR* MarkerSection = TEXT("Dominonline.SaveMigration");
	const TCHAR* GamePrefix = TEXT("Dominonline.");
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
	int32 Unlocked = 0;
	if (GConfig->GetInt(TEXT("Dominonline.ComputerLevels"), TEXT("Unlocked"), Unlocked, TargetIni))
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
		if (!Section.StartsWith(GamePrefix) || Section == MarkerSection) continue;
		if (Line.StartsWith(TEXT("+")) || Line.StartsWith(TEXT("-")) || Line.StartsWith(TEXT("!"))) continue;
		FString Key, Value;
		if (!Line.Split(TEXT("="), &Key, &Value) || Key.IsEmpty()) continue;
		GConfig->SetString(*Section, *Key, *Value, TargetIni);
		Copied.Add(Section);
	}

	MarkDone();
	UE_LOG(LogTemp, Display, TEXT("DOMINO_SAVE_MIGRATION copied=%d from=%s"), Copied.Num(), *LegacyFile);
	return Copied.Num();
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
