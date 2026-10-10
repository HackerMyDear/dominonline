// Copyright Epic Games, Inc. All Rights Reserved.
#include "DominoCafeBackgroundActivity.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"

void FDominoCafePatronSchedule::Initialize(int32 Seed, int32 PatronIndex, float IdleDuration)
{
	Random.Initialize(Seed);
	UntilAction = Random.FRandRange(6.f, 15.f) + PatronIndex * .8f;
	RemainingAction = 0.f;
	InitialIdlePhase = Random.FRandRange(0.f, FMath::Max(IdleDuration - .05f, .05f));
	PlayRate = Random.FRandRange(.88f, 1.07f);
	ActiveClip = ActionCount = 0;
}

int32 FDominoCafePatronSchedule::ChooseAction(int32 PatronIndex)
{
	// Breath=0, Look=1, Conversation=2, TeaReach=3, DominoTouch=4.
	// Neighbours have different habits in addition to independent timers.
	static constexpr int32 Habits[4][3] = { { 3, 1, 2 }, { 1, 2, 3 }, { 4, 2, 1 }, { 1, 2, 4 } };
	ActiveClip = Habits[FMath::Clamp(PatronIndex, 0, 3)][Random.RandRange(0, 2)];
	++ActionCount;
	return ActiveClip;
}

void FDominoCafePatronSchedule::FinishAction()
{
	ActiveClip = 0;
	RemainingAction = 0.f;
	UntilAction = Random.FRandRange(6.f, 15.f);
}

UDominoCafeBackgroundActivity::UDominoCafeBackgroundActivity()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = SchedulingInterval;
	SetIsReplicatedByDefault(false);
}

float UDominoCafeBackgroundActivity::PoseUpdateInterval(float DistanceCm, bool bRecentlyRendered)
{
	if (!bRecentlyRendered || DistanceCm > 1600.f) return 0.f;
	if (DistanceCm > 1100.f) return 1.f / 3.f;
	if (DistanceCm > 650.f) return 1.f / 8.f;
	return 1.f / 20.f;
}

void UDominoCafeBackgroundActivity::Configure(const TArray<TObjectPtr<USkeletalMeshComponent>>& InPatrons)
{
	if (Patrons == InPatrons && GetConfiguredPatronCount() == InPatrons.Num()) return;
	Patrons = InPatrons;
	Clips.Reset();
	const TCHAR* ClipNames[] = { TEXT("Breath"), TEXT("Look"), TEXT("Conversation"), TEXT("TeaReach"), TEXT("DominoTouch") };
	for (const TCHAR* Name : ClipNames)
	{
		const FString Path = FString::Printf(TEXT("/Game/Art/V2/FinalMaxVisual/Background/Animations/A_FMV_Cafe_%s.A_FMV_Cafe_%s"), Name, Name);
		Clips.Add(LoadObject<UAnimSequence>(nullptr, *Path));
	}
	if (Clips.Contains(nullptr)) return;
	Schedules.SetNum(Patrons.Num());
	const TCHAR* Identities[] = { TEXT("Elder"), TEXT("Mature"), TEXT("Young"), TEXT("Mature") };
	for (int32 Index = 0; Index < Patrons.Num(); ++Index)
	{
		USkeletalMeshComponent* Mesh = Patrons[Index];
		if (!Mesh) continue;
		const TCHAR* Identity = Identities[Index % UE_ARRAY_COUNT(Identities)];
		const FString Path = FString::Printf(TEXT("/Game/Art/V2/FinalMaxVisual/Background/Meshes/SK_FMV_CafePatron_%s.SK_FMV_CafePatron_%s"), Identity, Identity);
		USkeletalMesh* Asset = LoadObject<USkeletalMesh>(nullptr, *Path);
		if (!Asset) continue;
		Mesh->SetSkeletalMesh(Asset);
		Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		Mesh->bEnableUpdateRateOptimizations = false; // This scheduler already controls pose cadence.
		Mesh->SetComponentTickInterval(1.f / 20.f);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetVisibility(true);
		// Warm neutral and burgundy wardrobe accents replace decorative olive/teal.
		// Keep the fourth patron's existing rust identity and every activity intact.
		if (Index == 0 || Index == 2 || Index == 3)
		{
			const int32 Slot = Mesh->GetMaterialIndex(TEXT("M_Stage5_Upper"));
			if (Slot != INDEX_NONE)
				if (UMaterialInstanceDynamic* Shirt = Mesh->CreateAndSetMaterialInstanceDynamic(Slot))
					Shirt->SetVectorParameterValue(TEXT("Color"), Index == 0 ? FLinearColor(.27f, .235f, .19f)
						: Index == 2 ? FLinearColor(.21f, .046f, .039f) : FLinearColor(.30f, .12f, .075f));
		}
		const uint32 OwnerSeed = GetOwner() ? FCrc::StrCrc32(*GetOwner()->GetName()) : 9127u;
		Schedules[Index].Initialize(int32(HashCombine(OwnerSeed ^ FPlatformTime::Cycles(), 13847u + Index * 7919u)), Index, Clips[0]->GetPlayLength());
		StartClip(Index, 0, true, Schedules[Index].InitialIdlePhase);
	}
}

