// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "DominoCafeEnvironmentV2.h"
#include "DominoGameState.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "DominoPlayerController.h"
#include "DominoVenues.h"
#include "DominoViewRig.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace DominoVenuesRendered
{
/** Starts a real vs-computer hand in CafeGameplay_V2, then captures the player's view in every venue. */
class FReview final : public IAutomationLatentCommand
{
public:
	explicit FReview(FAutomationTestBase& InTest) : Test(InTest) {}

	bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (Now >= Deadline)
		{
			Test.AddError(FString::Printf(TEXT("Venue capture timed out at venue %d"), Index));
			Finish();
			return true;
		}
		auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
		UWorld* World = Viewport ? Viewport->GetWorld() : nullptr;
		auto* Controller = World ? Cast<ADominoPlayerController>(World->GetFirstPlayerController()) : nullptr;
		if (!Controller || !Controller->GetViewRig() || World->GetNetMode() != NM_Standalone) return false;

		if (!bStarted)
		{
			if (!Controller->IsShowingMainMenu()) return false;
			Controller->StartVsComputerFromMainMenu();
			bStarted = true;
			return false;
		}
		const auto* State = World->GetGameState<ADominoGameState>();
		if (!Env.IsValid())
		{
			if (!State || !State->bHandActive || Controller->IsGameplayPresentationBusy()) return false;
			TActorIterator<ADominoCafeEnvironmentV2> Cafe(World);
			if (!Test.TestTrue(TEXT("Game has the V2 café"), Cafe ? true : false)) return true;
			Env = *Cafe;
			Output = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Venues") /
				(TEXT("Rendered_") + FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S"))));
			IFileManager::Get().MakeDirectory(*Output, true);
			BeginVenue();
			return false;
		}
		if (!PendingFile.IsEmpty())
		{
			if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*PendingFile) <= 128) return false;
			Test.AddInfo(TEXT("Captured: ") + PendingFile);
			PendingFile.Reset();
			Test.TestTrue(TEXT("Hand is still running after the venue swap"), State && State->bHandActive);
			if (Index > 0 && !ReviewCamera.IsValid())
			{
				PreviousTarget = Controller->GetViewTarget();
				const float Yaw = Index == 1 ? -80.f : Index == 2 ? 25.f : -10.f;
				const FTransform Pose = Env->GetActorTransform();
				ReviewCamera = World->SpawnActor<ACameraActor>(Pose.TransformPosition(FVector(-75, 0, 155)),
					Pose.TransformRotation(FRotator(2.f, Yaw, 0.f).Quaternion()).Rotator());
				if (!Test.TestNotNull(TEXT("Exterior review camera"), ReviewCamera.Get())) { Finish(); return true; }
				ReviewCamera->GetCameraComponent()->SetFieldOfView(86.f);
				Controller->SetViewTarget(ReviewCamera.Get());
				CaptureAt = Now + 2.0;
				return false;
			}
			RestoreView();
			if (++Index == DominoVenues::All().Num())
			{
				Finish();
				return true;
			}
			BeginVenue();
			return false;
		}
		if (Now >= CaptureAt)
		{
			PendingFile = Output / FString::Printf(TEXT("%02d_%s%s.png"), Index, *DominoVenues::All()[Index].Id.ToString(), ReviewCamera.IsValid() ? TEXT("_Exterior") : TEXT(""));
			FScreenshotRequest::RequestScreenshot(PendingFile, false, false);
		}
		return false;
	}

private:
	FAutomationTestBase& Test;
	const double Deadline = FPlatformTime::Seconds() + 240.0;
	double CaptureAt = 0.0;
	bool bStarted = false;
	int32 Index = 0;
	FString Output;
	FString PendingFile;
	TWeakObjectPtr<ADominoCafeEnvironmentV2> Env;

	TWeakObjectPtr<ACameraActor> ReviewCamera;
	TWeakObjectPtr<AActor> PreviousTarget;

	void RestoreView()
	{
		if (!ReviewCamera.IsValid()) return;
		if (auto* PC = ReviewCamera->GetWorld()->GetFirstPlayerController(); PC && PreviousTarget.IsValid())
			PC->SetViewTarget(PreviousTarget.Get());
		ReviewCamera->Destroy();
		ReviewCamera.Reset();
	}

	void BeginVenue()
	{
		const DominoVenues::FVenueInfo& Venue = DominoVenues::All()[Index];
		ADominoVenueBackdrop* Backdrop = DominoVenues::Apply(Env.Get(), Venue.Id);
		if (Venue.MeshPath) Test.TestNotNull(*(Venue.Id.ToString() + TEXT(" loads in the live game")), Backdrop);
		else Test.TestNull(TEXT("Classic café has no backdrop"), Backdrop);
		CaptureAt = FPlatformTime::Seconds() + 2.0; // let textures stream in
	}

	void Finish()
	{
		RestoreView();
		if (Env.IsValid()) DominoVenues::Apply(Env.Get(), DominoVenues::DefaultId());
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenuesRenderedReview, "Dominonline.Venues.Rendered.Review",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::NonNullRHI | EAutomationTestFlags::ProductFilter)
bool FDominoVenuesRenderedReview::RunTest(const FString&)
{
	ADD_LATENT_AUTOMATION_COMMAND(DominoVenuesRendered::FReview(*this));
	return true;
}
#endif
