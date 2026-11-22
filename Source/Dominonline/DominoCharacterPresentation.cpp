// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoCharacterPresentation.h"
#include "DominoPresentationTiming.h"
#include "DominoTablePresentation.h"
#include "DominoSeatedProxyV2.h"
#include "Domino3DPrototype.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// Test hook for the Rodin selfie avatar. Off by default; enable with
	// "dom.AvatarTest 1" (or -ExecCmds) to put SK_Avatar in the Across seat.
	TAutoConsoleVariable<int32> CVarDominoAvatarTest(TEXT("dom.AvatarTest"), 0,
		TEXT("1 = show the Rodin avatar (SK_Avatar) in the Across seat for visual testing."));
	TAutoConsoleVariable<float> CVarDominoAvatarZ(TEXT("dom.AvatarTestZ"), 0.f,
		TEXT("Extra vertical offset (cm) for the test avatar while its seat pose is tuned."));
	TAutoConsoleVariable<float> CVarDominoAvatarYaw(TEXT("dom.AvatarTestYaw"), 0.f,
		TEXT("Extra yaw (degrees) for the test avatar while its facing is tuned."));

	const TCHAR* AvatarMeshPath = TEXT("/Game/Art/V2/Characters/Avatar/SK_Avatar.SK_Avatar");
	const TCHAR* AvatarIdlePath = TEXT("/Game/Art/V2/Characters/Avatar/Animations/A_Avatar_V2_Idle_Mature.A_Avatar_V2_Idle_Mature");

	bool IsAvatarMesh(const USkeletalMeshComponent* Mesh)
	{
		return Mesh && Mesh->GetSkeletalMeshAsset() && Mesh->GetSkeletalMeshAsset()->GetFName() == TEXT("SK_Avatar");
	}
}

