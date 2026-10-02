// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DominoCharacterPresentation.generated.h"

UENUM(BlueprintType)
enum class EDominoCharacterRole : uint8
{
	Left,
	Across,
	Right,
	Invalid
};

/** Short, presentation-only motions layered over the seated rest pose. */
UENUM(BlueprintType)
enum class EDominoCharacterReaction : uint8
{
	None,
	TurnAwareness,
	Play,
	Pass,
	Win,
	Loss
};

/** Lightweight presentation-only seated character placeholder. */
UCLASS()
class DOMINONLINE_API ADominoCharacterPresentation : public AActor
{
	GENERATED_BODY()
public:
	ADominoCharacterPresentation();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void SetPresentationRole(EDominoCharacterRole InRole, int32 InSeatIndex);
	void UpdateState(bool bIsBot, bool bIsActiveTurn);
	void SetPresentationHidden(bool bInHidden);
	void TriggerTurnAwareness();
	void TriggerPlayReaction();
	bool TriggerConfirmedTilePlay(int32 LeftPip, int32 RightPip, const FTransform& Placement);
	bool IsPresentingTile() const { return HandTile != nullptr; }
	void TriggerPassReaction();
	void TriggerResultReaction(bool bWon);

	EDominoCharacterRole GetRole() const { return Role; }
	int32 GetAssignedSeatIndex() const { return AssignedSeatIndex; }
	bool IsBot() const { return bBotControlled; }
	bool IsActiveTurn() const { return bActiveTurn; }
	bool IsUsingSkeletalCharacter() const;
	EDominoCharacterReaction GetCurrentReaction() const { return CurrentReaction; }
	float GetIdlePhase() const { return IdlePhase; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<class USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<class UStaticMeshComponent> TorsoMesh;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<class UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<class USkeletalMeshComponent> CharacterMesh;

	// The imported Stage 5 eye mesh has no usable iris material.  These two
	// tiny spheres are attached to the eye bones as a presentation-only pupil
	// fallback, so they keep tracking the seated skeletal pose.
	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<class UStaticMeshComponent> LeftPupilFallback;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<class UStaticMeshComponent> RightPupilFallback;

private:
	EDominoCharacterRole Role = EDominoCharacterRole::Invalid;
	int32 AssignedSeatIndex = INDEX_NONE;
	bool bBotControlled = false;
	bool bActiveTurn = false;
	EDominoCharacterReaction CurrentReaction = EDominoCharacterReaction::None;
	float IdlePhase = 0.f;
	float BreathSpeed = 1.f;
	float ReactionElapsed = 0.f;
	float ReactionDuration = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> TorsoMaterial;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> HeadMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> CharacterMaterials;
	UPROPERTY()
	TObjectPtr<class UAnimSequence> PlayAnimation;
	UPROPERTY(Transient)
	TObjectPtr<class ADominoTileActor> HandTile;
	FTransform TilePlacement;
	FTransform TileRelease;
	float TileInteractionElapsed = 0.f;
	bool bTileReleased = false;
	void UpdateTileInteraction(float DeltaTime);

	void ApplyRoleStyle();
	void TriggerReaction(EDominoCharacterReaction Reaction, float Duration);
	void UpdateV2Motion(float DeltaTime);
	void UpdatePupilFallbacks();
};
