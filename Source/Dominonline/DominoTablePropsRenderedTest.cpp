#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Domino3DPrototype.h"
#include "DominoBoard.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoGameState.h"
#include "DominoPlayerController.h"
#include "DominoTableProps.h"
#include "DominoViewRig.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace DominoTablePropsRendered
{
class FReview final : public IAutomationLatentCommand
{
public:
	explicit FReview(FAutomationTestBase& InTest) : Test(InTest) {}

	bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (Now >= Deadline)
		{
			Test.AddError(FString::Printf(TEXT("Table props capture timed out at frame %d: %s"), Frame, *PendingFile));
			return true;
		}

		auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
		auto* World = Viewport ? Viewport->GetWorld() : nullptr;
		auto* Controller = World ? Cast<ADominoPlayerController>(World->GetFirstPlayerController()) : nullptr;
		if (!Controller || !Controller->GetViewRig() || World->GetNetMode() != NM_Standalone) return false;

		if (!bStarted)
		{
			if (!Controller->IsShowingMainMenu()) return false;
			Controller->StartVsComputerFromMainMenu();
			bStarted = true;
			return false;
		}
		if (Output.IsEmpty())
		{
			const auto* State = World->GetGameState<ADominoGameState>();
			if (!State || !State->bHandActive || Controller->IsGameplayPresentationBusy()) return false;
			if (!Prepare(*World, *Controller)) return true;
			CaptureAt = Now + 1.0;
			return false;
		}

		if (!PendingFile.IsEmpty())
		{
			if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*PendingFile) <= 128) return false;
			Test.AddInfo(TEXT("Captured: ") + PendingFile);
			PendingFile.Reset();
			++Frame;
			if (Frame == UE_ARRAY_COUNT(FrameNames))
			{
				Controller->SetViewTarget(Controller->GetViewRig());
				Controller->SetActorTickEnabled(true);
				UGameplayStatics::SetGamePaused(World, false);
				Camera->Destroy();
				return true;
			}
			SetReviewCamera(*Controller);
			CaptureAt = Now + 1.0;
			return false;
		}

		if (Now >= CaptureAt)
		{
			PendingFile = Output / FrameNames[Frame];
			FScreenshotRequest::RequestScreenshot(PendingFile, false, false);
		}
		return false;
	}

