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
	/** Next cloth in the cycle; the seasonal cloth is offered only while an event runs. Owned season cloths follow the base list. */
	DOMINONLINE_API FString Next(const FString& Key, const FDominoSeasonalEvent* Event);
	/**
	 * Season cloths the signed-in player owns (inventory category "table_cloth", e.g. the Novruz kəlağayı).
	 * The inventory replaces the whole set after every snapshot and clears it on sign-out. Keys are catalog item keys;
	 * Name() returns the catalog display name and Color() the item tint. Count()/KeyAt() keep listing only the base cloths.
	 */
	struct FOwnedCloth { FString Key; FString Name; FLinearColor Color; };
	DOMINONLINE_API void SetOwnedCosmetics(const TArray<FOwnedCloth>& Cloths);
	DOMINONLINE_API int32 OwnedCosmeticCount();
}

namespace DominoSeasonalEvents
{
	/** The event running on that date, or null. */
	DOMINONLINE_API const FDominoSeasonalEvent* ActiveOn(int32 Month, int32 Day);
	DOMINONLINE_API const FDominoSeasonalEvent* ActiveToday();
}
