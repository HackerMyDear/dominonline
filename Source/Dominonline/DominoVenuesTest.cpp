// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoVenues.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
struct FVenueTestIni
{
	FString Path;
	TGuardValue<FString> Guard;
	FVenueTestIni()
		: Path(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/Venues") /
			FString::Printf(TEXT("Venue-%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))))
		, Guard(GGameUserSettingsIni, Path)
	{
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
		FFileHelper::SaveStringToFile(TEXT("[Dominonline.Venue]\n"), *Path);
		GConfig->LoadFile(Path);
	}
	~FVenueTestIni()
	{
		GConfig->UnloadFile(Path);
		IFileManager::Get().Delete(*Path);
	}
};

UWorld* MakeVenueWorld()
{
	UWorld* World = NewObject<UWorld>(GetTransientPackage(), TEXT("CafeGameplay_V2_VenueTest"));
	World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
	return World;
}

TMap<FName, bool> HiddenState(const ADominoCafeEnvironmentV2* Environment)
{
	TMap<FName, bool> State;
	TArray<UPrimitiveComponent*> Components;
	Environment->GetComponents(Components);
	for (const UPrimitiveComponent* Component : Components) State.Add(Component->GetFName(), Component->bHiddenInGame);
	return State;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenueCatalogTest, "Dominonline.Venues.Catalog",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVenueCatalogTest::RunTest(const FString& Parameters)
{
	FVenueTestIni Ini;
	TestEqual(TEXT("Four venues"), DominoVenues::All().Num(), 4);
	TestEqual(TEXT("Classic café is the default"), DominoVenues::DefaultId(), FName(TEXT("Classic")));
	TestNull(TEXT("Classic café has no backdrop mesh"), DominoVenues::All()[0].MeshPath);
	TestEqual(TEXT("Nothing saved resolves to the classic café"), DominoVenues::GetSelected(), DominoVenues::DefaultId());
	TestFalse(TEXT("Unknown venue is rejected"), DominoVenues::SetSelected(FName(TEXT("Moon"))));
	TestEqual(TEXT("Rejected venue leaves default"), DominoVenues::GetSelected(), DominoVenues::DefaultId());
	TestTrue(TEXT("Known venue saves"), DominoVenues::SetSelected(FName(TEXT("NarHeyeti"))));
	TestEqual(TEXT("Saved venue reads back"), DominoVenues::GetSelected(), FName(TEXT("NarHeyeti")));
	GConfig->SetString(TEXT("Dominonline.Venue"), TEXT("Selected"), TEXT("Garbage"), GGameUserSettingsIni);
	TestEqual(TEXT("Corrupt saved value falls back to classic"), DominoVenues::GetSelected(), DominoVenues::DefaultId());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenueAssetsTest, "Dominonline.Venues.AssetsLoad",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVenueAssetsTest::RunTest(const FString& Parameters)
{
	for (const DominoVenues::FVenueInfo& Venue : DominoVenues::All())
	{
		if (!Venue.MeshPath) continue;
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Venue.MeshPath);
		if (!TestNotNull(*FString::Printf(TEXT("%s mesh loads"), *Venue.Id.ToString()), Mesh)) continue;
		const FBox Box = Mesh->GetBoundingBox();
		AddInfo(FString::Printf(TEXT("%s bounds %s tris %d materials %d"), *Venue.Id.ToString(), *Box.ToString(),
			Mesh->GetNumTriangles(0), Mesh->GetStaticMaterials().Num()));
		TestTrue(*FString::Printf(TEXT("%s has geometry"), *Venue.Id.ToString()), Mesh->GetNumTriangles(0) > 0);
		TestTrue(*FString::Printf(TEXT("%s surrounds the hero table"), *Venue.Id.ToString()),
			Box.Min.X < -200.f && Box.Max.X > 200.f && Box.Min.Y < -200.f && Box.Max.Y > 200.f);
		// Floor top is at Z=0; outdoor backdrops (lake, ridges) may reach below it and far out.
		TestTrue(*FString::Printf(TEXT("%s reaches floor and ceiling height"), *Venue.Id.ToString()),
			Box.Min.Z < 5.f && Box.Max.Z > 250.f);
		TestTrue(*FString::Printf(TEXT("%s is scaled in centimetres, not metres or kilometres"), *Venue.Id.ToString()),
			Box.GetSize().GetMax() > 1000.f && Box.GetSize().GetMax() < 60000.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenueApplyTest, "Dominonline.Venues.ApplyAndRestore",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVenueApplyTest::RunTest(const FString& Parameters)
{
	FVenueTestIni Ini;
	UWorld* World = MakeVenueWorld();
	ADominoCafeEnvironmentV2* Env = World->SpawnActor<ADominoCafeEnvironmentV2>();
	if (!TestNotNull(TEXT("Café spawns"), Env)) { World->CleanupWorld(); return false; }
	Env->SetActorLocationAndRotation(FVector(12, -25, 9), FRotator(0, 23, 0));
	const TMap<FName, bool> Classic = HiddenState(Env);
	const int32 EnvironmentMeshes = Env->GetEnvironmentMeshCount();

	DominoVenues::ApplySelected(World);
	TestFalse(TEXT("Default selection spawns no backdrop"), TActorIterator<ADominoVenueBackdrop>(World) ? true : false);
	TestTrue(TEXT("Default selection leaves the classic café untouched"), HiddenState(Env).OrderIndependentCompareEqual(Classic));

	for (const DominoVenues::FVenueInfo& Venue : DominoVenues::All())
	{
		if (!Venue.MeshPath) continue;
		const FString Name = Venue.Id.ToString();
		ADominoVenueBackdrop* Backdrop = DominoVenues::Apply(Env, Venue.Id);
		if (!TestNotNull(*(Name + TEXT(" backdrop spawns")), Backdrop)) continue;
		TestNotNull(*(Name + TEXT(" mesh assigned")), Backdrop->GetVenueMesh()->GetStaticMesh().Get());
		TestTrue(*(Name + TEXT(" backdrop follows the café transform")),
			Backdrop->GetActorTransform().Equals(Env->GetActorTransform(), .01f));
		TestEqual(*(Name + TEXT(" backdrop has no collision")), (int32)Backdrop->GetVenueMesh()->GetCollisionEnabled(), (int32)ECollisionEnabled::NoCollision);
		TestTrue(*(Name + TEXT(" classic room is hidden")), Backdrop->GetHiddenCafeComponentCount() > 0);
		TestFalse(*(Name + TEXT(" hero table stays")), Env->GetPremiumTableVisual()->bHiddenInGame);
		TArray<UStaticMeshComponent*> Chairs;
		Env->GetPremiumChairVisuals(Chairs);
		TestEqual(*(Name + TEXT(" four hero chairs")), Chairs.Num(), 4);
		for (const UStaticMeshComponent* Chair : Chairs) TestFalse(*(Name + TEXT(" hero chair stays")), Chair->bHiddenInGame);
		TestTrue(*(Name + TEXT(" table alignment unchanged")), Env->IsPremiumTableAligned());
		int32 Count = 0;
		for (TActorIterator<ADominoVenueBackdrop> It(World); It; ++It) if (IsValid(*It)) ++Count;
		TestEqual(*(Name + TEXT(" exactly one backdrop")), Count, 1);
		TestTrue(*(Name + TEXT(" re-apply is idempotent")), DominoVenues::Apply(Env, Venue.Id) == Backdrop);
	}

	TestNull(TEXT("Classic removes the backdrop"), DominoVenues::Apply(Env, DominoVenues::DefaultId()));
	TestTrue(TEXT("Classic restores every café component"), HiddenState(Env).OrderIndependentCompareEqual(Classic));
	TestEqual(TEXT("Café mesh count unchanged"), Env->GetEnvironmentMeshCount(), EnvironmentMeshes);

	TestTrue(TEXT("Selecting a venue applies it to the world"), DominoVenues::SetSelected(FName(TEXT("Atelye")), World));
	TActorIterator<ADominoVenueBackdrop> Selected(World);
	TestTrue(TEXT("Selected venue is live"), Selected && Selected->GetVenueId() == FName(TEXT("Atelye")));
	TestTrue(TEXT("Back to classic"), DominoVenues::SetSelected(DominoVenues::DefaultId(), World));
	TestTrue(TEXT("Classic restored after selection round trip"), HiddenState(Env).OrderIndependentCompareEqual(Classic));

	World->CleanupWorld();
	return true;
}

#endif
