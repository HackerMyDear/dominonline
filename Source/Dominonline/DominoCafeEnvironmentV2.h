// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DominoCafeEnvironmentV2.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class USceneComponent;
class URectLightComponent;
class UPostProcessComponent;
class USkeletalMeshComponent;
class UDominoCafeBackgroundActivity;

USTRUCT(BlueprintType)
struct FDominoChairTransformV2
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Chair Transform")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Chair Transform")
	FRotator Rotation = FRotator::ZeroRotator;
};

UCLASS()
class DOMINONLINE_API ADominoCafeEnvironmentV2 : public AActor
{
	GENERATED_BODY()

public:
	ADominoCafeEnvironmentV2();
	void SetFrontEndPresentation(bool bFrontEnd);
	/** Tints the hero table felt; null restores the approved felt material. */
	void ApplyTableCloth(const FLinearColor* Color);
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void PostRegisterAllComponents() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	int32 GetEnvironmentMeshCount() const { return EnvironmentMeshes.Num(); }
	int32 GetImportantDynamicLightCount() const { return CafeLights.Num(); }
	int32 GetCuratedPropCount() const { return CuratedProps.Num(); }
	bool IsUsingBlenderHeroTable() const;
	int32 GetBlenderHeroChairCount() const;
	int32 GetFabBackgroundTableCount() const;
	int32 GetFabBackgroundPatronCount() const;
	int32 GetAnimatedBackgroundPatronCount() const;
	static float GetPatronAnimationInterval(float DistanceCm, bool bVisible);
	UStaticMeshComponent* GetPremiumTableVisual() const { return BlenderHeroTable; }
	void GetPremiumChairVisuals(TArray<UStaticMeshComponent*>& OutChairs) const;
	bool IsPremiumTableAligned() const;
	bool IsPremiumFurnitureCollisionSafe() const;
	FString GetPremiumVisualDiagnostic() const;
	int32 GetPremiumLightingQuality() const;
	int32 GetMobileLocalLightTier() const;
	int32 GetActiveLocalPointLightCount() const;
	/** Soft object paths for all runtime-loaded cafe presentation assets (preloaded asynchronously via FStreamableManager). */
	static TArray<FSoftObjectPath> GetPreloadAssetPaths();

	UPROPERTY(VisibleAnywhere, Category = "Domino|CafeV2")
	TArray<TObjectPtr<USkeletalMeshComponent>> AnimatedBackgroundPatrons;

	UPROPERTY(VisibleAnywhere, Category = "Domino|CafeV2")
	TObjectPtr<USceneComponent> PresentationRoot;

	UPROPERTY(VisibleAnywhere, Category = "Domino|CafeV2")
	TArray<TObjectPtr<UStaticMeshComponent>> EnvironmentMeshes;

	UPROPERTY(VisibleAnywhere, Category = "Domino|CafeV2")
	TArray<TObjectPtr<UStaticMeshComponent>> CuratedProps;

	UPROPERTY(VisibleAnywhere, Category = "Domino|CafeV2")
	TArray<TObjectPtr<UPointLightComponent>> CafeLights;

	UPROPERTY(VisibleAnywhere, Category = "Domino|CafeV2")
	TArray<TObjectPtr<URectLightComponent>> RectLights;

	UPROPERTY(VisibleAnywhere, Category = "Domino|CafeV2")
	TObjectPtr<UPostProcessComponent> CafeExposure;

	UPROPERTY(EditAnywhere, Category = "V2 Seating")
	FDominoChairTransformV2 LocalChairTransform;

	UPROPERTY(EditAnywhere, Category = "V2 Seating")
	FDominoChairTransformV2 LeftChairTransform;

	UPROPERTY(EditAnywhere, Category = "V2 Seating")
	FDominoChairTransformV2 AcrossChairTransform;

	UPROPERTY(EditAnywhere, Category = "V2 Seating")
	FDominoChairTransformV2 RightChairTransform;

private:
	UPROPERTY(VisibleAnywhere, Category = "Domino|CafeV2")
	TObjectPtr<UDominoCafeBackgroundActivity> BackgroundActivity;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> DressingMeshes;
	TArray<FString> DressingAssetPaths;
	TArray<FRotator> BackgroundPatronRotations;
	void CreateDressing(const TCHAR* Name, const TCHAR* AssetPath, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> MenuChain;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> MenuChainAccents;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> MenuTableFill;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> MenuPendantLight;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> MenuPendant;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TeaServices;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TeaServiceFallbacks;
	void ApplyPresentationAssets();
	void ApplyChairTransforms();
	void ApplySharedPremiumChairs();
	void ApplyPremiumLighting();
	bool bFrontEndPresentation = false;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ProceduralHeroFallback;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BlenderHeroTable;

	UPROPERTY()
	TObjectPtr<UStaticMesh> V2HeroTableAsset;

	UPROPERTY()
	TObjectPtr<UStaticMesh> V2CafeChairAsset;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> V2TableWoodMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> V2TableFeltMaterial;
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> TableClothMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> V2ChairWoodMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> V2ChairCushionMaterial;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> BlenderHeroChairs;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FabBackgroundTableAsset;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> FabBackgroundTables;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ProceduralBackgroundFurniture;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> FabPatronAssets;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> FabBackgroundPatrons;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ProceduralBackgroundPatrons;

	UPROPERTY(Transient)
	TArray<FLinearColor> EnvironmentColors;

	UPROPERTY(Transient)
	TArray<FLinearColor> PropColors;

	TObjectPtr<UStaticMeshComponent> CreateBox(
		const TCHAR* Name,
		const FVector& Dimensions,
		const FVector& Location,
		const FVector& Color,
		bool bIsProp = false,
		const FRotator& Rotation = FRotator::ZeroRotator);

	TObjectPtr<UStaticMeshComponent> CreateCylinder(
		const TCHAR* Name,
		float Radius,
		float Height,
		const FVector& Location,
		const FVector& Color,
		bool bIsProp = false,
		const FRotator& Rotation = FRotator::ZeroRotator);

	TObjectPtr<URectLightComponent> CreateRectLight(
		const TCHAR* Name,
		const FVector& Location,
		const FRotator& Rotation,
		float Width,
		float Height,
		float Intensity,
		float Attenuation,
		const FLinearColor& Color,
		float Temperature);

	void CreateTeaService(const TCHAR* Name, const FVector& Location);

	void CreateBackgroundTable(const TCHAR* Name, const FVector& Location, const FRotator& Rotation, bool bIncludeCharacters);
	void CreateBackgroundCharacter(const TCHAR* Name, const FVector& Location, const FRotator& Rotation, const FVector& ColorTint);
};
