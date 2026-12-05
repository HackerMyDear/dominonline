// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominonlineAccountTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominoPushSubsystem.generated.h"

class UDominonlineAccountSubsystem;

UENUM(BlueprintType)
enum class EDominoPushTargetKind : uint8
{
	None = 0,
	Tournament,
	Room,
	Daily,
	/** Shared table link: TargetId is the 32-hex cloud room id. */
	Table,
};

struct DOMINONLINE_API FDominoPushDeepLink
{
	EDominoPushTargetKind Kind = EDominoPushTargetKind::None;
	FString NotificationKind;
	FString TargetId;

	bool IsValid() const { return Kind != EDominoPushTargetKind::None; }

	/** Parses FCM data payload target: "tournament:<id>" | "room:<id>" | "daily". */
	static FDominoPushDeepLink Parse(const FString& InKind, const FString& InTarget);
};

struct DOMINONLINE_API FDominoPushPreferences
{
	bool bFriends = true;
	bool bTournaments = true;
	bool bDaily = true;
};

class DOMINONLINE_API IDominoPushPlatformBridge
{
public:
	virtual ~IDominoPushPlatformBridge() = default;
	virtual bool IsSupported() const = 0;
	virtual FString GetPlatformName() const = 0;
	virtual bool HasOsPermission() const = 0;
	virtual void RequestOsPermission() = 0;
	virtual void RequestToken() = 0;
	virtual bool ConsumeLaunchTarget(FString& OutKind, FString& OutTarget) = 0;
};

using FDominoPushRpcSender = TFunction<void(const FString& /*RpcName*/, const FString& /*JsonBody*/)>;

DECLARE_MULTICAST_DELEGATE(FDominoPushPermissionPrimerRequested);
DECLARE_MULTICAST_DELEGATE_OneParam(FDominoPushDeepLinkReceived, const FDominoPushDeepLink&);

/**
 * Wave 4 (G15) Push notification client following Contract B.
 * Active on Android (FCM via DominoFirebase_Android.xml); safe no-op on Windows and iOS.
 */
UCLASS()
class DOMINONLINE_API UDominoPushSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	bool IsFeatureEnabled() const;
	bool IsPlatformSupported() const;
	bool HasOsPermission() const;
	bool ShouldShowPermissionPrimer() const { return bPendingPermissionPrimer; }
	bool WasPermissionPromptShown() const { return bPermissionPromptShown; }
	bool WasPermissionDeclined() const { return bPermissionDeclined; }

	/** Called when any match finishes; triggers Android 13+ permission primer once after the first finished match. */
	void NotifyMatchCompleted();
	void AcceptPermissionPrimer();
	void DeclinePermissionPrimer();
	void RequestPermissionFromSettings();

	const FDominoPushPreferences& GetPreferences() const { return Prefs; }
	void SetPreferences(const FDominoPushPreferences& NewPrefs);
	void ToggleFriendsPref();
	void ToggleTournamentsPref();
	void ToggleDailyPref();

	const FString& GetCurrentToken() const { return CurrentToken; }
	const FString& GetLastRegisteredToken() const { return LastRegisteredToken; }

	/** Platform / JNI callbacks (always safe to call on GameThread). */
	void HandlePlatformTokenReceived(const FString& Token);
	void HandlePlatformPermissionResult(bool bGranted);
	void HandlePlatformNotificationTapped(const FString& Kind, const FString& Target);

	/** Consumes a pending notification tap deep link if one arrived before UI was ready. */
	bool ConsumePendingDeepLink(FDominoPushDeepLink& OutLink);

	/** Builds Contract B JSON bodies (public for deterministic verification). */
	static FString BuildRegisterDeviceBody(const FString& Token, const FString& Platform, const FString& Locale);
	static FString BuildUnregisterDeviceBody(const FString& Token);
	static FString BuildSetPrefsBody(const FDominoPushPreferences& InPrefs);

	FDominoPushPermissionPrimerRequested OnPermissionPrimerRequested;
	FDominoPushDeepLinkReceived OnDeepLinkReceived;

#if WITH_DEV_AUTOMATION_TESTS
	void InstallTestServices(
		TSharedRef<IDominoPushPlatformBridge> InBridge,
		const FString& InConfigPath,
		FDominoPushRpcSender InRpcSender);
	void SimulateAuthStateForTest(EDominonlineAuthState NewState, const FString& UserId);
	void SimulateBeforeLogoutForTest();
#endif

private:
	TSharedPtr<IDominoPushPlatformBridge> Bridge;
	FString ConfigPath;
	FDominoPushPreferences Prefs;

	int32 CompletedMatchCount = 0;
	bool bPermissionPromptShown = false;
	bool bPermissionDeclined = false;
	bool bPendingPermissionPrimer = false;

	FString CurrentToken;
	FString LastRegisteredToken;
	FString LastRegisteredUserId;
	FString LastRegisteredLocale;

	FDominoPushDeepLink PendingDeepLink;
	FDelegateHandle BeforeLogoutHandle;

#if WITH_DEV_AUTOMATION_TESTS
	FDominoPushRpcSender TestRpcSender;
	bool bTestLoggedIn = false;
	FString TestUserId;
#endif

	void LoadLocalState();
	void SaveLocalState() const;
	void SyncTokenIfLoggedIn();
	void UnregisterCurrentToken();
	/** Done(true) on a 2xx reply; Done(false) on any failure or when nothing could be sent. */
	void SendRpc(const FString& RpcName, const FString& JsonBody, TFunction<void(bool)> Done = nullptr);
	bool IsAccountLoggedIn(FString& OutUserId) const;
	UFUNCTION() void HandleAuthStateChanged(EDominonlineAuthState NewState);
	void HandleBeforeLogout();
};
