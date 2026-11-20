// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"

// Runs only in a cooked game: real pak download from a local HTTP server, real mount, select, remove.
#if WITH_DEV_AUTOMATION_TESTS && !WITH_EDITOR
#include "DominoCafeEnvironmentV2.h"
#include "DominoPlayerController.h"
#include "DominoVenueContent.h"
#include "DominoVenues.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace DominoVenuePackaged
{
const TCHAR* Package = TEXT("/Game/Venues/Atelye/SM_Venue_Atelye");

class FRun final : public IAutomationLatentCommand
{
public:
	explicit FRun(FAutomationTestBase& InTest) : Test(InTest) {}

	bool Update() override
	{
		if (FPlatformTime::Seconds() > Deadline) { Test.AddError(FString::Printf(TEXT("Timed out in step %d"), Step)); return true; }
		auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
		UWorld* World = Viewport ? Viewport->GetWorld() : nullptr;
		if (!World || !World->GetFirstPlayerController()) return false;
		TActorIterator<ADominoCafeEnvironmentV2> Cafe(World);
		if (!Cafe) return false;
		FDominoVenueContent& Content = FDominoVenueContent::Get();
		const FName Atelye(TEXT("Atelye"));
		switch (Step)
		{
		case 0:
			if (Content.GetState(Atelye) == EDominoVenueInstall::Installed) Content.RemoveVenue(Atelye, World); // clean start
			Test.TestFalse(TEXT("Base game does not contain the venue package"), FPackageName::DoesPackageExist(Package));
			Test.TestEqual(TEXT("Classic café is selected"), DominoVenues::GetSelected(), DominoVenues::DefaultId());
			Test.TestFalse(TEXT("Venue cannot be selected before download"), DominoVenues::SetSelected(Atelye, World));
			Test.TestNull(TEXT("No backdrop before download"), DominoVenues::Apply(*Cafe, Atelye));
			Test.TestTrue(TEXT("Download starts"), Content.RequestVenueDownload(Atelye));
			++Step; return false;
		case 1:
			if (Content.GetState(Atelye) == EDominoVenueInstall::Downloading)
			{
				MaxProgress = FMath::Max(MaxProgress, Content.GetProgress(Atelye));
				return false;
			}
			Test.TestEqual(TEXT("Venue installed from the local server"), FString(LexToString(Content.GetState(Atelye))), FString(TEXT("Installed")));
			Test.AddInfo(FString::Printf(TEXT("Downloaded %lld bytes, max progress seen %.2f, error '%s'"), Content.GetDownloadSizeBytes(Atelye), MaxProgress, *Content.GetLastError(Atelye)));
			Test.TestTrue(TEXT("Mounted pak exposes the venue package"), FPackageName::DoesPackageExist(Package));
			Test.TestTrue(TEXT("Installed venue can be selected"), DominoVenues::SetSelected(Atelye, World));
			{
				TActorIterator<ADominoVenueBackdrop> Backdrop(World);
				Test.TestTrue(TEXT("Venue backdrop is live with its mesh"), Backdrop && Backdrop->GetVenueMesh()->GetStaticMesh() != nullptr);
			}
			Shot = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Venues/Packaged_Atelye.png"));
			IFileManager::Get().Delete(*Shot);
			FScreenshotRequest::RequestScreenshot(Shot, false, false);
			ShotDeadline = FPlatformTime::Seconds() + 15.0;
			++Step; return false;
		case 2:
			if ((FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*Shot) <= 128) && FPlatformTime::Seconds() < ShotDeadline) return false;
			Test.AddInfo(TEXT("Screenshot: ") + Shot);
			Test.TestTrue(TEXT("Remove succeeds"), Content.RemoveVenue(Atelye, World));
			Test.TestEqual(TEXT("Removing selects the classic café"), DominoVenues::GetSelected(), DominoVenues::DefaultId());
			{
				TActorIterator<ADominoVenueBackdrop> Backdrop(World);
				Test.TestFalse(TEXT("Backdrop gone after removal"), Backdrop ? true : false);
			}
			Test.TestEqual(TEXT("Venue shows as not installed right away"), FString(LexToString(Content.GetState(Atelye))), FString(TEXT("NotInstalled")));
			++Step; return false;
		case 3:
			// Unmount waits a few frames until the renderer has released the venue's materials.
			if (Content.IsRemovalPending(Atelye)) return false;
			Test.TestFalse(TEXT("Venue files deleted"), IFileManager::Get().DirectoryExists(*(Content.GetConfig().InstallDir / TEXT("Atelye"))));
			Test.TestFalse(TEXT("Venue package gone after unmount"), FPackageName::DoesPackageExist(Package));
			Test.TestTrue(TEXT("Venue can be downloaded again"), Content.RequestVenueDownload(Atelye));
			++Step; return false;
		case 4:
			if (Content.GetState(Atelye) == EDominoVenueInstall::Downloading) return false;
			Test.TestEqual(TEXT("Second download after removal installs again"), FString(LexToString(Content.GetState(Atelye))), FString(TEXT("Installed")));
			Test.TestTrue(TEXT("Final cleanup"), Content.RemoveVenue(Atelye, World));
			++Step; return false;
		case 5:
			return !Content.IsRemovalPending(Atelye);
		}
		return true;
	}

private:
	FAutomationTestBase& Test;
	const double Deadline = FPlatformTime::Seconds() + 300.0;
	double ShotDeadline = 0.0;
	int32 Step = 0;
	float MaxProgress = 0.f;
	FString Shot;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenuePackagedDownloadTest, "Dominonline.PackagedVenues.Download",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoVenuePackagedDownloadTest::RunTest(const FString&)
{
	if (FDominoVenueContent::Get().GetConfig().BaseUrl.IsEmpty())
	{
		AddError(TEXT("Launch the cooked game with -VenueContentUrl=http://127.0.0.1:<port>"));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(DominoVenuePackaged::FRun(*this));
	return true;
}
#endif
