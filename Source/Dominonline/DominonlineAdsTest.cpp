#include "Misc/AutomationTest.h"
#include "DominonlineAdsSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominoInterstitialPolicy.h"
#include "DominoText.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace DominonlineAdsTestInternal
{
	const FString AdsTestUser = TEXT("11111111-1111-4111-8111-111111111111");
	const FString AdGrantId = TEXT("22222222-2222-4222-8222-222222222222");
	const FString OtherGrant = TEXT("33333333-3333-4333-8333-333333333333");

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
		FString LastBody(EDominonlineAccountRequest Kind) const
		{
			for (int32 Index = Queue.Num() - 1; Index >= 0; --Index) if (Queue[Index].Kind == Kind) return Queue[Index].Body;
			return FString();
		}
	};

	class FFakeProvider : public IDominonlineAdProvider
	{
	public:
		bool bSupported = true;
		int32 Starts = 0, RewardedLoads = 0, RewardedShows = 0, InterstitialLoads = 0, InterstitialShows = 0;
		FString ShownUserId, ShownCustomData;
		virtual bool IsSupported() const override { return bSupported; }
		virtual void Start(const FDominonlineAdUnits&) override { ++Starts; }
		virtual void LoadRewarded() override { ++RewardedLoads; }
		virtual void ShowRewarded(const FString& UserId, const FString& CustomData) override { ++RewardedShows; ShownUserId = UserId; ShownCustomData = CustomData; }
		virtual void LoadInterstitial() override { ++InterstitialLoads; }
		virtual void ShowInterstitial() override { ++InterstitialShows; }
		virtual bool IsPrivacyOptionsRequired() const override { return false; }
		virtual void ShowPrivacyOptions() override {}
		void Fire(EDominonlineAdEvent Event) { if (OnEvent) OnEvent(Event); }
	};

	struct FFixture
	{
		TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};
		TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(Owner.Get())};
		TStrongObjectPtr<UDominonlineAdsSubsystem> Ads{NewObject<UDominonlineAdsSubsystem>(Owner.Get())};
		TSharedRef<FHttp> Http = MakeShared<FHttp>();
		TSharedRef<FFakeProvider> Provider = MakeShared<FFakeProvider>();
		FString PacingPath = TempIni(TEXT("Pacing"));

		FFixture()
		{
			Account->InstallTestServices(Http, MakeShared<FSessionStore>());
			Ads->InstallForTest(Account.Get(), Provider, PacingPath, 1'800'000'000);
			Ads->TickForTest(0.1f);
		}
		~FFixture() { GConfig->UnloadFile(PacingPath); IFileManager::Get().Delete(*PacingPath, false, true); }
		void Profile(int64 Coins)
		{
			Http->Reply(EDominonlineAccountRequest::Profile, FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"ad_viewer\",\"display_name\":\"Baxan\",\"level\":3,\"xp\":200,\"coins\":%lld}]"), *AdsTestUser, static_cast<long long>(Coins)));
			Http->Reply(EDominonlineAccountRequest::Role, TEXT("\"player\""));
			Http->Reply(EDominonlineAccountRequest::Progression, TEXT("[{\"level\":3,\"total_xp\":200,\"level_start_xp\":150,\"next_level\":4,\"next_level_xp\":300}]"));
		}
		void Ready()
		{
			Account->Login(TEXT("qa@example.invalid"), TEXT("fixture-password"));
			Http->Reply(EDominonlineAccountRequest::Login, FString::Printf(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *AdsTestUser));
			Profile(100);
		}
		/** Runs the free-coins flow up to the point where the ad is on screen. */
		void StartShowing()
		{
			Ads->ShowRewarded(EDominonlineAdPlacement::FreeCoins);
			Http->Reply(EDominonlineAccountRequest::AdBegin, BeginJson(AdGrantId, 25));
			Provider->Fire(EDominonlineAdEvent::RewardedLoaded);
		}
	};
}

