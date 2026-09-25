// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoCharacterPresentation.h"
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

	FLinearColor BaseColor = bBotControlled ? FLinearColor(0.2f, 0.2f, 0.8f) : FLinearColor(0.8f, 0.4f, 0.1f);
	if (bActiveTurn)
	{
		BaseColor *= 2.0f; // Highlight
	}

	if (TorsoMaterial) TorsoMaterial->SetVectorParameterValue(TEXT("Color"), BaseColor);
	if (HeadMaterial) HeadMaterial->SetVectorParameterValue(TEXT("Color"), BaseColor);
}

void ADominoCharacterPresentation::SetPresentationHidden(bool bInHidden)
{
	SetActorHiddenInGame(bInHidden);
}
