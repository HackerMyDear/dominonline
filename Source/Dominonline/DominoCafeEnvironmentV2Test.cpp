// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoPlayerController.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoCafeEnvironmentV2Test,
	"Dominonline.CafeGameplayV2",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoCafeEnvironmentV2Test::RunTest(const FString& Parameters)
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

	ADominoCafeEnvironmentV2* Environment = World->SpawnActor<ADominoCafeEnvironmentV2>();
	TestNotNull(TEXT("Cafe V2 environment spawns"), Environment);

	if (Environment)
	{
		TestTrue(TEXT("V2 environment has meshes"), Environment->GetEnvironmentMeshCount() > 0);
		TestTrue(TEXT("V2 environment has lights"), Environment->GetImportantDynamicLightCount() > 0);
	}

	World->CleanupWorld();
	return true;
}

#endif
