// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "DominoMainMenuWidget.h"


#include "Components/Button.h"
#include "DominoText.h"
#include "Components/TextBlock.h"
#include "DominoVenueContent.h"
#include "DominoVenues.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/PanelWidget.h"
#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoMainMenuTest,
	"Dominonline.MainMenu",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoMainMenuTest::RunTest(const FString& Parameters)
{
	UDominoMainMenuWidget* Menu = NewObject<UDominoMainMenuWidget>();
	TestNotNull(TEXT("Main menu widget constructs safely"), Menu);
	if (!Menu)
	{
		return false;
	}

	TestEqual(TEXT("Fallback menu exposes its six explicit computer, online, LAN, and utility routes"), Menu->GetPrimaryActionCount(), 6);
	TestFalse(TEXT("Main menu starts on the root panel"), Menu->IsShowingSubPanel());
	TestTrue(TEXT("Main menu panel state starts empty"), Menu->GetLastPanelName().IsEmpty());
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoMainMenuVenueSelectorTest,
	"Dominonline.MainMenu.VenueSelector",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoMainMenuVenueSelectorTest::RunTest(const FString&)
{
	if (!TestNotNull(TEXT("Engine is available"), GEngine)
		|| !TestNotNull(TEXT("Config cache is available"), GConfig))
	{
		return false;
	}

	const FString Suffix = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const FString IniPath = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectSavedDir() / TEXT("Automation/Venues") / (TEXT("VenueSelector-") + Suffix + TEXT(".ini")));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(IniPath), true);
	if (!TestTrue(TEXT("Temporary venue INI is created"),
		FFileHelper::SaveStringToFile(TEXT("[Dominonline.Venue]\n"), *IniPath)))
	{
		return false;
	}
	GConfig->LoadFile(IniPath);
	ON_SCOPE_EXIT
	{
		GConfig->UnloadFile(IniPath);
		IFileManager::Get().Delete(*IniPath);
	};
	const TGuardValue<FString> SettingsIni(GGameUserSettingsIni, IniPath);

	const FString WorldName = TEXT("CafeGameplay_V2_VenueSelector_") + Suffix;
	UPackage* Package = CreatePackage(*(TEXT("/Engine/Transient/") + WorldName));
	Package->SetFlags(RF_Transient);
	UWorld* World = UWorld::CreateWorld(EWorldType::GamePreview, false, FName(*WorldName), Package);
	if (!TestNotNull(TEXT("V2 café preview world is created"), World)) return false;
	GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};

	UDominoMainMenuWidget* Menu = NewObject<UDominoMainMenuWidget>(World);
	if (!TestTrue(TEXT("Main menu initializes"), Menu->Initialize())) return false;
	const auto MenuSlate = Menu->TakeWidget();
	Menu->ShowSettingsForTest();
	TestTrue(TEXT("Settings opens"), Menu->IsShowingSubPanel());
	TestEqual(TEXT("Classic is the initial venue"), DominoVenues::GetSelected(), FName(TEXT("Classic")));
	TestEqual(TEXT("Settings shows the localized classic café label"), Menu->GetVenueLabelForTest().ToString(),
		DominoText::Format(TEXT("Venue: %s"), DominoText::String(TEXT("Classic Café"))));

	UButton* VenueButton = Cast<UButton>(Menu->GetWidgetFromName(TEXT("VenueToggle")));
	if (!TestNotNull(TEXT("Settings has a venue selector"), VenueButton)) return false;

	for (const TCHAR* Expected : { TEXT("Atelye"), TEXT("GolSahili"), TEXT("NarHeyeti"), TEXT("Classic") })
	{
		VenueButton->OnClicked.Broadcast();
		TestEqual(FString::Printf(TEXT("Venue click selects %s"), Expected), DominoVenues::GetSelected(), FName(Expected));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoMainMenuVenueDownloadButtonsTest,
	"Dominonline.MainMenu.VenueDownloadButtons",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoMainMenuVenueDownloadButtonsTest::RunTest(const FString&)
{
	if (!TestNotNull(TEXT("Engine is available"), GEngine)
		|| !TestNotNull(TEXT("Config cache is available"), GConfig))
	{
		return false;
	}

	const FString Suffix = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const FString InstallDir = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectSavedDir() / TEXT("Automation/Venues") / (TEXT("DownloadButtons-") + Suffix));
	if (!TestTrue(TEXT("Temporary venue folder is created"), IFileManager::Get().MakeDirectory(*InstallDir, true)))
	{
		return false;
	}
	ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*InstallDir, false, true); };

	const FString IniPath = InstallDir / TEXT("GameUserSettings.ini");
	if (!TestTrue(TEXT("Temporary venue INI is created"),
		FFileHelper::SaveStringToFile(TEXT("[Dominonline.Venue]\n"), *IniPath)))
	{
		return false;
	}
	GConfig->LoadFile(IniPath);
	ON_SCOPE_EXIT { GConfig->UnloadFile(IniPath); };
	const TGuardValue<FString> SettingsIni(GGameUserSettingsIni, IniPath);

	FDominoVenueContent::FConfig Config;
	Config.BaseUrl = TEXT("http://127.0.0.1:1");
	Config.Platform = TEXT("Test");
	Config.InstallDir = InstallDir;
	Config.bRequireDownload = true;
	Config.Mount = [](const FString&) { return true; };
	Config.Unmount = [](const FString&) { return true; };
	const auto Content = MakeShared<FDominoVenueContent>(MoveTemp(Config));
	Content->Initialize();
	FDominoVenueContent::OverrideForTest(Content);
	ON_SCOPE_EXIT { FDominoVenueContent::OverrideForTest(nullptr); };

	const FString WorldName = TEXT("CafeGameplay_V2_VenueDownloadButtons_") + Suffix;
	UPackage* Package = CreatePackage(*(TEXT("/Engine/Transient/") + WorldName));
	Package->SetFlags(RF_Transient);
	UWorld* World = UWorld::CreateWorld(EWorldType::GamePreview, false, FName(*WorldName), Package);
	if (!TestNotNull(TEXT("V2 café preview world is created"), World)) return false;
	GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};

	UDominoMainMenuWidget* Menu = NewObject<UDominoMainMenuWidget>(World);
	if (!TestTrue(TEXT("Main menu initializes"), Menu->Initialize())) return false;
	const auto MenuSlate = Menu->TakeWidget();
	Menu->ShowSettingsForTest();

	UButton* Toggle = Cast<UButton>(Menu->GetWidgetFromName(TEXT("VenueToggle")));
	UButton* Action = Cast<UButton>(Menu->GetWidgetFromName(TEXT("VenueAction")));
	if (!TestNotNull(TEXT("Settings has a venue selector"), Toggle)
		|| !TestNotNull(TEXT("Settings has a venue action"), Action))
	{
		return false;
	}
	UTextBlock* ActionLabel = Cast<UTextBlock>(Action->GetContent());
	if (!TestNotNull(TEXT("Venue action has a label"), ActionLabel)) return false;

	TestTrue(TEXT("Classic has no venue action"), Action->GetParent()->GetVisibility() == ESlateVisibility::Collapsed);
	Toggle->OnClicked.Broadcast();
	const FName Atelye(TEXT("Atelye"));
	TestTrue(TEXT("Browsing moves to Atelye"), Menu->GetVenueLabelForTest().ToString().StartsWith(
		DominoText::Format(TEXT("Venue: %s"), DominoText::String(TEXT("Atelye")))));
	TestEqual(TEXT("Browsing a missing venue keeps Classic selected"), DominoVenues::GetSelected(), DominoVenues::DefaultId());
	TestTrue(TEXT("Atelye has a download action"), Action->GetParent()->GetVisibility() == ESlateVisibility::Visible);
	TestEqual(TEXT("Download is shown before the catalog supplies a size"),
		ActionLabel->GetText().ToString(), DominoText::String(TEXT("Download")));

	Action->OnClicked.Broadcast();
	TestTrue(TEXT("Atelye is waiting for the catalog"), Content->GetState(Atelye) == EDominoVenueInstall::Downloading);
	TestEqual(TEXT("Download progress starts at zero"),
		ActionLabel->GetText().ToString(), DominoText::Format(TEXT("Downloading %d%%"), 0));

	Action->OnClicked.Broadcast();
	// Without a loaded catalog, the service returns cancelled venues to Unavailable.
	TestTrue(TEXT("Cancellation returns Atelye to Unavailable"), Content->GetState(Atelye) == EDominoVenueInstall::Unavailable);
	TestTrue(TEXT("Unavailable venues hide the action"), Action->GetParent()->GetVisibility() == ESlateVisibility::Collapsed);
	TestEqual(TEXT("Cancelling keeps Classic selected"), DominoVenues::GetSelected(), DominoVenues::DefaultId());
	return true;
}

#endif
