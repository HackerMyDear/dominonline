// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoTelemetry.h"
#include "HAL/IConsoleManager.h"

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
#endif
