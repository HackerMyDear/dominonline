#include "DominoViewRig.h"
#include "DominoTablePresentation.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"

ADominoViewRig::ADominoViewRig()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	PresentationRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PresentationRoot"));
	RootComponent = PresentationRoot;

	ClassicCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ClassicCamera"));
	ClassicCamera->SetupAttachment(PresentationRoot);
	ClassicCamera->SetRelativeLocation(FVector(-720.f, 0.f, 1080.f));
	ClassicCamera->SetRelativeRotation(FRotator(-56.f, 0.f, 0.f));
	ClassicCamera->SetFieldOfView(66.f);

	ImmersiveLookPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ImmersiveLookPivot"));
	ImmersiveLookPivot->SetupAttachment(PresentationRoot);
	ImmersiveLookPivot->SetRelativeLocation(FVector(-600.f, 0.f, 400.f));
	ImmersiveLookPivot->SetRelativeRotation(FRotator(-28.f, 0.f, 0.f));

	ImmersiveCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ImmersiveCamera"));
	ImmersiveCamera->SetupAttachment(ImmersiveLookPivot);
	ImmersiveCamera->SetFieldOfView(100.f);

	auto MakeAnchor = [this](const TCHAR* Name, const FVector& Position)
	{
		USceneComponent* Anchor = CreateDefaultSubobject<USceneComponent>(Name);
		Anchor->SetupAttachment(PresentationRoot);
		Anchor->SetRelativeLocation(Position);
		return Anchor;
	};
	BoardFocusAnchor = MakeAnchor(TEXT("BoardFocusAnchor"), FVector::ZeroVector);
	ClassicHandAnchor = MakeAnchor(TEXT("ClassicHandAnchor"), FVector(-340.f, 0.f, 14.f));
	ClassicHandAnchor->SetRelativeRotation(FRotator::ZeroRotator);

	ImmersiveHandAnchor = MakeAnchor(TEXT("ImmersiveHandAnchor"), FVector(-390.f, 0.f, 2.5f));

	// Keep the far player just left of the centered score panel while preserving across seating.
	LocalSeatAnchor = MakeAnchor(TEXT("LocalSeatAnchor"), FVector(-680.f, 0.f, 0.f));
	LeftOpponentAnchor = MakeAnchor(TEXT("LeftOpponentAnchor"), FVector(0.f, -680.f, 0.f));
	AcrossOpponentAnchor = MakeAnchor(TEXT("AcrossOpponentAnchor"), FVector(460.f, -360.f, 0.f));
	RightOpponentAnchor = MakeAnchor(TEXT("RightOpponentAnchor"), FVector(0.f, 680.f, 0.f));
	ApplyViewMode(EDominoViewMode::ClassicTable);
}

void ADominoViewRig::BeginPlay()
{
	Super::BeginPlay();
	if (GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
		bUsingV2TileAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/V2/Domino/SM_V2_DominoTile.SM_V2_DominoTile")) != nullptr;
		ClassicCamera->SetRelativeLocation(FVector(-118.f, 0.f, 240.f));
		ClassicCamera->SetRelativeRotation(FRotator(-54.2f, 0.f, 0.f));
		ClassicCamera->SetFieldOfView(68.f);

		// Keep side heads inside the forward frame and the whole board readable
		// during the restrained V2 left/right looks.
		// A slightly raised viewpoint separates the rows of distant pip marks.
		// Keep the across-seat face below its HUD badge and all four felt edges visible.
		ImmersiveLookPivot->SetRelativeLocation(FVector(-140.f, 0.f, 156.f));
		ImmersiveLookPivot->SetRelativeRotation(FRotator(-23.f, 0.f, 0.f));
		ImmersiveCamera->SetFieldOfView(86.f);
		for (UCameraComponent* Camera : { ClassicCamera.Get(), ImmersiveCamera.Get() })
		{
			Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
			Camera->PostProcessSettings.MotionBlurAmount = 0.f;
			Camera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
			Camera->PostProcessSettings.DepthOfFieldFocalDistance = 0.f;
		}

		ClassicHandAnchor->SetRelativeLocation(FVector(-48.f, 0.f, 78.6f));
		ImmersiveHandAnchor->SetRelativeLocation(FVector(-48.f, 0.f, 78.6f));
		ClassicHandAnchor->SetRelativeRotation(FRotator(75.f, 0.f, 0.f));
		ImmersiveHandAnchor->SetRelativeRotation(FRotator(75.f, 0.f, 0.f));

		LocalSeatAnchor->SetRelativeLocation(FVector(-DominoTablePresentation::SeatX, 0.f, 45.f));
		// These are the centres of the V2 chair cushions. Keeping the actor root
		// on the cushion fixes the pelvis/back contact and keeps both side seats
		// readable in the limited immersive look range.
		LeftOpponentAnchor->SetRelativeLocation(FVector(0.f, -DominoTablePresentation::SeatY, 45.f));
		AcrossOpponentAnchor->SetRelativeLocation(FVector(DominoTablePresentation::SeatX, 0.f, 45.f));
		RightOpponentAnchor->SetRelativeLocation(FVector(0.f, DominoTablePresentation::SeatY, 45.f));
	}
}