int32 UDominoCafeBackgroundActivity::GetConfiguredPatronCount() const
{
	int32 Count = 0;
	for (const USkeletalMeshComponent* Mesh : Patrons)
		if (Mesh && Mesh->GetSkeletalMeshAsset() && Mesh->IsVisible()) ++Count;
	return Count;
}

void UDominoCafeBackgroundActivity::StartClip(int32 Index, int32 ClipIndex, bool bLoop, float StartTime)
{
	if (!Patrons.IsValidIndex(Index) || !Schedules.IsValidIndex(Index) || !Clips.IsValidIndex(ClipIndex)) return;
	USkeletalMeshComponent* Mesh = Patrons[Index];
	UAnimSequence* Clip = Clips[ClipIndex];
	if (!Mesh || !Mesh->GetSkeletalMeshAsset() || !Clip) return;
	Mesh->PlayAnimation(Clip, bLoop);
	Mesh->SetPosition(StartTime, false);
	Mesh->SetPlayRate(Schedules[Index].PlayRate);
	if (!bLoop) Schedules[Index].RemainingAction = Clip->GetPlayLength() / Schedules[Index].PlayRate;
}

void UDominoCafeBackgroundActivity::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Clips.Num() != 5 || Clips.Contains(nullptr)) return;
	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APlayerCameraManager* Camera = Player ? Player->PlayerCameraManager.Get() : nullptr;
	for (int32 Index = 0; Index < Patrons.Num() && Index < Schedules.Num(); ++Index)
	{
		USkeletalMeshComponent* Mesh = Patrons[Index];
		if (!Mesh || !Mesh->GetSkeletalMeshAsset()) continue;
		const float Distance = Camera ? FVector::Dist(Camera->GetCameraLocation(), Mesh->GetComponentLocation()) : 0.f;
		// Give new components time to submit their first frame. Offscreen clocks
		// pause as well as pose updates, so resuming never jumps to a different action.
		const bool bVisible = !Camera || GetWorld()->GetTimeSeconds() < 3.f || Mesh->WasRecentlyRendered(.8f);
		const float Interval = PoseUpdateInterval(Distance, bVisible);
		Mesh->bPauseAnims = Interval == 0.f;
		Mesh->SetComponentTickEnabled(Interval > 0.f);
		if (Interval == 0.f) continue;
		Mesh->SetComponentTickInterval(Interval);
		FDominoCafePatronSchedule& State = Schedules[Index];
		if (State.ActiveClip != 0)
		{
			State.RemainingAction -= DeltaTime;
			if (State.RemainingAction <= 0.f)
			{
				State.FinishAction();
				StartClip(Index, 0, true);
			}
		}
		else
		{
			State.UntilAction -= DeltaTime;
			if (State.UntilAction <= 0.f) StartClip(Index, State.ChooseAction(Index), false);
		}
	}
}
