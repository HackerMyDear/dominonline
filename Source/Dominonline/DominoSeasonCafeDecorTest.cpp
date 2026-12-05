#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DominoSeason.h"
#include "DominoSeasonCafeDecor.h"
#include "DominoTableProps.h"
#include "DominonlineInventoryTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

namespace DominoSeasonCafeDecorTest
{
	UWorld* NewWorld()
	{
		UWorld* World = NewObject<UWorld>(GetTransientPackage());
		World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
			.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
		return World;
	}

	FBox LocalBounds(const UPrimitiveComponent* Primitive, const AActor& Owner)
	{
		return Primitive->Bounds.GetBox().TransformBy(Owner.GetActorTransform().Inverse());
	}

	/** A New Year status with every decoration's stage filled. */
	FDominoSeasonStatus FullDecorStatus()
	{
		FDominoSeasonStatus S;
		S.bHasSeason = true;
		S.bEarning = true;
		S.SeasonKey = TEXT("new_year_2027");
		for (const FString& Key : DominoSeasonCafeDecor::KnownKeys()) S.CafeDecor.Add({Key, 0});
		return S;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoNewYearDecorLayoutTest, "Dominonline.Season.NewYearDecor.Layout",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoNewYearDecorLayoutTest::RunTest(const FString&)
{
	using namespace DominoSeasonCafeDecorTest;
	TestEqual(TEXT("Five New Year decor keys"), DominoSeasonCafeDecor::KnownKeys().Num(), 5);
	TestEqual(TEXT("Full status yields every key"), DominoSeason::ActiveCafeDecor(FullDecorStatus()).Num(), 5);
	FDominoSeasonStatus ClaimWeek = FullDecorStatus(); ClaimWeek.bEarning = false;
	TestTrue(TEXT("Decor comes down in the claim week"), DominoSeason::ActiveCafeDecor(ClaimWeek).IsEmpty());

	const FBox KeepOut = DominoSeasonCafeDecor::TableKeepOut();
	const TArray<FVector> Bulbs = DominoSeasonCafeDecor::GarlandBulbPoints();
	TestTrue(TEXT("Garland has a festive number of bulbs"), Bulbs.Num() >= 60 && Bulbs.Num() <= 120);
	for (const FVector& P : Bulbs) if (KeepOut.IsInside(P)) { AddError(TEXT("A garland bulb is over the table")); break; }
	TestFalse(TEXT("Match snow globe is off the table"), KeepOut.IsInside(DominoSeasonCafeDecor::SnowGlobeTransform(false).GetLocation()));

	UWorld* World = NewWorld();
	ADominoSeasonCafeDecor* Decor = World->SpawnActor<ADominoSeasonCafeDecor>();
	if (!TestNotNull(TEXT("Decor actor spawns"), Decor)) { World->CleanupWorld(); return false; }
	Decor->SetActorLocationAndRotation(FVector(12, -25, 9), FRotator(0, 23, 0));

	TArray<UPrimitiveComponent*> Visible;
	Decor->GetVisibleDecor(Visible);
	TestEqual(TEXT("Off-season: nothing visible, nothing loaded"), Visible.Num(), 0);

	Decor->ApplyKeys({TEXT("yolka"), TEXT("bogus"), TEXT("yolka")});
	TestEqual(TEXT("Unknown and duplicate keys are dropped"), Decor->GetShownKeys().Num(), 1);

	Decor->SetMainMenu(false);
	Decor->ApplyKeys(DominoSeasonCafeDecor::KnownKeys());
	for (const FString& Key : DominoSeasonCafeDecor::KnownKeys()) TestTrue(*(TEXT("Shows ") + Key), Decor->IsShowing(Key));
	TestEqual(TEXT("Every garland bulb is instanced"), Decor->GetGarlandBulbCount(), Bulbs.Num());

	Visible.Reset();
	Decor->GetVisibleDecor(Visible);
	// Yolka + gifts + tree lights + globe + 2 snow + 2 frost + 4 bulb colours + wire.
	TestEqual(TEXT("All decor primitives visible"), Visible.Num(), 13);
	int32 Triangles = 0;
	for (UPrimitiveComponent* Primitive : Visible)
	{
		const auto* Mesh = Cast<UStaticMeshComponent>(Primitive);
		if (!TestTrue(*(Primitive->GetName() + TEXT(" has its mesh")), Mesh && Mesh->GetStaticMesh())) continue;
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			TestNotNull(*FString::Printf(TEXT("%s material %d"), *Primitive->GetName(), Slot), Mesh->GetMaterial(Slot));
		const int32 MeshTris = Mesh->GetStaticMesh()->GetNumTriangles(0);
		TestTrue(*(Primitive->GetName() + TEXT(" stays under 5.2k triangles")), MeshTris <= 5200);
		const auto* Instanced = Cast<UInstancedStaticMeshComponent>(Primitive);
		Triangles += MeshTris * (Instanced ? Instanced->GetInstanceCount() : 1);
		Primitive->UpdateBounds();
		TestFalse(*(Primitive->GetName() + TEXT(" stays clear of the table during a match")),
			LocalBounds(Primitive, *Decor).Intersect(KeepOut));
	}
	TestTrue(*FString::Printf(TEXT("Whole decor budget (%d tris) fits a mid-range phone"), Triangles), Triangles > 0 && Triangles < 20000);

	const UStaticMesh* Globe = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/V2/Seasonal/NewYear/Meshes/SM_NY_SnowGlobe.SM_NY_SnowGlobe"));
	if (TestNotNull(TEXT("Snow globe mesh"), Globe))
	{
		const FVector Size = Globe->GetBoundingBox().GetSize();
		TestTrue(TEXT("Snow globe is ~12 cm tall"), FMath::IsNearlyEqual(Size.Z, 12.0, 0.6));
		TestEqual(TEXT("Snow globe has body + glass slots"), Globe->GetStaticMaterials().Num(), 2);
		if (Globe->GetStaticMaterials().Num() == 2 && Globe->GetStaticMaterials()[1].MaterialInterface)
			TestEqual(TEXT("Glass slot is translucent"), (int32)Globe->GetStaticMaterials()[1].MaterialInterface->GetBlendMode(), (int32)BLEND_Translucent);
	}

	Decor->ApplyKeys({});
	Visible.Reset();
	Decor->GetVisibleDecor(Visible);
	TestEqual(TEXT("Season end hides everything"), Visible.Num(), 0);
	World->CleanupWorld();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoNewYearShekerburaTest, "Dominonline.Season.NewYearDecor.Shekerbura",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoNewYearShekerburaTest::RunTest(const FString&)
{
	FDominonlineInventorySnapshot Snapshot;
	FDominonlineCosmeticItem Item;
	Item.ItemId = TEXT("shek");
	Item.ItemKey = TEXT("snack_new_year_shekerbura");
	Item.Category = TEXT("snack");
	Item.Metadata = TEXT("{\"season\":\"new_year_2027\",\"base_mesh\":\"snack_sugar_bowl\",\"tint\":\"#E9C98B\"}");
	Snapshot.Catalog.Add(Item);
	FDominonlineEquippedCosmetics Equipped;
	Equipped.Category = TEXT("snack");
	Equipped.ItemId = TEXT("shek");
	Snapshot.Equipped.Add(Equipped);

	TestEqual(TEXT("Wire loadout carries the shekerbura key (the Worker accepts it)"), DominoTableProps::FromInventory(Snapshot).Snack,
		FString(TEXT("snack_new_year_shekerbura")));
	const FString Local = DominoTableProps::FromInventory(Snapshot, true).Snack;
	TestEqual(TEXT("Local table shows the shekerbura itself"), Local, FString(TEXT("snack_new_year_shekerbura")));
	TestFalse(TEXT("Shekerbura is not a server table-prop key"), DominoTableProps::KeysForSlot(EDominoTablePropSlot::Snack).Contains(Local));
	TestTrue(TEXT("Shekerbura never draws in the drink slot"), DominoTableProps::MeshPathForKey(Local, EDominoTablePropSlot::Drink)
		!= DominoTableProps::MeshPathForKey(Local, EDominoTablePropSlot::Snack));
	const UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *DominoTableProps::MeshPathForKey(Local, EDominoTablePropSlot::Snack));
	if (TestNotNull(TEXT("Shekerbura mesh loads"), Mesh))
	{
		const FVector Size = Mesh->GetBoundingBox().GetSize();
		TestTrue(TEXT("Plate fits the snack spot (<= 17 cm)"), Size.X <= 17.0 && Size.Y <= 17.0 && Size.Z < 6.0);
		TestTrue(TEXT("Under 5k triangles"), Mesh->GetNumTriangles(0) <= 5000);
	}
	return true;
}

#if WITH_EDITOR && PLATFORM_WINDOWS
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoGameState.h"
#include "DominoPlayerController.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace DominoSeasonCafeDecorTest
{
/** Menu, match and a corner close-up of the decorated cafe, saved under Saved/NewYearDecor/Rendered_<time>. */
class FCapture final : public IAutomationLatentCommand
{
public:
	explicit FCapture(FAutomationTestBase& InTest) : Test(InTest) {}

	bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (Now >= Deadline) { Test.AddError(TEXT("New Year decor capture timed out: ") + PendingFile); return true; }
		auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
		UWorld* World = Viewport ? Viewport->GetWorld() : nullptr;
		auto* Controller = World ? Cast<ADominoPlayerController>(World->GetFirstPlayerController()) : nullptr;
		if (!Controller || !Controller->GetViewRig() || World->GetNetMode() != NM_Standalone) return false;

		if (!PendingFile.IsEmpty())
		{
			if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*PendingFile) <= 128) return false;
			Test.AddInfo(TEXT("Captured: ") + PendingFile);
			PendingFile.Reset();
			++Frame;
			if (Frame == 1) { Controller->StartVsComputerFromMainMenu(); return false; }
			if (Frame == 3)
			{
				Controller->SetViewTarget(Controller->GetViewRig());
				Controller->SetActorTickEnabled(true);
				UGameplayStatics::SetGamePaused(World, false);
				if (Camera.IsValid()) Camera->Destroy();
				return true;
			}
			// Corner close-up of the yolka, garland and frosted window.
			Camera = World->SpawnActor<ACameraActor>();
			if (!Test.TestTrue(TEXT("Review camera"), Camera.IsValid())) return true;
			Camera->GetCameraComponent()->SetFieldOfView(70.f);
			const FVector Eye = Origin.TransformPosition(FVector(90.f, 140.f, 170.f));
			const FVector Look = Origin.TransformPosition(FVector(440.f, -170.f, 120.f));
			Camera->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
			Controller->SetViewTarget(Camera.Get());
			Controller->PlayerCameraManager->UpdateCamera(0.f);
			CaptureAt = Now + 1.0;
			return false;
		}

		if (Frame == 0)
		{
			if (!Controller->IsShowingMainMenu()) return false;
			if (!bSeasonSet)
			{
				TActorIterator<ADominoSeasonCafeDecor> Decor(World);
				TActorIterator<ADominoCafeEnvironmentV2> Cafe(World);
				auto* Season = World->GetGameInstance()->GetSubsystem<UDominoSeasonSubsystem>();
				if (!Test.TestTrue(TEXT("V2 cafe spawned the decor actor"), Decor && Cafe && Season)) return true;
				Origin = Cafe->GetActorTransform();
				Season->SetStatusForTest(FullDecorStatus());
				Test.TestEqual(TEXT("Season status drives the decor"), Decor->GetShownKeys().Num(), 5);
				bSeasonSet = true;
				CaptureAt = Now + 3.0;
			}
		}
		else if (Frame == 1 && !bMatchReady)
		{
			const auto* State = World->GetGameState<ADominoGameState>();
			if (!State || !State->bHandActive || Controller->IsGameplayPresentationBusy()) return false;
			TActorIterator<ADominoSeasonCafeDecor> Decor(World);
			TActorIterator<ADominoTablePropPresenter> Props(World);
			if (!Test.TestTrue(TEXT("Decor and table props in the match"), Decor && Props)) return true;
			UGameplayStatics::SetGamePaused(World, true);
			Controller->SetActorTickEnabled(false);
			Decor->SetMainMenu(false);
			Props->SetPresentationHidden(false);
			Props->ApplySeat(EDominoTableSeat::Local, {FString(), TEXT("snack_new_year_shekerbura"), FString()});
			TArray<UPrimitiveComponent*> Visible;
			Decor->GetVisibleDecor(Visible);
			for (UPrimitiveComponent* Primitive : Visible)
				Test.TestFalse(*(Primitive->GetName() + TEXT(" leaves the board clear")),
					Primitive->Bounds.GetBox().TransformBy(Origin.Inverse()).Intersect(DominoSeasonCafeDecor::TableKeepOut()));
			bMatchReady = true;
			CaptureAt = Now + 1.5;
		}
		if (Now < CaptureAt || CaptureAt <= 0.0) return false;
		if (Output.IsEmpty())
		{
			Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("NewYearDecor") /
				(TEXT("Rendered_") + FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S"))));
			IFileManager::Get().MakeDirectory(*Output, true);
		}
		static const TCHAR* Names[] = {TEXT("01_Menu.png"), TEXT("02_Match.png"), TEXT("03_Corner.png")};
		PendingFile = Output / Names[Frame];
		FScreenshotRequest::RequestScreenshot(PendingFile, false, false);
		CaptureAt = 0.0;
		return false;
	}

private:
	FAutomationTestBase& Test;
	const double Deadline = FPlatformTime::Seconds() + 240.0;
	double CaptureAt = 0.0;
	int32 Frame = 0;
	bool bSeasonSet = false, bMatchReady = false;
	FString Output, PendingFile;
	FTransform Origin;
	TWeakObjectPtr<ACameraActor> Camera;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoNewYearDecorRendered, "Dominonline.Season.NewYearDecor.Rendered",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FDominoNewYearDecorRendered::RunTest(const FString&)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("DominoNetworkFixture")) || !GDynamicRHI || !FString(GDynamicRHI->GetName()).Contains(TEXT("D3D11")))
	{
		AddError(TEXT("Launch with -game -d3d11 -DominoNetworkFixture (tools/run_automation_filter.ps1 -Rendered)."));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(DominoSeasonCafeDecorTest::FCapture(*this));
	return true;
}
#endif
#endif
