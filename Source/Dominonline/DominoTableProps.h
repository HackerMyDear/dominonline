#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DominoTableProps.generated.h"

class UStaticMeshComponent;
struct FDominonlineInventorySnapshot;

/** Per-seat table cosmetics: one drink, one snack, one hookah. Presentation only. */
enum class EDominoTablePropSlot : uint8 { Drink, Snack, Hookah, Count };

/** V2 seats relative to the viewer: Local -X, Left -Y, Across +X, Right +Y. */
enum class EDominoTableSeat : uint8 { Local, Left, Across, Right, Count };

struct DOMINONLINE_API FDominoTablePropLoadout
{
	FString Drink, Snack, Hookah;
	const FString& Get(EDominoTablePropSlot Slot) const;
	FString& Get(EDominoTablePropSlot Slot);
	bool operator==(const FDominoTablePropLoadout& Other) const { return Drink == Other.Drink && Snack == Other.Snack && Hookah == Other.Hookah; }
};

namespace DominoTableProps
{
	/** Catalog key -> slot. False for keys that are not table props. */
	DOMINONLINE_API bool SlotForKey(const FString& ItemKey, EDominoTablePropSlot& OutSlot);
	/** Object path of the key's mesh; the empty drink key maps to the free armudu tea. */
	DOMINONLINE_API FString MeshPathForKey(const FString& ItemKey, EDominoTablePropSlot Slot);
	/** Prop transform relative to the V2 presentation root (table centre on the floor). */
	DOMINONLINE_API FTransform Placement(EDominoTableSeat Seat, EDominoTablePropSlot Slot);
	/**
	 * Equipped drink/snack/hookah from an inventory snapshot; unknown keys are dropped.
	 * Seasonal items map to their metadata.base_mesh key, which is what the match servers accept. With
	 * bOwnSeasonArt (local presentation only) an item that has its own seasonal mesh keeps its own key instead.
	 */
	DOMINONLINE_API FDominoTablePropLoadout FromInventory(const FDominonlineInventorySnapshot& Snapshot, bool bOwnSeasonArt = false);
	/** Seasonal items with their own table mesh (e.g. snack_new_year_shekerbura). Never sent over the network. */
	DOMINONLINE_API bool HasOwnSeasonArt(const FString& ItemKey, EDominoTablePropSlot Slot);
	/** Stable, varied loadout for a bot seat. Same seed+seat always returns the same props. */
	DOMINONLINE_API FDominoTablePropLoadout ForBot(int32 Seat, uint32 Seed);
	DOMINONLINE_API const TArray<FString>& KeysForSlot(EDominoTablePropSlot Slot);
	/** Viewer-relative seat of an absolute seat in the V2 layout. */
	DOMINONLINE_API EDominoTableSeat RelativeSeat(int32 LocalSeat, int32 Seat);
}

UCLASS()
class DOMINONLINE_API ADominoTablePropPresenter : public AActor
{
	GENERATED_BODY()
public:
	ADominoTablePropPresenter();
	void ApplySeat(EDominoTableSeat Seat, const FDominoTablePropLoadout& Loadout);
	void SetPresentationHidden(bool bHidden);
	UStaticMeshComponent* GetSlotComponent(EDominoTableSeat Seat, EDominoTablePropSlot Slot) const;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere)
	TArray<TObjectPtr<UStaticMeshComponent>> Slots;
	FDominoTablePropLoadout Applied[(int32)EDominoTableSeat::Count];
	bool bAppliedValid[(int32)EDominoTableSeat::Count] = {};
	bool bHidden = false;
};
