// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "DominoPushSubsystem.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

namespace
{
	class FMockPushPlatformBridge final : public IDominoPushPlatformBridge
	{
	public:
		bool bSupported = true;
		bool bHasPermission = false;
		int32 PermissionRequests = 0;
		int32 TokenRequests = 0;

		virtual bool IsSupported() const override { return bSupported; }
		virtual FString GetPlatformName() const override { return TEXT("android"); }
		virtual bool HasOsPermission() const override { return bHasPermission; }
		virtual void RequestOsPermission() override { ++PermissionRequests; }
		virtual void RequestToken() override { ++TokenRequests; }
		virtual bool ConsumeLaunchTarget(FString& OutKind, FString& OutTarget) override { return false; }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoPushUnitTest,
	"Dominonline.Push.Unit.NoOpTokenFlowPrefsAndDeepLink",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDominoPushUnitTest::RunTest(const FString& Parameters)
{
	UGameInstance* TestGI = NewObject<UGameInstance>();

	// 1. Default bridge on Windows/Editor is a safe no-op.
	{
		UDominoPushSubsystem* NoOpPush = NewObject<UDominoPushSubsystem>(TestGI);
		TestFalse(TEXT("Windows/Editor bridge is not supported (no-op)"), NoOpPush->IsPlatformSupported());
		TestFalse(TEXT("No OS permission on desktop"), NoOpPush->HasOsPermission());
		NoOpPush->NotifyMatchCompleted();
		TestFalse(TEXT("No permission primer on desktop"), NoOpPush->ShouldShowPermissionPrimer());
	}

	const FString TempDir = FPaths::ProjectSavedDir() / TEXT("TestPush") / FGuid::NewGuid().ToString(EGuidFormats::Digits);
	IFileManager::Get().MakeDirectory(*TempDir, true);
	const FString IniPath = TempDir / TEXT("Push.ini");

	// 2. Permission primer rule + token lifecycle + prefs with mock Android bridge & mock RPC transport.
	TArray<TPair<FString, FString>> RpcLog;
	UDominoPushSubsystem* Push = NewObject<UDominoPushSubsystem>(TestGI);
	TSharedRef<FMockPushPlatformBridge> MockBridge = MakeShared<FMockPushPlatformBridge>();
	Push->InstallTestServices(
		MockBridge,
		IniPath,
		[&RpcLog](const FString& Rpc, const FString& Body) { RpcLog.Emplace(Rpc, Body); });

	// Never prompt on first launch.
	TestFalse(TEXT("No permission primer before first match"), Push->ShouldShowPermissionPrimer());
	TestEqual(TEXT("No OS permission dialog on launch"), MockBridge->PermissionRequests, 0);

	// First completed match triggers our explanation primer (NOT OS dialog directly).
	Push->NotifyMatchCompleted();
	TestTrue(TEXT("Primer shown after first completed match"), Push->ShouldShowPermissionPrimer());
	TestEqual(TEXT("OS dialog not called until user accepts primer"), MockBridge->PermissionRequests, 0);

	// Decline primer -> never re-ask automatically on subsequent matches.
	Push->DeclinePermissionPrimer();
	TestFalse(TEXT("Primer dismissed after decline"), Push->ShouldShowPermissionPrimer());
	TestTrue(TEXT("Declined flag persisted"), Push->WasPermissionDeclined());
	Push->NotifyMatchCompleted();
	TestFalse(TEXT("Never re-prompts automatically after decline"), Push->ShouldShowPermissionPrimer());

	// Settings can still request permission manually.
	Push->RequestPermissionFromSettings();
	TestEqual(TEXT("Settings request invokes OS permission dialog"), MockBridge->PermissionRequests, 1);

	// Token flow: login requests token -> token received -> register_push_device.
	Push->SimulateAuthStateForTest(EDominonlineAuthState::Ready, TEXT("user-uuid-1"));
	TestEqual(TEXT("Login requested FCM token"), MockBridge->TokenRequests, 1);

	Push->HandlePlatformTokenReceived(TEXT("fcm-token-abc"));
	TestEqual(TEXT("register_push_device called once"), RpcLog.Num(), 1);
	TestEqual(TEXT("RPC name is register_push_device"), RpcLog[0].Key, FString(TEXT("register_push_device")));
	TestTrue(TEXT("Payload has p_token"), RpcLog[0].Value.Contains(TEXT("\"p_token\":\"fcm-token-abc\"")));
	TestTrue(TEXT("Payload has p_platform"), RpcLog[0].Value.Contains(TEXT("\"p_platform\":\"android\"")));
	TestTrue(TEXT("Payload has p_locale"), RpcLog[0].Value.Contains(TEXT("\"p_locale\":")));

	// Duplicate token is deduplicated.
	Push->HandlePlatformTokenReceived(TEXT("fcm-token-abc"));
	TestEqual(TEXT("Duplicate token does not re-send"), RpcLog.Num(), 1);

	// Token refresh re-registers.
	Push->HandlePlatformTokenReceived(TEXT("fcm-token-xyz"));
	TestEqual(TEXT("Refreshed token re-registers"), RpcLog.Num(), 2);
	TestTrue(TEXT("New token in payload"), RpcLog[1].Value.Contains(TEXT("\"p_token\":\"fcm-token-xyz\"")));

	// Preferences toggle sends set_push_prefs.
	Push->ToggleDailyPref();
	TestEqual(TEXT("set_push_prefs sent"), RpcLog.Num(), 3);
	TestEqual(TEXT("RPC name is set_push_prefs"), RpcLog[2].Key, FString(TEXT("set_push_prefs")));
	TestEqual(TEXT("Exact prefs JSON"), RpcLog[2].Value, FString(TEXT("{\"p_friends\":true,\"p_tournaments\":true,\"p_daily\":false}")));

	// Logout calls unregister_push_device with active token.
	Push->SimulateBeforeLogoutForTest();
	TestEqual(TEXT("unregister_push_device sent on logout"), RpcLog.Num(), 4);
	TestEqual(TEXT("RPC name is unregister_push_device"), RpcLog[3].Key, FString(TEXT("unregister_push_device")));
	TestEqual(TEXT("Unregister payload"), RpcLog[3].Value, FString(TEXT("{\"p_token\":\"fcm-token-xyz\"}")));

	// 3. Deep link parser tests.
	{
		const FDominoPushDeepLink TLink = FDominoPushDeepLink::Parse(TEXT("tournament_start"), TEXT("tournament:tour-99_a"));
		TestTrue(TEXT("Tournament link valid"), TLink.IsValid());
		TestEqual(TEXT("Tournament kind"), TLink.Kind, EDominoPushTargetKind::Tournament);
		TestEqual(TEXT("Tournament ID"), TLink.TargetId, FString(TEXT("tour-99_a")));

		const FDominoPushDeepLink RLink = FDominoPushDeepLink::Parse(TEXT("friend_invite"), TEXT("room:abc-123"));
		TestTrue(TEXT("Room link valid"), RLink.IsValid());
		TestEqual(TEXT("Room kind"), RLink.Kind, EDominoPushTargetKind::Room);
		TestEqual(TEXT("Room ID"), RLink.TargetId, FString(TEXT("abc-123")));

		const FDominoPushDeepLink DLink = FDominoPushDeepLink::Parse(TEXT("daily_reminder"), TEXT("daily"));
		TestTrue(TEXT("Daily link valid"), DLink.IsValid());
		TestEqual(TEXT("Daily kind"), DLink.Kind, EDominoPushTargetKind::Daily);

		TestFalse(TEXT("Empty target rejected"), FDominoPushDeepLink::Parse(TEXT(""), TEXT("")).IsValid());
		TestFalse(TEXT("Unknown prefix rejected"), FDominoPushDeepLink::Parse(TEXT(""), TEXT("admin:123")).IsValid());
		TestFalse(TEXT("Missing ID rejected"), FDominoPushDeepLink::Parse(TEXT(""), TEXT("room:")).IsValid());
		TestFalse(TEXT("Unsafe chars rejected"), FDominoPushDeepLink::Parse(TEXT(""), TEXT("room:../evil")).IsValid());
	}

	if (GConfig)
	{
		GConfig->UnloadFile(IniPath);
	}
	IFileManager::Get().DeleteDirectory(*TempDir, false, true);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
