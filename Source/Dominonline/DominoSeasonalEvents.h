#pragma once

#include "CoreMinimal.h"

/** A holiday the tea house dresses up for: a greeting in the menu and a festive table cloth. Texts are authored English. */
struct FDominoSeasonalEvent
{
	const TCHAR* Key;
	const TCHAR* Greeting;
	const TCHAR* ClothName;
	FLinearColor Cloth;
};

/** Table cloths the player can choose. The classic green keeps the approved felt material untouched. */
namespace DominoTableCloth
{
	DOMINONLINE_API int32 Count();
	DOMINONLINE_API FString KeyAt(int32 Index);
	/** Authored English name; the seasonal cloth uses the active event's name. */
	DOMINONLINE_API const TCHAR* Name(const FString& Key, const FDominoSeasonalEvent* Event);
	/** Felt colour for the key, or false for the classic felt. The seasonal cloth falls back to classic off-season. */
	DOMINONLINE_API bool Color(const FString& Key, const FDominoSeasonalEvent* Event, FLinearColor& OutColor);
	DOMINONLINE_API FString Load(const FString& Path);
	DOMINONLINE_API void Save(const FString& Key, const FString& Path);
	/** Next cloth in the cycle; the seasonal cloth is offered only while an event runs. */
	DOMINONLINE_API FString Next(const FString& Key, const FDominoSeasonalEvent* Event);
}

namespace DominoSeasonalEvents
{
	/** The event running on that date, or null. */
	DOMINONLINE_API const FDominoSeasonalEvent* ActiveOn(int32 Month, int32 Day);
	DOMINONLINE_API const FDominoSeasonalEvent* ActiveToday();
}
