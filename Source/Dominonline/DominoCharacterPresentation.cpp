// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoCharacterPresentation.h"
#include "DominoSeatedProxyV2.h"
#include "Domino3DPrototype.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ADominoCharacterPresentation::ADominoCharacterPresentation()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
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
	LeftPupilFallback->SetupAttachment(CharacterMesh);
	LeftPupilFallback->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LeftPupilFallback->SetCastShadow(false);
	// A flattened 2.3 cm disc reads clearly at table distance without covering
	// the sclera. Its world transform is positioned just beyond the eye surface.
	LeftPupilFallback->SetRelativeScale3D(FVector(0.004f, 0.009f, 0.009f));
	LeftPupilFallback->SetVisibility(false);

	RightPupilFallback = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightPupilFallback"));
	RightPupilFallback->SetupAttachment(CharacterMesh);
	RightPupilFallback->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RightPupilFallback->SetCastShadow(false);
	RightPupilFallback->SetRelativeScale3D(FVector(0.004f, 0.009f, 0.009f));
	RightPupilFallback->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> CharacterAsset(
		TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_CartoonGameMan_Seated.SK_V2_CartoonGameMan_Seated"));
	if (CharacterAsset.Succeeded())
	{
		CharacterMesh->SetSkeletalMesh(CharacterAsset.Object);
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> PlayAsset(
		TEXT("/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_PlayDomino.A_V2_PlayDomino"));
	if (PlayAsset.Succeeded()) PlayAnimation = PlayAsset.Object;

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
		// Seat-derived values deliberately avoid random streams: all clients see
		// distinct, stable rhythms without adding networked presentation state.
		IdlePhase = static_cast<float>(FMath::Max(AssignedSeatIndex, 0)) * 1.73f;
		BreathSpeed = 0.91f + static_cast<float>(FMath::Max(AssignedSeatIndex, 0)) * 0.045f;
		PrimaryActorTick.bCanEverTick = true;
		PrimaryActorTick.TickInterval = 1.f / 30.f;
		SetActorTickEnabled(true);
		CharacterMesh->PrimaryComponentTick.TickInterval = 1.f / 30.f;
		AddTickPrerequisiteComponent(CharacterMesh);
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

void ADominoCharacterPresentation::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateV2Motion(DeltaTime);
	UpdateTileInteraction(DeltaTime);
}

void ADominoCharacterPresentation::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HandTile) HandTile->Destroy();
	HandTile = nullptr;
	Super::EndPlay(EndPlayReason);
}

bool ADominoCharacterPresentation::TriggerConfirmedTilePlay(int32 LeftPip, int32 RightPip, const FTransform& Placement)
{
	if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2")) || !PlayAnimation ||
		!IsUsingSkeletalCharacter() || CharacterMesh->GetBoneIndex(TEXT("CC_Base_R_Hand")) == INDEX_NONE) return false;
	if (HandTile) HandTile->Destroy();
	HandTile = GetWorld()->SpawnActor<ADominoTileActor>();
	if (!HandTile) return false;
	HandTile->SetActorEnableCollision(false);
	HandTile->SetPips(LeftPip, RightPip);
	HandTile->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("CC_Base_R_Hand"));
	HandTile->SetActorRelativeLocation(FVector(4.f, 0.f, 0.f));
	HandTile->SetActorRelativeRotation(FRotator(0.f, 0.f, 90.f));
	TilePlacement = Placement;
	TileInteractionElapsed = 0.f;
	bTileReleased = false;
	CharacterMesh->PlayAnimation(PlayAnimation, false);
	TriggerReaction(EDominoCharacterReaction::Play, 0.9f);
	return true;
}

void ADominoCharacterPresentation::UpdateTileInteraction(float DeltaTime)
{
	if (!HandTile) return;
	TileInteractionElapsed += DeltaTime;
	if (TileInteractionElapsed >= 0.42f && !bTileReleased)
	{
		TileRelease = HandTile->GetActorTransform();
		HandTile->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		bTileReleased = true;
	}
	if (bTileReleased)
	{
		const float Alpha = FMath::Clamp((TileInteractionElapsed - 0.42f) / 0.23f, 0.f, 1.f);
		FTransform Placement;
		Placement.Blend(TileRelease, TilePlacement, Alpha);
		Placement.AddToTranslation(FVector(0, 0, FMath::Sin(Alpha * PI) * 3.f));
		HandTile->SetActorTransform(Placement);
		if (Alpha >= 1.f)
		{
			HandTile->Destroy();
			HandTile = nullptr;
		}
	}
}

void ADominoCharacterPresentation::SetPresentationRole(EDominoCharacterRole InRole, int32 InSeatIndex)
{
	const bool bChanged = Role != InRole || AssignedSeatIndex != InSeatIndex;
	Role = InRole;
	AssignedSeatIndex = InSeatIndex;
	IdlePhase = static_cast<float>(FMath::Max(AssignedSeatIndex, 0)) * 1.73f;
	BreathSpeed = 0.91f + static_cast<float>(FMath::Max(AssignedSeatIndex, 0)) * 0.045f;
	if (bChanged) ApplyRoleStyle();
}

