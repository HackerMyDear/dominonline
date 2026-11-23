// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DominoGameState.h"
#include "Domino3DPrototype.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UTextRenderComponent;
class USceneComponent;

UCLASS()
class DOMINONLINE_API ADominoTileActor : public AActor
{
	GENERATED_BODY()
public:
	ADominoTileActor();
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> TileMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> PackFaceMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> LeftText;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> RightText;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> CenterDivider;

	UPROPERTY(VisibleAnywhere)
	TArray<TObjectPtr<UStaticMeshComponent>> PipMeshes;

	int32 HandIndex = INDEX_NONE;
	bool bIsSelected = false;
	bool IsUsingV2TileAsset() const { return bUsingV2TileAsset; }
	bool IsUsingPackTileAsset() const { return bUsingPackTileAsset; }
	const FDominoTile& GetDisplayedTile() const { return DisplayedTile; }

	void SetPips(int32 Left, int32 Right);
	void SetSelected(bool bInSelected);
	void SetAsHandTile();
	void SetOnTableSurface();

	UFUNCTION()
	void OnTileClicked(UPrimitiveComponent* TouchedComponent, FKey ButtonPressed);

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> BoardContact;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> PackTileMeshAssets;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> PackDefaultMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> PackSelectedMaterial;

	UPROPERTY()
	TObjectPtr<UStaticMesh> V2TileMeshAsset;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> V2IvoryMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> V2SelectedMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> V2GrooveMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> V2PipInkMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> V2AdaptiveSixInkMaterial;

	bool bUsingV2TileAsset = false;
	bool bUsingPackTileAsset = false;
	FDominoTile DisplayedTile;
	bool bTileVisualsReady = false;
	void ConfigurePipHalf(int32 HalfIndex, int32 PipValue);
	void UpdateVisualStyle();
};

UCLASS()
class DOMINONLINE_API ADominoBoardVisualizer : public AActor
{
	GENERATED_BODY()
public:
	ADominoBoardVisualizer();
	virtual void BeginPlay() override;

	virtual void Tick(float DeltaTime) override;
	bool GetLatestTilePresentation(const TArray<FDominoPublicBoardTile>& History,
		FTransform& OutTransform, int32& OutLeft, int32& OutRight, int32& OutSequence) const;
	void DeferTileReveal(int32 Sequence, float Seconds);
	void SetPresentationHistory(const TArray<FDominoPublicBoardTile>* History, bool bInHideBoard, bool bInIndependentHistory = false);
	static struct FDominoBoardLayoutSettings GetV2ReadabilitySettings();
	/** Public visual footprint, including the landing/recenter transition. No hand data. */
	FBox GetPresentationBounds() const;
	bool GetPlacementPreview(const TArray<FDominoPublicBoardTile>& History,
		const struct FDominoTile& Tile, int32 Side, FTransform& OutTransform,
		int32& OutNegativePip, int32& OutPositivePip) const;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> PresentationRoot;

	/** Green felt surface; retained as TableMesh for board-height compatibility. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> TableMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> TableBase;

	UPROPERTY(VisibleAnywhere)
	TArray<TObjectPtr<UStaticMeshComponent>> TableRails;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Seat0;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Seat1;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Seat2;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Seat3;

private:
	UPROPERTY()
	TArray<ADominoTileActor*> PlayedVisualTiles;

	TArray<FDominoPublicBoardTile> LastPlayedHistory;
	TMap<int32, TWeakObjectPtr<ADominoTileActor>> TilesBySequence;
	TMap<int32, float> RevealTimes;
	TSet<int32> PendingPlacementSounds;
	// A newly accepted tile lands against the currently displayed endpoint.
	// Only after landing does the whole chain ease back to its centered pose.
	TMap<int32, FTransform> CenteredTileTransforms;
	FVector RecenterFrom = FVector::ZeroVector;
	float RecenterStart = -1.f;
	FVector CurrentCenterOffset() const;
	int32 LandingSequence = INDEX_NONE;
	float LandingStart = 0.f;
	FTransform LandingFinal;
	/** The tile that ended the hand by emptying a hand is slammed down instead of placed. */
	int32 SlamSequence = INDEX_NONE;
	bool bLandingSlam = false;
	float SlamImpactTime = -1.f;
	float SlamHopStart = -1.f;
	static constexpr float PlaceSeconds = .24f;
	static constexpr float SlamSeconds = .34f;
	static constexpr float SlamHopSeconds = .18f;
	bool bHistoryObserved = false;
	bool bWasMatchComplete = false;
	bool bOverrideHistory = false, bHideBoard = false;
	bool bIndependentHistory = false;
	TArray<FDominoPublicBoardTile> OverrideHistory;
};
