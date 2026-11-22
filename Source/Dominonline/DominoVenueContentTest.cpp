// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "DominoVenueContent.h"
#include "DominoVenues.h"
#include "HAL/FileManager.h"
#include "HttpPath.h"
#include "HttpServerModule.h"
#include "HttpServerResponse.h"
#include "IHttpRouter.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include <openssl/sha.h>

namespace DominoVenueContentTest
{
constexpr uint32 Port = 18765;

FString Sha1(const TArray<uint8>& Bytes)
{
	uint8 Digest[FSHA1::DigestSize];
	FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num(), Digest);
	return BytesToHex(Digest, FSHA1::DigestSize).ToLower();
}

TArray<uint8> Bytes(int32 Size, uint8 Seed)
{
	TArray<uint8> Out;
	Out.SetNumUninitialized(Size);
	for (int32 I = 0; I < Size; ++I) Out[I] = uint8((I * 31 + Seed) & 0xff);
	return Out;
}

/** A local "CDN": catalog + Atelye (good), GolSahili (damaged sha1), NarHeyeti not offered. */
class FServer
{
public:
	TArray<uint8> AtelyePak = Bytes(700 * 1024, 1), AtelyeToc = Bytes(4096, 2), GolPak = Bytes(64 * 1024, 3);
	TSharedPtr<IHttpRouter> Router;
	TArray<FHttpRouteHandle> Routes;
	int32 FileRequests = 0;

	bool Start()
	{
		Router = FHttpServerModule::Get().GetHttpRouter(Port, true);
		if (!Router) return false;
		const FString Catalog = FString::Printf(TEXT("{\"build\":\"venue-test\",\"venues\":["
			"{\"id\":\"Atelye\",\"chunk\":101,\"files\":[{\"name\":\"pakchunk101-Windows.pak\",\"size\":%d,\"sha1\":\"%s\"},{\"name\":\"pakchunk101-Windows.utoc\",\"size\":%d,\"sha1\":\"%s\"}]},"
			"{\"id\":\"GolSahili\",\"chunk\":102,\"files\":[{\"name\":\"pakchunk102-Windows.pak\",\"size\":%d,\"sha1\":\"0000000000000000000000000000000000000000\"}]}]}"),
			AtelyePak.Num(), *Sha1(AtelyePak), AtelyeToc.Num(), *Sha1(AtelyeToc), GolPak.Num());
		Serve(TEXT("/venues/Windows/venues.json"), Catalog);
		Serve(TEXT("/venues/Windows/pakchunk101-Windows.pak"), AtelyePak);
		Serve(TEXT("/venues/Windows/pakchunk101-Windows.utoc"), AtelyeToc);
		Serve(TEXT("/venues/Windows/pakchunk102-Windows.pak"), GolPak);
		FHttpServerModule::Get().StartAllListeners();
		return true;
	}
	void Stop()
	{
		if (Router) for (const FHttpRouteHandle& Route : Routes) Router->UnbindRoute(Route);
		Routes.Reset();
		Router.Reset();
	}

private:
	void Serve(const TCHAR* Path, const FString& Text)
	{
		Routes.Add(Router->BindRoute(FHttpPath(Path), EHttpServerRequestVerbs::VERB_GET,
			FHttpRequestHandler::CreateLambda([Text](const FHttpServerRequest&, const FHttpResultCallback& Done)
			{ Done(FHttpServerResponse::Create(Text, TEXT("application/json"))); return true; })));
	}
	void Serve(const TCHAR* Path, const TArray<uint8>& Data)
	{
		Routes.Add(Router->BindRoute(FHttpPath(Path), EHttpServerRequestVerbs::VERB_GET,
			FHttpRequestHandler::CreateLambda([this, &Data](const FHttpServerRequest&, const FHttpResultCallback& Done)
			{ ++FileRequests; TArray<uint8> Copy = Data; Done(FHttpServerResponse::Create(MoveTemp(Copy), TEXT("application/octet-stream"))); return true; })));
	}
};

