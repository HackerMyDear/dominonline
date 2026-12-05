// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPushSubsystem.h"

#include "Async/Async.h"
#include "Containers/Ticker.h"
#include "DominonlineAccountServices.h"
#include "DominonlineAccountSubsystem.h"
#include "DominoText.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"

#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#endif

namespace
{
	TAutoConsoleVariable<int32> CVarDomPush(
		TEXT("dom.Push"),
		1,
		TEXT("Enable Push Notifications client feature (1=on, 0=off). No-op on Windows and iOS."),
		ECVF_Default);

	const TCHAR* PushConfigSection = TEXT("Dominonline.Push");

	TWeakObjectPtr<UDominoPushSubsystem> GActivePushSubsystem;

	/** Safe no-op bridge for Windows, Editor, and iOS. */
	class FDominoNullPushPlatformBridge final : public IDominoPushPlatformBridge
	{
	public:
		virtual bool IsSupported() const override { return false; }
		virtual FString GetPlatformName() const override
		{
#if PLATFORM_IOS
			return TEXT("ios");
#else
			return TEXT("windows");
#endif
		}
		virtual bool HasOsPermission() const override { return false; }
		virtual void RequestOsPermission() override {}
		virtual void RequestToken() override {}
		virtual bool ConsumeLaunchTarget(FString& OutKind, FString& OutTarget) override
		{
			OutKind.Empty();
			OutTarget.Empty();
			return false;
		}
	};

#if PLATFORM_ANDROID
	class FDominoAndroidPushPlatformBridge final : public IDominoPushPlatformBridge
	{
	public:
		virtual bool IsSupported() const override { return true; }
		virtual FString GetPlatformName() const override { return TEXT("android"); }

