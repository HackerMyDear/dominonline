#pragma once

#include "CoreMinimal.h"

/** Offline computer ladder: seven levels, all open from the start; each pays its own coins and XP. */
namespace DominoComputerLevels
{
    constexpr int32 Count = 7;
    /** Highest playable level stored in the given config file; at least 1. */
    DOMINONLINE_API int32 LoadUnlocked(const FString& Path);
    /** Last chosen level, clamped to the unlocked range. */
    DOMINONLINE_API int32 LoadSelected(const FString& Path);
    /** Highest level already beaten, or 0. */
    DOMINONLINE_API int32 LoadBeaten(const FString& Path);
    DOMINONLINE_API bool Select(int32 Level, const FString& Path);
    /** Records a won match; returns the newly unlocked level, or INDEX_NONE. */
    DOMINONLINE_API int32 RecordWin(int32 Level, const FString& Path);
    DOMINONLINE_API const TCHAR* Name(int32 Level);
    DOMINONLINE_API const TCHAR* Description(int32 Level);
    /** Tea-house road: the venue each level is played in, and the two opponents met there. */
    DOMINONLINE_API const TCHAR* Venue(int32 Level);
    DOMINONLINE_API const TCHAR* Opponents(int32 Level);
    /** One opponent's name: Index 0 sits on the player's left, 1 on the right. */
    DOMINONLINE_API FString OpponentName(int32 Level, int32 Index);
    /** Mirror of the server table public.computer_level_rewards (coins and XP for a win). */
    DOMINONLINE_API int32 WinCoins(int32 Level);
    DOMINONLINE_API int32 WinXp(int32 Level);
}
