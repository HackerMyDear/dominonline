#pragma once

#include "DominoTableProps.h"
#include "DominoSeatCosmetics.generated.h"

/** Public, sanitized table cosmetics carried by the Unreal PlayerState. */
USTRUCT()
struct FDominoSeatCosmetics
{
	GENERATED_BODY()

	UPROPERTY() FString Drink;
	UPROPERTY() FString Snack;
	UPROPERTY() FString Hookah;

	FDominoTablePropLoadout ToLoadout() const { return {Drink, Snack, Hookah}; }
};

FDominoTablePropLoadout SanitizeDominoTableProps(FDominoTablePropLoadout Loadout);
