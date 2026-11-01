#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Camera/CameraTypes.h"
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

/** Menu-only camera sequence. Gameplay cameras and board anchors are unchanged. */
UENUM(BlueprintType)
enum class EDominoMenuCameraState : uint8
{
	Off, Establishing, Approaching, Idle, ModeSelection
};

/** Stable local camera and scene anchors for the two presentations. */
UCLASS()
class DOMINONLINE_API ADominoViewRig : public AActor
{
	GENERATED_BODY()

public:
	ADominoViewRig();

	virtual void BeginPlay() override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	void SetFrontEndComposition(bool bFrontEnd);
	bool IsFrontEndComposition() const { return bFrontEndComposition; }
	void SkipMenuIntro();
	void StartMenuIntro();
	void SetMenuModeSelection(bool bOpen);
	EDominoMenuCameraState GetMenuCameraState() const { return MenuCameraState; }
	float GetMenuCameraProgress() const { return MenuCameraProgress; }
	void SetMenuPanelOpen(bool bOpen) { bMenuPanelOpen = bOpen; }
	void SetPresentationViewport(FIntPoint Viewport);
	void SetCameraOrbitYaw(float YawDegrees);
	float GetCameraOrbitYaw() const { return CameraOrbitYaw; }
	void ZoomCamera(float Scale);
	void PanCamera(FVector2D PixelDelta);
	void ResetNavigation();
	void FitLocalBounds(const FBox& Bounds);
	float GetZoomScale() const { return NavigationZoom; }
	FVector2D GetPanOffset() const { return NavigationPan; }
	bool IsPortraitPresentation() const { return bPortraitPresentation; }
#if WITH_DEV_AUTOMATION_TESTS
	void CompleteCameraBlendForTest() { CameraBlendStart = -1.f; }
	void RestartMenuIntroForTest() { StartMenuIntro(); }
#endif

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
	bool bPortraitPresentation = false;
	bool bFrontEndComposition = false;
	bool bMenuPanelOpen = false;
	EDominoMenuCameraState MenuCameraState = EDominoMenuCameraState::Off;
	bool bMenuTargetMode = false;
	float MenuCameraProgress = 0.f;
	float MenuStageStart = 0.f;
	float MenuStageDuration = 0.f;
	FMinimalViewInfo MenuTransitionFrom;
	void BeginMenuTransition(bool bToMode, float Duration);
	FIntPoint PresentationViewport = FIntPoint(1280, 720);
	FVector ClassicBaseLocation = FVector::ZeroVector;
	FRotator ClassicBaseRotation = FRotator::ZeroRotator;
	FVector ImmersiveBaseLocation = FVector::ZeroVector;
	FRotator ImmersiveBaseRotation = FRotator::ZeroRotator;
	float CameraOrbitYaw = 0.f;
	float NavigationZoom = 1.f;
	FVector2D NavigationPan = FVector2D::ZeroVector;
	bool bFitBounds = false;
	FBox NavigationBounds = FBox(ForceInit);
	void UpdateCameraComposition();
	void ApplyCameraOrbit();
	FMinimalViewInfo LastCameraView;
	FMinimalViewInfo BlendStartView;
	bool bHasCameraView = false;
	float CameraBlendStart = -1.f;
	UPROPERTY(Transient)
	EDominoViewMode ViewMode = EDominoViewMode::ClassicTable;

	UPROPERTY(Transient)
	bool bUsingV2TileAsset = false;
};