using namespace DominonlineAdsTestInternal;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlineAdsProtocolTest, "Dominonline.Ads.Unit.ProtocolParsing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominonlineAdsProtocolTest::RunTest(const FString&)
{
	FDominonlineAdStatus Status;
	TestTrue(TEXT("Status parses"), DominonlineAdsProtocol::ParseStatus(StatusJson(1, 50, true, false, 40), Status));
	TestTrue(TEXT("Ladder, use and the next step"), Status.bValid && Status.FreeCoinsLadder == TArray<int64>({25, 50, 75}) && Status.FreeCoinsUsed == 1 && Status.NextFreeCoins == 50);
	TestTrue(TEXT("Daily double offer"), Status.bDailyDoubleAvailable && Status.DailyDoubleCoins == 40);
	TestTrue(TEXT("A full day offers nothing more"), DominonlineAdsProtocol::ParseStatus(StatusJson(3, 75, false, true, 40), Status) && Status.NextFreeCoins == 0 && !Status.bDailyDoubleAvailable);
	TestFalse(TEXT("Server refusal is not a status"), DominonlineAdsProtocol::ParseStatus(TEXT("{\"error\":\"ad_auth_required\"}"), Status));
	TestFalse(TEXT("Negative coins rejected"), DominonlineAdsProtocol::ParseStatus(StatusJson(0, -5, false, false, 0), Status));
	TestFalse(TEXT("Fractional count rejected"), DominonlineAdsProtocol::ParseStatus(StatusJson(1, 50, false, false, 0).Replace(TEXT("\"free_coins_used\":1"), TEXT("\"free_coins_used\":1.5")), Status));

	FString Id, Error;
	int64 Coins = 0;
	TestTrue(TEXT("Grant parses"), DominonlineAdsProtocol::ParseBegin(BeginJson(AdGrantId, 25), Id, Coins, Error) && Id == AdGrantId && Coins == 25);
	TestTrue(TEXT("Upper-case grant ids are normalised"), DominonlineAdsProtocol::ParseBegin(BeginJson(AdGrantId.ToUpper(), 25), Id, Coins, Error) && Id == AdGrantId);
	TestFalse(TEXT("A refusal carries its code"), DominonlineAdsProtocol::ParseBegin(TEXT("{\"error\":\"ad_limit_reached\"}"), Id, Coins, Error));
	TestEqual(TEXT("Refusal code read"), Error, FString(TEXT("ad_limit_reached")));
	TestFalse(TEXT("A malformed grant id is rejected"), DominonlineAdsProtocol::ParseBegin(BeginJson(TEXT("not-a-uuid"), 25), Id, Coins, Error));
	TestFalse(TEXT("A zero-coin grant is rejected"), DominonlineAdsProtocol::ParseBegin(BeginJson(AdGrantId, 0), Id, Coins, Error));

	FString State;
	TestTrue(TEXT("Granted result"), DominonlineAdsProtocol::ParseResult(ResultJson(AdGrantId, TEXT("granted"), 50), AdGrantId, State, Coins) && State == TEXT("granted") && Coins == 50);
	TestFalse(TEXT("Another grant's result is ignored"), DominonlineAdsProtocol::ParseResult(ResultJson(OtherGrant, TEXT("granted"), 50), AdGrantId, State, Coins));
	TestFalse(TEXT("Unknown state rejected"), DominonlineAdsProtocol::ParseResult(ResultJson(AdGrantId, TEXT("paid"), 50), AdGrantId, State, Coins));
	TestFalse(TEXT("Granted without coins rejected"), DominonlineAdsProtocol::ParseResult(ResultJson(AdGrantId, TEXT("granted"), 0), AdGrantId, State, Coins));

	TestEqual(TEXT("Begin body names the placement only"), DominonlineAdsProtocol::BeginBody(EDominonlineAdPlacement::DailyDouble), FString(TEXT("{\"p_placement\":\"daily_double\"}")));
	TestEqual(TEXT("A bad grant id never reaches the body"), DominonlineAdsProtocol::ResultBody(TEXT("x\"},{\"y")), FString(TEXT("{}")));
	for (const TCHAR* Code : {TEXT("ad_limit_reached"), TEXT("daily_not_claimed"), TEXT("daily_already_doubled"), TEXT("ad_too_many_requests"), TEXT("ad_auth_required"), TEXT("server-secret")})
	{
		const FString Message = DominonlineAdsProtocol::RefusalMessage(Code);
		TestFalse(TEXT("Raw server codes are never shown"), Message.Contains(Code));
		TestNotEqual(TEXT("Every refusal has an Azerbaijani text"), DominoText::String(*Message), Message);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlineAdsPacingTest, "Dominonline.Ads.Unit.InterstitialPacing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominonlineAdsPacingTest::RunTest(const FString&)
{
	FDominoInterstitialPacing Pacing;
	const int64 Now = 1'800'000'000;
	for (int32 Match = 1; Match <= DominoInterstitialPolicy::GraceMatches; ++Match)
	{
		DominoInterstitialPolicy::NoteComputerMatch(Pacing);
		TestFalse(*FString::Printf(TEXT("No ad after match %d"), Match), DominoInterstitialPolicy::IsDue(Pacing, Now));
	}
	DominoInterstitialPolicy::NoteComputerMatch(Pacing);
	TestTrue(TEXT("First ad after the fourth match"), DominoInterstitialPolicy::IsDue(Pacing, Now));
	DominoInterstitialPolicy::NoteShown(Pacing, Now);
	DominoInterstitialPolicy::NoteComputerMatch(Pacing);
	DominoInterstitialPolicy::NoteComputerMatch(Pacing);
	TestFalse(TEXT("Not after two more"), DominoInterstitialPolicy::IsDue(Pacing, Now + 600));
	DominoInterstitialPolicy::NoteComputerMatch(Pacing);
	TestFalse(TEXT("Three quick matches still wait three minutes"), DominoInterstitialPolicy::IsDue(Pacing, Now + 120));
	TestTrue(TEXT("Due on the third match after three minutes"), DominoInterstitialPolicy::IsDue(Pacing, Now + 180));
	TestTrue(TEXT("A clock set backwards cannot block ads"), DominoInterstitialPolicy::IsDue(Pacing, Now - 3600));

	const FString Path = TempIni(TEXT("PacingSave"));
	DominoInterstitialPolicy::Save(Pacing, Path);
	const FDominoInterstitialPacing Loaded = DominoInterstitialPolicy::Load(Path);
	TestTrue(TEXT("Pacing survives a restart"), Loaded.ComputerMatches == Pacing.ComputerMatches && Loaded.MatchesSinceAd == 3 && Loaded.LastAdUnix == Now);
	GConfig->SetInt(TEXT("Dominonline.AdPacing"), TEXT("MatchesSinceAd"), -7, Path);
	TestEqual(TEXT("Tampered counts are clamped"), DominoInterstitialPolicy::Load(Path).MatchesSinceAd, 0);
	GConfig->UnloadFile(Path);
	IFileManager::Get().Delete(*Path, false, true);
	TestFalse(TEXT("Tests never address the owner's real settings"), Path == GGameUserSettingsIni);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlineAdsRewardedTest, "Dominonline.Ads.Unit.RewardedGrantFlow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominonlineAdsRewardedTest::RunTest(const FString&)
{
	DominonlineAdsTestInternal::FFixture F;
	TestEqual(TEXT("The SDK starts on the first tick"), F.Provider->Starts, 1);
	F.Ads->ShowRewarded(EDominonlineAdPlacement::FreeCoins);
	TestTrue(TEXT("Signed-out players are asked to sign in"), F.Ads->GetRewardedState() == EDominonlineRewardedAdState::Failed && F.Ads->GetMessage() == TEXT("Sign in to earn coins from ads."));
	TestEqual(TEXT("No grant without an account"), F.Http->Count(EDominonlineAccountRequest::AdBegin), 0);

	F.Ready();
	F.Ads->TickForTest(0.1f);
	TestTrue(TEXT("Status loads after sign-in"), F.Http->Reply(EDominonlineAccountRequest::AdStatus, StatusJson(0, 25, false, false, 0)));
	TestTrue(TEXT("Status ready"), F.Ads->GetStatus().bValid && F.Ads->GetStatus().NextFreeCoins == 25);

	F.Ads->ShowRewarded(EDominonlineAdPlacement::FreeCoins);
	TestTrue(TEXT("Asks the server for a grant"), F.Ads->GetRewardedState() == EDominonlineRewardedAdState::Starting && F.Http->Count(EDominonlineAccountRequest::AdBegin) == 1);
	TestEqual(TEXT("The client sends no amount"), F.Http->LastBody(EDominonlineAccountRequest::AdBegin), FString(TEXT("{\"p_placement\":\"free_coins\"}")));
	TestEqual(TEXT("The video loads while the grant opens"), F.Provider->RewardedLoads, 1);
	F.Ads->ShowRewarded(EDominonlineAdPlacement::FreeCoins);
	TestEqual(TEXT("A double tap opens one grant"), F.Http->Count(EDominonlineAccountRequest::AdBegin), 1);

	F.Http->Reply(EDominonlineAccountRequest::AdBegin, BeginJson(AdGrantId, 25));
	TestEqual(TEXT("Waits for the video"), F.Ads->GetRewardedState(), EDominonlineRewardedAdState::Loading);
	F.Provider->Fire(EDominonlineAdEvent::RewardedLoaded);
	TestTrue(TEXT("Shows with the account id and grant id for SSV"), F.Ads->GetRewardedState() == EDominonlineRewardedAdState::Showing
		&& F.Provider->RewardedShows == 1 && F.Provider->ShownUserId == AdsTestUser && F.Provider->ShownCustomData == AdGrantId);
	TestTrue(TEXT("Counts as a full-screen ad"), F.Ads->IsFullscreenAdShowing());

	F.Provider->Fire(EDominonlineAdEvent::RewardedEarned);
	F.Provider->Fire(EDominonlineAdEvent::RewardedClosed);
	TestEqual(TEXT("Watched: waits for the server"), F.Ads->GetRewardedState(), EDominonlineRewardedAdState::Verifying);
	TestEqual(TEXT("No coins until the server confirms"), F.Ads->GetLastGrantedCoins(), int64(0));
	F.Ads->TickForTest(1.6f);
	TestEqual(TEXT("Polls the grant"), F.Http->LastBody(EDominonlineAccountRequest::AdResult), FString::Printf(TEXT("{\"p_grant\":\"%s\"}"), *AdGrantId));
	F.Http->Reply(EDominonlineAccountRequest::AdResult, ResultJson(AdGrantId, TEXT("pending"), 0));
	TestEqual(TEXT("Pending keeps waiting"), F.Ads->GetRewardedState(), EDominonlineRewardedAdState::Verifying);
	F.Ads->TickForTest(1.6f);
	F.Http->Reply(EDominonlineAccountRequest::AdResult, ResultJson(AdGrantId, TEXT("granted"), 25));
	TestTrue(TEXT("Granted with the server's coins"), F.Ads->GetRewardedState() == EDominonlineRewardedAdState::Granted && F.Ads->GetLastGrantedCoins() == 25);
	TestEqual(TEXT("Profile refetch is the balance"), F.Http->Count(EDominonlineAccountRequest::Profile), 1);
	F.Profile(125);
	TestEqual(TEXT("Balance from the server"), F.Account->GetProfile().Coins, int64(125));
	F.Ads->TickForTest(1.1f);
	TestTrue(TEXT("Status refreshes after the grant"), F.Http->Reply(EDominonlineAccountRequest::AdStatus, StatusJson(1, 50, false, false, 0)) && F.Ads->GetStatus().NextFreeCoins == 50);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlineAdsRewardedEdgeTest, "Dominonline.Ads.Unit.RewardedSkipLimitAndLogout",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominonlineAdsRewardedEdgeTest::RunTest(const FString&)
{
	DominonlineAdsTestInternal::FFixture F;
	F.Ready();
	F.Ads->TickForTest(0.1f);
	F.Http->Reply(EDominonlineAccountRequest::AdStatus, StatusJson(0, 25, false, false, 0));

	F.StartShowing();
	F.Provider->Fire(EDominonlineAdEvent::RewardedClosed);
	F.Ads->TickForTest(0.5f);
	TestEqual(TEXT("A closed ad waits briefly for a late reward"), F.Ads->GetRewardedState(), EDominonlineRewardedAdState::Showing);
	F.Ads->TickForTest(0.7f);
	TestTrue(TEXT("Skipped ad pays nothing"), F.Ads->GetRewardedState() == EDominonlineRewardedAdState::Idle && F.Ads->GetMessage() == TEXT("Watch the whole ad to earn the coins."));
	TestEqual(TEXT("No poll for a skipped ad"), F.Http->Count(EDominonlineAccountRequest::AdResult), 0);

	F.StartShowing();
	F.Provider->Fire(EDominonlineAdEvent::RewardedClosed);
	F.Ads->TickForTest(0.3f);
	F.Provider->Fire(EDominonlineAdEvent::RewardedEarned);
	TestEqual(TEXT("A reward right after the close still counts"), F.Ads->GetRewardedState(), EDominonlineRewardedAdState::Verifying);
	for (int32 Step = 0; Step < 14; ++Step)
	{
		F.Ads->TickForTest(1.6f);
		F.Http->Reply(EDominonlineAccountRequest::AdResult, ResultJson(AdGrantId, TEXT("pending"), 0));
	}
	TestTrue(TEXT("A slow server callback leaves the coins pending"), F.Ads->GetRewardedState() == EDominonlineRewardedAdState::Pending && F.Ads->GetMessage() == TEXT("Your coins will arrive in a moment."));
	F.Ads->TickForTest(31.f);
	F.Http->Reply(EDominonlineAccountRequest::AdResult, ResultJson(AdGrantId, TEXT("granted"), 25));
	TestTrue(TEXT("A late check still credits the coins"), F.Ads->GetRewardedState() == EDominonlineRewardedAdState::Granted && F.Ads->GetLastGrantedCoins() == 25);
	F.Profile(125);

	F.Ads->ShowRewarded(EDominonlineAdPlacement::FreeCoins);
	F.Http->Reply(EDominonlineAccountRequest::AdBegin, TEXT("{\"error\":\"ad_limit_reached\"}"));
	TestTrue(TEXT("Server limit shown without an ad"), F.Ads->GetRewardedState() == EDominonlineRewardedAdState::Failed
		&& F.Ads->GetMessage() == TEXT("No more ads today. Come back tomorrow.") && F.Provider->RewardedShows == 2);

	F.Ads->ShowRewarded(EDominonlineAdPlacement::DailyDouble);
	F.Http->Reply(EDominonlineAccountRequest::AdBegin, BeginJson(AdGrantId, 40));
	F.Provider->Fire(EDominonlineAdEvent::RewardedLoaded);
	F.Provider->Fire(EDominonlineAdEvent::RewardedEarned);
	F.Provider->Fire(EDominonlineAdEvent::RewardedClosed);
	F.Ads->TickForTest(1.6f);
	F.Account->Logout();
	F.Http->Reply(EDominonlineAccountRequest::AdResult, ResultJson(AdGrantId, TEXT("granted"), 40));
	TestTrue(TEXT("Logout drops the grant and ignores its late answer"), F.Ads->GetRewardedState() == EDominonlineRewardedAdState::Idle
		&& F.Ads->GetLastGrantedCoins() == 0 && !F.Ads->GetStatus().bValid);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlineAdsInterstitialTest, "Dominonline.Ads.Unit.InterstitialAfterComputerMatch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominonlineAdsInterstitialTest::RunTest(const FString&)
{
	DominonlineAdsTestInternal::FFixture F;
	int32 Continued = 0;
	auto Leave = [&Continued]() { ++Continued; };
	for (int32 Match = 1; Match <= 3; ++Match) F.Ads->RunAfterComputerMatch(Leave);
	TestTrue(TEXT("The first three matches leave at once"), Continued == 3 && F.Provider->InterstitialShows == 0);
	F.Ads->RunAfterComputerMatch(Leave);
	TestTrue(TEXT("A due ad that is not loaded never blocks the player"), Continued == 4 && F.Provider->InterstitialShows == 0);
	TestEqual(TEXT("Keeps asking the SDK for an ad while none is loaded"), F.Provider->InterstitialLoads, 4);

	F.Provider->Fire(EDominonlineAdEvent::InterstitialLoaded);
	F.Ads->RunAfterComputerMatch(Leave);
	TestTrue(TEXT("The loaded ad shows before leaving"), Continued == 4 && F.Provider->InterstitialShows == 1 && F.Ads->IsFullscreenAdShowing());
	F.Provider->Fire(EDominonlineAdEvent::InterstitialClosed);
	TestTrue(TEXT("Closing the ad continues"), Continued == 5 && !F.Ads->IsFullscreenAdShowing());
	F.Provider->Fire(EDominonlineAdEvent::InterstitialClosed);
	TestEqual(TEXT("A second close never continues twice"), Continued, 5);

	F.Provider->Fire(EDominonlineAdEvent::InterstitialLoaded);
	F.Ads->RunAfterComputerMatch(Leave);
	F.Ads->RunAfterComputerMatch(Leave);
	TestTrue(TEXT("No ad for the next two matches"), Continued == 7 && F.Provider->InterstitialShows == 1);
	F.Ads->SetNowForTest(1'800'000'000 + 200);
	F.Ads->RunAfterComputerMatch(Leave);
	TestTrue(TEXT("Every third match after three minutes"), Continued == 7 && F.Provider->InterstitialShows == 2);
	F.Provider->Fire(EDominonlineAdEvent::InterstitialShowFailed);
	TestEqual(TEXT("A failed show continues"), Continued, 8);

	F.Provider->Fire(EDominonlineAdEvent::InterstitialLoaded);
	F.Ads->SetNowForTest(1'800'000'000 + 1000);
	for (int32 Match = 0; Match < 3; ++Match) F.Ads->RunAfterComputerMatch(Leave);
	TestEqual(TEXT("The third match shows again"), F.Provider->InterstitialShows, 3);
	F.Ads->TickForTest(91.f);
	TestEqual(TEXT("A lost close callback cannot trap the player"), Continued, 11);

	F.Provider->bSupported = false;
	F.Ads->RunAfterComputerMatch(Leave);
	TestEqual(TEXT("Without an ad SDK the player leaves at once"), Continued, 12);
	F.Ads->ShowRewarded(EDominonlineAdPlacement::FreeCoins);
	TestEqual(TEXT("Rewarded ads say they are unavailable"), F.Ads->GetMessage(), FString(TEXT("Ads are not available on this device.")));
	return true;
}
#endif