void ADominoCharacterPresentation::UpdateState(bool bIsBot, bool bIsActiveTurn)
{
	const bool bChanged = bBotControlled != bIsBot || bActiveTurn != bIsActiveTurn;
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
		if (bChanged) ApplyRoleStyle();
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

void ADominoCharacterPresentation::TriggerReaction(EDominoCharacterReaction Reaction, float Duration)
{
	if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2"))) return;
	CurrentReaction = Reaction;
	ReactionElapsed = 0.f;
	ReactionDuration = Duration;
}

void ADominoCharacterPresentation::TriggerTurnAwareness()
{
	TriggerReaction(EDominoCharacterReaction::TurnAwareness, 0.8f);
}

void ADominoCharacterPresentation::TriggerPlayReaction()
{
	TriggerReaction(EDominoCharacterReaction::Play, 0.65f);
}

void ADominoCharacterPresentation::TriggerPassReaction()
{
	TriggerReaction(EDominoCharacterReaction::Pass, 0.7f);
}

void ADominoCharacterPresentation::TriggerResultReaction(bool bWon)
{
	TriggerReaction(bWon ? EDominoCharacterReaction::Win : EDominoCharacterReaction::Loss, 1.25f);
}

void ADominoCharacterPresentation::UpdateV2Motion(float DeltaTime)
{
	if (!CharacterMesh || !CharacterMesh->IsVisible() || IsHidden()) return;

	const float Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	const float Breath = FMath::Sin(Time * BreathSpeed * 1.55f + IdlePhase);
	// A slow gated sine gives a brief glance rather than a constant scan.
	const float GlanceGate = FMath::Pow(FMath::Max(0.f, FMath::Sin(Time * (0.21f + 0.015f * AssignedSeatIndex) + IdlePhase)), 8.f);
	float Pitch = Breath * 0.38f;
	float Yaw = FMath::Sin(Time * 0.33f + IdlePhase) * GlanceGate * 2.1f;
	float Forward = Breath * 0.32f;
	float Up = Breath * 0.45f;

	if (CurrentReaction != EDominoCharacterReaction::None)
	{
		ReactionElapsed += DeltaTime;
		const float Alpha = ReactionDuration > 0.f
			? FMath::Sin(FMath::Clamp(ReactionElapsed / ReactionDuration, 0.f, 1.f) * PI) : 0.f;
		switch (CurrentReaction)
		{
		case EDominoCharacterReaction::TurnAwareness: Pitch -= 2.2f * Alpha; Forward += 1.4f * Alpha; break;
		case EDominoCharacterReaction::Play: Pitch -= 3.0f * Alpha; Forward += 3.2f * Alpha; Yaw += 1.3f * Alpha; break;
		case EDominoCharacterReaction::Pass: Pitch += 1.4f * Alpha; Yaw += FMath::Sin(ReactionElapsed * 18.f) * 2.3f * Alpha; Forward -= 1.5f * Alpha; break;
		case EDominoCharacterReaction::Win: Pitch -= 2.5f * Alpha; Up += 1.4f * Alpha; break;
		case EDominoCharacterReaction::Loss: Pitch += 3.5f * Alpha; Forward -= 2.0f * Alpha; break;
		default: break;
		}
		if (ReactionElapsed >= ReactionDuration) CurrentReaction = EDominoCharacterReaction::None;
	}

	// Root-relative movement keeps the chair anchor and actor seating transform
	// untouched. Eye fallbacks are children of this mesh, so they remain aligned.
	CharacterMesh->SetRelativeLocation(FVector(Forward, 0.f, -98.f + Up));
	CharacterMesh->SetRelativeRotation(FRotator(Pitch, -90.f + Yaw, 0.f));
	UpdatePupilFallbacks();
}

void ADominoCharacterPresentation::UpdatePupilFallbacks()
{
	if (!CharacterMesh) return;
	// The imported character's visible face is mesh local +Y. The mesh has a
	// -90° yaw correction, so its world right vector (not forward vector) is
	// the visual eye-facing direction.
	const FVector EyeOutward = CharacterMesh->GetRightVector();
	const FRotator EyeRotation = FRotationMatrix::MakeFromX(EyeOutward).Rotator();
	// Eye-bone positions are in the center of the imported white eyeballs. The
	// previous spheres therefore rendered inside the sclera. Put thin discs 1.3
	// cm in front. The pivots sit slightly below the sclera centers, so keep the
	// small discs 3.5 cm forward and only a fraction above the pivot.
	for (const TPair<FName, UStaticMeshComponent*> Eye : {
		TPair<FName, UStaticMeshComponent*>(TEXT("CC_Base_L_Eye"), LeftPupilFallback),
		TPair<FName, UStaticMeshComponent*>(TEXT("CC_Base_R_Eye"), RightPupilFallback) })
	{
		if (!Eye.Value || CharacterMesh->GetBoneIndex(Eye.Key) == INDEX_NONE) continue;
		Eye.Value->SetWorldLocation(CharacterMesh->GetBoneLocation(Eye.Key) + EyeOutward * 3.5f + CharacterMesh->GetUpVector() * 0.1f);
		Eye.Value->SetWorldRotation(EyeRotation);
	}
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