		virtual bool HasOsPermission() const override
		{
			JNIEnv* Env = FAndroidApplication::GetJavaEnv();
			if (!Env) return false;
			jmethodID Method = FJavaWrapper::FindMethod(
				Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_DominonlinePushHasPermission", "()Z", true);
			if (!Method) return false;
			return FJavaWrapper::CallBooleanMethod(Env, FJavaWrapper::GameActivityThis, Method) == JNI_TRUE;
		}

		virtual void RequestOsPermission() override
		{
			JNIEnv* Env = FAndroidApplication::GetJavaEnv();
			if (!Env) return;
			if (jmethodID Method = FJavaWrapper::FindMethod(
				Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_DominonlinePushRequestPermission", "()V", true))
			{
				FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method);
			}
		}

		virtual void RequestToken() override
		{
			JNIEnv* Env = FAndroidApplication::GetJavaEnv();
			if (!Env) return;
			if (jmethodID Method = FJavaWrapper::FindMethod(
				Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_DominonlinePushRequestToken", "()V", true))
			{
				FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method);
			}
		}

		virtual bool ConsumeLaunchTarget(FString& OutKind, FString& OutTarget) override
		{
			OutKind.Empty();
			OutTarget.Empty();
			JNIEnv* Env = FAndroidApplication::GetJavaEnv();
			if (!Env) return false;
			jmethodID Method = FJavaWrapper::FindMethod(
				Env,
				FJavaWrapper::GameActivityClassID,
				"AndroidThunkJava_DominonlinePushConsumeLaunchTarget",
				"()Ljava/lang/String;",
				true);
			if (!Method) return false;
			jstring JPacked = static_cast<jstring>(FJavaWrapper::CallObjectMethod(Env, FJavaWrapper::GameActivityThis, Method));
			if (!JPacked) return false;
			const FString Packed = FJavaHelper::FStringFromLocalRef(Env, JPacked);
			if (Packed.IsEmpty()) return false;
			if (!Packed.Split(TEXT("|"), &OutKind, &OutTarget))
			{
				OutTarget = Packed;
			}
			return !OutTarget.IsEmpty();
		}
	};
#endif

	bool IsSafeTargetId(const FString& Id)
	{
		if (Id.IsEmpty() || Id.Len() > 128)
		{
			return false;
		}
		for (const TCHAR Ch : Id)
		{
			const bool bOk = (Ch >= TEXT('a') && Ch <= TEXT('z'))
				|| (Ch >= TEXT('A') && Ch <= TEXT('Z'))
				|| (Ch >= TEXT('0') && Ch <= TEXT('9'))
				|| Ch == TEXT('-') || Ch == TEXT('_');
			if (!bOk)
			{
				return false;
			}
		}
		return true;
	}
}

#if PLATFORM_ANDROID
extern "C" JNIEXPORT void JNICALL Java_com_epicgames_unreal_GameActivity_nativeOnDominonlinePushToken(
	JNIEnv* Env, jobject, jstring JToken)
{
	const FString Token = FJavaHelper::FStringFromParam(Env, JToken);
	AsyncTask(ENamedThreads::GameThread, [Token]()
	{
		if (UDominoPushSubsystem* Sub = GActivePushSubsystem.Get())
		{
			Sub->HandlePlatformTokenReceived(Token);
		}
	});
}

extern "C" JNIEXPORT void JNICALL Java_com_epicgames_unreal_GameActivity_nativeOnDominonlinePushPermissionResult(
	JNIEnv*, jobject, jboolean JGranted)
{
	const bool bGranted = (JGranted == JNI_TRUE);
	AsyncTask(ENamedThreads::GameThread, [bGranted]()
	{
		if (UDominoPushSubsystem* Sub = GActivePushSubsystem.Get())
		{
			Sub->HandlePlatformPermissionResult(bGranted);
		}
	});
}

extern "C" JNIEXPORT void JNICALL Java_com_epicgames_unreal_GameActivity_nativeOnDominonlinePushTarget(
	JNIEnv* Env, jobject, jstring JKind, jstring JTarget)
{
	const FString Kind = FJavaHelper::FStringFromParam(Env, JKind);
	const FString Target = FJavaHelper::FStringFromParam(Env, JTarget);
	AsyncTask(ENamedThreads::GameThread, [Kind, Target]()
	{
		if (UDominoPushSubsystem* Sub = GActivePushSubsystem.Get())
		{
			Sub->HandlePlatformNotificationTapped(Kind, Target);
		}
	});
}
#endif

FDominoPushDeepLink FDominoPushDeepLink::Parse(const FString& InKind, const FString& InTarget)
{
	FDominoPushDeepLink Out;
	const FString Trimmed = InTarget.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return Out;
	}

	Out.NotificationKind = InKind.TrimStartAndEnd();
	if (Trimmed == TEXT("daily"))
	{
		Out.Kind = EDominoPushTargetKind::Daily;
		return Out;
	}

	FString Prefix, Id;
	if (!Trimmed.Split(TEXT(":"), &Prefix, &Id) || !IsSafeTargetId(Id))
	{
		return FDominoPushDeepLink{};
	}

	if (Prefix == TEXT("table"))
	{
		// Only a well-formed cloud room id; the join itself is authorized by the Worker.
		if (Id.Len() != 32) return FDominoPushDeepLink{};
		for (const TCHAR Ch : Id)
			if (!((Ch >= TEXT('0') && Ch <= TEXT('9')) || (Ch >= TEXT('a') && Ch <= TEXT('f')))) return FDominoPushDeepLink{};
		Out.Kind = EDominoPushTargetKind::Table;
		Out.TargetId = Id;
		return Out;
	}
	if (Prefix == TEXT("tournament"))
	{
		Out.Kind = EDominoPushTargetKind::Tournament;
		Out.TargetId = Id;
		return Out;
	}
	// "match_invite:<invite id>" (and the older "match:<id>") is a friends-vs-bots invite; it opens
	// the same invite flow as a room invite.
	if (Prefix == TEXT("room") || Prefix == TEXT("match") || Prefix == TEXT("match_invite"))
	{
		Out.Kind = EDominoPushTargetKind::Room;
		Out.TargetId = Id;
		return Out;
	}

	return FDominoPushDeepLink{};
}

void UDominoPushSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ConfigPath = GGameUserSettingsIni;
#if PLATFORM_ANDROID
	Bridge = MakeShared<FDominoAndroidPushPlatformBridge>();
#else
	Bridge = MakeShared<FDominoNullPushPlatformBridge>();
#endif
	GActivePushSubsystem = this;
	LoadLocalState();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UDominonlineAccountSubsystem* Account = GI->GetSubsystem<UDominonlineAccountSubsystem>())
		{
			Account->OnAuthStateChanged.AddDynamic(this, &UDominoPushSubsystem::HandleAuthStateChanged);
			BeforeLogoutHandle = Account->OnBeforeLogout.AddUObject(this, &UDominoPushSubsystem::HandleBeforeLogout);
			if (Account->IsReady())
			{
				HandleAuthStateChanged(EDominonlineAuthState::Ready);
			}
		}
	}

	// Check if launched via notification tap (no permission prompt on first launch!).
	if (IsFeatureEnabled() && Bridge.IsValid() && Bridge->IsSupported())
	{
		FString LaunchKind, LaunchTarget;
		if (Bridge->ConsumeLaunchTarget(LaunchKind, LaunchTarget))
		{
			HandlePlatformNotificationTapped(LaunchKind, LaunchTarget);
		}
	}
}