ADominoCharacterPresentation::ADominoCharacterPresentation()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	PublicTileBacks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PublicTileBacks"));
	PublicTileBacks->SetupAttachment(Root);
	PublicTileBacks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PublicTileBacks->SetCastShadow(false);
	PublicTileBacks->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RackTile(TEXT("/Game/Art/V2/Domino/SM_V2_DominoTile.SM_V2_DominoTile"));
	if (RackTile.Succeeded()) PublicTileBacks->SetStaticMesh(RackTile.Object);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PackBlank(
		TEXT("/Game/Art/V2/Domino/PackRev1/SM_Domino_00.SM_Domino_00"));
	if (PackBlank.Succeeded()) PublicTileBacks->SetStaticMesh(PackBlank.Object);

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
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> DetailedAsset(
		TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Detailed.SK_V2_Seated_Detailed"));
	if (DetailedAsset.Succeeded()) CharacterMesh->SetSkeletalMesh(DetailedAsset.Object);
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
		PublicTileBacks->SetVisibility(true);
		const bool bPackBack = PublicTileBacks->GetStaticMesh()
			&& PublicTileBacks->GetStaticMesh()->GetFName() == TEXT("SM_Domino_00");
		if (UMaterialInterface* Back = bPackBack ? nullptr : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/V2/Materials/M_V2_Surface_Master.M_V2_Surface_Master")))
		{
			UMaterialInstanceDynamic* BackMaterial = UMaterialInstanceDynamic::Create(Back, this);
			BackMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.015f, 0.065f, 0.038f));
			BackMaterial->SetScalarParameterValue(TEXT("Roughness"), 0.75f);
			BackMaterial->SetScalarParameterValue(TEXT("DetailStrength"), 0.12f);
			PublicTileBacks->SetMaterial(0, BackMaterial);
			PublicTileBacks->SetMaterial(1, BackMaterial);
		}
		if (UMaterialInterface* Back = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Art/V2/Visual3DSprint/M_V3D_TileBack.M_V3D_TileBack"), nullptr, LOAD_NoWarn))
		{
			for (int32 Slot=0; Slot<PublicTileBacks->GetNumMaterials(); ++Slot)
				PublicTileBacks->SetMaterial(Slot, Back);
		}
		CharacterMesh->PrimaryComponentTick.TickInterval = 1.f / 30.f;
		CharacterMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		AddTickPrerequisiteComponent(CharacterMesh);
		// The skeletal character is V2-only. The original V1 proxy remains intact,
		// and the previous primitive body is retained as a load-failure fallback.
		TorsoMesh->SetVisibility(false);
		HeadMesh->SetVisibility(false);
		if (CharacterMesh->GetSkeletalMeshAsset())
		{
			CharacterMesh->SetVisibility(true);
			const bool bDetailedEyes = CharacterMesh->GetSkeletalMeshAsset()->GetFName() == TEXT("SK_V2_Seated_Detailed") || HasAuthoredIdentity();
			LeftPupilFallback->SetVisibility(!bDetailedEyes);
			RightPupilFallback->SetVisibility(!bDetailedEyes);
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

void ADominoCharacterPresentation::SetPublicHandCount(int32 Count)
{
	if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2")) || !PublicTileBacks) return;
	Count = FMath::Clamp(Count, 0, 7);
	if (Count == LastPublicHandCount) return;
	LastPublicHandCount = Count;
	PublicTileBacks->ClearInstances();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// Only a replicated count is used. Opponent tile identities never enter
		// the rack; one instanced component avoids an actor and pips per back.
		PublicTileBacks->AddInstance(FTransform(FRotator(75.f, 0.f, 0.f), FVector(37.f, (Index - (Count - 1) * 0.5f) * 3.f, 33.6f)));
	}
}

void ADominoCharacterPresentation::SetTableViewPresentation(bool bTableView)
{
	if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2"))) return;
	// Table view gives the board the frame. Public racks stay visible; the
	// seated bodies return in immersive view without spawning new opponents.
	if (CharacterMesh && CharacterMesh->GetSkeletalMeshAsset()) CharacterMesh->SetVisibility(!bTableView);
	const bool bFallbackEyes = CharacterMesh && CharacterMesh->GetSkeletalMeshAsset()
		&& CharacterMesh->GetSkeletalMeshAsset()->GetFName() != TEXT("SK_V2_Seated_Detailed") && !HasAuthoredIdentity();
	LeftPupilFallback->SetVisibility(!bTableView && bFallbackEyes);
	RightPupilFallback->SetVisibility(!bTableView && bFallbackEyes);
}

void ADominoCharacterPresentation::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HandTile) HandTile->Destroy();
	HandTile = nullptr;
	Super::EndPlay(EndPlayReason);
}

bool ADominoCharacterPresentation::TriggerConfirmedTilePlay(int32 LeftPip, int32 RightPip, const FTransform& Placement)
{
	UAnimSequence* Gesture = IsAvatarMesh(CharacterMesh) ? LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Art/V2/Characters/Avatar/Animations/A_Avatar_V2_PlayDomino.A_Avatar_V2_PlayDomino")) : PlayAnimation.Get();
	if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2")) || !Gesture ||
		!IsUsingSkeletalCharacter() || CharacterMesh->GetBoneIndex(TEXT("CC_Base_R_Hand")) == INDEX_NONE) return false;
	if (HandTile) HandTile->Destroy();
	HandTile = GetWorld()->SpawnActor<ADominoTileActor>();
	if (!HandTile) return false;
	HandTile->SetActorEnableCollision(false);
	HandTile->SetPips(LeftPip, RightPip);
	HandTile->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("CC_Base_R_Hand"));
	// The authored palm faces down. Its bone X axis is the palm normal and
	// the fingers extend along -Y; seat the tile beneath the palm rather than
	// four centimetres above the wrist, with its face toward the palm normal.
	HandTile->SetActorRelativeLocation(FVector(-1.3f, -7.f, 2.5f));
	HandTile->SetActorScale3D(FVector(DominoTablePresentation::SizeScale));
	HandTile->SetActorRelativeRotation(FRotationMatrix::MakeFromXZ(FVector(0.f, -1.f, 0.f), FVector(1.f, 0.f, 0.f)).Rotator());
	TilePlacement = Placement;
	TileInteractionElapsed = 0.f;
	bTileReleased = false;
	CharacterMesh->PlayAnimation(Gesture, false);
	IdleResumeTime = GetWorld()->GetTimeSeconds() + Gesture->GetPlayLength();
	TriggerReaction(EDominoCharacterReaction::Play, 0.9f);
	return true;
}

