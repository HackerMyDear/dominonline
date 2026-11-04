#pragma once

#include "CoreMinimal.h"
#include "DominoPlayerStats.h"

/** One badge earned from this device's play record. Titles and descriptions are authored English for DominoText. */
struct FDominoAchievement
{
	const TCHAR* Key;
	const TCHAR* Title;
	const TCHAR* Description;
	int32 Target;
	int32 (*Progress)(const FDominoPlayerStats&);
	/** Coins the server grants once per account when the badge is claimed. */
	int32 Coins;
};

namespace DominoAchievements
{
	DOMINONLINE_API int32 Count();
	DOMINONLINE_API const FDominoAchievement& Get(int32 Index);
	DOMINONLINE_API int32 FindByKey(const FString& Key);
	DOMINONLINE_API int32 ProgressOf(int32 Index, const FDominoPlayerStats& Stats);
	DOMINONLINE_API bool IsUnlocked(int32 Index, const FString& Path);
	/** Unlocks every badge the stats now reach; returns the newly unlocked ones. */
	DOMINONLINE_API TArray<int32> UnlockReached(const FDominoPlayerStats& Stats, const FString& Path);
}