void UDominoPushSubsystem::Deinitialize()
{
	if (GActivePushSubsystem.Get() == this)
	{
		GActivePushSubsystem.Reset();
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UDominonlineAccountSubsystem* Account = GI->GetSubsystem<UDominonlineAccountSubsystem>())
		{
			Account->OnAuthStateChanged.RemoveDynamic(this, &UDominoPushSubsystem::HandleAuthStateChanged);
			if (BeforeLogoutHandle.IsValid())
			{
				Account->OnBeforeLogout.Remove(BeforeLogoutHandle);
				BeforeLogoutHandle.Reset();
			}
		}
	}
	Super::Deinitialize();
}

bool UDominoPushSubsystem::IsFeatureEnabled() const
{
	return CVarDomPush.GetValueOnAnyThread() != 0;
}

bool UDominoPushSubsystem::IsPlatformSupported() const
{
	return Bridge.IsValid() && Bridge->IsSupported();
}

bool UDominoPushSubsystem::HasOsPermission() const
{
	return Bridge.IsValid() && Bridge->IsSupported() && Bridge->HasOsPermission();
}

void UDominoPushSubsystem::NotifyMatchCompleted()
{
	++CompletedMatchCount;
	SaveLocalState();

	if (!IsFeatureEnabled() || !IsPlatformSupported())
	{
		return;
	}
	// Never re-ask after shown/declined; never ask if already granted.
	if (bPermissionPromptShown || bPermissionDeclined || HasOsPermission())
	{
		return;
	}

	bPendingPermissionPrimer = true;
	OnPermissionPrimerRequested.Broadcast();
}

void UDominoPushSubsystem::AcceptPermissionPrimer()
{
	bPendingPermissionPrimer = false;
	bPermissionPromptShown = true;
	SaveLocalState();

	if (IsFeatureEnabled() && Bridge.IsValid() && Bridge->IsSupported())
	{
		Bridge->RequestOsPermission();
	}
}

void UDominoPushSubsystem::DeclinePermissionPrimer()
{
	bPendingPermissionPrimer = false;
	bPermissionPromptShown = true;
	bPermissionDeclined = true;
	SaveLocalState();
}

void UDominoPushSubsystem::RequestPermissionFromSettings()
{
	if (!IsFeatureEnabled() || !Bridge.IsValid() || !Bridge->IsSupported())
	{
		return;
	}
	bPendingPermissionPrimer = false;
	bPermissionPromptShown = true;
	SaveLocalState();
	Bridge->RequestOsPermission();
}

