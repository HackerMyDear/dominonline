#include "DominoSeatCosmetics.h"

FDominoTablePropLoadout SanitizeDominoTableProps(FDominoTablePropLoadout Loadout)
{
	for (int32 Index = 0; Index < int32(EDominoTablePropSlot::Count); ++Index)
	{
		const auto Slot = EDominoTablePropSlot(Index);
		FString& Key = Loadout.Get(Slot);
		EDominoTablePropSlot CatalogSlot;
		if (Key.Len() > 64 || !DominoTableProps::SlotForKey(Key, CatalogSlot) || CatalogSlot != Slot)
			Key.Reset();
	}
	return Loadout;
}
