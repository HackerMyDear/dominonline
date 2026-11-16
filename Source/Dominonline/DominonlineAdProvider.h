#pragma once

#include "CoreMinimal.h"

/** Ad SDK callbacks. Values match the kinds sent by DominonlineAds_Android.xml; keep them in step. */
enum class EDominonlineAdEvent : uint8
{
	Ready = 0,
	RewardedLoaded = 1,
	RewardedLoadFailed = 2,
	RewardedEarned = 3,
	RewardedClosed = 4,
	RewardedShowFailed = 5,
	InterstitialLoaded = 6,
	InterstitialLoadFailed = 7,
	InterstitialClosed = 8,
	InterstitialShowFailed = 9,
};

struct FDominonlineAdUnits
{
	FString Rewarded;
	FString Interstitial;
};

/** Thin bridge to the platform ad SDK. The subsystem owns all game rules. */
class DOMINONLINE_API IDominonlineAdProvider
{
public:
	virtual ~IDominonlineAdProvider() = default;
	virtual bool IsSupported() const = 0;
	/** Gathers consent where the law requires it, starts the SDK and preloads both ads. */
	virtual void Start(const FDominonlineAdUnits& Units) = 0;
	virtual void LoadRewarded() = 0;
	/** UserId and CustomData reach our server through Google's signed SSV callback. */
	virtual void ShowRewarded(const FString& UserId, const FString& CustomData) = 0;
	virtual void LoadInterstitial() = 0;
	virtual void ShowInterstitial() = 0;
	/** True where the user must be able to change ad consent later (EEA, UK). */
	virtual bool IsPrivacyOptionsRequired() const = 0;
	virtual void ShowPrivacyOptions() = 0;

	/** Set by the subsystem; always called on the game thread. */
	TFunction<void(EDominonlineAdEvent)> OnEvent;
};

namespace DominonlineAdProvider
{
	/** AdMob on Android; elsewhere a provider that reports ads as unsupported. */
	DOMINONLINE_API TSharedRef<IDominonlineAdProvider> MakePlatformProvider();
}
