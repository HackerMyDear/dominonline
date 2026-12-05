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
	// The pack mesh is 5 x 2.5 cm. Keep layout and visible footprint in step.
	Settings.TileLength = 5.f * DominoTablePresentation::PlacedTileScale;
	Settings.TileWidth = 2.5f * DominoTablePresentation::PlacedTileScale;
	Settings.TileHeight = 0.9f;
	Settings.NormalGap = 0.34f;
	Settings.DoubleGap = 0.5f;
	Settings.TurnMargin = 2.f;
	Settings.RowSpacing = 12.5f;
	Settings.SafeXExtent = 45.f;
	Settings.SafeYExtent = 58.f;
	Settings.bCenterFootprint = true;
	const float Scale = DominoTablePresentation::SizeScale;
	Settings.NormalGap *= Scale; Settings.DoubleGap *= Scale;
	Settings.TurnMargin *= Scale; Settings.RowSpacing *= Scale;
	Settings.SafeXExtent *= Scale; Settings.SafeYExtent *= Scale;
	return Settings;
}

FDominoBoardLayoutSettings ADominoBoardVisualizer::GetV2ReadabilitySettings() { return V2BoardSettings(); }

static FVector PreviousOpeningOffset(const TArray<FDominoPublicBoardTile>& History,
	const TArray<FDominoBoardTileLayout>& Layout)
{
	if (History.Num() < 2 || Layout.IsEmpty()) return FVector::ZeroVector;
	TArray<FDominoPublicBoardTile> Previous = History;
	Previous.RemoveAll([&](const auto& Tile) { return Tile.PlacementSequence == History.Num()-1; });
	TArray<FDominoBoardTileLayout> PreviousLayout;
	if (!FDominoBoardLayout::Calculate(Previous, PreviousLayout, V2BoardSettings()) || PreviousLayout.IsEmpty())
		return FVector::ZeroVector;
	// Calculate returns chronological order: element zero is sequence zero,
	// even when the newest left extension is first in logical History order.
	return PreviousLayout[0].Position - Layout[0].Position;
}

FVector ADominoBoardVisualizer::CurrentCenterOffset() const
{
	if (RecenterStart < 0.f || !GetWorld()) return FVector::ZeroVector;
	const float Alpha = FMath::Clamp((GetWorld()->GetTimeSeconds()-RecenterStart)/.35f, 0.f, 1.f);
	return RecenterFrom * (1.f-Alpha*Alpha*(3.f-2.f*Alpha));
}

