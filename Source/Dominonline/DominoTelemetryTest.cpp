// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoTelemetry.h"
#include "DominonlineAdsSubsystem.h"
#include "DominonlineAdProvider.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoTelemetryUnitTest, "Dominonline.Telemetry.Unit.BridgeAndPrivacy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoTelemetryUnitTest::RunTest(const FString&)
{
	DominoTelemetry::ResetForTest();

#if !PLATFORM_ANDROID
	TestFalse(TEXT("Non-Android platforms run telemetry in safe no-op mode"), DominoTelemetry::IsPlatformSupported());
#endif

	// 1. UserId accepts canonical UUID only — never email or display name.
	const FString ValidUuid = TEXT("11111111-2222-4333-8444-555555555555");
	TestTrue(TEXT("Valid Supabase UUID accepted"), DominoTelemetry::SetUserId(ValidUuid));
	TestEqual(TEXT("UUID stored"), DominoTelemetry::GetSnapshotForTest().LastUserId, ValidUuid);
	TestFalse(TEXT("Email rejected as UserId"), DominoTelemetry::SetUserId(TEXT("player@example.com")));
	TestFalse(TEXT("Display name rejected as UserId"), DominoTelemetry::SetUserId(TEXT("Senan")));
	TestEqual(TEXT("Rejected PII does not overwrite UUID"), DominoTelemetry::GetSnapshotForTest().LastUserId, ValidUuid);
	TestTrue(TEXT("Empty string clears UserId on logout"), DominoTelemetry::SetUserId(FString()));
	TestTrue(TEXT("UserId cleared"), DominoTelemetry::GetSnapshotForTest().LastUserId.IsEmpty());

	// 2. Breadcrumbs, non-fatals, and events sanitize newlines and clamp length.
	DominoTelemetry::Log(TEXT("venue_installed\nAtelye"));
	DominoTelemetry::RecordNonFatal(TEXT("online_join_failed"), TEXT("timeout\r\nretry"));
	DominoTelemetry::LogMatchStart(TEXT("computer"));
	DominoTelemetry::LogMatchEnd(TEXT("computer"), true);
	DominoTelemetry::LogCoinClaim(TEXT("match_reward"), 10);
	DominoTelemetry::LogOnlineJoinFailed(TEXT("room_request_timeout"));

	const DominoTelemetry::FTestSnapshot& Snap = DominoTelemetry::GetSnapshotForTest();
	TestEqual(TEXT("Breadcrumb recorded"), Snap.Breadcrumbs.Num(), 1);
	TestFalse(TEXT("Breadcrumb sanitized (no newline)"), Snap.Breadcrumbs[0].Contains(TEXT("\n")));
	TestEqual(TEXT("Non-fatal recorded"), Snap.NonFatals.Num(), 1);
	TestEqual(TEXT("Four analytics events recorded"), Snap.Events.Num(), 4);
	TestTrue(TEXT("match_start event formatted"), Snap.Events[0].StartsWith(TEXT("match_start:mode=computer")));
	TestTrue(TEXT("match_end event formatted"), Snap.Events[1].Contains(TEXT("won=true")));
	TestTrue(TEXT("coin_claim event formatted"), Snap.Events[2].Contains(TEXT("coins=10")));
	TestTrue(TEXT("online_join_failed event formatted"), Snap.Events[3].Contains(TEXT("room_request_timeout")));

	// 3. Analytics consent defaults false and tracks UMP consent updates.
	TestFalse(TEXT("Consent starts false"), Snap.bAnalyticsConsent);
	DominoTelemetry::SetAnalyticsConsent(true);
	TestTrue(TEXT("Consent updates to true"), DominoTelemetry::GetSnapshotForTest().bAnalyticsConsent);
	DominoTelemetry::SetAnalyticsConsent(false);
	TestFalse(TEXT("Consent updates to false"), DominoTelemetry::GetSnapshotForTest().bAnalyticsConsent);

#if !UE_BUILD_SHIPPING
	TestNotNull(TEXT("dom.TelemetryTestCrash console command registered in non-Shipping builds"),
		IConsoleManager::Get().FindConsoleObject(TEXT("dom.TelemetryTestCrash")));
#endif

	DominoTelemetry::ResetForTest();
	return true;
}

namespace DominoTelemetryConsentTestInternal
{
	class FConsentFakeAdProvider final : public IDominonlineAdProvider
	{
	public:
		int32 Starts = 0;
		int32 RewardedLoads = 0;
		int32 InterstitialLoads = 0;
		int32 InterstitialShows = 0;
		int32 PrivacyOptionOpens = 0;

