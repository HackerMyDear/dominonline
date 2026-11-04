#pragma once

#include "CoreMinimal.h"
#include "DominoPlayerStats.h"

/** Client side of the server's daily tasks: which play-record counter each task key counts. */
namespace DominoDailyTasks
{
	/** The counter's running total, or INDEX_NONE for a key this build does not know. */
	DOMINONLINE_API int32 Counter(const FString& Key, const FDominoPlayerStats& Stats);
	/** Authored English with one %d for the target, or empty. */
	DOMINONLINE_API const TCHAR* Description(const FString& Key);
	/** Remembers each counter the first time a day's tasks are seen; a new day replaces the old baseline. */
	DOMINONLINE_API void RememberBaseline(const FString& Day, const TArray<FString>& Keys, const FDominoPlayerStats& Stats, const FString& Path);
	/** Progress since the baseline, or 0 before one exists for that day. */
	DOMINONLINE_API int32 Progress(const FString& Day, const FString& Key, const FDominoPlayerStats& Stats, const FString& Path);
}
