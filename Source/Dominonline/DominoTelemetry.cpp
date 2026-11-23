// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoTelemetry.h"

#include "HAL/IConsoleManager.h"
#include "Misc/Guid.h"

#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#endif

namespace DominoTelemetry
{
namespace
{
#if WITH_DEV_AUTOMATION_TESTS
	FTestSnapshot& TestState()
	{
		static FTestSnapshot Snapshot;
		return Snapshot;
	}
#endif

#if PLATFORM_ANDROID
	void CallJavaVoid(const char* MethodName)
	{
		JNIEnv* Env = FAndroidApplication::GetJavaEnv();
		if (!Env) return;
		if (jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, MethodName, "()V", true))
		{
			FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method);
		}
	}

	void CallJavaBool(const char* MethodName, bool Value)
	{
		JNIEnv* Env = FAndroidApplication::GetJavaEnv();
		if (!Env) return;
		if (jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, MethodName, "(Z)V", true))
		{
			FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method, static_cast<jboolean>(Value));
		}
	}

	void CallJavaString1(const char* MethodName, const FString& A)
	{
		JNIEnv* Env = FAndroidApplication::GetJavaEnv();
		if (!Env) return;
		jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, MethodName, "(Ljava/lang/String;)V", true);
		if (!Method) return;
		jstring JA = Env->NewStringUTF(TCHAR_TO_UTF8(*A));
		FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method, JA);
		Env->DeleteLocalRef(JA);
	}

	void CallJavaString2(const char* MethodName, const FString& A, const FString& B)
	{
		JNIEnv* Env = FAndroidApplication::GetJavaEnv();
		if (!Env) return;
		jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, MethodName, "(Ljava/lang/String;Ljava/lang/String;)V", true);
		if (!Method) return;
		jstring JA = Env->NewStringUTF(TCHAR_TO_UTF8(*A));
		jstring JB = Env->NewStringUTF(TCHAR_TO_UTF8(*B));
		FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method, JA, JB);
		Env->DeleteLocalRef(JA);
		Env->DeleteLocalRef(JB);
	}

	void CallJavaEvent(const FString& EventName, const FString& K1, const FString& V1, const FString& K2, const FString& V2)
	{
		JNIEnv* Env = FAndroidApplication::GetJavaEnv();
		if (!Env) return;
		jmethodID Method = FJavaWrapper::FindMethod(
			Env,
			FJavaWrapper::GameActivityClassID,
			"AndroidThunkJava_DominonlineTelemetryLogEvent",
			"(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
			true);
		if (!Method) return;
		jstring JName = Env->NewStringUTF(TCHAR_TO_UTF8(*EventName));
		jstring JK1 = Env->NewStringUTF(TCHAR_TO_UTF8(*K1));
		jstring JV1 = Env->NewStringUTF(TCHAR_TO_UTF8(*V1));
		jstring JK2 = Env->NewStringUTF(TCHAR_TO_UTF8(*K2));
		jstring JV2 = Env->NewStringUTF(TCHAR_TO_UTF8(*V2));
		FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method, JName, JK1, JV1, JK2, JV2);
		Env->DeleteLocalRef(JName);
		Env->DeleteLocalRef(JK1);
		Env->DeleteLocalRef(JV1);
		Env->DeleteLocalRef(JK2);
		Env->DeleteLocalRef(JV2);
	}
#endif

	void SendAnalyticsEvent(const FString& Name, const FString& K1, const FString& V1, const FString& K2 = FString(), const FString& V2 = FString())
	{
		const FString SafeName = SanitizeText(Name, 40);
		const FString SafeV1 = SanitizeText(V1, 64);
		const FString SafeV2 = SanitizeText(V2, 64);
#if WITH_DEV_AUTOMATION_TESTS
		TestState().Events.Add(FString::Printf(TEXT("%s:%s=%s;%s=%s"), *SafeName, *K1, *SafeV1, *K2, *SafeV2));
#endif
#if PLATFORM_ANDROID
		CallJavaEvent(SafeName, K1, SafeV1, K2, SafeV2);
#endif
	}

#if !UE_BUILD_SHIPPING
	FAutoConsoleCommand CmdTelemetryTestCrash(
		TEXT("dom.TelemetryTestCrash"),
		TEXT("Triggers a deliberate Crashlytics test crash on Android (non-Shipping builds only)."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			UE_LOG(LogTemp, Warning, TEXT("DOMINO_TELEMETRY_TEST_CRASH triggered"));
#if PLATFORM_ANDROID
			CallJavaVoid("AndroidThunkJava_DominonlineTelemetryTestCrash");
#endif
		}));
#endif
}

bool IsPlatformSupported()
{
#if PLATFORM_ANDROID
	return true;
#else
	return false;
#endif
}

bool IsValidUserId(const FString& Candidate)
{
	FGuid Parsed;
	return FGuid::ParseExact(Candidate, EGuidFormats::DigitsWithHyphens, Parsed) && Parsed.IsValid();
}

