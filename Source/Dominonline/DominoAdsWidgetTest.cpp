#include "Misc/AutomationTest.h"
#include "DominonlineAdsSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountWidget.h"
#include "DominoMainMenuWidget.h"
#include "DominoMatchEndWidget.h"
#include "DominoPlayerController.h"
#include "DominoViewRig.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/LocalPlayer.h"
#include "Components/ScrollBox.h"
#include "ImageUtils.h"
#include "RenderingThread.h"
#include "RHI.h"
#include "Slate/WidgetRenderer.h"
#include "DominoText.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS
struct FDominoWalletRefreshTestAccessor
{
	static void BindRig(ADominoPlayerController& Controller, ADominoViewRig& Rig) { Controller.ViewRig = &Rig; }
	static UDominonlineAccountWidget* GetAccountWidget(UDominoMainMenuWidget& Menu) { return Menu.AccountWidget; }
	static void TickMenu(UDominoMainMenuWidget& Menu) { Menu.NativeTick(FGeometry(), 0.f); }
};

namespace DominoAdsWidgetTestInternal
{
	const FString User = TEXT("11111111-1111-4111-8111-111111111111");
	const FString AdGrantId = TEXT("22222222-2222-4222-8222-222222222222");

	FString StatusJson(int32 Used, int64 Next, bool bDoubleAvailable, bool bDoubleDone, int64 DoubleCoins)
	{
		return FString::Printf(TEXT("{\"day\":\"2026-11-05\",\"free_coins_used\":%d,\"free_coins_limit\":3,\"free_coins_ladder\":[25,50,75],\"next_free_coins\":%lld,\"daily_double_available\":%s,\"daily_double_done\":%s,\"daily_double_coins\":%lld}"),
			Used, static_cast<long long>(Next), bDoubleAvailable ? TEXT("true") : TEXT("false"), bDoubleDone ? TEXT("true") : TEXT("false"), static_cast<long long>(DoubleCoins));
	}
	FString BeginJson(const FString& Id, int64 Coins) { return FString::Printf(TEXT("{\"grant_id\":\"%s\",\"placement\":\"free_coins\",\"coins\":%lld,\"step\":1}"), *Id, static_cast<long long>(Coins)); }
	FString ResultJson(const FString& Id, const TCHAR* State, int64 Coins) { return FString::Printf(TEXT("{\"grant_id\":\"%s\",\"status\":\"%s\",\"coins\":%lld}"), *Id, State, static_cast<long long>(Coins)); }

	FString TempIni(const TCHAR* Name)
	{
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Automation/Ads") /
			FString::Printf(TEXT("%s-%s.ini"), Name, *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
		FFileHelper::SaveStringToFile(TEXT("[Dominonline.AdPacing]\n"), *Path);
		GConfig->LoadFile(Path);
		return Path;
	}

	class FSessionStore : public IDominonlineSessionStore
	{
	public:
		virtual bool Load(FString&) override { return false; }
		virtual bool Save(const FString&) override { return true; }
		virtual bool Clear() override { return true; }
	};

	class FHttp : public IDominonlineAccountTransport
	{
	public:
		struct FPending { EDominonlineAccountRequest Kind; FString Body; FDominonlineHttpCompletion Callback; };
		TArray<FPending> Queue;
		virtual TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString& Body, const FString&, const FString&, FDominonlineHttpCompletion Completion) override
		{
			Queue.Add({Kind, Body, MoveTemp(Completion)});
			return nullptr;
		}
		bool Reply(EDominonlineAccountRequest Kind, const FString& Json, int32 Status = 200, bool bConnected = true)
		{
			const int32 Index = Queue.IndexOfByPredicate([Kind](const FPending& P) { return P.Kind == Kind; });
			if (Index == INDEX_NONE) return false;
			FPending Pending = MoveTemp(Queue[Index]);
			Queue.RemoveAt(Index);
			Pending.Callback({bConnected, Status, Json});
			return true;
		}
		int32 Count(EDominonlineAccountRequest Kind) const { return Queue.FilterByPredicate([Kind](const FPending& P) { return P.Kind == Kind; }).Num(); }

	};

