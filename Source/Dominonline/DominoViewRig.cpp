#include "DominoViewRig.h"
#include "DominoTablePresentation.h"
#include "DominoMobilePresentation.h"
#include "Domino3DPrototype.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"

namespace
{
    TWeakObjectPtr<UGameInstance> LastMenuIntroOwner;
    TAutoConsoleVariable<int32> CVarDominoMenuIdleMotion(
        TEXT("domino.MenuIdleMotion"), PLATFORM_ANDROID ? 0 : 1,
        TEXT("Subtle front-end camera drift. Set to 0 for a static/reduced-motion menu."),
        ECVF_Default);
    float PortraitFOVReference(float CameraAspect)
    {
        const auto* Legacy=IConsoleManager::Get().FindConsoleVariable(TEXT("r.UseLegacyMaintainYFOVViewMatrix"));
        // UE 5.8 stores horizontal FOV even when the viewport maintains Y FOV.
        return CameraAspect>0 && (!Legacy || !Legacy->GetBool()) ? CameraAspect : 1.f;
    }
}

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
		ClassicCamera->SetRelativeLocation(FVector(-110.f, 0.f, 226.f));
		ClassicCamera->SetRelativeRotation(FRotator(-54.2f, 0.f, 0.f));
		ClassicCamera->SetFieldOfView(64.f);

		// Keep side heads inside the forward frame and the whole board readable
		// during the restrained V2 left/right looks.
		// A slightly raised viewpoint separates the rows of distant pip marks.
		// Keep the across-seat face below its HUD badge and all four felt edges visible.
		ImmersiveLookPivot->SetRelativeLocation(FVector(-175.f, 0.f, 156.f));
		ImmersiveLookPivot->SetRelativeRotation(FRotator(-22.f, 0.f, 0.f));
		ImmersiveCamera->SetFieldOfView(100.f);
		for (UCameraComponent* Camera : { ClassicCamera.Get(), ImmersiveCamera.Get() })
		{
			Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
			Camera->PostProcessSettings.MotionBlurAmount = 0.f;
			Camera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
			Camera->PostProcessSettings.DepthOfFieldFocalDistance = 0.f;
		}

		// Keep the physical rack outside the felt's near edge (X = -47.5).
		// The large UMG rack remains the mobile touch target.
		ClassicHandAnchor->SetRelativeLocation(FVector(-55.f, 0.f, 78.6f));
		ImmersiveHandAnchor->SetRelativeLocation(FVector(-55.f, 0.f, 78.6f));
		ClassicHandAnchor->SetRelativeRotation(FRotator(75.f, 0.f, 0.f));
		ImmersiveHandAnchor->SetRelativeRotation(FRotator(75.f, 0.f, 0.f));

		LocalSeatAnchor->SetRelativeLocation(FVector(-DominoTablePresentation::SeatX, 0.f, 45.f));
		// These are the centres of the V2 chair cushions. Keeping the actor root
		// on the cushion fixes the pelvis/back contact and keeps both side seats
		// readable in the limited immersive look range.
		LeftOpponentAnchor->SetRelativeLocation(FVector(0.f, -DominoTablePresentation::SeatY, 45.f));
		AcrossOpponentAnchor->SetRelativeLocation(FVector(DominoTablePresentation::SeatX, 0.f, 45.f));
		RightOpponentAnchor->SetRelativeLocation(FVector(0.f, DominoTablePresentation::SeatY, 45.f));
		UpdateCameraComposition();
	}
	else
	{
		ClassicBaseLocation = ClassicCamera->GetRelativeLocation();
		ClassicBaseRotation = ClassicCamera->GetRelativeRotation();
		ImmersiveBaseLocation = ImmersiveLookPivot->GetRelativeLocation();
		ImmersiveBaseRotation = ImmersiveLookPivot->GetRelativeRotation();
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
	if (bFrontEndComposition && GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
		const FMinimalViewInfo Hero = OutResult;
		FMinimalViewInfo Wide = Hero;
		Wide.Location = GetActorTransform().TransformPosition(FVector(-335.f, -185.f, 230.f));
		const FVector WideFocus = GetActorTransform().TransformPosition(FVector(150.f, 0.f, 61.f));
		Wide.Rotation = (WideFocus - Wide.Location).Rotation();
		Wide.FOV = bPortraitPresentation ? 79.f : 76.f;
		FMinimalViewInfo Mode = Hero;
		Mode.Location += GetActorQuat().RotateVector(FVector(23.f, 9.f, -5.f));
		Mode.Rotation.Pitch -= 3.f;
		Mode.FOV = Hero.FOV - 4.f;
		const float Now = GetWorld()->GetTimeSeconds();
		if (MenuCameraState == EDominoMenuCameraState::Establishing)
		{
			OutResult = Wide;
			MenuCameraProgress = 0.f;
			if (Now - MenuStageStart >= 1.05f)
			{
				MenuTransitionFrom = Wide;
				MenuCameraState = EDominoMenuCameraState::Approaching;
				MenuStageStart = Now;
				MenuStageDuration = 2.9f;
			}
		}
		else if (MenuCameraState == EDominoMenuCameraState::Approaching)
		{
			const float Alpha = FMath::Clamp((Now - MenuStageStart) / FMath::Max(0.01f, MenuStageDuration), 0.f, 1.f);
			const float Smooth = Alpha * Alpha * (3.f - 2.f * Alpha);
			const FMinimalViewInfo& Target = bMenuTargetMode ? Mode : Hero;
			OutResult.Location = FMath::Lerp(MenuTransitionFrom.Location, Target.Location, Smooth);
			OutResult.Rotation = FQuat::Slerp(MenuTransitionFrom.Rotation.Quaternion(), Target.Rotation.Quaternion(), Smooth).Rotator();
			OutResult.FOV = FMath::Lerp(MenuTransitionFrom.FOV, Target.FOV, Smooth);
			MenuCameraProgress = Alpha;
			if (Alpha >= 1.f) MenuCameraState = bMenuTargetMode ? EDominoMenuCameraState::ModeSelection : EDominoMenuCameraState::Idle;
		}
		else if (MenuCameraState == EDominoMenuCameraState::ModeSelection)
		{
			OutResult = Mode;
			MenuCameraProgress = 1.f;
		}
		else
		{
			OutResult = Hero;
			MenuCameraProgress = 1.f;
		}
	}
	// Keep the local camera above the felt and shorten its path if a wall or
	// piece of static furniture obstructs the requested orbit/zoom composition.
	if (!bFrontEndComposition && GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2")))
	{
		FVector Local=GetActorTransform().InverseTransformPosition(OutResult.Location);
		// V2's decorative room meshes deliberately have no physics collision.
		// Keep the view inside its existing front/rear/side walls and ceiling.
		Local.X=FMath::Clamp(Local.X,-370.f,490.f);
		Local.Y=FMath::Clamp(Local.Y,-470.f,470.f);
		Local.Z=FMath::Clamp(Local.Z,108.f,290.f);
		OutResult.Location=GetActorTransform().TransformPosition(Local);
		const FVector Focus=GetActorTransform().TransformPosition(FVector(NavigationPan.X,NavigationPan.Y,108.f));
		FHitResult Hit; FCollisionQueryParams Query(SCENE_QUERY_STAT(DominoCamera),false,this);
		if(GetWorld()->SweepSingleByChannel(Hit,Focus,OutResult.Location,FQuat::Identity,ECC_WorldStatic,FCollisionShape::MakeSphere(4.f),Query))
			OutResult.Location=Hit.Location;
		if(bFitBounds && NavigationBounds.IsValid && FMath::IsNearlyEqual(NavigationZoom,1.f) && NavigationPan.IsNearlyZero())
		{
			// A safe shortened position must still fit the requested bounds.
			// Adjust the actual view FOV; projection and tile hit testing then
			// use the same camera that is rendered.
			const FVector Forward=OutResult.Rotation.Vector(),Right=OutResult.Rotation.RotateVector(FVector::YAxisVector),Up=OutResult.Rotation.RotateVector(FVector::ZAxisVector);
			const float Aspect=float(PresentationViewport.X)/FMath::Max(1,PresentationViewport.Y);
			const float Reference=bPortraitPresentation?PortraitFOVReference(OutResult.AspectRatio):1.f;
			float RequiredTan=FMath::Tan(FMath::DegreesToRadians(OutResult.FOV*.5f));
			for(int32 I=0;I<8;++I)
			{
				const FVector Corner((I&1)?NavigationBounds.Max.X:NavigationBounds.Min.X,(I&2)?NavigationBounds.Max.Y:NavigationBounds.Min.Y,(I&4)?NavigationBounds.Max.Z:NavigationBounds.Min.Z);
				const FVector Delta=GetActorTransform().TransformPosition(Corner)-OutResult.Location;
				const float Depth=FMath::Max(1.f,FVector::DotProduct(Delta,Forward));
				RequiredTan=FMath::Max(RequiredTan,FMath::Abs(FVector::DotProduct(Delta,Right))/(Depth*.78f*(bPortraitPresentation?Aspect/Reference:1.f)));
				RequiredTan=FMath::Max(RequiredTan,FMath::Abs(FVector::DotProduct(Delta,Up))/(Depth*.48f*(bPortraitPresentation?1.f/Reference:1.f/Aspect)));
			}
			OutResult.FOV=FMath::Clamp(FMath::RadiansToDegrees(2.f*FMath::Atan(RequiredTan)),OutResult.FOV,120.f);
		}
		// Fit the public chain before applying navigation. Portrait seated play
		// needs the same automatic fit as the overhead view; landscape seated
		// keeps its established composition.
		const bool bPortraitSeatedFit=ViewMode==EDominoViewMode::ImmersiveSeated && bPortraitPresentation;
		if (bPortraitSeatedFit && !bFitBounds)
		{
			// Keep the across player's crown below the centered portrait seat badge.
			// Aim upward only as much as necessary; the chain fit below still reserves
			// the hand and top HUD regions using the final camera rotation.
			const FVector2D Design=DominoMobilePresentation::HudDesignSize(PresentationViewport);
			const FVector Crown=GetActorTransform().TransformPosition(FVector(DominoTablePresentation::SeatX,0.f,122.f));
			const FVector Delta=Crown-OutResult.Location;
			const FVector Forward=OutResult.Rotation.Vector();
			const FVector Up=OutResult.Rotation.RotateVector(FVector::ZAxisVector);
			const float Depth=FVector::DotProduct(Delta,Forward);
			if (Depth>1.f)
			{
				const float TanV=FMath::Tan(FMath::DegreesToRadians(OutResult.FOV*.5f))/PortraitFOVReference(OutResult.AspectRatio);
				const float SafeTop=1.f-2.f*242.f/Design.Y;
				const float HeadAngle=FMath::Atan2(FVector::DotProduct(Delta,Up),Depth);
				OutResult.Rotation.Pitch+=FMath::RadiansToDegrees(FMath::Max(0.f,HeadAngle-FMath::Atan(TanV*SafeTop)));
			}
		}
		if ((ViewMode==EDominoViewMode::ClassicTable || bPortraitSeatedFit) && !bFitBounds)
		{
			FBox Bounds(ForceInit);
			for (TActorIterator<ADominoBoardVisualizer> It(GetWorld());It;++It)
				if (!It->IsHidden()) Bounds+=It->GetPresentationBounds();
			if (Bounds.IsValid)
			{
				const FVector2D Design=DominoMobilePresentation::HudDesignSize(PresentationViewport);
				// Twelve extra design pixels cushion each portrait seated HUD edge.
				// The overhead view retains its existing development-corner margin.
				const float SafeH=1.f-(bPortraitSeatedFit?72.f:96.f)/Design.X;
				const float SafeTop=1.f-2.f*(bPortraitSeatedFit?242.f:172.f)/Design.Y;
				const float SafeBottom=1.f-2.f*212.f/Design.Y;
				const float Aspect=float(PresentationViewport.X)/PresentationViewport.Y;
				const float Reference=bPortraitPresentation?PortraitFOVReference(OutResult.AspectRatio):Aspect;
				const float Tan=FMath::Tan(FMath::DegreesToRadians(OutResult.FOV*.5f));
				const float TanV=Tan/Reference, TanH=TanV*Aspect;
				const FVector Forward=OutResult.Rotation.Vector();
				const FVector Right=OutResult.Rotation.RotateVector(FVector::YAxisVector);
				const FVector Up=OutResult.Rotation.RotateVector(FVector::ZAxisVector);
				float Backoff=0.f;
				for (int32 I=0;I<8;++I)
				{
					const FVector Corner((I&1)?Bounds.Max.X:Bounds.Min.X,(I&2)?Bounds.Max.Y:Bounds.Min.Y,(I&4)?Bounds.Max.Z:Bounds.Min.Z);
					const FVector Delta=Corner-OutResult.Location;
					const float Depth=FVector::DotProduct(Delta,Forward), Vertical=FVector::DotProduct(Delta,Up);
					Backoff=FMath::Max(Backoff,FMath::Abs(FVector::DotProduct(Delta,Right))/(TanH*SafeH)-Depth);
					Backoff=FMath::Max(Backoff,FMath::Abs(Vertical)/(TanV*(Vertical>=0?SafeTop:SafeBottom))-Depth);
				}
				// Dolly up/back first; respect the existing room/ceiling limits.
				FVector Candidate=GetActorTransform().InverseTransformPosition(OutResult.Location-Forward*Backoff);
				Candidate.X=FMath::Clamp(Candidate.X,-370.f,490.f);
				Candidate.Y=FMath::Clamp(Candidate.Y,-470.f,470.f);
				Candidate.Z=FMath::Clamp(Candidate.Z,108.f,290.f);
				OutResult.Location=GetActorTransform().TransformPosition(Candidate);
				float RequiredTan=Tan;
				for (int32 I=0;I<8;++I)
				{
					const FVector Corner((I&1)?Bounds.Max.X:Bounds.Min.X,(I&2)?Bounds.Max.Y:Bounds.Min.Y,(I&4)?Bounds.Max.Z:Bounds.Min.Z);
					const FVector Delta=Corner-OutResult.Location;
					const float Depth=FMath::Max(1.f,FVector::DotProduct(Delta,Forward)), Vertical=FVector::DotProduct(Delta,Up);
					RequiredTan=FMath::Max(RequiredTan,FMath::Abs(FVector::DotProduct(Delta,Right))*Reference/(Depth*Aspect*SafeH));
					RequiredTan=FMath::Max(RequiredTan,FMath::Abs(Vertical)*Reference/(Depth*(Vertical>=0?SafeTop:SafeBottom)));
				}
				OutResult.FOV=FMath::Clamp(FMath::RadiansToDegrees(2.f*FMath::Atan(RequiredTan)),OutResult.FOV,120.f);
			}
			FVector Navigated=GetActorTransform().InverseTransformPosition(OutResult.Location);
			const FVector Pivot(0,0,75.8f);
			Navigated=Pivot+(Navigated-Pivot)*NavigationZoom+FVector(NavigationPan.X,NavigationPan.Y,0);
			Navigated.X=FMath::Clamp(Navigated.X,-370.f,490.f);
			Navigated.Y=FMath::Clamp(Navigated.Y,-470.f,470.f);
			Navigated.Z=FMath::Clamp(Navigated.Z,108.f,290.f);
			OutResult.Location=GetActorTransform().TransformPosition(Navigated);
			if(GetWorld()->SweepSingleByChannel(Hit,Focus,OutResult.Location,FQuat::Identity,ECC_WorldStatic,FCollisionShape::MakeSphere(4.f),Query))
				OutResult.Location=Hit.Location;
		}
	}

	// Only the menu view receives ambient drift. The component transforms and
	// gameplay camera remain fixed, and mobile defaults to a static fallback.
	if (bFrontEndComposition && MenuCameraState == EDominoMenuCameraState::Idle && !bMenuPanelOpen
		&& CVarDominoMenuIdleMotion.GetValueOnGameThread() != 0 && GetWorld())
	{
		const float Seconds = GetWorld()->GetTimeSeconds();
		OutResult.Location += GetActorQuat().RotateVector(FVector(0.f,
			0.85f * FMath::Sin(Seconds * 0.29f), 0.45f * FMath::Sin(Seconds * 0.19f)));
		OutResult.Rotation.Yaw += 0.16f * FMath::Sin(Seconds * 0.22f);
	}
	LastCameraView = OutResult;
	bHasCameraView = true;
}

void ADominoViewRig::SetFrontEndComposition(bool bFrontEnd)
{
	if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2"))) return;
	if (bHasCameraView) { BlendStartView = LastCameraView; CameraBlendStart = GetWorld()->GetTimeSeconds(); }
	bFrontEndComposition = bFrontEnd;
	if (bFrontEnd)
	{
		const UGameInstance* MenuGameInstance = GetWorld()->GetGameInstance();
		const bool bFirstVisit = MenuGameInstance && LastMenuIntroOwner.Get() != MenuGameInstance;
		if (bFirstVisit) LastMenuIntroOwner = GetWorld()->GetGameInstance();
		bMenuTargetMode = false;
		MenuCameraState = bFirstVisit ? EDominoMenuCameraState::Establishing : EDominoMenuCameraState::Idle;
		MenuStageStart = GetWorld()->GetTimeSeconds();
		MenuCameraProgress = bFirstVisit ? 0.f : 1.f;
		CameraBlendStart = -1.f;
	}
	else
	{
		MenuCameraState = EDominoMenuCameraState::Off;
		MenuCameraProgress = 0.f;
	}
	UpdateCameraComposition();
}

void ADominoViewRig::BeginMenuTransition(bool bToMode, float Duration)
{
	if (!bFrontEndComposition || !GetWorld()) return;
	MenuTransitionFrom = bHasCameraView ? LastCameraView : FMinimalViewInfo();
	if (!bHasCameraView) ClassicCamera->GetCameraView(0.f, MenuTransitionFrom);
	bMenuTargetMode = bToMode;
	MenuCameraState = EDominoMenuCameraState::Approaching;
	MenuStageStart = GetWorld()->GetTimeSeconds();
	MenuStageDuration = Duration;
	MenuCameraProgress = 0.f;
}

void ADominoViewRig::SkipMenuIntro()
{
	if (MenuCameraState == EDominoMenuCameraState::Establishing ||
		(MenuCameraState == EDominoMenuCameraState::Approaching && !bMenuTargetMode))
		BeginMenuTransition(false, 0.24f);
}

void ADominoViewRig::StartMenuIntro()
{
	if (!bFrontEndComposition || !GetWorld()) return;
	bMenuTargetMode = false;
	MenuCameraState = EDominoMenuCameraState::Establishing;
	MenuStageStart = GetWorld()->GetTimeSeconds();
	MenuCameraProgress = 0.f;
}

void ADominoViewRig::SetMenuModeSelection(bool bOpen)
{
	if (!bFrontEndComposition || !GetWorld() || bMenuTargetMode == bOpen) return;
	BeginMenuTransition(bOpen, 0.42f);
}

void ADominoViewRig::SetPresentationViewport(FIntPoint Viewport)
{
	if (Viewport.X <= 0 || Viewport.Y <= 0 || Viewport == PresentationViewport) return;
	PresentationViewport = Viewport;
	const bool bPortrait = DominoMobilePresentation::IsPortrait(Viewport);
	bPortraitPresentation = bPortrait;
	// Resize uses the settled viewport, not a requested rotation or an in-flight blend.
	CameraBlendStart = -1.f;
	UpdateCameraComposition();
}

void ADominoViewRig::UpdateCameraComposition()
{
	if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2"))) return;
	for (UCameraComponent* Camera : { ClassicCamera.Get(), ImmersiveCamera.Get() })
	{
		Camera->bOverrideAspectRatioAxisConstraint = bPortraitPresentation;
		// Holding vertical FOV in portrait prevents a tall display from revealing
		// excessive floor and making the physical table look distant.
		if (bPortraitPresentation) Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainYFOV);
	}
	if (bPortraitPresentation)
	{
		const float Aspect = static_cast<float>(PresentationViewport.X) / PresentationViewport.Y;
		const float TallPhone = FMath::Clamp((0.5625f - Aspect) / 0.12f, 0.f, 1.f);
		ClassicBaseLocation = bFrontEndComposition
			? FVector(-175.f, -75.f, 175.f)
			: FMath::Lerp(FVector(-110.f, 0.f, 210.f), FVector(-101.f, 0.f, 196.f), TallPhone);
		ClassicBaseRotation = bFrontEndComposition
			? FRotator(-22.f, 20.f, 0.f)
			: FRotator(FMath::Lerp(-55.f, -56.f, TallPhone), 0.f, 0.f);
		ClassicCamera->SetFieldOfView(bFrontEndComposition ? 74.f : FMath::Lerp(68.f, 66.f, TallPhone));
		ImmersiveBaseLocation = FMath::Lerp(FVector(-148.f, 0.f, 154.f), FVector(-141.f, 0.f, 148.f), TallPhone);
		ImmersiveBaseRotation = FRotator(FMath::Lerp(-27.f, -28.f, TallPhone), 0.f, 0.f);
		ImmersiveCamera->SetFieldOfView(FMath::Lerp(80.f, 78.f, TallPhone));
	}
	else
	{
		ClassicBaseLocation = bFrontEndComposition ? FVector(-155.f, -88.f, 150.f) : FVector(-110.f, 0.f, 226.f);
		ClassicBaseRotation = bFrontEndComposition ? FRotator(-18.f, 25.f, 0.f) : FRotator(-54.2f, 0.f, 0.f);
		ClassicCamera->SetFieldOfView(bFrontEndComposition ? 72.f : 64.f);
		// Fit faces and near-edge tea props between the upper HUD and lower
		// touch rack; pitching downward alone crops the partner's head.
		ImmersiveBaseLocation = bFrontEndComposition ? FVector(-175.f,0.f,156.f) : FVector(-128.f,0.f,158.f);
		ImmersiveBaseRotation = bFrontEndComposition ? FRotator(-22.f,0.f,0.f) : FRotator(-25.f,0.f,0.f);
		const float Aspect = float(PresentationViewport.X) / PresentationViewport.Y;
		const float WidePhone = bFrontEndComposition ? 0.f : FMath::Clamp((Aspect - 1.9f) / .32f, 0.f, 1.f);
		ImmersiveCamera->SetFieldOfView(bFrontEndComposition?100.f:FMath::Lerp(94.f,84.f,WidePhone));
	}
	ApplyCameraOrbit();
}