void UDominoPushSubsystem::SetPreferences(const FDominoPushPreferences& NewPrefs)
{
	Prefs = NewPrefs;
	SaveLocalState();

	if (!IsFeatureEnabled())
	{
		return;
	}
	FString UserId;
	if (IsAccountLoggedIn(UserId))
	{
		SendRpc(TEXT("set_push_prefs"), BuildSetPrefsBody(Prefs));
	}
}

void UDominoPushSubsystem::ToggleFriendsPref()
{
	FDominoPushPreferences Next = Prefs;
	Next.bFriends = !Next.bFriends;
	SetPreferences(Next);
}

void UDominoPushSubsystem::ToggleTournamentsPref()
{
	FDominoPushPreferences Next = Prefs;
	Next.bTournaments = !Next.bTournaments;
	SetPreferences(Next);
}

void UDominoPushSubsystem::ToggleDailyPref()
{
	FDominoPushPreferences Next = Prefs;
	Next.bDaily = !Next.bDaily;
	SetPreferences(Next);
}

void UDominoPushSubsystem::HandlePlatformTokenReceived(const FString& Token)
{
	const FString Clean = Token.TrimStartAndEnd();
	if (Clean.IsEmpty())
	{
		return;
	}
	CurrentToken = Clean;
	SyncTokenIfLoggedIn();
}

void UDominoPushSubsystem::HandlePlatformPermissionResult(bool bGranted)
{
	bPendingPermissionPrimer = false;
	bPermissionPromptShown = true;
	if (!bGranted)
	{
		bPermissionDeclined = true;
	}
	SaveLocalState();

	if (bGranted && IsFeatureEnabled() && Bridge.IsValid() && Bridge->IsSupported())
	{
		Bridge->RequestToken();
	}
}

void UDominoPushSubsystem::HandlePlatformNotificationTapped(const FString& Kind, const FString& Target)
{
	const FDominoPushDeepLink Link = FDominoPushDeepLink::Parse(Kind, Target);
	if (!Link.IsValid())
	{
		return;
	}
	PendingDeepLink = Link;
	OnDeepLinkReceived.Broadcast(Link);
}

bool UDominoPushSubsystem::ConsumePendingDeepLink(FDominoPushDeepLink& OutLink)
{
	if (!PendingDeepLink.IsValid())
	{
		return false;
	}
	OutLink = PendingDeepLink;
	PendingDeepLink = FDominoPushDeepLink{};
	return true;
}

FString UDominoPushSubsystem::BuildRegisterDeviceBody(const FString& Token, const FString& Platform, const FString& Locale)
{
	return FString::Printf(
		TEXT("{\"p_token\":\"%s\",\"p_platform\":\"%s\",\"p_locale\":\"%s\"}"),
		*Token.ReplaceCharWithEscapedChar(),
		*Platform.ReplaceCharWithEscapedChar(),
		*Locale.ReplaceCharWithEscapedChar());
}

FString UDominoPushSubsystem::BuildUnregisterDeviceBody(const FString& Token)
{
	return FString::Printf(
		TEXT("{\"p_token\":\"%s\"}"),
		*Token.ReplaceCharWithEscapedChar());
}

FString UDominoPushSubsystem::BuildSetPrefsBody(const FDominoPushPreferences& InPrefs)
{
	return FString::Printf(
		TEXT("{\"p_friends\":%s,\"p_tournaments\":%s,\"p_daily\":%s}"),
		InPrefs.bFriends ? TEXT("true") : TEXT("false"),
		InPrefs.bTournaments ? TEXT("true") : TEXT("false"),
		InPrefs.bDaily ? TEXT("true") : TEXT("false"));
}