struct FFixture
{
	FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/VenueContent") /
		FGuid::NewGuid().ToString(EGuidFormats::Digits));
	FString Ini = Root / TEXT("GameUserSettings.ini");
	FString SavedIni = GGameUserSettingsIni;
	TArray<FString> Mounted, Unmounted;
	FServer Server;
	TSharedPtr<FDominoVenueContent> Content;

	FDominoVenueContent::FConfig MakeConfig(const FString& BaseUrl)
	{
		FDominoVenueContent::FConfig Config;
		Config.BaseUrl = BaseUrl;
		Config.Platform = TEXT("Windows");
		Config.InstallDir = Root / TEXT("Install");
		Config.BuildVersion = TEXT("venue-test");
		Config.bRequireDownload = true; // behave like the cooked game
		Config.ActivityTimeoutSeconds = 5.f;
		Config.RemovalDelayFrames = 0; // fake mounts: remove synchronously
		Config.Mount = [this](const FString& Pak) { Mounted.Add(Pak); return true; };
		Config.Unmount = [this](const FString& Pak) { Unmounted.Add(Pak); return true; };
		return Config;
	}
	void Use(const FString& BaseUrl)
	{
		Content = MakeShared<FDominoVenueContent>(MakeConfig(BaseUrl));
		Content->Initialize();
		FDominoVenueContent::OverrideForTest(Content);
	}
	FFixture()
	{
		IFileManager::Get().MakeDirectory(*Root, true);
		FFileHelper::SaveStringToFile(TEXT("[Dominonline.Venue]\n"), *Ini);
		GConfig->LoadFile(Ini);
		GGameUserSettingsIni = Ini;
	}
	~FFixture()
	{
		FDominoVenueContent::OverrideForTest(nullptr);
		Content.Reset();
		Server.Stop();
		GConfig->UnloadFile(Ini);
		GGameUserSettingsIni = SavedIni;
		IFileManager::Get().DeleteDirectory(*Root, false, true);
	}
};

class FRun final : public IAutomationLatentCommand
{
public:
	FRun(FAutomationTestBase& InTest, TSharedRef<FFixture> InFixture) : Test(InTest), F(InFixture) {}

