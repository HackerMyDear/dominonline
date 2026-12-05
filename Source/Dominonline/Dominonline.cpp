// Copyright Epic Games, Inc. All Rights Reserved.

#include "Dominonline.h"
#include "Modules/ModuleManager.h"
#include "DominoSaveMigration.h"
#include "Misc/ConfigCacheIni.h"

class FDominonlineGameModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
#if PLATFORM_ANDROID
		DominoSaveMigration::MigrateLegacyAndroidUserSettings();
#endif
		// Player settings safety net: mirror every save, restore when the settings file was lost.
		if (!GIsEditor && FPlatformProperties::RequiresCookedData())
		{
			const FString Backup = DominoSaveMigration::DefaultBackupFile();
			DominoSaveMigration::InstallUserSettingsBackup(Backup);
			DominoSaveMigration::RestoreUserSettingsFromBackup(Backup, GGameUserSettingsIni);
		}
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE( FDominonlineGameModule, Dominonline, "Dominonline" );