void ADominoViewRig::SetCameraOrbitYaw(float YawDegrees)
{
	const float Limit = GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2")) ? 30.f : 65.f;
	CameraOrbitYaw = FMath::Clamp(YawDegrees, -Limit, Limit);
	ApplyCameraOrbit();
}

void ADominoViewRig::ApplyCameraOrbit()
{
	if (!ClassicCamera || !ImmersiveLookPivot) return;
	const bool bV2 = GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2"));
	const float AppliedYaw = bFrontEndComposition ? 0.f : CameraOrbitYaw;
	if (!bV2)
	{
		FRotator Rotation = ImmersiveBaseRotation;
		Rotation.Yaw += FMath::Clamp(AppliedYaw, -65.f, 65.f);
		ImmersiveLookPivot->SetRelativeLocation(ImmersiveBaseLocation);
		ImmersiveLookPivot->SetRelativeRotation(Rotation);
		return;
	}

	const FVector Focus = BoardFocusAnchor ? BoardFocusAnchor->GetRelativeLocation() : FVector::ZeroVector;
	const FRotator OrbitRotation(0.f, AppliedYaw, 0.f);
	auto Navigate = [&](FVector Base, FRotator Rotation, UCameraComponent* Camera)
	{
		FVector Location=Focus+OrbitRotation.RotateVector(Base-Focus);
		if(!bFrontEndComposition)
		{
			const FVector Pan(NavigationPan.X,NavigationPan.Y,0);
			const FVector Pivot(0,0,75.8f);
			// Automatically fitted cameras apply navigation after fitting in
			// CalcCamera, so the first pinch or pan cannot jump to an unfitted view.
			const bool bAutomaticViewportFit=!bFitBounds && (Camera==ClassicCamera.Get()
				|| (Camera==ImmersiveCamera.Get() && bPortraitPresentation));
			if (!bAutomaticViewportFit)
				Location=Pivot+(Location-Pivot)*NavigationZoom+Pan;
			if(bFitBounds && NavigationBounds.IsValid)
			{
				const FVector Center=NavigationBounds.GetCenter();
				const FVector Forward=Rotation.Vector(), Right=Rotation.RotateVector(FVector::YAxisVector), Up=Rotation.RotateVector(FVector::ZAxisVector);
				const float Aspect=static_cast<float>(PresentationViewport.X)/FMath::Max(1,PresentationViewport.Y);
				const float Tan=FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView*.5f));
				const float TanV=bPortraitPresentation?Tan/PortraitFOVReference(Camera->AspectRatio):Tan/Aspect;
				const float TanH=bPortraitPresentation?TanV*Aspect:Tan;
				float Distance=110;
				for(int32 I=0;I<8;++I)
				{
					const FVector Corner((I&1)?NavigationBounds.Max.X:NavigationBounds.Min.X,(I&2)?NavigationBounds.Max.Y:NavigationBounds.Min.Y,(I&4)?NavigationBounds.Max.Z:NavigationBounds.Min.Z);
					const FVector V=Corner-Center;
					Distance=FMath::Max(Distance,FMath::Abs(FVector::DotProduct(V,Right))/(TanH*.78f)-FVector::DotProduct(V,Forward));
					Distance=FMath::Max(Distance,FMath::Abs(FVector::DotProduct(V,Up))/(TanV*.48f)-FVector::DotProduct(V,Forward));
				}
				Location=Center-Forward*FMath::Clamp(Distance*NavigationZoom,110.f,600.f)+Pan;
			}
			Location.Z=FMath::Clamp(Location.Z,108.f,290.f);
		}
		return Location;
	};
	FRotator ClassicRotation = ClassicBaseRotation;
	// Fit from above the felt, clear of the chair backs.
	if(bFitBounds) ClassicRotation.Pitch=-78.f;
	ClassicRotation.Yaw += AppliedYaw;
	ClassicCamera->SetRelativeLocation(Navigate(ClassicBaseLocation,ClassicRotation,ClassicCamera));
	ClassicCamera->SetRelativeRotation(ClassicRotation);

	FRotator ImmersiveRotation = ImmersiveBaseRotation;
	FVector ImmersiveLocation=ImmersiveBaseLocation;
	if (!bFrontEndComposition && !bPortraitPresentation && !bFitBounds)
	{
		// Side looks need the established wider framing to keep near-edge tea
		// props out of the touch rack. Forward play keeps the closer composition.
		const float Look=FMath::SmoothStep(0.f,24.f,FMath::Abs(AppliedYaw));
		const float Aspect=float(PresentationViewport.X)/PresentationViewport.Y;
		const float Wide=FMath::Clamp((Aspect-1.9f)/.32f,0.f,1.f);
		ImmersiveLocation=FMath::Lerp(ImmersiveBaseLocation,FVector(-175.f,0.f,156.f),Look);
		ImmersiveRotation.Pitch=FMath::Lerp(ImmersiveBaseRotation.Pitch,-22.f,Look);
		ImmersiveCamera->SetFieldOfView(FMath::Lerp(FMath::Lerp(94.f,84.f,Wide),FMath::Lerp(100.f,88.f,Wide),Look));
	}
	if(bFitBounds) ImmersiveRotation.Pitch=-78.f;
	ImmersiveRotation.Yaw += AppliedYaw;
	ImmersiveLookPivot->SetRelativeLocation(Navigate(ImmersiveLocation,ImmersiveRotation,ImmersiveCamera));
	ImmersiveLookPivot->SetRelativeRotation(ImmersiveRotation);
}