void UDominoPushSubsystem::LoadLocalState()
{
	if (!GConfig || ConfigPath.IsEmpty())
	{
		return;
	}
	const FString NormalizedPath = FConfigCacheIni::NormalizeConfigIniPath(ConfigPath);
	GConfig->GetInt(PushConfigSection, TEXT("CompletedMatchCount"), CompletedMatchCount, NormalizedPath);
	GConfig->GetBool(PushConfigSection, TEXT("PermissionPromptShown"), bPermissionPromptShown, NormalizedPath);
	GConfig->GetBool(PushConfigSection, TEXT("PermissionDeclined"), bPermissionDeclined, NormalizedPath);
	GConfig->GetBool(PushConfigSection, TEXT("PrefFriends"), Prefs.bFriends, NormalizedPath);
	GConfig->GetBool(PushConfigSection, TEXT("PrefTournaments"), Prefs.bTournaments, NormalizedPath);
	GConfig->GetBool(PushConfigSection, TEXT("PrefDaily"), Prefs.bDaily, NormalizedPath);
}

void UDominoPushSubsystem::SaveLocalState() const
{
	if (!GConfig || ConfigPath.IsEmpty())
	{
		return;
	}
	const FString NormalizedPath = FConfigCacheIni::NormalizeConfigIniPath(ConfigPath);
	GConfig->SetInt(PushConfigSection, TEXT("CompletedMatchCount"), CompletedMatchCount, NormalizedPath);
	GConfig->SetBool(PushConfigSection, TEXT("PermissionPromptShown"), bPermissionPromptShown, NormalizedPath);
	GConfig->SetBool(PushConfigSection, TEXT("PermissionDeclined"), bPermissionDeclined, NormalizedPath);
	GConfig->SetBool(PushConfigSection, TEXT("PrefFriends"), Prefs.bFriends, NormalizedPath);
	GConfig->SetBool(PushConfigSection, TEXT("PrefTournaments"), Prefs.bTournaments, NormalizedPath);
	GConfig->SetBool(PushConfigSection, TEXT("PrefDaily"), Prefs.bDaily, NormalizedPath);
	GConfig->Flush(false, NormalizedPath);
}

bool UDominoPushSubsystem::IsAccountLoggedIn(FString& OutUserId) const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (TestRpcSender)
	{
		OutUserId = TestUserId;
		return bTestLoggedIn;
	}
#endif
	const UGameInstance* GI = GetGameInstance();
	const UDominonlineAccountSubsystem* Account = GI ? GI->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
	if (!Account || !Account->IsReady())
	{
		return false;
	}
	OutUserId = Account->GetProfile().UserId;
	return !OutUserId.IsEmpty();
}

void UDominoPushSubsystem::SyncTokenIfLoggedIn()
{
	if (!IsFeatureEnabled() || !IsPlatformSupported() || CurrentToken.IsEmpty())
	{
		return;
	}
	FString UserId;
	if (!IsAccountLoggedIn(UserId))
	{
		return;
	}
	const FString Locale = DominoText::GetLanguage();
	if (LastRegisteredToken == CurrentToken && LastRegisteredUserId == UserId && LastRegisteredLocale == Locale)
	{
		return;
	}

	const FString Platform = Bridge.IsValid() ? Bridge->GetPlatformName() : TEXT("android");
	LastRegisteredToken = CurrentToken;
	LastRegisteredUserId = UserId;
	LastRegisteredLocale = Locale;
	// A failed registration (network blip, token refresh) must not leave this phone without
	// invites for the whole session: forget the attempt and try again in 30 seconds.
	const TWeakObjectPtr<UDominoPushSubsystem> Weak(this);
	const FString Attempted = CurrentToken;
	SendRpc(TEXT("register_push_device"), BuildRegisterDeviceBody(CurrentToken, Platform, Locale), [Weak, Attempted](bool bOk)
	{
		if (bOk || !Weak.IsValid() || Weak->LastRegisteredToken != Attempted) return;
		Weak->LastRegisteredToken.Empty();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak](float)
		{
			if (Weak.IsValid()) Weak->SyncTokenIfLoggedIn();
			return false;
		}), 30.f);
	});
}