private:
	static constexpr const TCHAR* FrameNames[] = {
		TEXT("01_Player.png"), TEXT("02_Overhead.png"), TEXT("03_Royal.png")
	};
	FAutomationTestBase& Test;
	const double Deadline = FPlatformTime::Seconds() + 180.0;
	double CaptureAt = 0.0;
	bool bStarted = false;
	int32 Frame = 0;
	FString Output;
	FString PendingFile;
	FTransform TableOrigin;
	FVector RoyalOrigin = FVector::ZeroVector;
	TWeakObjectPtr<ACameraActor> Camera;
	TArray<FDominoPublicBoardTile> BoardTiles;

	bool Prepare(UWorld& World, ADominoPlayerController& Controller)
	{
		TActorIterator<ADominoTablePropPresenter> Props(&World);
		TActorIterator<ADominoCafeEnvironmentV2> Cafe(&World);
		if (!Test.TestTrue(TEXT("Game has a real cafe, table presenter and camera manager"),
			Props && Cafe && Controller.PlayerCameraManager != nullptr)) return false;

		Controller.SetViewMode(EDominoViewMode::ClassicTable);
		Controller.GetViewRig()->CompleteCameraBlendForTest();
		Controller.Tick(0.f);
		if (!Test.TestTrue(TEXT("Freeze offline gameplay for repeatable screenshots"),
			UGameplayStatics::SetGamePaused(&World, true))) return false;
		Controller.SetActorTickEnabled(false);
		Controller.PlayerCameraManager->UpdateCamera(0.f);

		const FDominoTablePropLoadout Loadouts[] = {
			{TEXT("drink_cola"), TEXT("snack_nuts"), TEXT("prop_hookah_royal")},
			{TEXT("drink_orange_soda"), TEXT("snack_lokum"), TEXT("prop_hookah_gold")},
			{TEXT("drink_ayran"), TEXT("snack_semichka"), TEXT("prop_hookah_copper")},
			{TEXT("drink_lemon_tea"), TEXT("snack_sugar_bowl"), TEXT("prop_hookah_classic")},
		};
		TableOrigin = Props->GetActorTransform();
		Props->SetPresentationHidden(false);
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Loadouts); ++Index)
		{
			const auto Seat = static_cast<EDominoTableSeat>(Index);
			Props->ApplySeat(Seat, Loadouts[Index]);
			for (int32 SlotIndex = 0; SlotIndex < static_cast<int32>(EDominoTablePropSlot::Count); ++SlotIndex)
			{
				const auto Slot = static_cast<EDominoTablePropSlot>(SlotIndex);
				const auto* Mesh = Props->GetSlotComponent(Seat, Slot);
				const FString& Key = Loadouts[Index].Get(Slot);
				if (Test.TestTrue(*FString::Printf(TEXT("Rendered mesh for %s"), *Key), Mesh && Mesh->IsVisible() &&
					Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetPathName() == DominoTableProps::MeshPathForKey(Key, Slot)) &&
					Slot == EDominoTablePropSlot::Hookah)
				{
					const FBox Bounds = Mesh->GetStaticMesh()->GetBoundingBox().TransformBy(Mesh->GetRelativeTransform());
					Test.TestTrue(*FString::Printf(TEXT("%s rests on the floor"), *Key), FMath::Abs(Bounds.Min.Z) <= 2.0);
				}
			}
		}
		RoyalOrigin = DominoTableProps::Placement(EDominoTableSeat::Local, EDominoTablePropSlot::Hookah).GetLocation();
		TArray<UStaticMeshComponent*> CafeMeshes;
		Cafe->GetComponents(CafeMeshes);
		for (auto* Mesh : CafeMeshes)
			if (Mesh->GetFName() == FName(TEXT("LocalSugarDish"))) Mesh->SetHiddenInGame(true);

		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(6, 6));
		const FDominoTile Chain[] = {{6,5},{5,5},{5,4},{4,4},{4,3},{3,3},{3,2},{2,2},{2,1},{1,1},{1,0},{0,0},{0,6}};
		for (const auto& Tile : Chain)
			Test.TestTrue(TEXT("Review chain uses legal unique tiles"), Board.PlaceTile(Tile, EDominoBoardSide::Right).IsSuccess());
		for (const auto& Tile : Board.GetPlayedTiles())
			BoardTiles.Add({Tile.PhysicalTile.Left, Tile.PhysicalTile.Right, Tile.OrientedLeft, Tile.OrientedRight,
				Tile.PlacementSequence, Tile.PlacementSide});
		const TArray<FDominoPublicBoardTile> EmptyBoard;
		for (TActorIterator<ADominoBoardVisualizer> It(&World); It; ++It)
		{
			It->SetPresentationHistory(*It == Controller.GetBoardVisualizer() ? &BoardTiles : &EmptyBoard, false);
			It->Tick(0.f);
		}

		Camera = World.SpawnActor<ACameraActor>();
		if (!Test.TestTrue(TEXT("Review camera spawned"), Camera.IsValid())) return false;
		Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("TableProps") /
			(TEXT("Rendered_") + FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S"))));
		return Test.TestTrue(TEXT("Screenshot folder created"), IFileManager::Get().MakeDirectory(*Output, true));
	}

	void SetReviewCamera(ADominoPlayerController& Controller) const
	{
		auto* Lens = Camera->GetCameraComponent();
		if (Frame == 1)
		{
			Lens->SetProjectionMode(ECameraProjectionMode::Orthographic);
			Lens->SetOrthoWidth(660.f);
			Camera->SetActorLocationAndRotation(TableOrigin.TransformPosition(FVector(20, 0, 278)),
				TableOrigin.TransformRotation(FRotator(-90, 0, 0).Quaternion()));
		}
		else
		{
			Lens->SetProjectionMode(ECameraProjectionMode::Perspective);
			Lens->SetFieldOfView(62.f);
			const FVector Position = TableOrigin.TransformPosition(RoyalOrigin + FVector(-95, 100, 90));
			const FVector Target = TableOrigin.TransformPosition(RoyalOrigin + FVector(0, 0, 39));
			Camera->SetActorLocationAndRotation(Position, (Target - Position).Rotation());
		}
		Controller.SetViewTarget(Camera.Get());
		Controller.PlayerCameraManager->UpdateCamera(0.f);
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoTablePropsRenderedReview, "Dominonline.TableProps.Rendered.Review",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FDominoTablePropsRenderedReview::RunTest(const FString&)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("TablePropsRendered")) ||
		!FParse::Param(FCommandLine::Get(), TEXT("DominoNetworkFixture")) ||
		!GDynamicRHI || !FString(GDynamicRHI->GetName()).Contains(TEXT("D3D11")))
	{
		AddError(TEXT("Launch with -game -d3d11 -DominoNetworkFixture -TablePropsRendered."));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(DominoTablePropsRendered::FReview(*this));
	return true;
}
#endif
