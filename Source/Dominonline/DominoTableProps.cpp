#include "DominoTableProps.h"
#include "DominoSeason.h"

#include "Components/StaticMeshComponent.h"
#include "DominoTablePresentation.h"
#include "DominonlineInventoryTypes.h"
#include "Engine/StaticMesh.h"
#include "Math/RandomStream.h"

namespace
{
	struct FPropEntry { const TCHAR* Key; EDominoTablePropSlot Slot; const TCHAR* Mesh; };

	// Keys mirror supabase/migrations/20261103140000_table_props_catalog.sql.
	const FPropEntry TablePropEntries[] = {
		{TEXT("drink_classic_tea"), EDominoTablePropSlot::Drink, TEXT("SM_TP_Drink_TeaSet")},
		{TEXT("drink_lemon_tea"), EDominoTablePropSlot::Drink, TEXT("SM_TP_Drink_LemonTea")},
		{TEXT("drink_ayran"), EDominoTablePropSlot::Drink, TEXT("SM_TP_Drink_Ayran")},
		{TEXT("drink_turkish_coffee"), EDominoTablePropSlot::Drink, TEXT("SM_TP_Drink_TurkishCoffee")},
		{TEXT("drink_cola"), EDominoTablePropSlot::Drink, TEXT("SM_TP_Drink_Cola")},
		{TEXT("drink_orange_soda"), EDominoTablePropSlot::Drink, TEXT("SM_TP_Drink_OrangeSoda")},
		{TEXT("drink_energy"), EDominoTablePropSlot::Drink, TEXT("SM_TP_Drink_Energy")},
		{TEXT("snack_sugar_bowl"), EDominoTablePropSlot::Snack, TEXT("SM_TP_Snack_SugarBowl")},
		{TEXT("snack_semichka"), EDominoTablePropSlot::Snack, TEXT("SM_TP_Snack_Semichka")},
		{TEXT("snack_nuts"), EDominoTablePropSlot::Snack, TEXT("SM_TP_Snack_Nuts")},
		{TEXT("snack_lokum"), EDominoTablePropSlot::Snack, TEXT("SM_TP_Snack_Lokum")},
		{TEXT("prop_hookah_classic"), EDominoTablePropSlot::Hookah, TEXT("SM_TP_Hookah_Classic")},
		{TEXT("prop_hookah_copper"), EDominoTablePropSlot::Hookah, TEXT("SM_TP_Hookah_Copper")},
		{TEXT("prop_hookah_gold"), EDominoTablePropSlot::Hookah, TEXT("SM_TP_Hookah_Gold")},
		{TEXT("prop_hookah_royal"), EDominoTablePropSlot::Hookah, TEXT("SM_TP_Hookah_Royal")},
	};
	// Seasonal snacks/drinks with their own art. The Worker's TableProps.ts lists the same keys, so every seat sees
	// them; older clients drop the unknown key and show no snack there.
	const FPropEntry SeasonArtEntries[] = {
		{TEXT("snack_new_year_shekerbura"), EDominoTablePropSlot::Snack,
			TEXT("/Game/Art/V2/Seasonal/NewYear/Meshes/SM_NY_Shekerbura.SM_NY_Shekerbura")},
	};
	const FPropEntry* FindSeasonArt(const FString& Key)
	{
		for (const FPropEntry& Entry : SeasonArtEntries) if (Key.Equals(Entry.Key, ESearchCase::CaseSensitive)) return &Entry;
		return nullptr;
	}
	const TCHAR* DefaultDrinkPath =TEXT("/Game/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea.SM_Ref_ArmuduTea");
	constexpr float TableTopZ = 76.f;

	const FPropEntry* Find(const FString& Key)
	{
		for (const FPropEntry& Entry : TablePropEntries) if (Key.Equals(Entry.Key, ESearchCase::CaseSensitive)) return &Entry;
		return nullptr;
	}
	const TCHAR* CategoryFor(EDominoTablePropSlot Slot)
	{
		return Slot == EDominoTablePropSlot::Drink ? TEXT("drink") : Slot == EDominoTablePropSlot::Snack ? TEXT("snack") : TEXT("smoking_prop");
	}
}

const FString& FDominoTablePropLoadout::Get(EDominoTablePropSlot Slot) const
{
	return Slot == EDominoTablePropSlot::Drink ? Drink : Slot == EDominoTablePropSlot::Snack ? Snack : Hookah;
}

