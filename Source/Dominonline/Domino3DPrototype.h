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

	void SetPips(int32 Left, int32 Right);
	void SetSelected(bool bInSelected);
	void SetAsHandTile();

	UFUNCTION()
	void OnTileClicked(UPrimitiveComponent* TouchedComponent, FKey ButtonPressed);

private:
	UPROPERTY()
	TObjectPtr<UStaticMesh> V2TileMeshAsset;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> V2IvoryMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> V2SelectedMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> V2GrooveMaterial;

	bool bUsingV2TileAsset = false;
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
	void SetPresentationHistory(const TArray<FDominoPublicBoardTile>* History, bool bInHideBoard);
	static struct FDominoBoardLayoutSettings GetV2ReadabilitySettings();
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
	bool bHistoryObserved = false;
	bool bWasMatchComplete = false;
	bool bOverrideHistory = false, bHideBoard = false;
	TArray<FDominoPublicBoardTile> OverrideHistory;
};
