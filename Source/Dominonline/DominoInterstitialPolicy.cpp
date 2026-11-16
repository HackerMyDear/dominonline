#include "DominoInterstitialPolicy.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* PacingSection = TEXT("Dominonline.AdPacing");
}

void DominoInterstitialPolicy::NoteComputerMatch(FDominoInterstitialPacing& Pacing)
{
	Pacing.ComputerMatches = FMath::Min(Pacing.ComputerMatches, MAX_int32 - 1) + 1;
	Pacing.MatchesSinceAd = FMath::Min(Pacing.MatchesSinceAd, MAX_int32 - 1) + 1;
}

bool DominoInterstitialPolicy::IsDue(const FDominoInterstitialPacing& Pacing, int64 NowUnix)
{
	if (Pacing.ComputerMatches <= GraceMatches || Pacing.MatchesSinceAd < MatchesBetweenAds) return false;
	// A clock set backwards must not block ads for good.
	return Pacing.LastAdUnix <= 0 || NowUnix < Pacing.LastAdUnix || NowUnix - Pacing.LastAdUnix >= MinSecondsBetweenAds;
}

void DominoInterstitialPolicy::NoteShown(FDominoInterstitialPacing& Pacing, int64 NowUnix)
{
	Pacing.MatchesSinceAd = 0;
	Pacing.LastAdUnix = NowUnix;
}

FDominoInterstitialPacing DominoInterstitialPolicy::Load(const FString& Path)
{
	FDominoInterstitialPacing Pacing;
	if (!GConfig || Path.IsEmpty()) return Pacing;
	GConfig->GetInt(PacingSection, TEXT("ComputerMatches"), Pacing.ComputerMatches, Path);
	GConfig->GetInt(PacingSection, TEXT("MatchesSinceAd"), Pacing.MatchesSinceAd, Path);
	FString Last;
	if (GConfig->GetString(PacingSection, TEXT("LastAdUnix"), Last, Path)) LexFromString(Pacing.LastAdUnix, *Last);
	Pacing.ComputerMatches = FMath::Max(0, Pacing.ComputerMatches);
	Pacing.MatchesSinceAd = FMath::Max(0, Pacing.MatchesSinceAd);
	Pacing.LastAdUnix = FMath::Max<int64>(0, Pacing.LastAdUnix);
	return Pacing;
}

void DominoInterstitialPolicy::Save(const FDominoInterstitialPacing& Pacing, const FString& Path)
{
	if (!GConfig || Path.IsEmpty()) return;
	GConfig->SetInt(PacingSection, TEXT("ComputerMatches"), Pacing.ComputerMatches, Path);
	GConfig->SetInt(PacingSection, TEXT("MatchesSinceAd"), Pacing.MatchesSinceAd, Path);
	GConfig->SetString(PacingSection, TEXT("LastAdUnix"), *LexToString(Pacing.LastAdUnix), Path);
	GConfig->Flush(false, Path);
}
