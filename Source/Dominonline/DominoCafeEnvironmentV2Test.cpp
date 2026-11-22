// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoPlayerController.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Components/StaticMeshComponent.h"
#include "HAL/IConsoleManager.h"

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
		TestEqual(TEXT("Four imported main chairs"), Environment->GetBlenderHeroChairCount(), 4);
		const FVector ImportedBack(0, -1, 0);
		for (const FDominoChairTransformV2* Seat : { &Environment->LocalChairTransform,
			&Environment->LeftChairTransform, &Environment->AcrossChairTransform, &Environment->RightChairTransform })
		{
			TestTrue(TEXT("Measured imported backrest points away from table"),
				FVector::DotProduct(Seat->Rotation.RotateVector(ImportedBack), Seat->Location.GetSafeNormal()) > 0.99f);
		}
	}

	World->CleanupWorld();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoV2ChairAuthorityTest, "Dominonline.CafeV2.ChairAuthority",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoV2ChairAuthorityTest::RunTest(const FString& Parameters)
{
	UWorld* World = NewObject<UWorld>(GetTransientPackage(), TEXT("CafeGameplay_V2_ChairTest"));
	World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
	ADominoCafeEnvironmentV2* Env = World->SpawnActor<ADominoCafeEnvironmentV2>();
	Env->SetActorLocationAndRotation(FVector(12, -25, 9), FRotator(0, 23, 0));
	FDominoChairTransformV2* Properties[] = { &Env->LocalChairTransform, &Env->LeftChairTransform,
		&Env->AcrossChairTransform, &Env->RightChairTransform };
	const FName Names[] = { TEXT("BlenderChairLocal"), TEXT("BlenderChairLeft"), TEXT("BlenderChairAcross"), TEXT("BlenderChairRight") };
	for (auto* Property : Properties) { Property->Location += FVector(7, 20, 1); Property->Rotation.Yaw += 17; }
	Env->OnConstruction(Env->GetActorTransform());
	Env->DispatchBeginPlay();
	TArray<UStaticMeshComponent*> Components;
	Env->GetComponents(Components);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		UStaticMeshComponent* const* Found = Components.FindByPredicate([&](auto* C) { return C->GetFName() == Names[Index]; });
		TestNotNull(TEXT("Named chair component"), Found ? *Found : nullptr);
		if (!Found) continue;
		TestTrue(TEXT("Runtime relative location preserves custom property"), (*Found)->GetRelativeLocation().Equals(Properties[Index]->Location));
		TestTrue(TEXT("Runtime relative rotation preserves custom property"), (*Found)->GetRelativeRotation().Equals(Properties[Index]->Rotation));
		TestTrue(TEXT("World chair composes environment transform once"), (*Found)->GetComponentLocation().Equals(
			Env->GetActorTransform().TransformPosition(Properties[Index]->Location)));
	}
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoV2MobileLightTiersTest, "Dominonline.CafeV2.MobileLocalLightTiers",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoV2MobileLightTiersTest::RunTest(const FString&)
{
	IConsoleVariable* QualityVar = IConsoleManager::Get().FindConsoleVariable(TEXT("domino.PremiumLightingQuality"));
	IConsoleVariable* TierVar = IConsoleManager::Get().FindConsoleVariable(TEXT("domino.MobileLocalLightTier"));
	if (!TestNotNull(TEXT("domino.PremiumLightingQuality CVar exists"), QualityVar)
		|| !TestNotNull(TEXT("domino.MobileLocalLightTier CVar exists"), TierVar))
	{
		return false;
	}
	const int32 PrevQuality = QualityVar->GetInt();
	const int32 PrevTier = TierVar->GetInt();
	TestEqual(TEXT("Default MobileLocalLightTier is 2 (High)"), PrevTier, 2);

	UWorld* World = NewObject<UWorld>(GetTransientPackage(), TEXT("CafeGameplay_V2_LightTierTest"));
	World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
	ADominoCafeEnvironmentV2* Env = World->SpawnActor<ADominoCafeEnvironmentV2>();
	Env->OnConstruction(Env->GetActorTransform());
	Env->DispatchBeginPlay();

	// Desktop lighting must remain unaffected by MobileLocalLightTier.
	QualityVar->Set(1);
	TierVar->Set(2);
	Env->SetFrontEndPresentation(false);
	const int32 DesktopTier2 = Env->GetActiveLocalPointLightCount();
	TierVar->Set(0);
	Env->SetFrontEndPresentation(false);
	const int32 DesktopTier0 = Env->GetActiveLocalPointLightCount();
	TestEqual(TEXT("Desktop light count is unaffected by MobileLocalLightTier"), DesktopTier0, DesktopTier2);

	// Mobile lighting scales strictly by tier: Low=2, Mid=4, High=full set (10).
	QualityVar->Set(0);
	TierVar->Set(0);
	Env->SetFrontEndPresentation(false);
	TestEqual(TEXT("Mobile Tier 0 (Low) enables exactly 2 local point lights"), Env->GetActiveLocalPointLightCount(), 2);

	TierVar->Set(1);
	Env->SetFrontEndPresentation(false);
	TestEqual(TEXT("Mobile Tier 1 (Mid) enables exactly 4 local point lights"), Env->GetActiveLocalPointLightCount(), 4);

	TierVar->Set(2);
	Env->SetFrontEndPresentation(false);
	const int32 MobileHigh = Env->GetActiveLocalPointLightCount();
	TestTrue(TEXT("Mobile Tier 2 (High) enables full local light set (>4)"), MobileHigh > 4);

	QualityVar->Set(PrevQuality);
	TierVar->Set(PrevTier);
	World->DestroyWorld(false);
	return true;
}

#endif
