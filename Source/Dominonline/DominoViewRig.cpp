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
	ClassicCamera->SetRelativeLocation(FVector(-100.f, -150.f, 900.f));
	ClassicCamera->SetRelativeRotation(FRotator(-75.f, 0.f, 0.f));
	ClassicCamera->SetFieldOfView(90.f);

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
	ClassicHandAnchor = MakeAnchor(TEXT("ClassicHandAnchor"), FVector(-250.f, 0.f, 350.f));
	ClassicHandAnchor->SetRelativeRotation(FRotator(45.f, 0.f, 0.f));
	ImmersiveHandAnchor = MakeAnchor(TEXT("ImmersiveHandAnchor"), FVector(-390.f, 0.f, 2.5f));
	LocalSeatAnchor = MakeAnchor(TEXT("LocalSeatAnchor"), FVector(-680.f, 0.f, 0.f));
	LeftOpponentAnchor = MakeAnchor(TEXT("LeftOpponentAnchor"), FVector(0.f, -680.f, 0.f));
	AcrossOpponentAnchor = MakeAnchor(TEXT("AcrossOpponentAnchor"), FVector(680.f, 0.f, 0.f));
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

	const float Middle = TileCount / 2.0f;
	const FVector Location = HandAnchor->GetComponentLocation()
		+ FVector(0.f, (TileIndex - Middle) * 45.f, bSelected ? 10.f : 0.f);
	return FTransform(HandAnchor->GetComponentRotation(), Location);
}