FString SanitizeText(const FString& Input, int32 MaxLen)
{
	FString Out;
	Out.Reserve(FMath::Min(Input.Len(), MaxLen));
	for (const TCHAR Ch : Input)
	{
		if (Out.Len() >= MaxLen) break;
		if (Ch == TEXT('\r') || Ch == TEXT('\n') || Ch == TEXT('\t')) Out.AppendChar(TEXT(' '));
		else if (Ch >= 32) Out.AppendChar(Ch);
	}
	return Out.TrimStartAndEnd();
}

bool SetUserId(const FString& SupabaseUserId)
{
	if (!SupabaseUserId.IsEmpty() && !IsValidUserId(SupabaseUserId))
	{
		// Reject non-UUID strings so emails or display names can never leak into telemetry.
		return false;
	}
	const FString Normalized = SupabaseUserId.ToLower();
#if WITH_DEV_AUTOMATION_TESTS
	TestState().LastUserId = Normalized;
#endif
#if PLATFORM_ANDROID
	CallJavaString1("AndroidThunkJava_DominonlineTelemetrySetUserId", Normalized);
#endif
	return true;
}

void Log(const FString& Breadcrumb)
{
	const FString Safe = SanitizeText(Breadcrumb, 256);
	if (Safe.IsEmpty()) return;
#if WITH_DEV_AUTOMATION_TESTS
	TestState().Breadcrumbs.Add(Safe);
#endif
#if PLATFORM_ANDROID
	CallJavaString1("AndroidThunkJava_DominonlineTelemetryLog", Safe);
#endif
}

void RecordNonFatal(const FString& Code, const FString& Message)
{
	const FString SafeCode = SanitizeText(Code, 64);
	const FString SafeMessage = SanitizeText(Message, 256);
	if (SafeCode.IsEmpty() && SafeMessage.IsEmpty()) return;
#if WITH_DEV_AUTOMATION_TESTS
	TestState().NonFatals.Add(SafeCode + TEXT(":") + SafeMessage);
#endif
#if PLATFORM_ANDROID
	CallJavaString2("AndroidThunkJava_DominonlineTelemetryRecordNonFatal", SafeCode, SafeMessage);
#endif
}

void LogMatchStart(const FString& Mode)
{
	SendAnalyticsEvent(TEXT("match_start"), TEXT("mode"), Mode);
}

void LogMatchEnd(const FString& Mode, bool bWon)
{
	SendAnalyticsEvent(TEXT("match_end"), TEXT("mode"), Mode, TEXT("won"), bWon ? TEXT("true") : TEXT("false"));
}

void LogVariantStart(const FString& Mode)
{
	SendAnalyticsEvent(TEXT("variant_start"), TEXT("mode"), Mode);
}

void LogVariantEnd(const FString& Mode)
{
	SendAnalyticsEvent(TEXT("variant_end"), TEXT("mode"), Mode);
}

void LogCoinClaim(const FString& Source, int64 Coins)
{
	SendAnalyticsEvent(TEXT("coin_claim"), TEXT("source"), Source, TEXT("coins"), FString::Printf(TEXT("%lld"), static_cast<long long>(FMath::Max<int64>(0, Coins))));
}

void LogOnlineJoinFailed(const FString& Reason)
{
	SendAnalyticsEvent(TEXT("online_join_failed"), TEXT("reason"), Reason);
}

void LogTutorialStart()
{
	SendAnalyticsEvent(TEXT("tutorial_start"), FString(), FString());
}

void LogTutorialStep(int32 Step)
{
	SendAnalyticsEvent(TEXT("tutorial_step"), TEXT("step"), FString::FromInt(FMath::Max(0, Step)));
}

void LogTutorialComplete()
{
	SendAnalyticsEvent(TEXT("tutorial_complete"), FString(), FString());
}

void LogTutorialSkip(int32 Step)
{
	if (Step >= 0)
	{
		SendAnalyticsEvent(TEXT("tutorial_skip"), TEXT("step"), FString::FromInt(Step));
	}
	else
	{
		SendAnalyticsEvent(TEXT("tutorial_skip"), FString(), FString());
	}
}

void LogQuickPlayStart()
{
	SendAnalyticsEvent(TEXT("quickplay_start"), FString(), FString());
}

void LogQuickPlayMatched(int32 WaitedSeconds, int32 BotCount)
{
	SendAnalyticsEvent(
		TEXT("quickplay_matched"),
		TEXT("waited_s"),
		FString::FromInt(FMath::Max(0, WaitedSeconds)),
		TEXT("bots"),
		FString::FromInt(FMath::Max(0, BotCount)));
}

void LogQuickPlayCancel(int32 WaitedSeconds)
{
	SendAnalyticsEvent(TEXT("quickplay_cancel"), TEXT("waited_s"), FString::FromInt(FMath::Max(0, WaitedSeconds)));
}

void SetAnalyticsConsent(bool bAllowed)
{
#if WITH_DEV_AUTOMATION_TESTS
	TestState().bAnalyticsConsent = bAllowed;
#endif
#if PLATFORM_ANDROID
	CallJavaBool("AndroidThunkJava_DominonlineTelemetrySetConsent", bAllowed);
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
void ResetForTest()
{
	TestState() = FTestSnapshot{};
}

const FTestSnapshot& GetSnapshotForTest()
{
	return TestState();
}
#endif
}
