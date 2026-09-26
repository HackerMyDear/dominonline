// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "DominoCafeEnvironment.h"
#include "DominoPlayerController.h"
#include "DominoViewRig.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoCafeEnvironmentTest,
	"Dominonline.CafeEnvironment",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoCafeEnvironmentTest::RunTest(const FString& Parameters)
{
	UWorld* World = NewObject<UWorld>(GetTransientPackage());
	World->InitializeNewWorld(UWorld::InitializationValues()
		.AllowAudioPlayback(false)
		.CreatePhysicsScene(false)
		.RequiresHitProxies(false)
		.CreateNavigation(false)
		.CreateAISystem(false)
		.ShouldSimulatePhysics(false)
		.SetTransactional(false));
	if (!World) return false;

	ADominoCafeEnvironment* Environment = World->SpawnActor<ADominoCafeEnvironment>();
	ADominoViewRig* ViewRig = World->SpawnActor<ADominoViewRig>();
	TestNotNull(TEXT("Cafe environment spawns"), Environment);
	TestNotNull(TEXT("Shared view rig spawns"), ViewRig);
	if (Environment)
	{
		TestTrue(TEXT("Core café floor, walls, chairs, and trim exist"), Environment->HasCoreCafeSpace());
		TestTrue(TEXT("Environment uses a curated prop set"), Environment->GetCuratedPropCount() >= 19);
		TestEqual(TEXT("Environment owns exactly three important café lights"),
			Environment->GetImportantDynamicLightCount(), 3);
	}
	TestTrue(TEXT("A single environment can serve both view modes"), ViewRig != nullptr);

	World->CleanupWorld();
	return true;
}

#endif