FString& FDominoTablePropLoadout::Get(EDominoTablePropSlot Slot)
{
	return Slot == EDominoTablePropSlot::Drink ? Drink : Slot == EDominoTablePropSlot::Snack ? Snack : Hookah;
}

bool DominoTableProps::SlotForKey(const FString& ItemKey, EDominoTablePropSlot& OutSlot)
{
	// Seasonal items with their own art (shekerbura) are wire keys too: the Worker accepts them since 2026-12-02.
	const FPropEntry* Entry = Find(ItemKey);
	if (!Entry) Entry = FindSeasonArt(ItemKey);
	if (Entry) OutSlot = Entry->Slot;
	return Entry != nullptr;
}

FString DominoTableProps::MeshPathForKey(const FString& ItemKey, EDominoTablePropSlot Slot)
{
	const FPropEntry* Entry = Find(ItemKey);
	if (Entry && Entry->Slot == Slot) return FString::Printf(TEXT("/Game/Art/V2/TableProps/Meshes/%s.%s"), Entry->Mesh, Entry->Mesh);
	if (HasOwnSeasonArt(ItemKey, Slot)) return FindSeasonArt(ItemKey)->Mesh;
	return Slot == EDominoTablePropSlot::Drink ? FString(DefaultDrinkPath) : FString();
}

const TArray<FString>& DominoTableProps::KeysForSlot(EDominoTablePropSlot Slot)
{
	static TArray<FString> Keys[(int32)EDominoTablePropSlot::Count];
	TArray<FString>& Out = Keys[(int32)Slot];
	if (Out.IsEmpty()) for (const FPropEntry& Entry : TablePropEntries) if (Entry.Slot == Slot) Out.Add(Entry.Key);
	return Out;
}

FTransform DominoTableProps::Placement(EDominoTableSeat Seat, EDominoTablePropSlot Slot)
{
	using namespace DominoTablePresentation;
	// Direction from the table centre to the seat, matching the V2 seat anchors.
	static const FVector2D Dirs[] = {{-1, 0}, {0, -1}, {1, 0}, {0, 1}};
	const FVector2D D = Dirs[FMath::Clamp((int32)Seat, 0, 3)];
	const bool bAlongX = D.X != 0;
	const float HalfTable = bAlongX ? 56.f * SizeScale : 56.f * 1.3f * SizeScale;
	// The long sides carry a wider rim in the rendered table than the scale implies.
	const float Inset = bAlongX ? 15.f : 22.f;
	const float SeatDistance = bAlongX ? SeatX : SeatY;
	const FVector2D Facing = -D;
	const FVector2D Right(-Facing.Y, Facing.X);
	const float FacingYaw = FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X));
	FVector2D P;
	float Z = TableTopZ, Yaw = FacingYaw;
	switch (Slot)
	{
	// Inset past the raised walnut rim onto the felt border.
	// End seats sit on the short edges: the drink goes far right, clear of the local player's
	// reaction button and hand panel. Side seats keep both items near the middle of their own
	// long edge so they never sit beside a neighbour's items in the table corners.
	case EDominoTablePropSlot::Drink: P = D * (HalfTable - Inset) + Right * (bAlongX ? 50.f : 12.f); Yaw += 25.f; break;
	case EDominoTablePropSlot::Snack: P = D * (HalfTable - Inset - 2.f) - Right * (bAlongX ? 30.f : 12.f); break;
	default:
	{
		// On the floor at the sitter's right hand, hose turned toward them. Every
		// seat uses its right side, so the four hookahs take the four corners.
		P = D * (SeatDistance - 10.f) + Right * 66.f; Z = 0.f;
		Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Right.Y, -Right.X)); break;
	}
	}
	return FTransform(FRotator(0.f, Yaw, 0.f), FVector(P.X, P.Y, Z));
}

bool DominoTableProps::HasOwnSeasonArt(const FString& ItemKey, EDominoTablePropSlot Slot)
{
	const FPropEntry* Entry = FindSeasonArt(ItemKey);
	return Entry && Entry->Slot == Slot;
}

