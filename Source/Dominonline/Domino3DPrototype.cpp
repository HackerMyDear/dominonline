// Copyright Epic Games, Inc. All Rights Reserved.

#include "Domino3DPrototype.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "DominoPlayerController.h"
#include "DominoPrototypeHUDWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/StaticMesh.h"

ADominoTileActor::ADominoTileActor()
{
	PrimaryActorTick.bCanEverTick = false;

	TileMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TileMesh"));
	RootComponent = TileMesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		TileMesh->SetStaticMesh(CubeMesh.Object);
	}

	// A domino is roughly 2x1. Scale cube (100x100x100) to 40x20x5.
	TileMesh->SetWorldScale3D(FVector(0.4f, 0.2f, 0.05f));

	LeftText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("LeftText"));
	LeftText->SetupAttachment(TileMesh);
	LeftText->SetRelativeLocation(FVector(-25.0f, 0.0f, 51.0f));
	LeftText->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	LeftText->SetTextRenderColor(FColor::Black);
	LeftText->SetHorizontalAlignment(EHTA_Center);
	LeftText->SetVerticalAlignment(EVRTA_TextCenter);
	LeftText->SetWorldSize(30.0f);

	RightText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("RightText"));
	RightText->SetupAttachment(TileMesh);
	RightText->SetRelativeLocation(FVector(25.0f, 0.0f, 51.0f));
	RightText->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	RightText->SetTextRenderColor(FColor::Black);
	RightText->SetHorizontalAlignment(EHTA_Center);
	RightText->SetVerticalAlignment(EVRTA_TextCenter);
	RightText->SetWorldSize(30.0f);

	TileMesh->OnClicked.AddDynamic(this, &ADominoTileActor::OnTileClicked);
}

void ADominoTileActor::SetPips(int32 Left, int32 Right)
{
	LeftText->SetText(FText::AsNumber(Left));
	RightText->SetText(FText::AsNumber(Right));
}

void ADominoTileActor::SetSelected(bool bInSelected)
{
	if (bIsSelected != bInSelected)
	{
		bIsSelected = bInSelected;

		// Visual highlight: slightly lift the tile if selected
		FVector Loc = GetActorLocation();
		if (bIsSelected)
		{
			Loc.Z += 10.0f;
		}
		else
		{
			Loc.Z -= 10.0f;
		}
		SetActorLocation(Loc);
	}
}

void ADominoTileActor::OnTileClicked(UPrimitiveComponent* TouchedComponent, FKey ButtonPressed)
{
	if (HandIndex != INDEX_NONE)
	{
		if (ADominoPlayerController* PC = Cast<ADominoPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			if (UDominoPrototypeHUDWidget* HUD = PC->GetPrototypeHUDWidget())
			{
				HUD->TrySelectHandIndex(HandIndex);
			}
		}
	}
}

ADominoBoardVisualizer::ADominoBoardVisualizer()
{
	PrimaryActorTick.bCanEverTick = true;

	TableMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TableMesh"));
	RootComponent = TableMesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		TableMesh->SetStaticMesh(CubeMesh.Object);
	}
	TableMesh->SetWorldScale3D(FVector(10.0f, 10.0f, 0.2f));
	TableMesh->SetRelativeLocation(FVector(0, 0, -10.0f));

	auto CreateSeat = [&](const TCHAR* Name, FVector Offset) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Seat = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Seat->SetupAttachment(TableMesh);
		if (CubeMesh.Succeeded()) Seat->SetStaticMesh(CubeMesh.Object);
		Seat->SetWorldScale3D(FVector(0.5f, 0.5f, 0.5f));
		Seat->SetRelativeLocation(Offset);
		return Seat;
	};

	Seat0 = CreateSeat(TEXT("Seat0"), FVector(-60.0f, 0.0f, 25.0f));
	Seat1 = CreateSeat(TEXT("Seat1"), FVector(0.0f, -60.0f, 25.0f));
	Seat2 = CreateSeat(TEXT("Seat2"), FVector(60.0f, 0.0f, 25.0f));
	Seat3 = CreateSeat(TEXT("Seat3"), FVector(0.0f, 60.0f, 25.0f));
}

void ADominoBoardVisualizer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (ADominoGameState* GS = GetWorld()->GetGameState<ADominoGameState>())
	{
		bool bMatchComplete = (GS->GameplayPhase == EDominoGameplayPhase::MatchComplete);
		if (bMatchComplete && !bWasMatchComplete)
		{
			// Clear board on match end
			for (ADominoTileActor* Tile : PlayedVisualTiles) { if (Tile) Tile->Destroy(); }
			PlayedVisualTiles.Empty();
			LastPlayedCount = 0;
			bWasMatchComplete = true;
		}
		else if (!bMatchComplete)
		{
			bWasMatchComplete = false;
		}

		if (!bMatchComplete && (GS->PublicPlayedTiles.Num() != LastPlayedCount || (GS->PublicPlayedTiles.Num() == 0 && LastPlayedCount != 0)))
		{
			LastPlayedCount = GS->PublicPlayedTiles.Num();

			for (ADominoTileActor* Tile : PlayedVisualTiles) { if (Tile) Tile->Destroy(); }
			PlayedVisualTiles.Empty();

			for (int32 i = 0; i < GS->PublicPlayedTiles.Num(); ++i)
			{
				const FDominoPublicBoardTile& PublicTile = GS->PublicPlayedTiles[i];
				ADominoTileActor* NewTile = GetWorld()->SpawnActor<ADominoTileActor>();
				NewTile->SetPips(PublicTile.LeftPip, PublicTile.RightPip);

				float YPos = (i - (GS->PublicPlayedTiles.Num() / 2.0f)) * 42.0f;
				NewTile->SetActorLocation(FVector(0.0f, YPos, 2.0f));

				// Ensure correct visual flow based on orientation.
				if (PublicTile.LeftPip == PublicTile.OrientedLeft && PublicTile.LeftPip != PublicTile.RightPip)
				{
					NewTile->SetActorRotation(FRotator(0, 90, 0));
				}
				else if (PublicTile.RightPip == PublicTile.OrientedLeft && PublicTile.LeftPip != PublicTile.RightPip)
				{
					NewTile->SetActorRotation(FRotator(0, -90, 0));
				}
				else if (PublicTile.LeftPip == PublicTile.RightPip)
				{
					// Doubles are placed perpendicular
					NewTile->SetActorRotation(FRotator(0, 0, 0));
				}

				PlayedVisualTiles.Add(NewTile);
			}
		}
	}
}