	class FFakeProvider : public IDominonlineAdProvider
	{
	public:
		bool bSupported = true;
		bool bPrivacyRequired = false;
		int32 PrivacyShows = 0, InterstitialShows = 0;
		virtual bool IsSupported() const override { return bSupported; }
		virtual void Start(const FDominonlineAdUnits&) override {}
		virtual void LoadRewarded() override {}
		virtual void ShowRewarded(const FString&, const FString&) override {}
		virtual void LoadInterstitial() override {}
		virtual void ShowInterstitial() override { ++InterstitialShows; }
		virtual bool IsPrivacyOptionsRequired() const override { return bPrivacyRequired; }
		virtual void ShowPrivacyOptions() override { ++PrivacyShows; }
		void Fire(EDominonlineAdEvent Event) { if (OnEvent) OnEvent(Event); }
	};

	struct FFixture
	{
		TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>(GEngine)};
		UDominonlineAccountSubsystem* Account = nullptr;
		UDominonlineAdsSubsystem* Ads = nullptr;
		ADominoPlayerController* Controller = nullptr;
		TSharedRef<FHttp> Http = MakeShared<FHttp>();
		TSharedRef<FFakeProvider> Provider = MakeShared<FFakeProvider>();
		FString PacingPath = TempIni(TEXT("Pacing"));

		explicit FFixture(bool bCafe = false)
		{
			const FString WorldName = FString(bCafe ? TEXT("/Temp/CafeGameplay_V2_") : TEXT("/Temp/AdsWidgetV2_"))
				+ FGuid::NewGuid().ToString(EGuidFormats::Digits);
			Owner->InitializeForMinimalNetRPC(FName(*WorldName));
			Account = Owner->GetSubsystem<UDominonlineAccountSubsystem>();
			Ads = Owner->GetSubsystem<UDominonlineAdsSubsystem>();
			Account->InstallTestServices(Http, MakeShared<FSessionStore>());
			Ads->InstallForTest(Account, Provider, PacingPath, 1'800'000'000);
			Ads->TickForTest(0.1f);
			auto* Player = NewObject<ULocalPlayer>(GEngine);
			Owner->AddLocalPlayer(Player, FPlatformUserId::CreateFromInternalId(0));
			Controller = Owner->GetWorld()->SpawnActor<ADominoPlayerController>();
			Controller->Player = Player;
			Player->PlayerController = Controller;
			Controller->SetAsLocalPlayerController();
		}
		~FFixture()
		{
			UWorld* World = Owner->GetWorld();
			Account->Logout();
			Owner->Shutdown();
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
			GConfig->UnloadFile(PacingPath);
		}
		void Profile(int64 Coins)
		{
			Http->Reply(EDominonlineAccountRequest::Profile, FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"ad_viewer\",\"display_name\":\"Baxan\",\"level\":3,\"xp\":200,\"coins\":%lld}]"), *User, static_cast<long long>(Coins)));
			Http->Reply(EDominonlineAccountRequest::Role, TEXT("\"player\""));
			Http->Reply(EDominonlineAccountRequest::Progression, TEXT("[{\"level\":3,\"total_xp\":200,\"level_start_xp\":150,\"next_level\":4,\"next_level_xp\":300}]"));
		}
		void Ready()
		{
			Account->Login(TEXT("qa@example.invalid"), TEXT("fixture-password"));
			Http->Reply(EDominonlineAccountRequest::Login, FString::Printf(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *User));
			Profile(100);
		}
		bool Status(int32 Used, int64 Next, bool bDouble = false, bool bDone = false)
		{
			Ads->RefreshStatus();
			Ads->TickForTest(2.f);
			const FString Json = StatusJson(Used, Next, bDouble, bDone, 40);
			bool bReplied = false;
			while (Http->Reply(EDominonlineAccountRequest::AdStatus, Json))
				bReplied = true;
			return bReplied;
		}
		bool Watch(int64 Coins)
		{
			if (!Http->Reply(EDominonlineAccountRequest::AdBegin, BeginJson(AdGrantId, Coins))) return false;
			Provider->Fire(EDominonlineAdEvent::RewardedLoaded);
			Provider->Fire(EDominonlineAdEvent::RewardedEarned);
			Provider->Fire(EDominonlineAdEvent::RewardedClosed);
			return Ads->GetRewardedState() == EDominonlineRewardedAdState::Verifying;
		}
		bool Confirm(int64 Coins)
		{
			Ads->TickForTest(1.6f);
			return Http->Reply(EDominonlineAccountRequest::AdResult, ResultJson(AdGrantId, TEXT("granted"), Coins));
		}
		UDominoMainMenuWidget* Menu() const
		{
			auto* Widget = CreateWidget<UDominoMainMenuWidget>(Controller);
			Widget->InitializeForPlayer(Controller);
			return Widget;
		}
	};

	void OpenDaily(UDominoMainMenuWidget& Menu)
	{
		Menu.ProcessEvent(Menu.FindFunctionChecked(TEXT("HandleDailyClicked")), nullptr);
	}
}