FDominoTablePropLoadout DominoTableProps::FromInventory(const FDominonlineInventorySnapshot& Snapshot, bool bOwnSeasonArt)
{
	FDominoTablePropLoadout Out;
	for (const FDominonlineEquippedCosmetics& Equipped : Snapshot.Equipped)
		for (const FDominonlineCosmeticItem& Item : Snapshot.Catalog)
		{
			if (!Item.ItemId.Equals(Equipped.ItemId, ESearchCase::IgnoreCase)) continue;
			EDominoTablePropSlot Slot;
			if (SlotForKey(Item.ItemKey, Slot) && Equipped.Category.Equals(CategoryFor(Slot), ESearchCase::CaseSensitive))
				Out.Get(Slot) = Item.ItemKey;
			// Seasonal drinks and snacks (Novruz, Yeni il) draw with an existing prop mesh until their own art lands.
			else if (FString BaseKey; DominoSeason::BaseTablePropKey(Item, BaseKey) && SlotForKey(BaseKey, Slot)
				&& Equipped.Category.Equals(CategoryFor(Slot), ESearchCase::CaseSensitive))
				Out.Get(Slot) = bOwnSeasonArt && HasOwnSeasonArt(Item.ItemKey, Slot) ? Item.ItemKey : BaseKey;
		}
	return Out;
}

FDominoTablePropLoadout DominoTableProps::ForBot(int32 Seat, uint32 Seed)
{
	FRandomStream Stream((int32)HashCombine(Seed, GetTypeHash(Seat) * 2654435761u));
	auto Pick = [&Stream](EDominoTablePropSlot Slot) { const TArray<FString>& Keys = KeysForSlot(Slot); return Keys[Stream.RandRange(0, Keys.Num() - 1)]; };
	FDominoTablePropLoadout Out;
	// One in four bots keeps the house armudu tea.
	if (Stream.FRand() >= .25f) Out.Drink = Pick(EDominoTablePropSlot::Drink);
	if (Stream.FRand() < .6f) Out.Snack = Pick(EDominoTablePropSlot::Snack);
	if (Stream.FRand() < .3f) Out.Hookah = Pick(EDominoTablePropSlot::Hookah);
	return Out;
}

EDominoTableSeat DominoTableProps::RelativeSeat(int32 LocalSeat, int32 Seat)
{
	if (LocalSeat < 0 || LocalSeat > 3 || Seat < 0 || Seat > 3) return EDominoTableSeat::Count;
	return (EDominoTableSeat)((Seat - LocalSeat + 4) % 4);
}

ADominoTablePropPresenter::ADominoTablePropPresenter()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	for (int32 Seat = 0; Seat < (int32)EDominoTableSeat::Count; ++Seat)
		for (int32 Slot = 0; Slot < (int32)EDominoTablePropSlot::Count; ++Slot)
		{
			UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("TableProp_%d_%d"), Seat, Slot));
			Mesh->SetupAttachment(Root);
			Mesh->SetRelativeTransform(DominoTableProps::Placement((EDominoTableSeat)Seat, (EDominoTablePropSlot)Slot));
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCastShadow(false);
			Mesh->SetMobility(EComponentMobility::Movable);
			Mesh->SetVisibility(false);
			Slots.Add(Mesh);
		}
}

UStaticMeshComponent* ADominoTablePropPresenter::GetSlotComponent(EDominoTableSeat Seat, EDominoTablePropSlot Slot) const
{
	const int32 Index = (int32)Seat * (int32)EDominoTablePropSlot::Count + (int32)Slot;
	return Slots.IsValidIndex(Index) ? Slots[Index].Get() : nullptr;
}

void ADominoTablePropPresenter::ApplySeat(EDominoTableSeat Seat, const FDominoTablePropLoadout& Loadout)
{
	const int32 SeatIndex = (int32)Seat;
	if (SeatIndex < 0 || SeatIndex >= (int32)EDominoTableSeat::Count) return;
	if (bAppliedValid[SeatIndex] && Applied[SeatIndex] == Loadout) return;
	Applied[SeatIndex] = Loadout;
	bAppliedValid[SeatIndex] = true;
	for (int32 Slot = 0; Slot < (int32)EDominoTablePropSlot::Count; ++Slot)
	{
		UStaticMeshComponent* Mesh = GetSlotComponent(Seat, (EDominoTablePropSlot)Slot);
		const FString Path = DominoTableProps::MeshPathForKey(Loadout.Get((EDominoTablePropSlot)Slot), (EDominoTablePropSlot)Slot);
		UStaticMesh* Asset = Path.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, *Path);
		Mesh->SetStaticMesh(Asset);
		Mesh->SetVisibility(Asset != nullptr);
	}
}

void ADominoTablePropPresenter::SetPresentationHidden(bool bInHidden)
{
	if (bHidden == bInHidden) return;
	bHidden = bInHidden;
	SetActorHiddenInGame(bHidden);
}
