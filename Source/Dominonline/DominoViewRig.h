#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DominoViewRig.generated.h"

class UCameraComponent;
class USceneComponent;

/** Local presentation choice. Match state is never copied or replicated for a view. */
UENUM(BlueprintType)
enum class EDominoViewMode : uint8
{
	ClassicTable UMETA(DisplayName = "Classic Table"),
	ImmersiveSeated UMETA(DisplayName = "Immersive Seated"),
};

/** Stable local camera and scene anchors for the two presentations. */
UCLASS()
class DOMINONLINE_API ADominoViewRig : public AActor
{
	GENERATED_BODY()

public:
	ADominoViewRig();

	virtual void BeginPlay() override;

	void ApplyViewMode(EDominoViewMode Mode);
	EDominoViewMode GetViewMode() const { return ViewMode; }
	UCameraComponent* GetCameraForMode(EDominoViewMode Mode) const;
	FTransform GetHandTileTransform(
		EDominoViewMode Mode,
		int32 TileIndex,
		int32 TileCount,
		bool bSelected) const;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<USceneComponent> PresentationRoot;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<UCameraComponent> ClassicCamera;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<UCameraComponent> ImmersiveCamera;

	/** Reserved pivot for the later limited left/right seated-look implementation. */
	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<USceneComponent> ImmersiveLookPivot;

	/** Future board framing and seated character composition references. */
	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<USceneComponent> BoardFocusAnchor;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<USceneComponent> ClassicHandAnchor;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<USceneComponent> ImmersiveHandAnchor;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<USceneComponent> LocalSeatAnchor;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<USceneComponent> LeftOpponentAnchor;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<USceneComponent> AcrossOpponentAnchor;

	UPROPERTY(VisibleAnywhere, Category = "Domino|Presentation")
	TObjectPtr<USceneComponent> RightOpponentAnchor;

private:
	UPROPERTY(Transient)
	EDominoViewMode ViewMode = EDominoViewMode::ClassicTable;

	UPROPERTY(Transient)
	bool bUsingV2TileAsset = false;
};