bool ADominoBoardVisualizer::GetLatestTilePresentation(const TArray<FDominoPublicBoardTile>& History,
	FTransform& OutTransform, int32& OutLeft, int32& OutRight, int32& OutSequence) const
{
	if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2"))) return false;
	TArray<FDominoBoardTileLayout> Layout;
	if (!FDominoBoardLayout::Calculate(History, Layout, V2BoardSettings()) || Layout.IsEmpty()) return false;
	const FDominoBoardTileLayout& Latest = Layout.Last();
	const FVector Offset = History.Num() <= 1 ? FVector::ZeroVector
		: CurrentCenterOffset() + (History == LastPlayedHistory ? FVector::ZeroVector : PreviousOpeningOffset(History, Layout));
	OutTransform = FTransform(Latest.Rotation, Latest.Position + Offset + FVector(0, 0, 74.9f),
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
	if (Sequence == LastPlayedHistory.Num()-1 && !RecenterFrom.IsNearlyZero())
		RecenterStart = FMath::Max(RecenterStart, GetWorld()->GetTimeSeconds()+Seconds+.24f);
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
	BoardContact = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardContact"));
	BoardContact->SetupAttachment(TileMesh);
	BoardContact->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoardContact->SetCastShadow(false);
	BoardContact->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ContactPlane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (ContactPlane.Succeeded()) BoardContact->SetStaticMesh(ContactPlane.Object);
	BoardContact->SetRelativeLocation(FVector(0.f, 0.f, -.43f));
	BoardContact->SetRelativeScale3D(FVector(.057f, .032f, 1.f));
	PackFaceMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PackFaceMesh"));
	PackFaceMesh->SetupAttachment(TileMesh);
	PackFaceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PackFaceMesh->SetVisibility(false);
	PackFaceMesh->SetCastShadow(true);
	for (int32 Left = 0; Left <= 6; ++Left)
	{
		for (int32 Right = Left; Right <= 6; ++Right)
		{
			const FString Path = FString::Printf(TEXT("/Game/Art/V2/Domino/PackRev1/SM_Domino_%d%d.SM_Domino_%d%d"),
				Left, Right, Left, Right);
			ConstructorHelpers::FObjectFinder<UStaticMesh> Face(*Path);
			PackTileMeshAssets.Add(Face.Object);
		}
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PackDefault(
		TEXT("/Game/Art/V2/Domino/PackRev1/MI_DominoPack_Default.MI_DominoPack_Default"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PackSelected(
		TEXT("/Game/Art/V2/Domino/PackRev1/MI_DominoPack_Selected.MI_DominoPack_Selected"));
	PackDefaultMaterial = PackDefault.Object;
	PackSelectedMaterial = PackSelected.Object;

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
		TileMesh->SetLightingChannels(true,false,true);
		PackFaceMesh->SetLightingChannels(true,false,true);
		CenterDivider->SetLightingChannels(true,false,true);
		for(UStaticMeshComponent* Pip:PipMeshes) if(Pip) Pip->SetLightingChannels(true,false,true);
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
			CenterDivider->SetRelativeScale3D(FVector(0.0022f, 0.0215f, 0.0003f));
			CenterDivider->SetVisibility(true);
			UMaterialInterface* PipInk = LoadObject<UMaterialInterface>(nullptr,
				TEXT("/Game/Art/V2/Materials/M_V2_PipInk.M_V2_PipInk"));
			// Rotate only a far, foreshortened six pattern in the material. The
			// tile, values, authored centers and all other pip patterns stay fixed.
			V2PipInkMaterial = PipInk;
			V2AdaptiveSixInkMaterial = LoadObject<UMaterialInterface>(nullptr,
				TEXT("/Game/Art/V2/Materials/M_V2_PipInkAdaptiveSix.M_V2_PipInkAdaptiveSix"));
			CenterDivider->SetMaterial(0, PipInk ? PipInk : V2GrooveMaterial.Get());
			// A 24-sided, 92-triangle disc keeps dark marks stable without texture
			// mips. Dense sixes use a restrained oval and wider row spacing for
			// more pixel coverage while retaining six separated marks.
			UStaticMesh* PipDisc = LoadObject<UStaticMesh>(nullptr,
				TEXT("/Game/Art/V2/Domino/SM_V2_ReadablePipDisc.SM_V2_ReadablePipDisc"));
			if (!PipDisc)
			{
				PipDisc = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			}
			for (UStaticMeshComponent* Pip : PipMeshes)
			{
				if (PipDisc) Pip->SetStaticMesh(PipDisc);
				Pip->SetMaterial(0, PipInk ? PipInk : V2GrooveMaterial.Get());
				Pip->SetAbsolute(false, false, false);
				Pip->SetRelativeScale3D(FVector(0.0075f, 0.0075f, 0.0003f));
				Pip->SetEvaluateWorldPositionOffset(true);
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
	// The layout root keeps its established dimensions; only this child rotates
	// when the authored face must represent the opposite ordered pair.
	bUsingPackTileAsset = bUsingV2TileAsset && PackDefaultMaterial && PackSelectedMaterial
		&& PackTileMeshAssets.Num() == 28
		&& !PackTileMeshAssets.Contains(nullptr);
	if (bUsingPackTileAsset)
	{
		TileMesh->SetVisibility(false, false);
		TileMesh->SetCastShadow(false);
		PackFaceMesh->SetStaticMesh(PackTileMeshAssets[0]);
		PackFaceMesh->SetVisibility(true);
		CenterDivider->SetVisibility(false);
		for (UStaticMeshComponent* Pip : PipMeshes) Pip->SetVisibility(false);
	}
	bTileVisualsReady = true;
	SetPips(DisplayedTile.Left, DisplayedTile.Right);
}

void ADominoTileActor::SetPips(int32 Left, int32 Right)
{
	if (!FDominoTile::IsValidPip(Left) || !FDominoTile::IsValidPip(Right)) return;
	DisplayedTile = FDominoTile(Left, Right);
	LeftText->SetText(FText::AsNumber(Left));
	RightText->SetText(FText::AsNumber(Right));
	// Deferred spawn and pre-BeginPlay configuration must survive asset setup.
	// Legacy V1 editor fixtures retain immediate procedural-face updates.
	if (!bTileVisualsReady && GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2"))) return;
	if (bUsingPackTileAsset)
	{
		const int32 SafeLeft = FMath::Clamp(Left, 0, 6);
		const int32 SafeRight = FMath::Clamp(Right, 0, 6);
		const int32 Low = FMath::Min(SafeLeft, SafeRight);
		const int32 High = FMath::Max(SafeLeft, SafeRight);
		const int32 MeshIndex = Low * 7 - Low * (Low - 1) / 2 + High - Low;
		PackFaceMesh->SetStaticMesh(PackTileMeshAssets[MeshIndex]);
		PackFaceMesh->SetRelativeRotation(FRotator(0.f, SafeLeft > SafeRight ? 180.f : 0.f, 0.f));
		UpdateVisualStyle();
		return;
	}
	ConfigurePipHalf(0, Left);
	ConfigurePipHalf(1, Right);
	UpdateVisualStyle();
}

void ADominoTileActor::SetOnTableSurface()
{
	if (!bUsingV2TileAsset || !BoardContact) return;
	if (UMaterialInterface* Contact = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Art/V2/Visual3DSprint/M_V3D_TileContact.M_V3D_TileContact"), nullptr, LOAD_NoWarn))
	{
		BoardContact->SetMaterial(0, Contact);
		BoardContact->SetVisibility(true);
	}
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
		if (bUsingV2TileAsset)
		{
			// Keep the three-row axis restrained; increase dark area along the
			// two-column axis without closing the row gap at phone resolution.
			const FVector DiameterScale = SafePip == 6
				? FVector(.0058f, .0070f, .0003f)
				: FVector(.0075f, .0075f, .0003f);
			Pip->SetRelativeScale3D(DiameterScale);
			Pip->SetCustomPrimitiveDataFloat(0, SafePip == 6 ? 1.f : 0.f);
			Pip->SetCustomPrimitiveDataFloat(1, SafePip == 6 ? static_cast<float>((Slot / 2) - 1) : 0.f);
			Pip->SetCustomPrimitiveDataFloat(2, SafePip == 6 ? (Slot % 2 == 0 ? -1.f : 1.f) : 0.f);
			if (UMaterialInterface* Ink = SafePip == 6 && V2AdaptiveSixInkMaterial
				? V2AdaptiveSixInkMaterial.Get() : V2PipInkMaterial.Get())
			{
				Pip->SetMaterial(0, Ink);
			}
		}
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
				const float HalfDistance = SafePip == 6 ? 1.29f : 1.25f;
				const float HalfCenter = HalfIndex == 0 ? -HalfDistance : HalfDistance;
				const float RowOffset = SafePip == 6 ? ((Slot / 2) - 1) * .86f : Position.X * .065f;
				Pip->SetRelativeLocation(FVector(HalfCenter + RowOffset, Position.Y * .031f, .466f));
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
	if (BoardContact) BoardContact->SetVisibility(false);
	if (!bUsingV2TileAsset)
	{
		TileMesh->SetRelativeScale3D(FVector(0.70f, 0.35f, 0.08f));
	}
}

void ADominoTileActor::UpdateVisualStyle()
{
	if (bUsingPackTileAsset)
	{
		PackFaceMesh->SetMaterial(0, bIsSelected ? PackSelectedMaterial : PackDefaultMaterial);
		return;
	}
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

	const auto* PC = Cast<ADominoPlayerController>(GetWorld()->GetFirstPlayerController());
	const auto* GS = !bIndependentHistory && PC ? PC->GetPresentationState() : nullptr;
	if (bIndependentHistory || GS)
	{
		const auto& History = bOverrideHistory ? OverrideHistory : GS->PublicPlayedTiles;
		const bool bMatchComplete = GS && GS->GameplayPhase == EDominoGameplayPhase::MatchComplete;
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
			const bool bAppend = bKeepFinalBoard && !LastPlayedHistory.IsEmpty() && History.Num() == LastPlayedHistory.Num()+1;
			const FVector PreviousOffset = CurrentCenterOffset();
			if (History.Num() < LastPlayedHistory.Num()) PendingPlacementSounds.Reset();
			if (bHistoryObserved && bKeepFinalBoard && History.Num() > LastPlayedHistory.Num())
			{
				int32 Newest = INDEX_NONE;
				bool bNewestDouble = false;
				for (const auto& Tile : History)
					if (Tile.PlacementSequence > Newest) { Newest = Tile.PlacementSequence; bNewestDouble = Tile.LeftPip == Tile.RightPip && Tile.LeftPip >= 0; }
				PendingPlacementSounds.Add(Newest);
				// A double ("qoşa") is slammed onto the felt like at a real tea-house table.
				if (bNewestDouble && Newest > 0) SlamSequence = Newest;
				// The server resolves the hand in the same update as its last tile.
				if (GS && !GS->bHandActive && GS->LastHandResult.Summary.bValid && History.Num() == GS->LastHandResult.FinalBoard.Num()
					&& GS->LastHandResult.Summary.Reason == EDominoHandEndReason::NormalFinish) SlamSequence = Newest;
			}
			LastPlayedHistory = History;
			if (History.Num() < PlayedVisualTiles.Num()) RevealTimes.Reset();
			TilesBySequence.Reset();
			CenteredTileTransforms.Reset();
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
			RecenterFrom = bAppend ? PreviousOpeningOffset(History, Layout)+PreviousOffset : FVector::ZeroVector;
			RecenterStart = bAppend ? GetWorld()->GetTimeSeconds()+.24f : -1.f;
			if (const float* RevealAt = RevealTimes.Find(History.Num()-1); bAppend && RevealAt)
				RecenterStart = FMath::Max(RecenterStart, *RevealAt+.24f);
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
				if (GetWorld()->GetMapName().Contains(TEXT("V2"))) NewTile->SetOnTableSurface();
				const int32 Sequence = History[Placement.PublicTileIndex].PlacementSequence;
				if (bKeepFinalBoard)
				{
					CenteredTileTransforms.Add(Sequence, NewTile->GetActorTransform());
					NewTile->AddActorWorldOffset(GetActorTransform().TransformVector(RecenterFrom));
				}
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
					bLandingSlam = *It == SlamSequence;
					const float Duration = bLandingSlam ? SlamSeconds : PlaceSeconds;
					UE_LOG(LogTemp,Verbose,TEXT("V2_TILE_LANDED Sequence=%d Time=%.3f"),*It,GetWorld()->GetTimeSeconds());
					LandingSequence = *It;
					LandingStart = GetWorld()->GetTimeSeconds();
					LandingFinal = Tile->GetActorTransform();
					SlamImpactTime = bLandingSlam ? LandingStart + Duration : -1.f;
					// The slam sounds on impact; an ordinary tile sounds as it starts to drop.
					if (!bLandingSlam) UDominoPresentationAudio::PlayCue(this,EDominoPresentationCue::DominoPlaced);
					if (!RecenterFrom.IsNearlyZero()) RecenterStart = LandingStart+Duration;
					It.RemoveCurrent();
				}
			}
		}
	}
	// The newest tile drops the last few centimetres with a small twist instead of appearing flat on the felt.
	if (LandingSequence != INDEX_NONE)
	{
		const auto* Found = TilesBySequence.Find(LandingSequence);
		ADominoTileActor* Tile = Found ? Found->Get() : nullptr;
		const float Alpha = FMath::Clamp((GetWorld()->GetTimeSeconds() - LandingStart) / (bLandingSlam ? SlamSeconds : PlaceSeconds), 0.f, 1.f);
		if (Tile)
		{
			const float Rest = 1.f - FMath::InterpEaseIn(0.f, 1.f, Alpha, bLandingSlam ? 3.f : 2.f);
			FTransform Pose = LandingFinal;
			Pose.AddToTranslation(FVector(0, 0, (bLandingSlam ? 11.f : 3.f) * Rest));
			Pose.ConcatenateRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians((bLandingSlam ? 16.f : 7.f) * Rest)));
			Tile->SetActorTransform(Pose);
		}
		if (!Tile || Alpha >= 1.f) LandingSequence = INDEX_NONE;
	}
	if (SlamImpactTime > 0.f && GetWorld()->GetTimeSeconds() >= SlamImpactTime)
	{
		UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::DominoSlam);
		UDominoPresentationAudio::PlayHaptic(this, EDominoHaptic::Slam);
		SlamHopStart = SlamImpactTime;
		SlamImpactTime = -1.f;
		SlamSequence = INDEX_NONE;
	}
	// The rest of the chain jumps a few millimetres when the last tile hits the table.
	const float SinceSlam = GetWorld()->GetTimeSeconds() - SlamHopStart;
	const float SlamHop = SlamHopStart >= 0.f && SinceSlam < SlamHopSeconds ? .9f * FMath::Sin(PI * SinceSlam / SlamHopSeconds) : 0.f;
	// Recenter as a group only after the new tile has touched its advertised
	// endpoint. Two legal ghost destinations therefore never require moving the
	// existing board to two different hypothetical centers while selecting.
	const FVector WorldOffset = GetActorTransform().TransformVector(CurrentCenterOffset());
	for (const auto& Pair : CenteredTileTransforms)
	{
		if (Pair.Key == LandingSequence) continue;
		const auto* Found = TilesBySequence.Find(Pair.Key);
		if (ADominoTileActor* Tile = Found ? Found->Get() : nullptr)
		{
			FTransform Pose = Pair.Value;
			Pose.AddToTranslation(WorldOffset + FVector(0, 0, SlamHop));
			Tile->SetActorTransform(Pose);
		}
	}
}

void ADominoBoardVisualizer::SetPresentationHistory(const TArray<FDominoPublicBoardTile>* History, bool bInHideBoard, bool bInIndependentHistory)
{
	const bool bUseIndependentHistory = History && bInIndependentHistory;
	if (bIndependentHistory != bUseIndependentHistory)
	{
		for (ADominoTileActor* Tile : PlayedVisualTiles) if (Tile) Tile->Destroy();
		PlayedVisualTiles.Reset();
		LastPlayedHistory.Reset();
		TilesBySequence.Reset();
		RevealTimes.Reset();
		PendingPlacementSounds.Reset();
		CenteredTileTransforms.Reset();
		RecenterStart = -1.f;
		LandingSequence = INDEX_NONE;
		SlamSequence = INDEX_NONE;
		SlamImpactTime = -1.f;
		SlamHopStart = -1.f;
		bWasMatchComplete = false;
	}
	bOverrideHistory = History != nullptr;
	bIndependentHistory = bUseIndependentHistory;
	if (History && OverrideHistory != *History) OverrideHistory = *History;
	bHideBoard = bInHideBoard;
	for (const auto& Pair : TilesBySequence) if (ADominoTileActor* Tile = Pair.Value.Get())
		Tile->SetActorHiddenInGame(bInHideBoard || RevealTimes.Contains(Pair.Key));
}

FBox ADominoBoardVisualizer::GetPresentationBounds() const
{
	FBox Bounds(ForceInit);
	if (bHideBoard || !GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2"))) return Bounds;
	TArray<FDominoBoardTileLayout> Layout;
	if (!FDominoBoardLayout::Calculate(bOverrideHistory ? OverrideHistory : LastPlayedHistory, Layout, V2BoardSettings())) return Bounds;
	const FVector Offset=CurrentCenterOffset();
	for (const auto& Tile : Layout) for (int32 I=0;I<8;++I)
	{
		const FVector Corner=Tile.Position+FVector((I&1)?Tile.HalfExtent.X:-Tile.HalfExtent.X,
			(I&2)?Tile.HalfExtent.Y:-Tile.HalfExtent.Y,(I&4)?79.f:74.9f);
		Bounds+=GetActorTransform().TransformPosition(Corner);
		Bounds+=GetActorTransform().TransformPosition(Corner+Offset);
	}
	return Bounds;
}
