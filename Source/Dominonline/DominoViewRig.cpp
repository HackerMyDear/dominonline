#include "DominoViewRig.h"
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
		ClassicCamera->SetRelativeLocation(FVector(-190.f, 0.f, 265.f));
		ClassicCamera->SetRelativeRotation(FRotator(-42.f, 0.f, 0.f));
		ClassicCamera->SetFieldOfView(76.f);

		// Keep side heads inside the forward frame and the whole board readable
		// during the restrained V2 left/right looks.
		ImmersiveLookPivot->SetRelativeLocation(FVector(-150.f, 0.f, 140.f));
		ImmersiveLookPivot->SetRelativeRotation(FRotator(-20.f, 0.f, 0.f));
		ImmersiveCamera->SetFieldOfView(96.f);
		for (UCameraComponent* Camera : { ClassicCamera.Get(), ImmersiveCamera.Get() })
		{
			Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
			Camera->PostProcessSettings.MotionBlurAmount = 0.f;
			Camera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
			Camera->PostProcessSettings.DepthOfFieldFocalDistance = 0.f;
		}

		ClassicHandAnchor->SetRelativeLocation(FVector(-48.f, 0.f, 76.f));
		ImmersiveHandAnchor->SetRelativeLocation(FVector(-45.f, 0.f, 75.5f));

		LocalSeatAnchor->SetRelativeLocation(FVector(-88.f, 0.f, 45.f));
		// These are the centres of the V2 chair cushions. Keeping the actor root
		// on the cushion fixes the pelvis/back contact and keeps both side seats
		// readable in the limited immersive look range.
		LeftOpponentAnchor->SetRelativeLocation(FVector(0.f, -88.f, 45.f));
		AcrossOpponentAnchor->SetRelativeLocation(FVector(88.f, 0.f, 45.f));
		RightOpponentAnchor->SetRelativeLocation(FVector(0.f, 88.f, 45.f));
	}
}

void ADominoViewRig::ApplyViewMode(EDominoViewMode Mode)
{
	ViewMode = Mode;
	ClassicCamera->SetActive(Mode == EDominoViewMode::ClassicTable);
	ImmersiveCamera->SetActive(Mode == EDominoViewMode::ImmersiveSeated);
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
		TileSpacing = 3.2f;
		SelectedLift = 1.5f;
		Scale3D = bUsingV2TileAsset
			? FVector::OneVector
			: FVector(0.05f, 0.025f, 0.008f) / FVector(0.70f, 0.35f, 0.08f);
	}

	const FVector Location = HandAnchor->GetComponentLocation()
		+ FVector(0.f, (TileIndex - Middle) * TileSpacing, bSelected ? SelectedLift : 0.f);
	FTransform Result = FTransform(HandAnchor->GetComponentRotation(), Location);
	Result.SetScale3D(Scale3D);
	return Result;
}