using namespace DominoAdsWidgetTestInternal;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoAdsDailyWidgetTest, "Dominonline.Ads.UI.Daily",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAdsDailyWidgetTest::RunTest(const FString&)
{
	FFixture F;
	auto* Menu = F.Menu();
	F.Account->SignInAsGuest();
	TestTrue(TEXT("Offline guest is active"), F.Account->IsOfflineGuest());
	const auto Slate = Menu->TakeWidget();
	OpenDaily(*Menu);
	auto TickMenu = [&] { FDominoWalletRefreshTestAccessor::TickMenu(*Menu); };
	auto* Card = Menu->GetWidgetFromName(TEXT("FreeCoinsCard"));
	auto* Free = Cast<UButton>(Menu->GetWidgetFromName(TEXT("FreeCoinsAd")));
	auto* Label = Cast<UTextBlock>(Menu->GetWidgetFromName(TEXT("FreeCoinsAdLabel")));
	auto* Double = Cast<UButton>(Menu->GetWidgetFromName(TEXT("DailyDoubleAd")));
	if (!TestNotNull(TEXT("Free coins card exists"), Card) || !TestNotNull(TEXT("Free coins button"), Free)
		|| !TestNotNull(TEXT("Free coins label"), Label) || !TestNotNull(TEXT("Daily double button"), Double)) return false;
	F.Provider->bSupported = false;
	OpenDaily(*Menu);
	TestEqual(TEXT("Unsupported card hidden"), Card->GetVisibility(), ESlateVisibility::Collapsed);
	F.Provider->bSupported = true;
	OpenDaily(*Menu);
	TestEqual(TEXT("Guest sees card"), Card->GetVisibility(), ESlateVisibility::Visible);
	TestFalse(TEXT("Guest cannot start ads"), Free->GetIsEnabled());

	F.Ready();
	TestTrue(TEXT("Open daily panel reloads status once the profile is ready"), F.Http->Count(EDominonlineAccountRequest::DailyStatus) > 0);
	auto Status = [&](int32 Used, int64 Next, bool bDouble, bool bDone)
	{
		TestTrue(TEXT("Status requested"), F.Status(Used, Next, bDouble, bDone));
		TickMenu();
	};
	Status(0, 25, false, false);
	TestTrue(TEXT("First offer"), Free->GetIsEnabled() && Label->GetText().ToString().Contains(TEXT("+25")));
	TestEqual(TEXT("No double offer"), Double->GetVisibility(), ESlateVisibility::Collapsed);
	Status(1, 50, true, false);
	TestTrue(TEXT("Second offer"), Label->GetText().ToString().Contains(TEXT("+50")));
	TestEqual(TEXT("Double available"), Double->GetVisibility(), ESlateVisibility::Visible);
	Double->OnClicked.Broadcast();
	TestTrue(TEXT("Double starts its own placement"), F.Ads->GetActivePlacement() == EDominonlineAdPlacement::DailyDouble);
	TestTrue(TEXT("Free offer disabled during double"), !Free->GetIsEnabled());
	F.Http->Reply(EDominonlineAccountRequest::AdBegin, TEXT("{\"error\":\"daily_not_claimed\"}"));
	TickMenu();
	auto* DoubleFeedback = Cast<UTextBlock>(Menu->GetWidgetFromName(TEXT("DailyDoubleAdMessage")));
	TestTrue(TEXT("Double failure appears beside its own offer"), DoubleFeedback && DoubleFeedback->IsVisible());
	Status(3, 0, false, true);
	TestEqual(TEXT("Exhausted offer label"), Label->GetText().ToString(), DominoText::String(TEXT("Come back tomorrow")));
	TestFalse(TEXT("Exhausted offer disabled"), Free->GetIsEnabled());
	TestEqual(TEXT("Completed double hidden"), Double->GetVisibility(), ESlateVisibility::Collapsed);
	Status(1, 50, false, false);
	Free->OnClicked.Broadcast();
	Free->OnClicked.Broadcast();
	TestEqual(TEXT("Two clicks send one grant request"), F.Http->Count(EDominonlineAccountRequest::AdBegin), 1);
	TestFalse(TEXT("Reward in progress disables free offer"), Free->GetIsEnabled());
	TestTrue(TEXT("Mock ad reaches verification"), F.Watch(50));
	TickMenu();
	TestEqual(TEXT("Verifying label"), Label->GetText().ToString(), DominoText::String(TEXT("Checking the reward…")));
	TestTrue(TEXT("Server grant received"), F.Confirm(50));
	TestEqual(TEXT("Grant refreshes the profile in the background"), F.Http->Count(EDominonlineAccountRequest::Profile), 1);
	TestEqual(TEXT("Grant keeps the account ready"), F.Account->GetAuthState(), EDominonlineAuthState::Ready);
	TickMenu();
	TestTrue(TEXT("Daily panel stays visible during the grant's profile refresh"), Menu->IsMenuSurfaceVisibleForTest());
	auto* Reward = Cast<UTextBlock>(Menu->GetWidgetFromName(TEXT("FreeCoinsAdMessage")));
	TestTrue(TEXT("Granted amount shown"), Reward && Reward->IsVisible()
		&& Reward->GetText().ToString() == DominoText::Format(TEXT("+%lld coins!"), int64(50)));
	F.Profile(150);

	auto* Privacy = Cast<UButton>(Menu->GetWidgetFromName(TEXT("AdPrivacyButton")));
	if (!TestNotNull(TEXT("Settings privacy button"), Privacy)) return false;
	Menu->ShowSettingsForTest();
	TestEqual(TEXT("Privacy hidden when optional"), Privacy->GetVisibility(), ESlateVisibility::Collapsed);
	F.Provider->bPrivacyRequired = true;
	Menu->ShowSettingsForTest();
	TestEqual(TEXT("Required privacy shown"), Privacy->GetVisibility(), ESlateVisibility::Visible);
	Privacy->OnClicked.Broadcast();
	TestEqual(TEXT("Privacy opens through provider"), F.Provider->PrivacyShows, 1);
	Menu->ReleaseSlateResources(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoWalletRefreshWidgetTest, "Dominonline.Account.UI.WalletRefreshKeepsMenuOpen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoWalletRefreshWidgetTest::RunTest(const FString&)
{
	using ERequest = EDominonlineAccountRequest;
	FFixture F(true);
	const TGuardValue<FString> SettingsIni(GGameUserSettingsIni, F.PacingPath);
	auto* Rig = F.Owner->GetWorld()->SpawnActor<ADominoViewRig>();
	if (!TestNotNull(TEXT("Front-end view rig"), Rig)) return false;
	Rig->SetFrontEndComposition(true);
	FDominoWalletRefreshTestAccessor::BindRig(*F.Controller, *Rig);
	F.Ready();
	auto* Menu = F.Menu();
	const auto Slate = Menu->TakeWidget();
	auto* AccountWidget = FDominoWalletRefreshTestAccessor::GetAccountWidget(*Menu);
	if (!TestNotNull(TEXT("Account balance widget"), AccountWidget)) return false;
	TestEqual(TEXT("Initial menu entry starts the intro"), Rig->GetMenuCameraState(), EDominoMenuCameraState::Establishing);
	Rig->SkipMenuIntro();
	OpenDaily(*Menu);

	auto CheckMenu = [&](const TCHAR* Phase, int64 Coins)
	{
		FDominoWalletRefreshTestAccessor::TickMenu(*Menu);
		const FString Context(Phase);
		TestTrue(Context + TEXT(" keeps account Ready"), F.Account->IsReady());
		TestTrue(Context + TEXT(" keeps menu surface visible"), Menu->IsMenuSurfaceVisibleForTest());
		TestEqual(Context + TEXT(" keeps Daily open"), Menu->GetLastPanelName(), FString(TEXT("DAILY")));
		TestEqual(Context + TEXT(" leaves intro skipped"), Rig->GetMenuCameraState(), EDominoMenuCameraState::Approaching);
		TestEqual(Context + TEXT(" shows the authoritative coin balance"), AccountWidget->GetCompactCoinForTest(),
			DominoText::Text(DominoText::Format(TEXT("%lld Coins"), static_cast<long long>(Coins))).ToString());
	};
	auto ReplyDailyStatus = [&](bool bClaimed)
	{
		const FString Json = FString::Printf(TEXT("{\"day\":\"2026-11-19\",\"claimed_today\":%s,\"streak_day\":1,\"ladder\":[25,30,35,40,45,50,60]}"),
			bClaimed ? TEXT("true") : TEXT("false"));
		TestTrue(TEXT("Daily panel requested current status"), F.Http->Count(ERequest::DailyStatus) > 0);
		while (F.Http->Reply(ERequest::DailyStatus, Json)) {}
		while (F.Http->Reply(ERequest::RatingMine, TEXT("{}"))) {}
	};

	ReplyDailyStatus(false);
	CheckMenu(TEXT("Before the Daily claim"), 100);
	auto* Claim = Cast<UButton>(Menu->GetWidgetFromName(TEXT("DailyClaim")));
	auto* Free = Cast<UButton>(Menu->GetWidgetFromName(TEXT("FreeCoinsAd")));
	if (!TestNotNull(TEXT("Daily claim button"), Claim) || !TestNotNull(TEXT("Free coins button"), Free)) return false;
	TestTrue(TEXT("Daily claim is enabled"), Claim->GetIsEnabled());
	Claim->OnClicked.Broadcast();
	TestTrue(TEXT("Server confirms Daily claim"), F.Http->Reply(ERequest::DailyClaim, TEXT("{\"claimed\":true,\"coins\":25}")));
	CheckMenu(TEXT("While the Daily wallet request is pending"), 100);
	ReplyDailyStatus(true);
	F.Profile(125);
	CheckMenu(TEXT("After the Daily wallet response"), 125);
	ReplyDailyStatus(true);
	FDominoWalletRefreshTestAccessor::TickMenu(*Menu);
	TestFalse(TEXT("Claimed bonus is disabled"), Claim->GetIsEnabled());

	TestTrue(TEXT("Free coins status loaded"), F.Status(0, 25, true));
	CheckMenu(TEXT("Before the ad"), 125);
	TestTrue(TEXT("Free coins offer is enabled"), Free->GetIsEnabled());
	Free->OnClicked.Broadcast();
	TestTrue(TEXT("Ad reaches server verification"), F.Watch(25));
	TestTrue(TEXT("Server confirms ad grant"), F.Confirm(25));
	CheckMenu(TEXT("While the ad wallet request is pending"), 125);
	F.Profile(150);
	CheckMenu(TEXT("After the ad wallet response"), 150);
	ReplyDailyStatus(true);
	TestTrue(TEXT("Free coins status refreshed after the grant"),
		F.Http->Reply(ERequest::AdStatus, StatusJson(1, 50, true, false, 40)));
	FDominoWalletRefreshTestAccessor::TickMenu(*Menu);
	TestEqual(TEXT("Next free coin offer reflects the grant"), F.Ads->GetStatus().NextFreeCoins, int64(50));
	Menu->ClosePanelForTest();
	TestTrue(TEXT("Returning home shows the account summary"), AccountWidget->IsVisible());
	TestEqual(TEXT("Home summary shows the final balance"), AccountWidget->GetCompactCoinForTest(),
		DominoText::Text(DominoText::Format(TEXT("%lld Coins"), static_cast<long long>(150))).ToString());
	Menu->ReleaseSlateResources(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoAdsMatchEndWidgetTest, "Dominonline.Ads.UI.MatchEnd",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAdsMatchEndWidgetTest::RunTest(const FString&)
{
	FFixture F;
	auto* MatchEnd = CreateWidget<UDominoMatchEndWidget>(F.Controller);
	const auto Slate = MatchEnd->TakeWidget();
	F.Provider->Fire(EDominonlineAdEvent::InterstitialLoaded);
	int32 Continued = 0;
	auto Leave = [&] { MatchEnd->LeaveMatch([&](ADominoPlayerController&) { ++Continued; }); };
	auto Present = [&](bool bCanRematch, int32 Level)
	{
		MatchEnd->Present(false, false, 0, 0, 0, 0, bCanRematch, Level, INDEX_NONE, F.Controller);
		MatchEnd->Present(true, false, 0, 3, 0, 101, bCanRematch, Level, INDEX_NONE, F.Controller);
	};
	TestFalse(TEXT("Cloud or hosted flag excludes a standalone result even with a computer level"),
		UDominoMatchEndWidget::IsOfflineComputerMatch(true, 2, true, true));
	TestFalse(TEXT("Network world is excluded even with a computer level"),
		UDominoMatchEndWidget::IsOfflineComputerMatch(true, 2, false, false));
	for (int32 Match = 0; Match < 4; ++Match)
	{
		Present(true, 2);
		MatchEnd->bComputerMatch = UDominoMatchEndWidget::IsOfflineComputerMatch(true, 2, true, true);
		Leave();
	}
	TestEqual(TEXT("Network results continue without advancing pacing"), Continued, 4);
	TestEqual(TEXT("Network results never show an ad"), F.Provider->InterstitialShows, 0);
	Present(true, 0);
	Leave();
	TestEqual(TEXT("Standalone result without a computer level continues"), Continued, 5);
	for (int32 Match = 0; Match < 3; ++Match)
	{
		Present(true, 2);
		Leave();
	}
	TestEqual(TEXT("First three computer exits continue"), Continued, 8);
	TestEqual(TEXT("No ad in first three computer exits"), F.Provider->InterstitialShows, 0);
	Present(true, 2);
	Leave();
	Leave();
	TestEqual(TEXT("Fourth computer result opens exactly one ad"), F.Provider->InterstitialShows, 1);
	TestEqual(TEXT("Action waits for ad close"), Continued, 8);
	TestFalse(TEXT("Rematch disabled during ad"), MatchEnd->RematchButton->GetIsEnabled());
	TestFalse(TEXT("Menu disabled during ad"), MatchEnd->MenuButton->GetIsEnabled());
	F.Provider->Fire(EDominonlineAdEvent::InterstitialClosed);
	TestEqual(TEXT("Continuation runs once after ad"), Continued, 9);
	MatchEnd->ReleaseSlateResources(true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoAdsRenderedWidgetTest, "Dominonline.Ads.Visual.DailyAndPrivacy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoAdsRenderedWidgetTest::RunTest(const FString&)
{
	if (GUsingNullRHI)
	{
		AddInfo(TEXT("Run with a rendering RHI to capture the ads UI."));
		return true;
	}

	const FString Directory = FPaths::ProjectSavedDir() / TEXT("Automation/AdsUi/Screens");
	IFileManager::Get().MakeDirectory(*Directory, true);
	FWidgetRenderer Renderer(true);
	for (const FVector2D Size : {FVector2D(1280, 720), FVector2D(720, 1280)})
	{
		FFixture F;
		F.Ready();
		auto* Menu = F.Menu();
		const auto Slate = Menu->TakeWidget();
		auto* Scroll = Cast<UScrollBox>(Menu->GetWidgetFromName(TEXT("MainMenuPanelScroll")));
		auto* Card = Menu->GetWidgetFromName(TEXT("FreeCoinsCard"));
		auto* Free = Cast<UButton>(Menu->GetWidgetFromName(TEXT("FreeCoinsAd")));
		auto* Double = Menu->GetWidgetFromName(TEXT("DailyDoubleAd"));
		auto* Privacy = Menu->GetWidgetFromName(TEXT("AdPrivacyButton"));
		if (!Scroll || !Card || !Free || !Double || !Privacy)
		{
			AddError(TEXT("Ads widgets unavailable in the café tree."));
			return false;
		}
		auto Capture = [&](const TCHAR* Name, UWidget* Focus)
		{
			auto* Target = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, false);
			Scroll->ScrollWidgetIntoView(Focus, false, EDescendantScrollDestination::Center);
			for (int32 Frame = 0; Frame < 5; ++Frame)
			{
				Renderer.DrawWidget(Target, Slate, Size, 0.1f);
				FlushRenderingCommands();
			}
			const FString Path = Directory / FString::Printf(TEXT("%s-%dx%d.png"), Name, int32(Size.X), int32(Size.Y));
			TUniquePtr<FArchive> File(IFileManager::Get().CreateFileWriter(*Path));
			TestTrue(*Path, File && FImageUtils::ExportRenderTarget2DAsPNG(Target, *File));
		};

		TestTrue(TEXT("Limit status"), F.Status(3, 0, true));
		OpenDaily(*Menu);
		F.Http->Reply(EDominonlineAccountRequest::DailyStatus, TEXT(R"({"day":"2026-11-05","claimed_today":true,"streak_day":4,"ladder":[25,30,35,40,45,50,75]})"));
		Capture(TEXT("04_Limit"), Card);
		Capture(TEXT("05_DailyDouble"), Double);
		TestTrue(TEXT("Initial offer"), F.Status(0, 25));
		Capture(TEXT("01_Offer"), Card);
		Free->OnClicked.Broadcast();
		TestTrue(TEXT("Verifying"), F.Watch(25));
		Capture(TEXT("02_Verifying"), Card);
		TestTrue(TEXT("Granted"), F.Confirm(25));
		Capture(TEXT("03_Granted"), Card);
		F.Profile(125);
		F.Provider->bPrivacyRequired = true;
		Menu->ShowSettingsForTest();
		Capture(TEXT("06_Privacy"), Privacy);
		Menu->ReleaseSlateResources(true);
	}
	return true;
}
#endif