void ADominoViewRig::ApplyViewMode(EDominoViewMode Mode)
{
	if (ViewMode != Mode && bHasCameraView && GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
		BlendStartView = LastCameraView;
		CameraBlendStart = GetWorld()->GetTimeSeconds();
	}
	ViewMode = Mode;
	ClassicCamera->SetActive(Mode == EDominoViewMode::ClassicTable);
	ImmersiveCamera->SetActive(Mode == EDominoViewMode::ImmersiveSeated);
}

void ADominoViewRig::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	if (CameraBlendStart >= 0.f)
	{
		const float Alpha = FMath::Clamp((GetWorld()->GetTimeSeconds() - CameraBlendStart) / 0.32f, 0.f, 1.f);
		const float Smooth = Alpha * Alpha * (3.f - 2.f * Alpha);
		OutResult.Location = FMath::Lerp(BlendStartView.Location, OutResult.Location, Smooth);
		OutResult.Rotation = FQuat::Slerp(BlendStartView.Rotation.Quaternion(), OutResult.Rotation.Quaternion(), Smooth).Rotator();
		OutResult.FOV = FMath::Lerp(BlendStartView.FOV, OutResult.FOV, Smooth);
		if (Alpha >= 1.f) CameraBlendStart = -1.f;
	}
	LastCameraView = OutResult;
	bHasCameraView = true;
}

void ADominoViewRig::SetFrontEndComposition(bool bFrontEnd)
{
	if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2"))) return;
	if (bHasCameraView) { BlendStartView = LastCameraView; CameraBlendStart = GetWorld()->GetTimeSeconds(); }
	ClassicCamera->SetRelativeLocation(bFrontEnd ? FVector(-155.f, -88.f, 150.f) : FVector(-118.f, 0.f, 240.f));
	ClassicCamera->SetRelativeRotation(bFrontEnd ? FRotator(-18.f, 25.f, 0.f) : FRotator(-54.2f, 0.f, 0.f));
	ClassicCamera->SetFieldOfView(bFrontEnd ? 72.f : 68.f);
}

UCameraComponent* ADominoViewRig::GetCameraForMode(EDominoViewMode Mode) const
{
	return Mode == EDominoViewMode::ClassicTable ? ClassicCamera : ImmersiveCamera;
}

FTransform ADominoViewRig::GetHandTileTransform(
	EDominoViewMode Mode,
	int32 TileIndex,
	int32 TileCount,
	bool bSelected) const
{
	const USceneComponent* HandAnchor = Mode == EDominoViewMode::ClassicTable
		? ClassicHandAnchor
		: ImmersiveHandAnchor;
	if (!HandAnchor)
	{
		return FTransform::Identity;
	}

	const float Middle = (TileCount - 1) * 0.5f;
	float TileSpacing = Mode == EDominoViewMode::ClassicTable ? 78.f : 45.f;
	float SelectedLift = Mode == EDominoViewMode::ClassicTable ? 18.f : 10.f;
	FVector Scale3D = FVector::OneVector;

	if (GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
		TileSpacing = 3.2f * DominoTablePresentation::SizeScale;
		SelectedLift = 1.5f;
		Scale3D = bUsingV2TileAsset
			? FVector(DominoTablePresentation::SizeScale)
			: FVector(0.05f, 0.025f, 0.008f) / FVector(0.70f, 0.35f, 0.08f);
	}

	const FVector Location = HandAnchor->GetComponentLocation()
		+ FVector(0.f, (TileIndex - Middle) * TileSpacing, bSelected ? SelectedLift : 0.f);
	FTransform Result = FTransform(HandAnchor->GetComponentRotation(), Location);
	Result.SetScale3D(Scale3D);
	return Result;
}