void ADominoCharacterPresentation::UpdateTileInteraction(float DeltaTime)
{
	if (!HandTile) return;
	TileInteractionElapsed += DeltaTime;
	if (TileInteractionElapsed >= DominoPresentationTiming::TileRelease && !bTileReleased)
	{
		TileRelease = HandTile->GetActorTransform();
		HandTile->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		bTileReleased = true;
	}
	if (bTileReleased)
	{
		const float Alpha = FMath::Clamp((TileInteractionElapsed - DominoPresentationTiming::TileRelease) / (DominoPresentationTiming::TileLanding - DominoPresentationTiming::TileRelease), 0.f, 1.f);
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

void ADominoCharacterPresentation::TriggerShuffleReaction()
{
	if (!CharacterMesh || !GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2"))) return;
	if (HandTile) { HandTile->Destroy(); HandTile = nullptr; }
	if (auto* Animation = LoadObject<UAnimSequence>(nullptr, IsAvatarMesh(CharacterMesh)
		? TEXT("/Game/Art/V2/Characters/Avatar/Animations/A_Avatar_V2_Shuffle.A_Avatar_V2_Shuffle")
		: TEXT("/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_Shuffle.A_V2_Shuffle")))
	{
		CharacterMesh->PlayAnimation(Animation, false);
		IdleResumeTime = GetWorld()->GetTimeSeconds() + Animation->GetPlayLength();
	}
}

void ADominoCharacterPresentation::TriggerResultReaction(bool bWon)
{
	TriggerReaction(bWon ? EDominoCharacterReaction::Win : EDominoCharacterReaction::Loss, 1.25f);
}

void ADominoCharacterPresentation::TriggerSocialReaction(uint8 Id)
{
	if (Id > 7) return;
	const EDominoCharacterReaction Expressions[] = {
		EDominoCharacterReaction::Win, EDominoCharacterReaction::TurnAwareness,
		EDominoCharacterReaction::Win, EDominoCharacterReaction::Loss,
		EDominoCharacterReaction::TurnAwareness, EDominoCharacterReaction::Pass,
		EDominoCharacterReaction::Win, EDominoCharacterReaction::Play};
	TriggerReaction(Expressions[Id], 2.5f);
}

void ADominoCharacterPresentation::UpdateV2Motion(float DeltaTime)
{
	if (!CharacterMesh || !CharacterMesh->IsVisible() || IsHidden()) return;

	const float Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (IdleResumeTime >= 0.f && Time >= IdleResumeTime)
	{
		IdleResumeTime = -1.f;
		StartIdentityIdle();
	}
	const float Breath = FMath::Sin(Time * BreathSpeed * 1.55f + IdlePhase);
	// A slow gated sine gives a brief glance rather than a constant scan.
	const float GlanceGate = FMath::Pow(FMath::Max(0.f, FMath::Sin(Time * (0.21f + 0.015f * AssignedSeatIndex) + IdlePhase)), 8.f);
	float Pitch = Breath * 0.38f;
	float Yaw = FMath::Sin(Time * 0.33f + IdlePhase) * GlanceGate * 2.1f;
	float Forward = Breath * 0.32f;
	float Up = Breath * 0.45f;
	const bool bAuthoredIdle = HasAuthoredIdentity() && IdleAnimation;
	if (bAuthoredIdle)
	{
		// Breathing and glances now come from small spine/head bone motions.
		// Keep the pelvis anchored instead of lifting the entire person off a chair.
		Pitch = Yaw = Forward = Up = 0.f;
	}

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
	if (HasAuthoredIdentity() && !bOwnerShuffleArmsOnly)
	{
		// Geometry-only facial states consume the same public turn/result cues
		// as posture. No bot decision, hand identity or replicated state is added.
		const bool bJoy=CurrentReaction==EDominoCharacterReaction::Win;
		const bool bDisappointed=CurrentReaction==EDominoCharacterReaction::Loss || CurrentReaction==EDominoCharacterReaction::Pass;
		const bool bThink=bActiveTurn && !bJoy && !bDisappointed && CurrentReaction!=EDominoCharacterReaction::Play;
		for (const TPair<FName,float> Face : {
			TPair<FName,float>(TEXT("V3D_Think"),bThink?.7f:0.f),
			TPair<FName,float>(TEXT("V3D_Joy"),bJoy?.85f:0.f),
			TPair<FName,float>(TEXT("V3D_Disappointed"),bDisappointed?.8f:0.f)})
			CharacterMesh->SetMorphTarget(Face.Key,FMath::FInterpTo(CharacterMesh->GetMorphTarget(Face.Key),Face.Value,DeltaTime,6.f));
	}
	if (bAuthoredIdle)
	{
		// Restrain presentation reactions. Rotate about the pelvis to retain its
		// chair contact, with no whole-body forward/up translation.
		Pitch *= 0.22f;
		Yaw *= 0.28f;
		const bool bAvatar = IsAvatarMesh(CharacterMesh);
		const float AvatarYaw = bAvatar ? CVarDominoAvatarYaw.GetValueOnGameThread() : 0.f;
		const float AvatarZ = bAvatar ? 3.f + CVarDominoAvatarZ.GetValueOnGameThread() : 0.f;
		const FRotator Rotation(Pitch, -90.f + AvatarYaw + Yaw, 0.f);
		const FVector PelvisPivot(0.f, 0.f, 98.f);
		const FVector PivotCompensation = FRotator(0.f, -90.f + AvatarYaw, 0.f).RotateVector(PelvisPivot) - Rotation.RotateVector(PelvisPivot);
		CharacterMesh->SetRelativeLocation(FVector(0.f, 0.f, -98.f + AvatarZ) + PivotCompensation);
		CharacterMesh->SetRelativeRotation(Rotation);
		return;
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

void ADominoCharacterPresentation::SetOwnerShuffleArmsOnly()
{
	bOwnerShuffleArmsOnly = true;
	ApplyRoleStyle();
}

void ADominoCharacterPresentation::ApplyRoleStyle()
{
	if (!CharacterMesh || !CharacterMesh->GetSkeletalMeshAsset()) return;
	const bool bV2 = GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2"));
	if (bV2 && Role != EDominoCharacterRole::Invalid)
	{
		// All three visible opponents have different geometry and facial detail.
		// Selection is presentation-relative, retaining three distinct identities
		// for every local seat without adding replicated/gameplay state.
		const TCHAR* Identity = Role == EDominoCharacterRole::Right ? TEXT("Elder")
			: Role == EDominoCharacterRole::Across ? TEXT("Mature") : TEXT("Young");
		if (!bOwnerShuffleArmsOnly && Role == EDominoCharacterRole::Across && CVarDominoAvatarTest.GetValueOnGameThread() != 0)
		{
			USkeletalMesh* Avatar = LoadObject<USkeletalMesh>(nullptr, AvatarMeshPath);
			if (Avatar && CharacterMesh->GetSkeletalMeshAsset() != Avatar)
			{
				// Keep the avatar's own M_Avatar PBR material; the role tint slots don't exist on it.
				CharacterMesh->SetSkeletalMesh(Avatar);
				CharacterMesh->EmptyOverrideMaterials();
				CharacterMaterials.Reset();
				LeftPupilFallback->SetVisibility(false);
				RightPupilFallback->SetVisibility(false);
				IdleAnimation = LoadObject<UAnimSequence>(nullptr, AvatarIdlePath);
				IdleResumeTime = -1.f;
				StartIdentityIdle();
			}
			if (Avatar)
			{
				CharacterMesh->SetRelativeScale3D(FVector(0.9f));
				CharacterMesh->SetRelativeRotation(FRotator(0.f, -90.f + CVarDominoAvatarYaw.GetValueOnGameThread(), 0.f));
				return;
			}
		}
		const FString MeshPath = bOwnerShuffleArmsOnly
			? TEXT("/Game/Art/V2/AndroidHotfix/Sleeve/SK_AH_OwnerArms.SK_AH_OwnerArms")
			: FString::Printf(TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_%s.SK_V2_Seated_%s"), Identity, Identity);
		USkeletalMesh* Variant = LoadObject<USkeletalMesh>(nullptr, *MeshPath);
		if (!Variant && bOwnerShuffleArmsOnly)
			Variant = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms.SK_Ref_ShuffleArms"));
		if (Variant)
		{
			if (CharacterMesh->GetSkeletalMeshAsset() != Variant)
			{
				CharacterMesh->SetSkeletalMesh(Variant);
				CharacterMesh->EmptyOverrideMaterials();
				CharacterMaterials.Reset();
				for (int32 Index = 0; Index < CharacterMesh->GetNumMaterials(); ++Index)
					CharacterMaterials.Add(CharacterMesh->CreateAndSetMaterialInstanceDynamic(Index));
				LeftPupilFallback->SetVisibility(false);
				RightPupilFallback->SetVisibility(false);
				const FString IdlePath = FString::Printf(TEXT("/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_Idle_%s.A_V2_Idle_%s"), Identity, Identity);
				IdleAnimation = LoadObject<UAnimSequence>(nullptr, *IdlePath);
				IdleResumeTime = -1.f;
				StartIdentityIdle();
			}
		}
	}

	FLinearColor Skin(0.46f, 0.24f, 0.14f);
	FLinearColor Hair(0.018f, 0.012f, 0.009f);
	FLinearColor Lower(0.035f, 0.045f, 0.055f);
	FLinearColor Upper(0.12f, 0.082f, 0.055f);
	float Scale = 1.f;
	switch (Role)
	{
	case EDominoCharacterRole::Left:
		Skin = FLinearColor(0.50f, 0.30f, 0.19f);
		Upper = FLinearColor(0.18f, 0.095f, 0.055f);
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
	// A turn is communicated by posture and HUD, without making clothes flash.
	const bool bDetailed = CharacterMesh->GetSkeletalMeshAsset()->GetFName() == TEXT("SK_V2_Seated_Detailed");
	if (bDetailed)
	{
		Skin = Role == EDominoCharacterRole::Across ? FLinearColor(0.92f, 0.88f, 0.83f)
			: Role == EDominoCharacterRole::Right ? FLinearColor(1.f, 0.93f, 0.86f) : FLinearColor(1.f, 0.98f, 0.94f);
		Hair = Role == EDominoCharacterRole::Right ? FLinearColor(0.7f, 0.48f, 0.3f) : FLinearColor(0.35f, 0.3f, 0.26f);
	}
	const bool bIdentity = HasAuthoredIdentity();
	if (bIdentity)
	{
		const bool bMobileRenderer = PLATFORM_ANDROID
			|| (GetWorld() && GetWorld()->GetFeatureLevel() <= ERHIFeatureLevel::ES3_1);
		// Mobile DefaultLit lacks desktop subsurface scattering; slightly restrained warm skin
		// and linen albedos prevent chalky highlight clipping while preserving natural warmth.
		Skin = bMobileRenderer
			? (Role == EDominoCharacterRole::Across ? FLinearColor(.73f, .61f, .50f)
				: Role == EDominoCharacterRole::Right ? FLinearColor(.80f, .69f, .56f) : FLinearColor(.78f, .64f, .52f))
			: (Role == EDominoCharacterRole::Across ? FLinearColor(.80f, .66f, .53f)
				: Role == EDominoCharacterRole::Right ? FLinearColor(.86f, .73f, .59f) : FLinearColor(.84f, .68f, .54f));
		Hair = Role == EDominoCharacterRole::Right
			? (bMobileRenderer ? FLinearColor(.74f, .71f, .65f) : FLinearColor(.88f, .88f, .83f))
			: Role == EDominoCharacterRole::Across ? FLinearColor(.055f, .047f, .038f) : FLinearColor(.035f, .024f, .016f);
		Upper = Role == EDominoCharacterRole::Right
			? (bMobileRenderer ? FLinearColor(.34f, .27f, .20f) : FLinearColor(.47f, .38f, .28f))
			: Role == EDominoCharacterRole::Across
				? (bMobileRenderer ? FLinearColor(.38f, .35f, .28f) : FLinearColor(.69f, .65f, .53f))
				: (bMobileRenderer ? FLinearColor(.28f, .08f, .065f) : FLinearColor(.35f, .095f, .08f));
		Lower = Role == EDominoCharacterRole::Right ? FLinearColor(.058f, .062f, .052f)
			: Role == EDominoCharacterRole::Across ? FLinearColor(.045f, .045f, .043f) : FLinearColor(.035f, .055f, .07f);
		// Mesh silhouettes carry identity. Keep all chair/foot anchors at the
		// authored scale rather than enlarging the entire body per role.
		Scale = 1.f;
	}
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
	// FBX reimports can reorder slots. Their authored names remain stable.
	auto TintSlot = [&](const TCHAR* Name, const FLinearColor& Color)
	{
		const int32 Index = CharacterMesh->GetMaterialIndex(FName(Name));
		if (CharacterMaterials.IsValidIndex(Index) && CharacterMaterials[Index])
		{
			CharacterMaterials[Index]->SetVectorParameterValue(TEXT("Color"), Color);
			if (FCString::Strcmp(Name, TEXT("M_Stage5_Skin")) == 0)
			{
				CharacterMaterials[Index]->SetScalarParameterValue(TEXT("Roughness"), 0.86f);
				CharacterMaterials[Index]->SetScalarParameterValue(TEXT("Specular"), 0.10f);
			}
		}
	};
	TintSlot(TEXT("M_Stage5_Skin"), Skin);
	TintSlot(TEXT("M_Stage5_Hair"), Hair);
	TintSlot(TEXT("M_Stage5_Eyes"), bDetailed || bIdentity ? FLinearColor(.88f, .88f, .82f) : FLinearColor(0.72f, 0.72f, 0.66f));
	TintSlot(TEXT("M_Stage5_Lower"), Lower);
	TintSlot(TEXT("M_Stage5_Upper"), Upper);
}

bool ADominoCharacterPresentation::HasAuthoredIdentity() const
{
	if (!CharacterMesh || !CharacterMesh->GetSkeletalMeshAsset()) return false;
	const FName Name = CharacterMesh->GetSkeletalMeshAsset()->GetFName();
	return Name == TEXT("SK_V2_Seated_Elder") || Name == TEXT("SK_V2_Seated_Mature") || Name == TEXT("SK_V2_Seated_Young")
		|| Name == TEXT("SK_Ref_ShuffleArms") || Name == TEXT("SK_AH_OwnerArms") || Name == TEXT("SK_Avatar");
}

void ADominoCharacterPresentation::StartIdentityIdle()
{
	if (!CharacterMesh || !IdleAnimation || !GetWorld()) return;
	CharacterMesh->PlayAnimation(IdleAnimation, true);
	// Each seat has a different clip length and a stable nonzero phase.
	CharacterMesh->SetPosition(FMath::Fmod(IdlePhase, IdleAnimation->GetPlayLength()), false);
}

void ADominoCharacterPresentation::SetPresentationHidden(bool bInHidden)
{
	SetActorHiddenInGame(bInHidden);
	// The owner-only mesh evaluates offscreen while mixing, then stops completely.
	if (bOwnerShuffleArmsOnly && CharacterMesh) CharacterMesh->SetComponentTickEnabled(!bInHidden);
}
