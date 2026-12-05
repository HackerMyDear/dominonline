#pragma once

#include "CoreMinimal.h"

/**
 * One-time move of game progress written by builds that kept Saved/ on shared storage (/sdcard/UnrealGame/...).
 * Copies only the game's own "Dominonline.*" sections and never overwrites progress that already exists in the new location.
 */
namespace DominoSaveMigration
{
	/** Returns the number of sections copied from LegacyFile into TargetIni (0 when skipped or nothing to copy). */
	DOMINONLINE_API int32 MigrateUserSettings(const FString& LegacyFile, const FString& TargetIni);

	/**
	 * Safety net for player settings and progress (2026-11-29: on the owner's phone the table cloth and
	 * the computer level reset on every launch). Every save of GameUserSettings is mirrored to BackupFile;
	 * when TargetIni starts without the marker the mirror wrote, the "Dominonline.*" sections are copied
	 * back from BackupFile. Returns the number of sections restored.
	 */
	DOMINONLINE_API int32 RestoreUserSettingsFromBackup(const FString& BackupFile, const FString& TargetIni);
	/** Mirrors every GameUserSettings save to BackupFile. Safe to call once at module start. */
	DOMINONLINE_API void InstallUserSettingsBackup(const FString& BackupFile);
	/** The backup location: the app's own persistent folder (on Android, Android/data/<package>/files). */
	DOMINONLINE_API FString DefaultBackupFile();

#if PLATFORM_ANDROID
	void MigrateLegacyAndroidUserSettings();
#endif
}
