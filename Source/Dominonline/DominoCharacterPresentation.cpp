// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoCharacterPresentation.h"
#include "DominoSeatedProxyV2.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ADominoCharacterPresentation::ADominoCharacterPresentation()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	TorsoMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Torso"));
	TorsoMesh->SetupAttachment(Root);
	TorsoMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	HeadMesh->SetupAttachment(Root);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		TorsoMesh->SetStaticMesh(CubeMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));
	if (SphereMesh.Succeeded())
	{
		HeadMesh->SetStaticMesh(SphereMesh.Object);
	}

	// A seated opponent is represented by a clearly visible upper body above the
	// rail. The lower body is intentionally omitted at this placeholder stage.
	// Cube is 100x100x100
	TorsoMesh->SetRelativeScale3D(FVector(0.60f, 0.50f, 0.90f));
	TorsoMesh->SetRelativeLocation(FVector(0.f, 0.f, 75.f));

	HeadMesh->SetRelativeScale3D(FVector(0.32f));
	HeadMesh->SetRelativeLocation(FVector(0.f, 0.f, 145.f));
}

void ADominoCharacterPresentation::BeginPlay()
{
	Super::BeginPlay();
	if (GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
        // Runtime components exist only in V2; the original V1 proxy is untouched.
        UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
        UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        TorsoMesh->SetVisibility(false);
        HeadMesh->SetVisibility(false);
        DominoSeatedProxyV2::Build([&](const TCHAR* Name, const FVector& Size, const FVector& Position, const FVector& Color)
        {
            UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, Name == FString(TEXT("Torso")) ? FName(TEXT("SeatedTorso")) : FName(*FString::Printf(TEXT("Seated_%s"), Name)));
            Part->SetupAttachment(Root);
            Part->SetStaticMesh(Sphere);
            Part->SetMaterial(0, Material);
            Part->SetRelativeLocation(Position - FVector(0, 0, 45));
            Part->SetRelativeScale3D(Size / 100.f);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCastShadow(false);
            AddInstanceComponent(Part);
            Part->RegisterComponent();
            Part->SetVectorParameterValueOnMaterials(TEXT("Color"), Color);
        }, FVector(0.065f, 0.12f, 0.15f));
	}
}

void ADominoCharacterPresentation::SetPresentationRole(EDominoCharacterRole InRole, int32 InSeatIndex)
{
	Role = InRole;
	AssignedSeatIndex = InSeatIndex;
}

void ADominoCharacterPresentation::UpdateState(bool bIsBot, bool bIsActiveTurn)
{
	bBotControlled = bIsBot;
	bActiveTurn = bIsActiveTurn;

	if (!TorsoMaterial && TorsoMesh->GetMaterial(0))
	{
		TorsoMaterial = TorsoMesh->CreateAndSetMaterialInstanceDynamic(0);
	}
	if (!HeadMaterial && HeadMesh->GetMaterial(0))
	{
		HeadMaterial = HeadMesh->CreateAndSetMaterialInstanceDynamic(0);
	}

	const bool bV2 = GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2"));
	FLinearColor BaseColor = bV2
		? FLinearColor(0.02f, 0.028f, 0.028f)
		: (bBotControlled ? FLinearColor(0.2f, 0.2f, 0.8f) : FLinearColor(0.8f, 0.4f, 0.1f));
	if (bActiveTurn)
	{
		BaseColor *= bV2 ? 1.25f : 2.0f;
	}

	if (TorsoMaterial) TorsoMaterial->SetVectorParameterValue(TEXT("Color"), BaseColor);
	if (HeadMaterial) HeadMaterial->SetVectorParameterValue(TEXT("Color"), bV2 ? FLinearColor(0.48f, 0.30f, 0.20f) : BaseColor);
}

void ADominoCharacterPresentation::SetPresentationHidden(bool bInHidden)
{
	SetActorHiddenInGame(bInHidden);
}
