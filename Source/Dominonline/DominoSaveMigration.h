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

#if PLATFORM_ANDROID
	void MigrateLegacyAndroidUserSettings();
#endif
}