	bool Update() override
	{
		if (FPlatformTime::Seconds() > Deadline) { Test.AddError(FString::Printf(TEXT("Timed out in step %d"), Step)); return true; }
		const FName Atelye(TEXT("Atelye")), Gol(TEXT("GolSahili")), Nar(TEXT("NarHeyeti"));
		FDominoVenueContent& C = *F->Content;
		switch (Step)
		{
		case 0:
			Test.TestEqual(TEXT("Not downloaded yet"), (int32)C.GetState(Atelye), (int32)EDominoVenueInstall::NotInstalled);
			Test.TestFalse(TEXT("A venue that is not downloaded cannot be selected"), DominoVenues::SetSelected(Atelye));
			Test.TestEqual(TEXT("Classic café stays selected"), DominoVenues::GetSelected(), DominoVenues::DefaultId());
			Test.TestEqual(TEXT("Classic café is built in"), (int32)C.GetState(DominoVenues::DefaultId()), (int32)EDominoVenueInstall::BuiltIn);
			C.OnChanged.AddLambda([this](FName Id, EDominoVenueInstall State, float Progress)
			{ if (State == EDominoVenueInstall::Downloading && Progress > 0.f) ProgressEvents.FindOrAdd(Id)++; });
			C.RefreshCatalog([this](bool bOk) { bCatalog = bOk; });
			++Step; return false;
		case 1:
			if (!C.IsCatalogReady()) return false;
			Test.TestTrue(TEXT("Catalog loaded from the local server"), bCatalog);
			Test.TestEqual(TEXT("Download size comes from the catalog"), C.GetDownloadSizeBytes(Atelye), int64(F->Server.AtelyePak.Num() + F->Server.AtelyeToc.Num()));
			Test.TestEqual(TEXT("Venue missing from the catalog is unavailable"), (int32)C.GetState(Nar), (int32)EDominoVenueInstall::Unavailable);
			Test.TestFalse(TEXT("Unavailable venue cannot be requested"), C.RequestVenueDownload(Nar));
			Test.TestTrue(TEXT("Download starts"), C.RequestVenueDownload(Atelye));
			Test.TestTrue(TEXT("Damaged venue download starts"), C.RequestVenueDownload(Gol));
			++Step; return false;
		case 2:
			if (C.GetState(Atelye) == EDominoVenueInstall::Downloading || C.GetState(Gol) == EDominoVenueInstall::Downloading) return false;
			Test.TestEqual(TEXT("Atelye installed"), (int32)C.GetState(Atelye), (int32)EDominoVenueInstall::Installed);
			Test.TestTrue(TEXT("Progress was reported"), ProgressEvents.FindRef(Atelye) > 0);
			Test.TestEqual(TEXT("Only the .pak is mounted (IoStore siblings follow it)"), F->Mounted.Num(), 1);
			Test.TestTrue(TEXT("Pak and utoc are on disk"), IFileManager::Get().FileSize(*(C.GetConfig().InstallDir / TEXT("Atelye/pakchunk101-Windows.pak"))) == F->Server.AtelyePak.Num()
				&& IFileManager::Get().FileSize(*(C.GetConfig().InstallDir / TEXT("Atelye/pakchunk101-Windows.utoc"))) == F->Server.AtelyeToc.Num());
			Test.TestEqual(TEXT("Damaged download fails"), (int32)C.GetState(Gol), (int32)EDominoVenueInstall::Failed);
			Test.TestFalse(TEXT("Damaged download leaves nothing behind"), IFileManager::Get().DirectoryExists(*(C.GetConfig().InstallDir / TEXT("GolSahili"))));
			Test.TestFalse(TEXT("Failed venue cannot be selected"), DominoVenues::SetSelected(Gol));
			Test.TestTrue(TEXT("Installed venue can be selected"), DominoVenues::SetSelected(Atelye));
			Test.TestEqual(TEXT("Installed venue is selected"), DominoVenues::GetSelected(), Atelye);

			// Restart: a fresh instance mounts the installed venue from disk without downloading.
			F->Mounted.Reset();
			RequestsBeforeRestart = F->Server.FileRequests;
			F->Use(TEXT("http://127.0.0.1:18765/venues"));
			Test.TestEqual(TEXT("Installed venue survives a restart"), (int32)F->Content->GetState(Atelye), (int32)EDominoVenueInstall::Installed);
			Test.TestEqual(TEXT("Restart mounts it again"), F->Mounted.Num(), 1);
			Test.TestEqual(TEXT("Restart downloads nothing"), F->Server.FileRequests, RequestsBeforeRestart);
			Test.TestEqual(TEXT("Selection survives a restart"), DominoVenues::GetSelected(), Atelye);

			// Remove: selection falls back to classic, pak unmounted, files gone.
			Test.TestTrue(TEXT("Remove succeeds"), F->Content->RemoveVenue(Atelye));
			Test.TestEqual(TEXT("Removing the selected venue selects the classic café"), DominoVenues::GetSelected(), DominoVenues::DefaultId());
			Test.TestEqual(TEXT("Removed pak is unmounted"), F->Unmounted.Num(), 1);
			Test.TestFalse(TEXT("Removed files are deleted"), IFileManager::Get().DirectoryExists(*(F->Content->GetConfig().InstallDir / TEXT("Atelye"))));
			Test.TestEqual(TEXT("Removed venue can be downloaded again"), (int32)F->Content->GetState(Atelye), (int32)EDominoVenueInstall::NotInstalled);
			F->Mounted.Reset();
			F->Use(TEXT("http://127.0.0.1:18765/venues"));
			Test.TestEqual(TEXT("Removed venue stays removed after a restart"), F->Mounted.Num(), 0);

			// Offline: unreachable server fails quickly and never blocks; classic stays.
			F->Use(TEXT("http://127.0.0.1:1/venues"));
			Test.TestTrue(TEXT("Offline request is accepted (waits for catalog)"), F->Content->RequestVenueDownload(Atelye));
			++Step; return false;
		case 3:
			if (C.GetState(Atelye) == EDominoVenueInstall::Downloading) return false;
			Test.TestEqual(TEXT("Offline download fails"), (int32)C.GetState(Atelye), (int32)EDominoVenueInstall::Failed);
			Test.TestEqual(TEXT("Offline keeps the classic café"), DominoVenues::GetSelected(), DominoVenues::DefaultId());
			// No server configured at all: venues are simply unavailable.
			F->Use(FString());
			Test.TestEqual(TEXT("No server: venue unavailable"), (int32)F->Content->GetState(Atelye), (int32)EDominoVenueInstall::Unavailable);
			Test.TestFalse(TEXT("No server: download cannot start"), F->Content->RequestVenueDownload(Atelye));
			return true;
		}
		return true;
	}

private:
	FAutomationTestBase& Test;
	TSharedRef<FFixture> F;
	const double Deadline = FPlatformTime::Seconds() + 60.0;
	int32 Step = 0;
	bool bCatalog = false;
	int32 RequestsBeforeRestart = 0;
	TMap<FName, int32> ProgressEvents;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenueContentLocalTest, "Dominonline.Venues.Download.LocalServer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVenueContentLocalTest::RunTest(const FString& Parameters)
{
	using namespace DominoVenueContentTest;
	TSharedRef<FFixture> Fixture = MakeShared<FFixture>();
	if (!TestTrue(TEXT("Local venue server starts"), Fixture->Server.Start())) return false;
	Fixture->Use(FString::Printf(TEXT("http://127.0.0.1:%u/venues"), Port));
	ADD_LATENT_AUTOMATION_COMMAND(FRun(*this, Fixture));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenueContentEditorTest, "Dominonline.Venues.Download.EditorBuiltIn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVenueContentEditorTest::RunTest(const FString& Parameters)
{
	// Uncooked editor content has every venue on disk; only cooked builds download them.
	for (const DominoVenues::FVenueInfo& Venue : DominoVenues::All())
		TestEqual(*(Venue.Id.ToString() + TEXT(" is built in for the editor")), (int32)FDominoVenueContent::Get().GetState(Venue.Id), (int32)EDominoVenueInstall::BuiltIn);
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenueContentBundledTest, "Dominonline.Venues.Download.Bundled",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVenueContentBundledTest::RunTest(const FString& Parameters)
{
	// Full test APK: the venue chunk ships in the base package, so it is ready without any download.
	using namespace DominoVenueContentTest;
	FFixture Fixture;
	FDominoVenueContent::FConfig Config = Fixture.MakeConfig(TEXT("http://127.0.0.1:1/unused"));
	Config.IsBundled = [](FName Id) { return Id == FName(TEXT("Atelye")); };
	TSharedPtr<FDominoVenueContent> Content = MakeShared<FDominoVenueContent>(MoveTemp(Config));
	Content->Initialize();
	FDominoVenueContent::OverrideForTest(Content);
	TestEqual(TEXT("Bundled venue is built in"), (int32)Content->GetState(TEXT("Atelye")), (int32)EDominoVenueInstall::BuiltIn);
	TestTrue(TEXT("Bundled venue counts as installed"), Content->IsVenueInstalled(TEXT("Atelye")));
	TestTrue(TEXT("Download request is a no-op"), Content->RequestVenueDownload(TEXT("Atelye")));
	TestEqual(TEXT("Still built in, nothing downloading"), (int32)Content->GetState(TEXT("Atelye")), (int32)EDominoVenueInstall::BuiltIn);
	TestFalse(TEXT("Bundled venue cannot be removed"), Content->RemoveVenue(TEXT("Atelye"), nullptr));
	TestEqual(TEXT("Other venues still need a download"), (int32)Content->GetState(TEXT("GolSahili")), (int32)EDominoVenueInstall::NotInstalled);
	TestTrue(TEXT("Bundled venue can be selected"), DominoVenues::SetSelected(TEXT("Atelye"), nullptr));
	TestEqual(TEXT("Selection kept"), DominoVenues::GetSelected(), FName(TEXT("Atelye")));
	TestEqual(TEXT("Nothing mounted"), Fixture.Mounted.Num(), 0);
	FDominoVenueContent::OverrideForTest(nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenueContentCorruptMarkerTest, "Dominonline.Venues.Download.CorruptMarker",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVenueContentCorruptMarkerTest::RunTest(const FString& Parameters)
{
	using namespace DominoVenueContentTest;
	const FName Atelye(TEXT("Atelye"));
	const TArray<TPair<FString, FString>> Cases = {
		{TEXT("Malformed JSON"), TEXT("{not json")},
		{TEXT("Missing build"), TEXT("{\"files\":[{\"name\":\"pakchunk101-Windows.pak\",\"size\":10}]}")},
		{TEXT("Non-string build"), TEXT("{\"build\":123,\"files\":[{\"name\":\"pakchunk101-Windows.pak\",\"size\":10}]}")},
		{TEXT("Missing files"), TEXT("{\"build\":\"venue-test\"}")},
		{TEXT("Non-array files"), TEXT("{\"build\":\"venue-test\",\"files\":{}}")},
		{TEXT("Null and non-object file entries"), TEXT("{\"build\":\"venue-test\",\"files\":[null,42,\"bad\"]}")},
		{TEXT("Missing size field"), TEXT("{\"build\":\"venue-test\",\"files\":[{\"name\":\"pakchunk101-Windows.pak\"}]}")},
		{TEXT("Path traversal dot-dot"), TEXT("{\"build\":\"venue-test\",\"files\":[{\"name\":\"../escape.pak\",\"size\":10}]}")},
		{TEXT("Path traversal forward slash"), TEXT("{\"build\":\"venue-test\",\"files\":[{\"name\":\"sub/pakchunk101-Windows.pak\",\"size\":10}]}")},
		{TEXT("Path traversal backslash"), TEXT("{\"build\":\"venue-test\",\"files\":[{\"name\":\"sub\\\\pakchunk101-Windows.pak\",\"size\":10}]}")},
	};

	for (const TPair<FString, FString>& Case : Cases)
	{
		FFixture Fixture;
		const FString InstallDir = Fixture.Root / TEXT("Install");
		const FString VenueDir = InstallDir / TEXT("Atelye");
		const FString EscapePak = InstallDir / TEXT("escape.pak");
		IFileManager::Get().MakeDirectory(*VenueDir, true);
		FFileHelper::SaveStringToFile(TEXT("0123456789"), *EscapePak);
		FFileHelper::SaveStringToFile(TEXT("0123456789"), *(VenueDir / TEXT("pakchunk101-Windows.pak")));
		FFileHelper::SaveStringToFile(Case.Value, *(VenueDir / TEXT("installed.json")));

		Fixture.Use(TEXT("http://127.0.0.1:1/unused"));
		TestEqual(*(Case.Key + TEXT(": treated as NotInstalled")), (int32)Fixture.Content->GetState(Atelye), (int32)EDominoVenueInstall::NotInstalled);
		TestFalse(*(Case.Key + TEXT(": venue directory cleaned up")), IFileManager::Get().DirectoryExists(*VenueDir));
		TestEqual(*(Case.Key + TEXT(": nothing mounted")), Fixture.Mounted.Num(), 0);
		TestTrue(*(Case.Key + TEXT(": parent escape file untouched")), IFileManager::Get().FileExists(*EscapePak));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenueContentCorruptCatalogTest, "Dominonline.Venues.Download.CorruptCatalog",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVenueContentCorruptCatalogTest::RunTest(const FString& Parameters)
{
	using namespace DominoVenueContentTest;
	const FName Atelye(TEXT("Atelye")), Gol(TEXT("GolSahili")), Nar(TEXT("NarHeyeti"));

	// 1. Mixed catalog: corrupt entries & AsObject null & path traversal are skipped, valid venue still works.
	{
		FFixture Fixture;
		Fixture.Use(TEXT("http://127.0.0.1:1/unused"));
		const FString MixedCatalog = TEXT("{\"build\":\"venue-test\",\"venues\":["
			"null, 123, \"bad\","
			"{\"chunk\":101,\"files\":[]},"
			"{\"id\":\"GolSahili\",\"chunk\":102,\"files\":[null,\"not-an-object\"]},"
			"{\"id\":\"NarHeyeti\",\"chunk\":103,\"files\":[{\"name\":\"../evil.pak\",\"size\":1024,\"sha1\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}]},"
			"{\"id\":\"Atelye\",\"chunk\":101,\"files\":[{\"name\":\"pakchunk101-Windows.pak\",\"size\":1024,\"sha1\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\"}]}"
			"]}");
		TestTrue(TEXT("Mixed catalog parses valid entries"), Fixture.Content->ApplyCatalogJsonForTest(MixedCatalog));
		TestTrue(TEXT("Catalog is ready"), Fixture.Content->IsCatalogReady());
		TestEqual(TEXT("Valid venue stays NotInstalled"), (int32)Fixture.Content->GetState(Atelye), (int32)EDominoVenueInstall::NotInstalled);
		TestEqual(TEXT("Valid venue size parsed"), Fixture.Content->GetDownloadSizeBytes(Atelye), int64(1024));
		TestEqual(TEXT("Null-file-object venue skipped -> Unavailable"), (int32)Fixture.Content->GetState(Gol), (int32)EDominoVenueInstall::Unavailable);
		TestEqual(TEXT("Path-traversal venue skipped -> Unavailable"), (int32)Fixture.Content->GetState(Nar), (int32)EDominoVenueInstall::Unavailable);
	}

	// 2. Path traversal variants in catalog file names are all rejected without affecting valid venues.
	const TArray<FString> BadNames = {TEXT("../evil.pak"), TEXT("sub/evil.pak"), TEXT("sub\\\\evil.pak"), TEXT("")};
	for (const FString& BadName : BadNames)
	{
		FFixture Fixture;
		Fixture.Use(TEXT("http://127.0.0.1:1/unused"));
		const FString Catalog = FString::Printf(TEXT("{\"build\":\"venue-test\",\"venues\":["
			"{\"id\":\"GolSahili\",\"chunk\":102,\"files\":[{\"name\":\"%s\",\"size\":512,\"sha1\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}]},"
			"{\"id\":\"Atelye\",\"chunk\":101,\"files\":[{\"name\":\"pakchunk101-Windows.pak\",\"size\":512,\"sha1\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\"}]}"
			"]}"), *BadName);
		TestTrue(TEXT("Catalog with one traversal entry still accepts valid entries"), Fixture.Content->ApplyCatalogJsonForTest(Catalog));
		TestEqual(TEXT("Traversal entry is Unavailable"), (int32)Fixture.Content->GetState(Gol), (int32)EDominoVenueInstall::Unavailable);
		TestEqual(TEXT("Valid entry remains NotInstalled"), (int32)Fixture.Content->GetState(Atelye), (int32)EDominoVenueInstall::NotInstalled);
	}

	// 3. Wholly corrupted catalogs make all optional venues Unavailable.
	const TArray<TPair<FString, FString>> WholeBadCatalogs = {
		{TEXT("Malformed JSON"), TEXT("{broken")},
		{TEXT("Missing build"), TEXT("{\"venues\":[]}")},
		{TEXT("Non-string build"), TEXT("{\"build\":123,\"venues\":[]}")},
		{TEXT("Wrong build"), TEXT("{\"build\":\"other-build\",\"venues\":[]}")},
		{TEXT("Missing venues"), TEXT("{\"build\":\"venue-test\"}")},
		{TEXT("Non-array venues"), TEXT("{\"build\":\"venue-test\",\"venues\":{}}")},
	};
	for (const TPair<FString, FString>& Case : WholeBadCatalogs)
	{
		FFixture Fixture;
		Fixture.Use(TEXT("http://127.0.0.1:1/unused"));
		TestFalse(*(Case.Key + TEXT(": ParseCatalog returns false")), Fixture.Content->ApplyCatalogJsonForTest(Case.Value));
		TestFalse(*(Case.Key + TEXT(": Catalog not ready")), Fixture.Content->IsCatalogReady());
		TestEqual(*(Case.Key + TEXT(": Atelye Unavailable")), (int32)Fixture.Content->GetState(Atelye), (int32)EDominoVenueInstall::Unavailable);
		TestEqual(*(Case.Key + TEXT(": GolSahili Unavailable")), (int32)Fixture.Content->GetState(Gol), (int32)EDominoVenueInstall::Unavailable);
		TestEqual(*(Case.Key + TEXT(": NarHeyeti Unavailable")), (int32)Fixture.Content->GetState(Nar), (int32)EDominoVenueInstall::Unavailable);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVenueContentSha256Test, "Dominonline.Venues.Download.Sha256AndMarkerIntegrity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVenueContentSha256Test::RunTest(const FString& Parameters)
{
	using namespace DominoVenueContentTest;
	auto Sha256 = [](const TArray<uint8>& Data)
	{
		uint8 Digest[SHA256_DIGEST_LENGTH]{};
		SHA256(Data.GetData(), Data.Num(), Digest);
		return BytesToHex(Digest, SHA256_DIGEST_LENGTH).ToLower();
	};
	const FName Atelye(TEXT("Atelye")), Gol(TEXT("GolSahili")), Nar(TEXT("NarHeyeti"));
	const TArray<uint8> GoodData = Bytes(4096, 7);
	const TArray<uint8> TamperedData = Bytes(4096, 9);
	const FString GoodSha256 = Sha256(GoodData);
	const FString GoodSha1 = Sha1(GoodData);

	// 1. Catalog accepts sha256-only, sha1-only (transition), and dual-hash, while rejecting bad hex.
	{
		FFixture Fixture;
		Fixture.Use(TEXT("http://127.0.0.1:1/unused"));
		const FString Catalog = FString::Printf(TEXT("{\"build\":\"venue-test\",\"venues\":["
			"{\"id\":\"Atelye\",\"chunk\":101,\"files\":[{\"name\":\"pakchunk101-Windows.pak\",\"size\":4096,\"sha256\":\"%s\"}]},"
			"{\"id\":\"GolSahili\",\"chunk\":102,\"files\":[{\"name\":\"pakchunk102-Windows.pak\",\"size\":4096,\"sha1\":\"%s\"}]},"
			"{\"id\":\"NarHeyeti\",\"chunk\":103,\"files\":[{\"name\":\"pakchunk103-Windows.pak\",\"size\":4096,\"sha256\":\"not-hex\"}]}"
			"]}"), *GoodSha256, *GoodSha1);
		TestTrue(TEXT("Transition catalog parses"), Fixture.Content->ApplyCatalogJsonForTest(Catalog));
		TestEqual(TEXT("sha256-only venue accepted"), (int32)Fixture.Content->GetState(Atelye), (int32)EDominoVenueInstall::NotInstalled);
		TestEqual(TEXT("sha1-only legacy venue accepted"), (int32)Fixture.Content->GetState(Gol), (int32)EDominoVenueInstall::NotInstalled);
		TestEqual(TEXT("Malformed sha256 venue rejected"), (int32)Fixture.Content->GetState(Nar), (int32)EDominoVenueInstall::Unavailable);
	}

	// 2. Startup marker with matching size + mtime + sha256 mounts cleanly.
	{
		FFixture Fixture;
		const FString VenueDir = Fixture.Root / TEXT("Install/Atelye");
		const FString PakPath = VenueDir / TEXT("pakchunk101-Windows.pak");
		IFileManager::Get().MakeDirectory(*VenueDir, true);
		FFileHelper::SaveArrayToFile(GoodData, *PakPath);
		const int64 MTime = IFileManager::Get().GetTimeStamp(*PakPath).ToUnixTimestamp();
		const FString Marker = FString::Printf(TEXT("{\"build\":\"venue-test\",\"files\":[{\"name\":\"pakchunk101-Windows.pak\",\"size\":%d,\"mtime\":%lld,\"sha256\":\"%s\"}]}"),
			GoodData.Num(), static_cast<long long>(MTime), *GoodSha256);
		FFileHelper::SaveStringToFile(Marker, *(VenueDir / TEXT("installed.json")));
		Fixture.Use(TEXT("http://127.0.0.1:1/unused"));
		TestEqual(TEXT("Valid marker with sha256+mtime mounts"), (int32)Fixture.Content->GetState(Atelye), (int32)EDominoVenueInstall::Installed);
		TestEqual(TEXT("Mounted once"), Fixture.Mounted.Num(), 1);
	}

	// 3. Mtime mismatch on valid bytes re-verifies SHA-256 and still mounts.
	{
		FFixture Fixture;
		const FString VenueDir = Fixture.Root / TEXT("Install/Atelye");
		const FString PakPath = VenueDir / TEXT("pakchunk101-Windows.pak");
		IFileManager::Get().MakeDirectory(*VenueDir, true);
		FFileHelper::SaveArrayToFile(GoodData, *PakPath);
		const FString Marker = FString::Printf(TEXT("{\"build\":\"venue-test\",\"files\":[{\"name\":\"pakchunk101-Windows.pak\",\"size\":%d,\"mtime\":1,\"sha256\":\"%s\"}]}"),
			GoodData.Num(), *GoodSha256);
		FFileHelper::SaveStringToFile(Marker, *(VenueDir / TEXT("installed.json")));
		Fixture.Use(TEXT("http://127.0.0.1:1/unused"));
		TestEqual(TEXT("Valid bytes with stale mtime pass SHA-256 re-check"), (int32)Fixture.Content->GetState(Atelye), (int32)EDominoVenueInstall::Installed);
	}

	// 4. Same-size tampered bytes with stale/missing mtime fail SHA-256 re-check and get cleaned up.
	{
		FFixture Fixture;
		const FString VenueDir = Fixture.Root / TEXT("Install/Atelye");
		const FString PakPath = VenueDir / TEXT("pakchunk101-Windows.pak");
		IFileManager::Get().MakeDirectory(*VenueDir, true);
		FFileHelper::SaveArrayToFile(TamperedData, *PakPath);
		const FString Marker = FString::Printf(TEXT("{\"build\":\"venue-test\",\"files\":[{\"name\":\"pakchunk101-Windows.pak\",\"size\":%d,\"mtime\":1,\"sha256\":\"%s\"}]}"),
			GoodData.Num(), *GoodSha256);
		FFileHelper::SaveStringToFile(Marker, *(VenueDir / TEXT("installed.json")));
		Fixture.Use(TEXT("http://127.0.0.1:1/unused"));
		TestEqual(TEXT("Tampered same-size file rejected"), (int32)Fixture.Content->GetState(Atelye), (int32)EDominoVenueInstall::NotInstalled);
		TestFalse(TEXT("Tampered directory cleaned up"), IFileManager::Get().DirectoryExists(*VenueDir));
		TestEqual(TEXT("Tampered pak not mounted"), Fixture.Mounted.Num(), 0);
	}

	// 5. Marker missing both sha256 and sha1 is rejected and cleaned up.
	{
		FFixture Fixture;
		const FString VenueDir = Fixture.Root / TEXT("Install/Atelye");
		const FString PakPath = VenueDir / TEXT("pakchunk101-Windows.pak");
		IFileManager::Get().MakeDirectory(*VenueDir, true);
		FFileHelper::SaveArrayToFile(GoodData, *PakPath);
		const FString Marker = FString::Printf(TEXT("{\"build\":\"venue-test\",\"files\":[{\"name\":\"pakchunk101-Windows.pak\",\"size\":%d}]}"), GoodData.Num());
		FFileHelper::SaveStringToFile(Marker, *(VenueDir / TEXT("installed.json")));
		Fixture.Use(TEXT("http://127.0.0.1:1/unused"));
		TestEqual(TEXT("Hashless marker rejected"), (int32)Fixture.Content->GetState(Atelye), (int32)EDominoVenueInstall::NotInstalled);
		TestFalse(TEXT("Hashless marker directory cleaned up"), IFileManager::Get().DirectoryExists(*VenueDir));
	}
	return true;
}
#endif
