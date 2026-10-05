// Copyright Epic Games, Inc. All Rights Reserved.

#include "Domino3DPrototype.h"
#include "DominoBoardLayout.h"
#include "DominoTablePresentation.h"
#include "DominoTile.h"
#include "DominoPresentationAudio.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "DominoPlayerController.h"
#include "DominoPrototypeHUDWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/SceneComponent.h"

namespace DominoClassicVisuals
{
	const FName ColorParameter(TEXT("Color"));
	const FVector DominoIvory(0.92f, 0.84f, 0.66f);
	const FVector DominoSelected(1.0f, 0.58f, 0.08f);
	const FVector PipColor(0.012f, 0.018f, 0.015f);
	const FVector FeltColor(0.018f, 0.19f, 0.105f);
	const FVector WoodColor(0.20f, 0.055f, 0.018f);
	const FVector DarkWoodColor(0.075f, 0.018f, 0.008f);
	const FVector GoldColor(0.72f, 0.40f, 0.07f);
}

static FDominoBoardLayoutSettings V2BoardSettings()
{
	FDominoBoardLayoutSettings Settings;
	Settings.TileLength = 8.f;
	Settings.TileWidth = 4.f;
	Settings.TileHeight = 0.9f;
	Settings.NormalGap = 0.34f;
	Settings.DoubleGap = 0.5f;
	Settings.TurnMargin = 2.f;
	Settings.RowSpacing = 10.f;
	Settings.SafeXExtent = Settings.SafeYExtent = 48.f;
	const float Scale = DominoTablePresentation::SizeScale;
	Settings.TileLength *= Scale; Settings.TileWidth *= Scale;
	Settings.NormalGap *= Scale; Settings.DoubleGap *= Scale;
	Settings.TurnMargin *= Scale; Settings.RowSpacing *= Scale;
	Settings.SafeXExtent *= Scale; Settings.SafeYExtent *= Scale;
	return Settings;
}

FDominoBoardLayoutSettings ADominoBoardVisualizer::GetV2ReadabilitySettings() { return V2BoardSettings(); }

bool ADominoBoardVisualizer::GetLatestTilePresentation(const TArray<FDominoPublicBoardTile>& History,
	FTransform& OutTransform, int32& OutLeft, int32& OutRight, int32& OutSequence) const
{
	if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2"))) return false;
	TArray<FDominoBoardTileLayout> Layout;
	if (!FDominoBoardLayout::Calculate(History, Layout, V2BoardSettings()) || Layout.IsEmpty()) return false;
	const FDominoBoardTileLayout& Latest = Layout.Last();
	OutTransform = FTransform(Latest.Rotation, Latest.Position + FVector(0, 0, 74.9f),
		FVector(DominoTablePresentation::PlacedTileScale, DominoTablePresentation::PlacedTileScale, 1.f)) * GetActorTransform();
	OutLeft = Latest.NegativeAxisPip;
	OutRight = Latest.PositiveAxisPip;
	OutSequence = History[Latest.PublicTileIndex].PlacementSequence;
	return true;
}

bool ADominoBoardVisualizer::GetPlacementPreview(const TArray<FDominoPublicBoardTile>& History,
	const FDominoTile& Tile, int32 Side, FTransform& OutTransform,
	int32& OutNegativePip, int32& OutPositivePip) const
{
	if ((Side != 0 && Side != 1) || !Tile.IsValid()) return false;
	TArray<FDominoPublicBoardTile> Preview = History;
	FDominoPublicBoardTile Next{Tile.Left, Tile.Right, Tile.Left, Tile.Right,
		History.Num(), History.IsEmpty() ? INDEX_NONE : Side};
	if (!History.IsEmpty())
	{
		const int32 Open = Side == 0 ? History[0].OrientedLeft : History.Last().OrientedRight;
		if (Tile.Left != Open && Tile.Right != Open) return false;
		if ((Side == 0 && Tile.Right != Open) || (Side == 1 && Tile.Left != Open))
		{
			Next.OrientedLeft = Tile.Right; Next.OrientedRight = Tile.Left;
		}
	}
	if (!History.IsEmpty() && Side == 0) Preview.Insert(Next, 0);
	else Preview.Add(Next);
	int32 Sequence;
	return GetLatestTilePresentation(Preview, OutTransform, OutNegativePip, OutPositivePip, Sequence);
}

