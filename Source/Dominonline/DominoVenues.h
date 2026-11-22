// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DominoVenues.generated.h"

class ADominoCafeEnvironmentV2;
class UPointLightComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;

/**
 * Selectable café venues. Purely local and cosmetic: the hero table, chairs,
 * players, camera and rules are shared with the classic café.
 * The optional backdrop owns the room mesh and its localized table fill.
 */
namespace DominoVenues
{
struct FVenueInfo
{
	FName Id;
	/** English display name; translate with DominoText. */
	const TCHAR* DisplayName;
	/** Static mesh object path; null for the built-in classic café. */
	const TCHAR* MeshPath;
};

/** Index 0 is always the classic (default) café. */
DOMINONLINE_API TConstArrayView<FVenueInfo> All();
DOMINONLINE_API const FVenueInfo* Find(FName Id);
DOMINONLINE_API FName DefaultId();

/** Saved choice (GameUserSettings); unknown or missing values resolve to DefaultId(). */
DOMINONLINE_API FName GetSelected();
/** Saves the choice and, when World is given, applies it immediately. Unknown ids are rejected. */
DOMINONLINE_API bool SetSelected(FName Id, UWorld* World = nullptr);

/** Applies the saved venue to every V2 café environment in World. Safe to call repeatedly. */
DOMINONLINE_API void ApplySelected(UWorld* World);
/** Applies a specific venue to one environment. Returns the backdrop, or null for classic / missing asset. */
DOMINONLINE_API class ADominoVenueBackdrop* Apply(ADominoCafeEnvironmentV2* Environment, FName Id);

/** Café components fully inside this horizontal radius (cm) stay: hero table, chairs, tea service. */
inline constexpr float KeepRadius = 180.f;
}

UCLASS(NotPlaceable, Transient)
class DOMINONLINE_API ADominoVenueBackdrop : public AActor
{
	GENERATED_BODY()

public:
	ADominoVenueBackdrop();
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Destroyed() override;

	/** Loads the venue mesh and hides the classic room around the table. False if the asset is missing. */
	bool Configure(ADominoCafeEnvironmentV2* Environment, FName VenueId);
	/** Shows everything Configure hid. */
	void RestoreCafe();

	FName GetVenueId() const { return VenueId; }
	UStaticMeshComponent* GetVenueMesh() const { return VenueMesh; }
	ADominoCafeEnvironmentV2* GetEnvironment() const { return Environment.Get(); }
	int32 GetHiddenCafeComponentCount() const { return HiddenCafeComponents.Num(); }

private:
	UPROPERTY(VisibleAnywhere, Category = "Domino|Venue")
	TObjectPtr<UStaticMeshComponent> VenueMesh;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> TableFill;

	FName VenueId;
	TWeakObjectPtr<ADominoCafeEnvironmentV2> Environment;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> HiddenCafeComponents;
};
