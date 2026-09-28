// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoCharacterPresentation.h"
#include "DominoSeatedProxyV2.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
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

	CharacterMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SeatedCharacter"));
	CharacterMesh->SetupAttachment(Root);
	CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CharacterMesh->SetCastShadow(true);
	CharacterMesh->SetVisibility(false);
	// The source rig keeps its original standing root while the generated rest
	// pose raises the feet and bends the limbs. Offset the 98 cm hip origin so
	// the pelvis lands on the 45 cm café-chair cushion and the feet meet Z=0.
	CharacterMesh->SetRelativeLocation(FVector(0.f, 0.f, -98.f));
	// The imported seated mesh faces local +Y, while presentation actors face
	// local +X toward the table. Keep this axis conversion here exactly once.
	CharacterMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));

	LeftPupilFallback = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftPupilFallback"));
	LeftPupilFallback->SetupAttachment(CharacterMesh, TEXT("CC_Base_L_Eye"));
	LeftPupilFallback->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LeftPupilFallback->SetCastShadow(false);
	LeftPupilFallback->SetRelativeScale3D(FVector(0.018f));
	LeftPupilFallback->SetVisibility(false);

	RightPupilFallback = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightPupilFallback"));
	RightPupilFallback->SetupAttachment(CharacterMesh, TEXT("CC_Base_R_Eye"));
	RightPupilFallback->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RightPupilFallback->SetCastShadow(false);
	RightPupilFallback->SetRelativeScale3D(FVector(0.018f));
	RightPupilFallback->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> CharacterAsset(
		TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_CartoonGameMan_Seated.SK_V2_CartoonGameMan_Seated"));
	if (CharacterAsset.Succeeded())
	{
		CharacterMesh->SetSkeletalMesh(CharacterAsset.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		TorsoMesh->SetStaticMesh(CubeMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));
	if (SphereMesh.Succeeded())
	{
		HeadMesh->SetStaticMesh(SphereMesh.Object);
		LeftPupilFallback->SetStaticMesh(SphereMesh.Object);
		RightPupilFallback->SetStaticMesh(SphereMesh.Object);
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
		// The skeletal character is V2-only. The original V1 proxy remains intact,
		// and the previous primitive body is retained as a load-failure fallback.
		TorsoMesh->SetVisibility(false);
		HeadMesh->SetVisibility(false);
		if (CharacterMesh->GetSkeletalMeshAsset())
		{
			CharacterMesh->SetVisibility(true);
			LeftPupilFallback->SetVisibility(true);
			RightPupilFallback->SetVisibility(true);
			CharacterMaterials.Reset();
			for (int32 Index = 0; Index < CharacterMesh->GetNumMaterials(); ++Index)
			{
				CharacterMaterials.Add(CharacterMesh->CreateAndSetMaterialInstanceDynamic(Index));
			}
			ApplyRoleStyle();
		}
		else
		{
			UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
			UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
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
}

void ADominoCharacterPresentation::SetPresentationRole(EDominoCharacterRole InRole, int32 InSeatIndex)
{
	Role = InRole;
	AssignedSeatIndex = InSeatIndex;
	ApplyRoleStyle();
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
	if (bV2 && CharacterMesh->GetSkeletalMeshAsset())
	{
		ApplyRoleStyle();
		return;
	}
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

bool ADominoCharacterPresentation::IsUsingSkeletalCharacter() const
{
	return CharacterMesh && CharacterMesh->GetSkeletalMeshAsset() && CharacterMesh->IsVisible();
}

void ADominoCharacterPresentation::ApplyRoleStyle()
{
	if (!CharacterMesh || !CharacterMesh->GetSkeletalMeshAsset()) return;

	FLinearColor Skin(0.46f, 0.24f, 0.14f);
	FLinearColor Hair(0.018f, 0.012f, 0.009f);
	FLinearColor Lower(0.035f, 0.045f, 0.055f);
	FLinearColor Upper(0.055f, 0.12f, 0.15f);
	float Scale = 1.f;
	switch (Role)
	{
	case EDominoCharacterRole::Left:
		Skin = FLinearColor(0.50f, 0.30f, 0.19f);
		Upper = FLinearColor(0.035f, 0.18f, 0.16f);
		Lower = FLinearColor(0.035f, 0.055f, 0.07f);
		Scale = 0.97f;
		break;
	case EDominoCharacterRole::Across:
		Skin = FLinearColor(0.40f, 0.21f, 0.13f);
		Upper = FLinearColor(0.28f, 0.045f, 0.055f);
		Lower = FLinearColor(0.025f, 0.045f, 0.09f);
		break;
	case EDominoCharacterRole::Right:
		Skin = FLinearColor(0.56f, 0.34f, 0.20f);
		Hair = FLinearColor(0.055f, 0.025f, 0.012f);
		Upper = FLinearColor(0.19f, 0.12f, 0.035f);
		Lower = FLinearColor(0.045f, 0.04f, 0.035f);
		Scale = 1.03f;
		break;
	default:
		break;
	}
	if (bActiveTurn) Upper *= 1.18f;
	CharacterMesh->SetRelativeScale3D(FVector(Scale));
	// Actor yaw is calculated from the seat to BoardFocusAnchor. The imported
	// mesh needs only this one +Y-to-+X axis correction; per-role yaw tweaks
	// would rotate it away from the table.
	CharacterMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	for (UStaticMeshComponent* Pupil : { LeftPupilFallback, RightPupilFallback })
	{
		if (Pupil)
		{
			if (UMaterialInstanceDynamic* PupilMaterial = Pupil->CreateAndSetMaterialInstanceDynamic(0))
			{
				PupilMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.012f, 0.007f, 0.004f));
			}
		}
	}
	if (CharacterMaterials.IsValidIndex(0) && CharacterMaterials[0]) CharacterMaterials[0]->SetVectorParameterValue(TEXT("Color"), Skin);
	if (CharacterMaterials.IsValidIndex(1) && CharacterMaterials[1]) CharacterMaterials[1]->SetVectorParameterValue(TEXT("Color"), Hair);
	if (CharacterMaterials.IsValidIndex(2) && CharacterMaterials[2]) CharacterMaterials[2]->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.72f, 0.72f, 0.66f));
	if (CharacterMaterials.IsValidIndex(3) && CharacterMaterials[3]) CharacterMaterials[3]->SetVectorParameterValue(TEXT("Color"), Lower);
	if (CharacterMaterials.IsValidIndex(4) && CharacterMaterials[4]) CharacterMaterials[4]->SetVectorParameterValue(TEXT("Color"), Upper);
}

void ADominoCharacterPresentation::SetPresentationHidden(bool bInHidden)
{
	SetActorHiddenInGame(bInHidden);
}
