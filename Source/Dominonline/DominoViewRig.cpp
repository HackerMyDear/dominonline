#include "DominoViewRig.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"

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
	ImmersiveLookPivot->SetRelativeLocation(FVector(-680.f, 0.f, 360.f));
	ImmersiveLookPivot->SetRelativeRotation(FRotator(-28.f, 0.f, 0.f));

	ImmersiveCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ImmersiveCamera"));
	ImmersiveCamera->SetupAttachment(ImmersiveLookPivot);
	ImmersiveCamera->SetFieldOfView(90.f);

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
	LocalSeatAnchor = MakeAnchor(TEXT("LocalSeatAnchor"), FVector(-680.f, 0.f, 0.f));
	LeftOpponentAnchor = MakeAnchor(TEXT("LeftOpponentAnchor"), FVector(0.f, -680.f, 0.f));
	// The far player sits along the opposite rail's left half. This avoids the
	// central score panel while keeping the actor visually opposite the local seat.
	AcrossOpponentAnchor = MakeAnchor(TEXT("AcrossOpponentAnchor"), FVector(440.f, -260.f, 0.f));
	RightOpponentAnchor = MakeAnchor(TEXT("RightOpponentAnchor"), FVector(0.f, 680.f, 0.f));
	ApplyViewMode(EDominoViewMode::ClassicTable);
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
	const float TileSpacing = Mode == EDominoViewMode::ClassicTable ? 78.f : 45.f;
	const float SelectedLift = Mode == EDominoViewMode::ClassicTable ? 18.f : 10.f;
	const FVector Location = HandAnchor->GetComponentLocation()
		+ FVector(0.f, (TileIndex - Middle) * TileSpacing, bSelected ? SelectedLift : 0.f);
	return FTransform(HandAnchor->GetComponentRotation(), Location);
}