void ADominoBoardVisualizer::DeferTileReveal(int32 Sequence, float Seconds)
{
	RevealTimes.Add(Sequence, GetWorld()->GetTimeSeconds() + Seconds);
	if (const auto* Found = TilesBySequence.Find(Sequence))
	{
		if (ADominoTileActor* Tile = Found->Get()) Tile->SetActorHiddenInGame(true);
	}
}

ADominoTileActor::ADominoTileActor()
{
	PrimaryActorTick.bCanEverTick = false;

	TileMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TileMesh"));
	RootComponent = TileMesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));
	if (CubeMesh.Succeeded())
	{
		TileMesh->SetStaticMesh(CubeMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TileMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
	if (TileMaterial.Succeeded()) TileMesh->SetMaterial(0, TileMaterial.Object);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> V2TileAsset(TEXT("/Game/Art/V2/Domino/SM_V2_DominoTile.SM_V2_DominoTile"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> V2Ivory(TEXT("/Game/Art/V2/Materials/Instances/MI_V2_DominoIvory.MI_V2_DominoIvory"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> V2Selected(TEXT("/Game/Art/V2/Materials/Instances/MI_V2_DominoSelected.MI_V2_DominoSelected"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> V2Groove(TEXT("/Game/Art/V2/Materials/Instances/MI_V2_DominoGroove.MI_V2_DominoGroove"));
	if (V2TileAsset.Succeeded()) V2TileMeshAsset = V2TileAsset.Object;
	if (V2Ivory.Succeeded()) V2IvoryMaterial = V2Ivory.Object;
	if (V2Selected.Succeeded()) V2SelectedMaterial = V2Selected.Object;
	if (V2Groove.Succeeded()) V2GrooveMaterial = V2Groove.Object;

	// A domino is roughly 2x1. Scale cube (100x100x100) to 40x20x5.
	TileMesh->SetWorldScale3D(FVector(0.4f, 0.2f, 0.05f));
	TileMesh->SetCastShadow(true);

	LeftText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("LeftText"));
	LeftText->SetupAttachment(TileMesh);
	LeftText->SetRelativeLocation(FVector(-25.0f, 0.0f, 51.0f));
	LeftText->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	LeftText->SetTextRenderColor(FColor::Black);
	LeftText->SetHorizontalAlignment(EHTA_Center);
	LeftText->SetVerticalAlignment(EVRTA_TextCenter);
	LeftText->SetWorldSize(30.0f);
	LeftText->SetVisibility(false);

	RightText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("RightText"));
	RightText->SetupAttachment(TileMesh);
	RightText->SetRelativeLocation(FVector(25.0f, 0.0f, 51.0f));
	RightText->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	RightText->SetTextRenderColor(FColor::Black);
	RightText->SetHorizontalAlignment(EHTA_Center);
	RightText->SetVerticalAlignment(EVRTA_TextCenter);
	RightText->SetWorldSize(30.0f);
	RightText->SetVisibility(false);

	CenterDivider = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CenterDivider"));
	CenterDivider->SetupAttachment(TileMesh);
	if (CubeMesh.Succeeded()) CenterDivider->SetStaticMesh(CubeMesh.Object);
	if (TileMaterial.Succeeded()) CenterDivider->SetMaterial(0, TileMaterial.Object);
	CenterDivider->SetRelativeLocation(FVector(0.f, 0.f, 52.f));
	CenterDivider->SetAbsolute(false, false, true);
	CenterDivider->SetRelativeScale3D(FVector(0.012f, 0.16f, 0.012f));
	CenterDivider->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CenterDivider->SetCastShadow(false);

	for (int32 PipIndex = 0; PipIndex < 12; ++PipIndex)
	{
		UStaticMeshComponent* Pip = CreateDefaultSubobject<UStaticMeshComponent>(
			*FString::Printf(TEXT("Pip_%02d"), PipIndex));
		Pip->SetupAttachment(TileMesh);
		if (SphereMesh.Succeeded()) Pip->SetStaticMesh(SphereMesh.Object);
		if (TileMaterial.Succeeded()) Pip->SetMaterial(0, TileMaterial.Object);
		Pip->SetAbsolute(false, false, true);
		Pip->SetRelativeScale3D(FVector(0.045f, 0.045f, 0.018f));
		Pip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pip->SetCastShadow(false);
		Pip->SetVisibility(false);
		PipMeshes.Add(Pip);
	}

	TileMesh->OnClicked.AddDynamic(this, &ADominoTileActor::OnTileClicked);
}

void ADominoTileActor::BeginPlay()
{
	Super::BeginPlay();
	const bool bIsV2Map = GetWorld()->GetMapName().Contains(TEXT("V2"));
	if (bIsV2Map)
	{
		bUsingV2TileAsset = V2TileMeshAsset != nullptr;
		if (bUsingV2TileAsset)
		{
			TileMesh->SetStaticMesh(V2TileMeshAsset);
			TileMesh->SetRelativeScale3D(FVector::OneVector);
			TileMesh->SetMaterial(0, V2GrooveMaterial);
			TileMesh->SetMaterial(1, V2IvoryMaterial);
			LeftText->SetVisibility(false);
			RightText->SetVisibility(false);
			// A real dark face line survives phone-size filtering better than the
			// narrow recessed substrate alone. It stays inside the ivory bevel.
			CenterDivider->SetAbsolute(false, false, false);
			CenterDivider->SetRelativeLocation(FVector(0.f, 0.f, 0.466f));
			CenterDivider->SetRelativeScale3D(FVector(0.0018f, 0.0215f, 0.0003f));
			CenterDivider->SetVisibility(true);
			UMaterialInterface* PipInk = LoadObject<UMaterialInterface>(nullptr,
				TEXT("/Game/Art/V2/Materials/M_V2_PipInk.M_V2_PipInk"));
			CenterDivider->SetMaterial(0, PipInk ? PipInk : V2GrooveMaterial.Get());
			// Painted tabletop pips need a flat disc, not a 960-triangle sphere.
			// The wider, separated marks retain each original logical pip value.
			UStaticMesh* PipDisc = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			for (UStaticMeshComponent* Pip : PipMeshes)
			{
				if (PipDisc) Pip->SetStaticMesh(PipDisc);
				Pip->SetMaterial(0, PipInk ? PipInk : V2GrooveMaterial.Get());
				Pip->SetAbsolute(false, false, false);
				Pip->SetRelativeScale3D(FVector(0.0068f, 0.0068f, 0.0003f));
			}
		}
	}
	CenterDivider->SetVectorParameterValueOnMaterials(
		DominoClassicVisuals::ColorParameter, DominoClassicVisuals::PipColor);
	for (UStaticMeshComponent* Pip : PipMeshes)
	{
		if (Pip)
		{
			Pip->SetVectorParameterValueOnMaterials(
				DominoClassicVisuals::ColorParameter, DominoClassicVisuals::PipColor);
		}
	}
    if (bIsV2Map && !bUsingV2TileAsset)
    {
        // These components use absolute scale, so the cafe-sized root cannot shrink them.
        CenterDivider->SetRelativeScale3D(FVector(0.0015f, 0.020f, 0.001f));
        for (UStaticMeshComponent* Pip : PipMeshes)
        {
            Pip->SetRelativeScale3D(FVector(0.0055f, 0.0055f, 0.0012f));
        }
    }
	UpdateVisualStyle();
}

void ADominoTileActor::SetPips(int32 Left, int32 Right)
{
	LeftText->SetText(FText::AsNumber(Left));
	RightText->SetText(FText::AsNumber(Right));
	ConfigurePipHalf(0, Left);
	ConfigurePipHalf(1, Right);
}

void ADominoTileActor::ConfigurePipHalf(int32 HalfIndex, int32 PipValue)
{
	static const FVector2D PipPositions[5][5] =
	{
		{ FVector2D(0.f, 0.f) },
		{ FVector2D(-11.f, -22.f), FVector2D(11.f, 22.f) },
		{ FVector2D(-11.f, -22.f), FVector2D(0.f, 0.f), FVector2D(11.f, 22.f) },
		{ FVector2D(-11.f, -22.f), FVector2D(-11.f, 22.f), FVector2D(11.f, -22.f), FVector2D(11.f, 22.f) },
		{ FVector2D(-11.f, -22.f), FVector2D(-11.f, 22.f), FVector2D(0.f, 0.f), FVector2D(11.f, -22.f), FVector2D(11.f, 22.f) },
	};

	const int32 SafePip = FMath::Clamp(PipValue, 0, 6);
	const int32 StartIndex = HalfIndex * 6;
	for (int32 Slot = 0; Slot < 6; ++Slot)
	{
		UStaticMeshComponent* Pip = PipMeshes.IsValidIndex(StartIndex + Slot)
			? PipMeshes[StartIndex + Slot]
			: nullptr;
		if (!Pip) continue;

		const bool bVisible = Slot < SafePip;
		Pip->SetVisibility(bVisible);
		if (bVisible)
		{
			FVector2D Position;
			if (SafePip == 6)
			{
				const int32 Row = Slot / 2;
				Position = FVector2D((Row - 1) * 12.f, (Slot % 2 == 0) ? -22.f : 22.f);
			}
			else
			{
				Position = PipPositions[SafePip - 1][Slot];
			}
			if (bUsingV2TileAsset)
			{
				const float HalfCenter = HalfIndex == 0 ? -1.25f : 1.25f;
				Pip->SetRelativeLocation(FVector(HalfCenter + Position.X * 0.065f, Position.Y * 0.031f, 0.466f));
			}
			else
			{
				const float HalfCenter = HalfIndex == 0 ? -25.f : 25.f;
				Pip->SetRelativeLocation(FVector(HalfCenter + Position.X, Position.Y, 52.f));
			}
		}
	}
}

void ADominoTileActor::SetAsHandTile()
{
	if (!bUsingV2TileAsset)
	{
		TileMesh->SetRelativeScale3D(FVector(0.70f, 0.35f, 0.08f));
	}
}

void ADominoTileActor::UpdateVisualStyle()
{
	if (bUsingV2TileAsset)
	{
		TileMesh->SetMaterial(1, bIsSelected && V2SelectedMaterial ? V2SelectedMaterial : V2IvoryMaterial);
		return;
	}
	TileMesh->SetVectorParameterValueOnMaterials(
		DominoClassicVisuals::ColorParameter,
		bIsSelected ? DominoClassicVisuals::DominoSelected : DominoClassicVisuals::DominoIvory);
}

void ADominoTileActor::SetSelected(bool bInSelected)
{
	if (bIsSelected != bInSelected)
	{
		bIsSelected = bInSelected;

		// Preserve the large V1 lift; imported V2 tiles use a restrained real-scale lift.
		const float SelectedLift = bUsingV2TileAsset ? 1.5f : 10.f;
		FVector Loc = GetActorLocation();
		if (bIsSelected)
		{
			Loc.Z += SelectedLift;
		}
		else
		{
			Loc.Z -= SelectedLift;
		}
		SetActorLocation(Loc);
		UpdateVisualStyle();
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

	PresentationRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PresentationRoot"));
	RootComponent = PresentationRoot;

	TableMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TableMesh"));
	TableMesh->SetupAttachment(PresentationRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TableMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
	if (CubeMesh.Succeeded())
	{
		TableMesh->SetStaticMesh(CubeMesh.Object);
	}
	if (TableMaterial.Succeeded()) TableMesh->SetMaterial(0, TableMaterial.Object);
	TableMesh->SetRelativeScale3D(FVector(10.4f, 10.4f, 0.10f));
	TableMesh->SetRelativeLocation(FVector(0.f, 0.f, -5.f));

	TableBase = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TableBase"));
	TableBase->SetupAttachment(PresentationRoot);
	if (CubeMesh.Succeeded()) TableBase->SetStaticMesh(CubeMesh.Object);
	if (TableMaterial.Succeeded()) TableBase->SetMaterial(0, TableMaterial.Object);
	TableBase->SetRelativeScale3D(FVector(11.6f, 11.6f, 0.36f));
	TableBase->SetRelativeLocation(FVector(0.f, 0.f, -23.f));

	auto CreateRail = [&](const TCHAR* Name, const FVector& Scale, const FVector& Location)
	{
		UStaticMeshComponent* Rail = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Rail->SetupAttachment(PresentationRoot);
		if (CubeMesh.Succeeded()) Rail->SetStaticMesh(CubeMesh.Object);
		if (TableMaterial.Succeeded()) Rail->SetMaterial(0, TableMaterial.Object);
		Rail->SetRelativeScale3D(Scale);
		Rail->SetRelativeLocation(Location);
		TableRails.Add(Rail);
		return Rail;
	};
	CreateRail(TEXT("FrontRail"), FVector(0.35f, 11.6f, 0.22f), FVector(-562.f, 0.f, 7.f));
	CreateRail(TEXT("BackRail"), FVector(0.35f, 11.6f, 0.22f), FVector(562.f, 0.f, 7.f));
	CreateRail(TEXT("LeftRail"), FVector(10.9f, 0.35f, 0.22f), FVector(0.f, -562.f, 7.f));
	CreateRail(TEXT("RightRail"), FVector(10.9f, 0.35f, 0.22f), FVector(0.f, 562.f, 7.f));

	auto CreateSeat = [&](const TCHAR* Name, FVector Offset) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Seat = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Seat->SetupAttachment(PresentationRoot);
		if (CubeMesh.Succeeded()) Seat->SetStaticMesh(CubeMesh.Object);
		if (TableMaterial.Succeeded()) Seat->SetMaterial(0, TableMaterial.Object);
		Seat->SetRelativeScale3D(FVector(0.9f, 1.7f, 0.16f));
		Seat->SetRelativeLocation(Offset);
		return Seat;
	};

	Seat0 = CreateSeat(TEXT("Seat0"), FVector(-555.f, 0.f, 22.f));
	Seat1 = CreateSeat(TEXT("Seat1"), FVector(0.f, -555.f, 22.f));
	Seat1->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
	Seat2 = CreateSeat(TEXT("Seat2"), FVector(555.f, 0.f, 22.f));
	Seat3 = CreateSeat(TEXT("Seat3"), FVector(0.f, 555.f, 22.f));
	Seat3->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
}

void ADominoBoardVisualizer::BeginPlay()
{
	Super::BeginPlay();
	if (GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
		TableMesh->SetVisibility(false);
		TableBase->SetVisibility(false);
		for (auto Rail : TableRails) if (Rail) Rail->SetVisibility(false);
		if (Seat0) Seat0->SetVisibility(false);
		if (Seat1) Seat1->SetVisibility(false);
		if (Seat2) Seat2->SetVisibility(false);
		if (Seat3) Seat3->SetVisibility(false);
	}
	TableMesh->SetVectorParameterValueOnMaterials(
		DominoClassicVisuals::ColorParameter, DominoClassicVisuals::FeltColor);
	TableBase->SetVectorParameterValueOnMaterials(
		DominoClassicVisuals::ColorParameter, DominoClassicVisuals::DarkWoodColor);
	for (UStaticMeshComponent* Rail : TableRails)
	{
		if (Rail)
		{
			Rail->SetVectorParameterValueOnMaterials(
				DominoClassicVisuals::ColorParameter, DominoClassicVisuals::WoodColor);
		}
	}
	for (UStaticMeshComponent* Seat : { Seat0.Get(), Seat1.Get(), Seat2.Get(), Seat3.Get() })
	{
		if (Seat)
		{
			Seat->SetVectorParameterValueOnMaterials(
				DominoClassicVisuals::ColorParameter, DominoClassicVisuals::GoldColor);
		}
	}
}

void ADominoBoardVisualizer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	for (auto It = RevealTimes.CreateIterator(); It; ++It)
	{
		if (GetWorld()->GetTimeSeconds() >= It.Value())
		{
			if (const auto* Found = TilesBySequence.Find(It.Key()))
			{
				if (ADominoTileActor* Tile = Found->Get()) Tile->SetActorHiddenInGame(bHideBoard);
			}
			It.RemoveCurrent();
		}
	}

	if (ADominoGameState* GS = GetWorld()->GetGameState<ADominoGameState>())
	{
		const auto& History = bOverrideHistory ? OverrideHistory : GS->PublicPlayedTiles;
		bool bMatchComplete = (GS->GameplayPhase == EDominoGameplayPhase::MatchComplete);
		const bool bKeepFinalBoard = GetWorld()->GetMapName().Contains(TEXT("V2"));
		if (bMatchComplete && !bWasMatchComplete)
		{
			// V2 results retain the confirmed public chain, including the winning
			// tile. V1 keeps its established match-end clearing behavior.
			if (!bKeepFinalBoard)
			{
				for (ADominoTileActor* Tile : PlayedVisualTiles) { if (Tile) Tile->Destroy(); }
				PlayedVisualTiles.Empty();
				LastPlayedHistory.Reset();
				TilesBySequence.Reset();
				RevealTimes.Reset();
			}
			bWasMatchComplete = true;
		}
		else if (!bMatchComplete)
		{
			bWasMatchComplete = false;
		}

		if ((!bMatchComplete || bKeepFinalBoard) && History != LastPlayedHistory)
		{
			if (History.Num() < LastPlayedHistory.Num()) PendingPlacementSounds.Reset();
			if (bHistoryObserved && bKeepFinalBoard && History.Num() > LastPlayedHistory.Num())
			{
				int32 Newest = INDEX_NONE;
				for (const auto& Tile : History) Newest = FMath::Max(Newest,Tile.PlacementSequence);
				PendingPlacementSounds.Add(Newest);
			}
			LastPlayedHistory = History;
			if (History.Num() < PlayedVisualTiles.Num()) RevealTimes.Reset();
			TilesBySequence.Reset();
			for (ADominoTileActor* Tile : PlayedVisualTiles) { if (Tile) Tile->Destroy(); }
			PlayedVisualTiles.Empty();

			TArray<FDominoBoardTileLayout> Layout;
			FDominoBoardLayoutSettings Settings;
			if (GetWorld()->GetMapName().Contains(TEXT("V2")))
			{
				Settings = V2BoardSettings();
			}
			if (!FDominoBoardLayout::Calculate(History, Layout, Settings))
			{
				UE_LOG(LogTemp, Warning, TEXT("Public domino board cannot fit configured layout or has incomplete metadata"));
				return;
			}
			for (const auto& Placement : Layout)
			{
				ADominoTileActor* NewTile = GetWorld()->SpawnActor<ADominoTileActor>();
				if (!NewTile) continue;
				NewTile->SetPips(Placement.NegativeAxisPip, Placement.PositiveAxisPip);
				// The mesh is the actor root. Scale it directly to the layout footprint;
				// actor scaling here would multiply its existing 40x20x5 hand scale.
				NewTile->TileMesh->SetRelativeScale3D(NewTile->IsUsingV2TileAsset()
					? FVector::OneVector
					: FVector(Settings.TileLength, Settings.TileWidth, Settings.TileHeight) / 100.f);

				// Fix non-uniform scale distortion that makes text extremely thin/unreadable
				NewTile->LeftText->SetWorldScale3D(FVector(1.0f));
				NewTile->RightText->SetWorldScale3D(FVector(1.0f));

				// Anchor to the actual tabletop surface, never an assumed world Z.
				const float TableTop = GetWorld()->GetMapName().Contains(TEXT("V2"))
					? (NewTile->IsUsingV2TileAsset() ? 74.9f : 77.6f) // Imported V2 felt top / fallback top
					: (TableMesh->Bounds.Origin.Z + TableMesh->Bounds.BoxExtent.Z);

				// Explicit transform composition
				const FRotator BaseMeshFlatRotation = FRotator(0.0f, 0.0f, 0.0f);
				const FRotator BoardHeadingYaw = Placement.Rotation;
				NewTile->SetActorLocationAndRotation(Placement.Position + FVector(0, 0, TableTop), BaseMeshFlatRotation + BoardHeadingYaw);
				if (GetWorld()->GetMapName().Contains(TEXT("V2")))
				{
					NewTile->SetActorTransform(FTransform(BoardHeadingYaw,
						Placement.Position + FVector(0, 0, TableTop),
						FVector(DominoTablePresentation::PlacedTileScale, DominoTablePresentation::PlacedTileScale, 1.f)) * GetActorTransform());
				}

				PlayedVisualTiles.Add(NewTile);
				const int32 Sequence = History[Placement.PublicTileIndex].PlacementSequence;
				TilesBySequence.Add(Sequence, NewTile);
				NewTile->SetActorHiddenInGame(bHideBoard || RevealTimes.Contains(Sequence));
			}
		}
	}
	bHistoryObserved = true;
	if (!bHideBoard)
	{
		for (auto It=PendingPlacementSounds.CreateIterator();It;++It)
		{
			if (const auto* Found=TilesBySequence.Find(*It))
			{
				if (ADominoTileActor* Tile=Found->Get(); Tile && !Tile->IsHidden())
				{
					UDominoPresentationAudio::PlayCue(this,EDominoPresentationCue::DominoPlaced);
					UE_LOG(LogTemp,Verbose,TEXT("V2_TILE_LANDED Sequence=%d Time=%.3f"),*It,GetWorld()->GetTimeSeconds());
					It.RemoveCurrent();
				}
			}
		}
	}
}

void ADominoBoardVisualizer::SetPresentationHistory(const TArray<FDominoPublicBoardTile>* History, bool bInHideBoard)
{
	bOverrideHistory = History != nullptr;
	if (History && OverrideHistory != *History) OverrideHistory = *History;
	bHideBoard = bInHideBoard;
	for (const auto& Pair : TilesBySequence) if (ADominoTileActor* Tile = Pair.Value.Get())
		Tile->SetActorHiddenInGame(bInHideBoard || RevealTimes.Contains(Pair.Key));
}