		virtual bool IsSupported() const override { return true; }
		virtual void Start(const FDominonlineAdUnits&) override { ++Starts; }
		virtual void LoadRewarded() override { ++RewardedLoads; }
		virtual void ShowRewarded(const FString&, const FString&) override {}
		virtual void LoadInterstitial() override { ++InterstitialLoads; }
		virtual void ShowInterstitial() override { ++InterstitialShows; }
		virtual bool IsPrivacyOptionsRequired() const override { return true; }
		virtual void ShowPrivacyOptions() override { ++PrivacyOptionOpens; }

		void Fire(EDominonlineAdEvent Event)
		{
			if (OnEvent) OnEvent(Event);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoTelemetryConsentReevaluationTest, "Dominonline.Telemetry.Unit.ConsentReevaluationAndAdReset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoTelemetryConsentReevaluationTest::RunTest(const FString&)
{
	DominoTelemetry::ResetForTest();

	const FString PacingPath = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectSavedDir() / TEXT("Automation/TelemetryConsent") /
		FString::Printf(TEXT("Pacing-%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(PacingPath), true);
	FFileHelper::SaveStringToFile(TEXT("[Dominonline.AdPacing]\n"), *PacingPath);
	GConfig->LoadFile(PacingPath);

	TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};
	TStrongObjectPtr<UDominonlineAdsSubsystem> Ads{NewObject<UDominonlineAdsSubsystem>(Owner.Get())};
	TSharedRef<DominoTelemetryConsentTestInternal::FConsentFakeAdProvider> Provider =
		MakeShared<DominoTelemetryConsentTestInternal::FConsentFakeAdProvider>();

	Ads->InstallForTest(nullptr, Provider, PacingPath, 1'800'000'000);
	Ads->TickForTest(0.1f);
	TestEqual(TEXT("Ad provider started"), Provider->Starts, 1);

	// 1. Initial Ready enables analytics consent; preload interstitial.
	Provider->Fire(EDominonlineAdEvent::Ready);
	TestTrue(TEXT("Ready enables analytics consent"), DominoTelemetry::GetSnapshotForTest().bAnalyticsConsent);
	Provider->Fire(EDominonlineAdEvent::InterstitialLoaded);

	// 2. Privacy Options revokes consent: analytics turns OFF, cached interstitial is dropped and not reloaded.
	Ads->ShowPrivacyOptions();
	TestEqual(TEXT("Privacy options opened"), Provider->PrivacyOptionOpens, 1);
	const int32 RewardedBeforeRevoke = Provider->RewardedLoads;
	const int32 InterstitialBeforeRevoke = Provider->InterstitialLoads;
	Ads->ReevaluateConsent(false);
	TestFalse(TEXT("Revoked consent disables analytics"), DominoTelemetry::GetSnapshotForTest().bAnalyticsConsent);
	TestEqual(TEXT("Revoked consent does not reload rewarded"), Provider->RewardedLoads, RewardedBeforeRevoke);
	TestEqual(TEXT("Revoked consent does not reload interstitial"), Provider->InterstitialLoads, InterstitialBeforeRevoke);

	// Even when interstitial pacing is due (4th computer match), stale preloaded ad must not show.
	int32 Continued = 0;
	for (int32 Match = 1; Match <= 4; ++Match)
	{
		Ads->RunAfterComputerMatch([&Continued]() { ++Continued; });
	}
	TestEqual(TEXT("All 4 matches continue without showing revoked ad"), Continued, 4);
	TestEqual(TEXT("Revoked cached interstitial never shown"), Provider->InterstitialShows, 0);

	// 3. Re-granting consent later is NOT blocked by prior Ready state: re-enables analytics and reloads fresh ads.
	const int32 RewardedBeforeRegrant = Provider->RewardedLoads;
	const int32 InterstitialBeforeRegrant = Provider->InterstitialLoads;
	Ads->ReevaluateConsent(true);
	TestTrue(TEXT("Re-granted consent re-enables analytics"), DominoTelemetry::GetSnapshotForTest().bAnalyticsConsent);
	TestEqual(TEXT("Re-granted consent reloads rewarded ad"), Provider->RewardedLoads, RewardedBeforeRegrant + 1);
	TestEqual(TEXT("Re-granted consent reloads interstitial ad"), Provider->InterstitialLoads, InterstitialBeforeRegrant + 1);

	GConfig->UnloadFile(PacingPath);
	IFileManager::Get().Delete(*PacingPath, false, true);
	DominoTelemetry::ResetForTest();
	return true;
}
#endif
