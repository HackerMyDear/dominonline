// Copyright Epic Games, Inc. All Rights Reserved.

#include "Dominonline.h"
#include "Modules/ModuleManager.h"
#include "DominoSaveMigration.h"

class FDominonlineGameModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
#if PLATFORM_ANDROID
		DominoSaveMigration::MigrateLegacyAndroidUserSettings();
#endif
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE( FDominonlineGameModule, Dominonline, "Dominonline" );
