// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DominoCafeBackgroundActivity.generated.h"

class USkeletalMeshComponent;
class UAnimSequence;

// Each patron keeps its own local random stream. It never consumes gameplay RNG.
struct FDominoCafePatronSchedule
{
	FRandomStream Random;
	float UntilAction = 0.f;
	float RemainingAction = 0.f;
	float InitialIdlePhase = 0.f;
	float PlayRate = 1.f;
	int32 ActiveClip = 0;
	int32 ActionCount = 0;
	void Initialize(int32 Seed, int32 PatronIndex, float IdleDuration);
	int32 ChooseAction(int32 PatronIndex);
	void FinishAction();
};

/** One local 4 Hz activity scheduler for the entire four-person background. */
UCLASS()
class DOMINONLINE_API UDominoCafeBackgroundActivity : public UActorComponent
{
	GENERATED_BODY()
public:
	UDominoCafeBackgroundActivity();
	void Configure(const TArray<TObjectPtr<USkeletalMeshComponent>>& InPatrons);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	int32 GetConfiguredPatronCount() const;
	const TArray<TObjectPtr<USkeletalMeshComponent>>& GetPatrons() const { return Patrons; }
	const TArray<FDominoCafePatronSchedule>& GetSchedules() const { return Schedules; }
	// Zero means suspend; positive values are the skeletal pose update interval.
	static float PoseUpdateInterval(float DistanceCm, bool bRecentlyRendered);
	static constexpr float SchedulingInterval = .25f;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> Patrons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Clips;
	TArray<FDominoCafePatronSchedule> Schedules;
	void StartClip(int32 Index, int32 ClipIndex, bool bLoop, float StartTime = 0.f);
};
