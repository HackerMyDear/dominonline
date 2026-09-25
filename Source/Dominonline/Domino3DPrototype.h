// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DominoGameState.h"
#include "Domino3DPrototype.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS()
class DOMINONLINE_API ADominoTileActor : public AActor
{
	GENERATED_BODY()
public:
	ADominoTileActor();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> TileMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> LeftText;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> RightText;

	int32 HandIndex = INDEX_NONE;
	bool bIsSelected = false;

	void SetPips(int32 Left, int32 Right);
	void SetSelected(bool bInSelected);

	UFUNCTION()
	void OnTileClicked(UPrimitiveComponent* TouchedComponent, FKey ButtonPressed);
};

UCLASS()
class DOMINONLINE_API ADominoBoardVisualizer : public AActor
{
	GENERATED_BODY()
public:
	ADominoBoardVisualizer();

	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> TableMesh;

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
	bool bWasMatchComplete = false;
};
