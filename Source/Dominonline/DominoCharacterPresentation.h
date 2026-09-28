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

/** Lightweight presentation-only seated character placeholder. */
UCLASS()
class DOMINONLINE_API ADominoCharacterPresentation : public AActor
{
	GENERATED_BODY()
public:
	ADominoCharacterPresentation();
	virtual void BeginPlay() override;

	void SetPresentationRole(EDominoCharacterRole InRole, int32 InSeatIndex);
	void UpdateState(bool bIsBot, bool bIsActiveTurn);
	void SetPresentationHidden(bool bInHidden);

	EDominoCharacterRole GetRole() const { return Role; }
	int32 GetAssignedSeatIndex() const { return AssignedSeatIndex; }
	bool IsBot() const { return bBotControlled; }
	bool IsActiveTurn() const { return bActiveTurn; }
	bool IsUsingSkeletalCharacter() const;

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

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> TorsoMaterial;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> HeadMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> CharacterMaterials;

	void ApplyRoleStyle();
};