void UDominoPushSubsystem::UnregisterCurrentToken()
{
	if (!IsFeatureEnabled() || LastRegisteredToken.IsEmpty())
	{
		return;
	}
	const FString TokenToRemove = LastRegisteredToken;
	LastRegisteredToken.Empty();
	LastRegisteredUserId.Empty();
	LastRegisteredLocale.Empty();
	SendRpc(TEXT("unregister_push_device"), BuildUnregisterDeviceBody(TokenToRemove));
}

void UDominoPushSubsystem::SendRpc(const FString& RpcName, const FString& JsonBody, TFunction<void(bool)> Done)
{
#if WITH_DEV_AUTOMATION_TESTS
	if (TestRpcSender)
	{
		TestRpcSender(RpcName, JsonBody);
		if (Done) Done(true);
		return;
	}
#endif
	UGameInstance* GI = GetGameInstance();
	UDominonlineAccountSubsystem* Account = GI ? GI->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
	if (!Account || !Account->IsReady())
	{
		if (Done) Done(false);
		return;
	}

	EDominonlineAccountRequest Kind = EDominonlineAccountRequest::PushRegisterDevice;
	if (RpcName == TEXT("unregister_push_device"))
	{
		Kind = EDominonlineAccountRequest::PushUnregisterDevice;
	}
	else if (RpcName == TEXT("set_push_prefs"))
	{
		Kind = EDominonlineAccountRequest::PushSetPrefs;
	}

	Account->SendPushRequest(Kind, JsonBody, [Done = MoveTemp(Done)](const FDominonlineHttpResult& Result)
	{
		if (Done) Done(Result.bConnected && Result.Status >= 200 && Result.Status < 300);
	});
}

void UDominoPushSubsystem::HandleAuthStateChanged(EDominonlineAuthState NewState)
{
	if (!IsFeatureEnabled() || !IsPlatformSupported())
	{
		return;
	}

	if (NewState == EDominonlineAuthState::Ready)
	{
		if (CurrentToken.IsEmpty() && Bridge.IsValid())
		{
			Bridge->RequestToken();
		}
		else
		{
			SyncTokenIfLoggedIn();
		}
	}
	else if (NewState == EDominonlineAuthState::Unauthenticated)
	{
		LastRegisteredToken.Empty();
		LastRegisteredUserId.Empty();
		LastRegisteredLocale.Empty();
	}
}

void UDominoPushSubsystem::HandleBeforeLogout()
{
	UnregisterCurrentToken();
}

#if WITH_DEV_AUTOMATION_TESTS
void UDominoPushSubsystem::InstallTestServices(
	TSharedRef<IDominoPushPlatformBridge> InBridge,
	const FString& InConfigPath,
	FDominoPushRpcSender InRpcSender)
{
	Bridge = InBridge;
	ConfigPath = InConfigPath;
	TestRpcSender = MoveTemp(InRpcSender);
	CompletedMatchCount = 0;
	bPermissionPromptShown = false;
	bPermissionDeclined = false;
	bPendingPermissionPrimer = false;
	CurrentToken.Empty();
	LastRegisteredToken.Empty();
	LastRegisteredUserId.Empty();
	LastRegisteredLocale.Empty();
	Prefs = FDominoPushPreferences{};
	LoadLocalState();
}

void UDominoPushSubsystem::SimulateAuthStateForTest(EDominonlineAuthState NewState, const FString& UserId)
{
	bTestLoggedIn = (NewState == EDominonlineAuthState::Ready);
	TestUserId = bTestLoggedIn ? UserId : FString();
	HandleAuthStateChanged(NewState);
}

void UDominoPushSubsystem::SimulateBeforeLogoutForTest()
{
	HandleBeforeLogout();
	bTestLoggedIn = false;
	TestUserId.Empty();
}
#endif
