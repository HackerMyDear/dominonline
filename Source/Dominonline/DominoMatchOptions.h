#pragma once

#include "CoreMinimal.h"

/** Player choices for computer matches, kept in the given config file. */
namespace DominoMatchOptions
{
	constexpr int32 QuickSetTarget = 1;
	constexpr int32 StandardSetTarget = 3;
	/** Sets a team must win: 1 (quick) or 3 (standard, the default). */
	DOMINONLINE_API int32 LoadSetTarget(const FString& Path);
	DOMINONLINE_API void SaveSetTarget(int32 Target, const FString& Path);
	/** Blitz shortens turns to 8 s for a move and 3 s for a pass. Off by default. */
	DOMINONLINE_API bool LoadBlitz(const FString& Path);
	DOMINONLINE_API void SaveBlitz(bool bEnabled, const FString& Path);
}
