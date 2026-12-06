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

/** Seated character presentation driven by public game state. */
UCLASS()
class DOMINONLINE_API ADominoCharacterPresentation : public AActor
{
	GENERATED_BODY()
public:
	void SetPublicHandCount(int32 Count);
	void SetTableViewPresentation(bool bTableView);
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
	void TriggerShuffleReaction();
	void SetOwnerShuffleArmsOnly();
	/** Physical chair behind this seat. It is pulled out and pushed back in during the sit-down intro. */
	void SetSeatChair(class UStaticMeshComponent* Chair);
	/** Plays the one-time stand-to-seated intro. Normally started automatically on first gameplay visibility. */
	bool TriggerSitDown();
	bool HasSeatChair() const { return SeatChair.IsValid(); }
	bool IsSittingDown() const { return SitElapsed >= 0.f; }
	bool IsSitDownPending() const { return bSitDownPending; }
	/** Chair distance (cm) behind its authored slot at a time into the sit-down clip. Mirrors the Blender author script. */
	static float SitChairPullback(float Seconds);
	/** 0 = A_V2_PlayDomino, 1 = A_V2_PlayDomino_B for the most recent confirmed tile play. */
	int32 GetLastPlayVariant() const { return LastPlayVariant; }
	void TriggerResultReaction(bool bWon, bool bBigMoment = false);
	/** Avatar emotion: one tile left shows sweat drops at the temples. */
	void SetNervous(bool bInNervous);
	bool IsNervous() const { return bNervous; }
	void TriggerSocialReaction(uint8 ReactionId);

	/** Drink prop at this seat (DominoTableProps drink slot). The tea-sip gesture lifts it and puts it back. */
	void SetSeatDrink(class UStaticMeshComponent* Drink);
	bool HasSeatDrink() const { return SeatDrink.IsValid(); }
	/** Starts the seated sip now if the body is free (skips the wait/cooldown timers). */
	bool TriggerTeaSip();
	bool IsSippingTea() const { return TeaSipElapsed >= 0.f; }
	bool IsHoldingTeaGlass() const { return bTeaGlassHeld; }
	float GetTurnWaitSeconds() const { return TurnWaitSeconds; }
	/** Seat drink is where the clip's hand goes (sitter's right, on the table top). */
	bool IsSeatDrinkReachable() const;
	/** Timer rule for the automatic sip: 12 s without the turn, 25 s since the last sip, body free, not nervous. */
	static bool ShouldStartTeaSip(float WaitSeconds, float SecondsSinceLastSip, bool bBusy, bool bNervous);
	static constexpr float TeaSipWaitSeconds = 12.f;
	static constexpr float TeaSipCooldownSeconds = 25.f;
	/** Mirror TEA_GRAB / TEA_RELEASE in ArtSource/Blender/Scripts/create_tea_sip_animation.py. */
	static constexpr float TeaSipGrabSeconds = .95f;
	static constexpr float TeaSipReleaseSeconds = 2.62f;

	UFUNCTION(BlueprintPure, Category = "Domino|Presentation")
	EDominoCharacterRole GetRole() const { return Role; }
	UFUNCTION(BlueprintPure, Category = "Domino|Presentation")
	int32 GetAssignedSeatIndex() const { return AssignedSeatIndex; }
	bool IsBot() const { return bBotControlled; }
	bool IsActiveTurn() const { return bActiveTurn; }
	bool IsUsingSkeletalCharacter() const;
	EDominoCharacterReaction GetCurrentReaction() const { return CurrentReaction; }
	float GetIdlePhase() const { return IdlePhase; }

protected:
	bool bOwnerShuffleArmsOnly = false;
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

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<class UStaticMeshComponent> SweatDrops[2];

private:
	UPROPERTY()
	TObjectPtr<class UInstancedStaticMeshComponent> PublicTileBacks;
	int32 LastPublicHandCount = INDEX_NONE;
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
	TObjectPtr<class UMaterialInstanceDynamic> SweatMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> CharacterMaterials;
	UPROPERTY()
	TObjectPtr<class UAnimSequence> PlayAnimation;
	UPROPERTY()
	TObjectPtr<class UAnimSequence> PlayAnimationB;
	UPROPERTY()
	TObjectPtr<class UAnimSequence> IdleAnimation;
	UPROPERTY()
	TObjectPtr<class UAnimSequence> SitDownAnimation;
	TWeakObjectPtr<class UStaticMeshComponent> SeatChair;
	FVector SeatChairRest = FVector::ZeroVector;
	bool bSitDownPending = false;
	bool bSitDownConsumed = false;
	bool bIdleFromStart = false;
	float SitElapsed = -1.f;
	int32 LastPlayVariant = INDEX_NONE;
	int32 PlayVariantRepeats = 0;
	void UpdateSitDown(float DeltaTime);
	void UpdateSweat(float DeltaTime);
	bool bNervous = false;
	float SweatTime = 0.f;
	void CancelSitDown();
	UPROPERTY()
	TObjectPtr<class UAnimSequence> TeaSipAnimation;
	TWeakObjectPtr<class UStaticMeshComponent> SeatDrink;
	TWeakObjectPtr<class USceneComponent> SeatDrinkParent;
	FTransform SeatDrinkRest;
	bool bTeaGlassHeld = false;
	float TeaSipElapsed = -1.f;
	float TurnWaitSeconds = 0.f;
	float LastTeaSipStart = -1000.f;
	float LastIdlePosition = -1.f;
	bool IsBodyBusy() const;
	void UpdateTeaSip(float DeltaTime);
	/** Puts the glass back and, with bResumeIdle, returns the body to its idle at frame 0. */
	void CancelTeaSip(bool bResumeIdle);
	void RestoreSeatDrink();
	void ApplyChairPullback(float Distance);
	class UAnimSequence* ChoosePlayGesture();
	float IdleResumeTime = -1.f;
	bool HasAuthoredIdentity() const;
	void StartIdentityIdle();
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
