// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * Lightweight Firebase Crashlytics + Analytics bridge.
 * Active on Android via JNI (DominoFirebase_Android.xml); safe no-op on desktop/editor.
 * Privacy rules:
 *  - UserId accepts only a canonical Supabase UUID (never email, display name, or tokens).
 *  - Analytics collection stays OFF until UMP consent is granted via SetAnalyticsConsent(true).
 */
namespace DominoTelemetry
{
	/** Sets opaque Supabase UUID on Crashlytics/Analytics, or clears it when empty. Rejects non-UUID strings (no PII). */
	DOMINONLINE_API bool SetUserId(const FString& SupabaseUserId);

	/** Logs a sanitized breadcrumb to Crashlytics (venue load, online connect, match lifecycle, errors). */
	DOMINONLINE_API void Log(const FString& Breadcrumb);

	/** Records a non-fatal server/transport error in Crashlytics. */
	DOMINONLINE_API void RecordNonFatal(const FString& Code, const FString& Message);

	/** Analytics: match_start (mode). */
	DOMINONLINE_API void LogMatchStart(const FString& Mode);

	/** Analytics: match_end (mode, won). */
	DOMINONLINE_API void LogMatchEnd(const FString& Mode, bool bWon);

	DOMINONLINE_API void LogVariantStart(const FString& Mode);
	DOMINONLINE_API void LogVariantEnd(const FString& Mode);

	/** Analytics: coin_claim (source, coins). */
	DOMINONLINE_API void LogCoinClaim(const FString& Source, int64 Coins);

	/** Analytics: online_join_failed (reason). */
	DOMINONLINE_API void LogOnlineJoinFailed(const FString& Reason);

	/** Analytics: tutorial_start. */
	DOMINONLINE_API void LogTutorialStart();

	/** Analytics: tutorial_step (step). */
	DOMINONLINE_API void LogTutorialStep(int32 Step);

	/** Analytics: tutorial_complete. */
	DOMINONLINE_API void LogTutorialComplete();

	/** Analytics: tutorial_skip (step). */
	DOMINONLINE_API void LogTutorialSkip(int32 Step = INDEX_NONE);

	/** Analytics: quickplay_start. */
	DOMINONLINE_API void LogQuickPlayStart();

	/** Analytics: quickplay_matched (waited_s, bots). */
	DOMINONLINE_API void LogQuickPlayMatched(int32 WaitedSeconds, int32 BotCount);

	/** Analytics: quickplay_cancel (waited_s). */
	DOMINONLINE_API void LogQuickPlayCancel(int32 WaitedSeconds);

	/** Syncs AdMob UMP consent state to Firebase Analytics (analytics/ad_storage/ad_user_data/ad_personalization). */
	DOMINONLINE_API void SetAnalyticsConsent(bool bAllowed);

	/** True only on Android where the Firebase bridge is compiled in. */
	DOMINONLINE_API bool IsPlatformSupported();

	/** Validates canonical UUID format (used to prevent accidental PII in SetUserId). */
	DOMINONLINE_API bool IsValidUserId(const FString& Candidate);

	/** Sanitizes a breadcrumb/error string (strips newlines, clamps length). */
	DOMINONLINE_API FString SanitizeText(const FString& Input, int32 MaxLen = 256);

#if WITH_DEV_AUTOMATION_TESTS
	struct FTestSnapshot
	{
		FString LastUserId;
		TArray<FString> Breadcrumbs;
		TArray<FString> NonFatals;
		TArray<FString> Events;
		bool bAnalyticsConsent = false;
	};
	DOMINONLINE_API void ResetForTest();
	DOMINONLINE_API const FTestSnapshot& GetSnapshotForTest();
#endif
}
