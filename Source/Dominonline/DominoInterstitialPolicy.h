#pragma once

#include "CoreMinimal.h"

/** Device-local pacing for the full-screen ad shown after computer matches (ADS_PLAN.md). */
struct FDominoInterstitialPacing
{
	/** Computer matches finished on this device. */
	int32 ComputerMatches = 0;
	/** Computer matches finished since the last full-screen ad. */
	int32 MatchesSinceAd = 0;
	/** Unix seconds of the last full-screen ad, or 0 before the first one. */
	int64 LastAdUnix = 0;
};

/** Never in the first three matches, then every third match, never twice within three minutes. */
namespace DominoInterstitialPolicy
{
	constexpr int32 GraceMatches = 3;
	constexpr int32 MatchesBetweenAds = 3;
	constexpr int64 MinSecondsBetweenAds = 180;

	DOMINONLINE_API void NoteComputerMatch(FDominoInterstitialPacing& Pacing);
	DOMINONLINE_API bool IsDue(const FDominoInterstitialPacing& Pacing, int64 NowUnix);
	DOMINONLINE_API void NoteShown(FDominoInterstitialPacing& Pacing, int64 NowUnix);
	DOMINONLINE_API FDominoInterstitialPacing Load(const FString& Path);
	DOMINONLINE_API void Save(const FDominoInterstitialPacing& Pacing, const FString& Path);
}