void ADominoViewRig::ZoomCamera(float Scale)
{
	if(!FMath::IsFinite(Scale) || Scale<=0 || bFrontEndComposition) return;
	CameraBlendStart=-1;
	NavigationZoom=FMath::Clamp(NavigationZoom*Scale,.72f,2.8f); ApplyCameraOrbit();
}
void ADominoViewRig::PanCamera(FVector2D Delta)
{
	if(Delta.ContainsNaN() || bFrontEndComposition) return;
	const float Units=180.f*NavigationZoom/FMath::Max(1,PresentationViewport.X);
	NavigationPan.X=FMath::Clamp(NavigationPan.X+static_cast<float>(Delta.Y)*Units,-48.f,48.f);
	NavigationPan.Y=FMath::Clamp(NavigationPan.Y-static_cast<float>(Delta.X)*Units,-48.f,48.f);
	ApplyCameraOrbit();
}
void ADominoViewRig::ResetNavigation()
{
	if(bHasCameraView){BlendStartView=LastCameraView; CameraBlendStart=GetWorld()->GetTimeSeconds();}
	NavigationZoom=1; NavigationPan=FVector2D::ZeroVector; bFitBounds=false; ApplyCameraOrbit();
}
void ADominoViewRig::FitLocalBounds(const FBox& Bounds)
{
	if(!Bounds.IsValid) return;
	if(bHasCameraView){BlendStartView=LastCameraView;CameraBlendStart=GetWorld()->GetTimeSeconds();}
	bFitBounds=true; NavigationZoom=1; NavigationBounds=Bounds; NavigationPan=FVector2D::ZeroVector; ApplyCameraOrbit();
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
