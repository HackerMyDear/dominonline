#include "DominoSeasonalEvents.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/DateTime.h"

namespace
{
	const TCHAR* ClothSection = TEXT("Dominonline.TableCloth");

	struct FSeasonWindow { int32 FromMonth, FromDay, ToMonth, ToDay; FDominoSeasonalEvent Event; };
	// Windows may wrap the new year (New Year runs 25 December to 7 January).
	const FSeasonWindow Seasons[] = {
		{3, 14, 3, 24, {TEXT("novruz"), TEXT("Happy Novruz! The festive cloth is on the table."), TEXT("Novruz cloth"), FLinearColor(0.035f, 0.11f, 0.012f)}},
		{10, 26, 11, 10, {TEXT("pomegranate"), TEXT("Goychay pomegranate festival! A pomegranate cloth is on the table."), TEXT("Pomegranate cloth"), FLinearColor(0.19f, 0.012f, 0.03f)}},
		{12, 25, 1, 7, {TEXT("new_year"), TEXT("Happy New Year! A winter cloth is on the table."), TEXT("Winter cloth"), FLinearColor(0.012f, 0.03f, 0.12f)}},
	};

	struct FClothSpec { const TCHAR* Key; const TCHAR* Name; FLinearColor Color; };
	const FClothSpec Cloths[] = {
		{TEXT("classic"), TEXT("Classic green"), FLinearColor::Transparent},
		{TEXT("burgundy"), TEXT("Burgundy"), FLinearColor(0.11f, 0.008f, 0.012f)},
		{TEXT("navy"), TEXT("Night blue"), FLinearColor(0.008f, 0.02f, 0.07f)},
		{TEXT("walnut"), TEXT("Walnut brown"), FLinearColor(0.07f, 0.035f, 0.015f)},
		{TEXT("seasonal"), TEXT("Festive cloth"), FLinearColor::Transparent},
	};

	int32 DayOfYearKey(int32 Month, int32 Day) { return Month * 100 + Day; }

	TArray<DominoTableCloth::FOwnedCloth>& OwnedCloths()
	{
		static TArray<DominoTableCloth::FOwnedCloth> Owned;
		return Owned;
	}
	const DominoTableCloth::FOwnedCloth* FindOwned(const FString& Key)
	{
		return OwnedCloths().FindByPredicate([&](const DominoTableCloth::FOwnedCloth& C) { return C.Key.Equals(Key, ESearchCase::CaseSensitive); });
	}
}

const FDominoSeasonalEvent* DominoSeasonalEvents::ActiveOn(int32 Month, int32 Day)
{
	const int32 Today = DayOfYearKey(Month, Day);
	for (const FSeasonWindow& Window : Seasons)
	{
		const int32 From = DayOfYearKey(Window.FromMonth, Window.FromDay), To = DayOfYearKey(Window.ToMonth, Window.ToDay);
		const bool bInside = From <= To ? Today >= From && Today <= To : Today >= From || Today <= To;
		if (bInside) return &Window.Event;
	}
	return nullptr;
}

const FDominoSeasonalEvent* DominoSeasonalEvents::ActiveToday()
{
	const FDateTime Now = FDateTime::Now();
	return ActiveOn(Now.GetMonth(), Now.GetDay());
}

int32 DominoTableCloth::Count()
{
	return UE_ARRAY_COUNT(Cloths);
}

FString DominoTableCloth::KeyAt(int32 Index)
{
	return Cloths[FMath::Clamp(Index, 0, Count() - 1)].Key;
}

const TCHAR* DominoTableCloth::Name(const FString& Key, const FDominoSeasonalEvent* Event)
{
	if (Key == TEXT("seasonal") && Event) return Event->ClothName;
	for (const FClothSpec& Cloth : Cloths) if (Key == Cloth.Key) return Cloth.Name;
	if (const FOwnedCloth* Owned = FindOwned(Key)) return *Owned->Name;
	return Cloths[0].Name;
}

bool DominoTableCloth::Color(const FString& Key, const FDominoSeasonalEvent* Event, FLinearColor& OutColor)
{
	if (Key == TEXT("seasonal"))
	{
		if (!Event) return false;
		OutColor = Event->Cloth;
		return true;
	}
	for (const FClothSpec& Cloth : Cloths)
		if (Key == Cloth.Key && Cloth.Color.A > 0.f) { OutColor = Cloth.Color; return true; }
	if (const FOwnedCloth* Owned = FindOwned(Key)) { OutColor = Owned->Color; return true; }
	return false;
}

FString DominoTableCloth::Load(const FString& Path)
{
	FString Key = TEXT("classic");
	if (GConfig && !Path.IsEmpty()) GConfig->GetString(ClothSection, TEXT("Cloth"), Key, Path);
	for (const FClothSpec& Cloth : Cloths) if (Key == Cloth.Key) return Key;
	// A season cloth stays chosen while it is owned; after sign-out it falls back to classic.
	if (FindOwned(Key)) return Key;
	return TEXT("classic");
}

void DominoTableCloth::Save(const FString& Key, const FString& Path)
{
	if (!GConfig || Path.IsEmpty()) return;
	GConfig->SetString(ClothSection, TEXT("Cloth"), *Key, Path);
	GConfig->Flush(false, Path);
}

FString DominoTableCloth::Next(const FString& Key, const FDominoSeasonalEvent* Event)
{
	// One ring: the base cloths, then the owned season cloths.
	TArray<FString> Ring;
	for (const FClothSpec& Cloth : Cloths)
		if (FCString::Strcmp(Cloth.Key, TEXT("seasonal")) != 0 || Event) Ring.Add(Cloth.Key);
	for (const FOwnedCloth& Owned : OwnedCloths()) Ring.Add(Owned.Key);
	const int32 Index = Ring.IndexOfByKey(Key);
	if (Index == INDEX_NONE)
	{
		// Keep the original cycle position for a base key that is hidden now (the festive cloth off-season).
		for (int32 I = 0; I < Count(); ++I)
			if (Key == Cloths[I].Key)
				for (int32 Step = 1; Step <= Count(); ++Step)
				{
					const FString Candidate = Cloths[(I + Step) % Count()].Key;
					if (Ring.Contains(Candidate)) return Candidate;
				}
		return Ring.IsEmpty() ? FString(TEXT("classic")) : Ring[0];
	}
	return Ring[(Index + 1) % Ring.Num()];
}

void DominoTableCloth::SetOwnedCosmetics(const TArray<FOwnedCloth>& InCloths)
{
	TArray<FOwnedCloth>& Owned = OwnedCloths();
	Owned.Reset();
	for (const FOwnedCloth& Cloth : InCloths)
	{
		if (Cloth.Key.IsEmpty() || Cloth.Key.Len() > 64 || FindOwned(Cloth.Key)) continue;
		bool bBase = false;
		for (const FClothSpec& Base : Cloths) bBase |= Cloth.Key == Base.Key;
		if (!bBase && Owned.Num() < 32) Owned.Add(Cloth);
	}
}

int32 DominoTableCloth::OwnedCosmeticCount()
{
	return OwnedCloths().Num();
}
