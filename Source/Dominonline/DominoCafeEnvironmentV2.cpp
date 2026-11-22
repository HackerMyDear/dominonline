// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoCafeEnvironmentV2.h"
#include "DominoPresentationAudio.h"
#include "DominoTablePresentation.h"
#include "DominoPremiumTablePresentation.h"
#include "DominoSeatedProxyV2.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "DominoCafeBackgroundActivity.h"
#include "HAL/IConsoleManager.h"
#include "RenderUtils.h"

static TAutoConsoleVariable<int32> CVarDominoPremiumLightingQuality(
	TEXT("domino.PremiumLightingQuality"), PLATFORM_ANDROID ? 0 : 1,
	TEXT("0: shadowless mobile point-fill fallback. 1: desktop rect keys and chair shadows. Applied on presentation change."));

static TAutoConsoleVariable<int32> CVarDominoMobileLocalLightTier(
	TEXT("domino.MobileLocalLightTier"), 2,
	TEXT("Mobile local light tier (when domino.PremiumLightingQuality=0): 0=Low (2 lights), 1=Mid (4 lights), 2=High (full set)."));

namespace
{
void ApplyCafeExposure(FPostProcessSettings& Settings, int32 LightingQuality = PLATFORM_ANDROID ? 0 : 1)
{
	// Histogram metering is supported by the ES3_1 HDR path. Meter the mid-to-upper
	// scene percentiles with ample max-luminance headroom so overhead table views do
	// not saturate the exposure clamp and seated shadows do not blow out lit faces.
	Settings.bOverride_AutoExposureMethod = true;
	Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
	Settings.bOverride_AutoExposureLowPercent = true;
	Settings.bOverride_AutoExposureHighPercent = true;
	Settings.AutoExposureLowPercent = DominoPremiumTablePresentation::ExposureHistogramLowPercent;
	Settings.AutoExposureHighPercent = DominoPremiumTablePresentation::ExposureHistogramHighPercent;
	Settings.bOverride_AutoExposureMinBrightness = true;
	Settings.bOverride_AutoExposureMaxBrightness = true;
	const IConsoleVariable* ExtendedRange = IConsoleManager::Get().FindConsoleVariable(
		TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"));
	const bool bExtendedRange = ExtendedRange && ExtendedRange->GetInt() != 0;
	const IConsoleVariable* LensAttenuation = IConsoleManager::Get().FindConsoleVariable(
		TEXT("r.EyeAdaptation.LensAttenuation"));
	const float LuminanceMax = .78f / FMath::Max(LensAttenuation ? LensAttenuation->GetFloat() : .78f, .01f);
	// UE uses these same fields as EV100 when extended range is enabled. Match
	// Renderer/PostProcessEyeAdaptation.cpp rather than treating 0.03/16 as EV.
	Settings.AutoExposureMinBrightness = bExtendedRange
		? LuminanceToEV100(LuminanceMax, DominoPremiumTablePresentation::ExposureMinLuminance)
		: DominoPremiumTablePresentation::ExposureMinLuminance;
	Settings.AutoExposureMaxBrightness = bExtendedRange
		? LuminanceToEV100(LuminanceMax, DominoPremiumTablePresentation::ExposureMaxLuminance)
		: DominoPremiumTablePresentation::ExposureMaxLuminance;
	Settings.bOverride_AutoExposureBias = true;
	Settings.AutoExposureBias = DominoPremiumTablePresentation::ExposureBiasForQuality(LightingQuality);
	Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Settings.AutoExposureApplyPhysicalCameraExposure = false;
	Settings.bOverride_AutoExposureSpeedUp = true;
	Settings.bOverride_AutoExposureSpeedDown = true;
	Settings.AutoExposureSpeedUp = 3.f;
	Settings.AutoExposureSpeedDown = 1.5f;
}
}

namespace CafeV2Visuals
{
	const FVector DarkWood = FVector(0.12f, 0.055f, 0.023f);
	const FVector GreenFelt = FVector(0.006f, 0.095f, 0.035f);
	const FVector WarmPlaster = FVector(0.42f, 0.38f, 0.32f);
	const FVector FloorStone = FVector(0.25f, 0.22f, 0.18f);
	const FVector DarkSeating = FVector(0.015f, 0.012f, 0.01f);
	const FVector Brass = FVector(0.4f, 0.25f, 0.05f);
	const FVector Glass = FVector(0.7f, 0.7f, 0.7f);
	const FVector Tea = FVector(0.02f, 0.002f, 0.001f);
	const FVector Bone = FVector(0.92f, 0.84f, 0.66f); // For fake dominoes
}

ADominoCafeEnvironmentV2::ADominoCafeEnvironmentV2()
{
	PrimaryActorTick.bCanEverTick = false;
	BackgroundActivity = CreateDefaultSubobject<UDominoCafeBackgroundActivity>(TEXT("BackgroundActivity"));
	LocalChairTransform.Location = FVector(-88.f, 0.f, 0.f);
	LocalChairTransform.Rotation = FRotator(0.f, -90.f, 0.f);
	LeftChairTransform.Location = FVector(0.f, -88.f, 0.f);
	LeftChairTransform.Rotation = FRotator::ZeroRotator;
	AcrossChairTransform.Location = FVector(88.f, 0.f, 0.f);
	AcrossChairTransform.Rotation = FRotator(0.f, 90.f, 0.f);
	RightChairTransform.Location = FVector(0.f, 88.f, 0.f);
	RightChairTransform.Rotation = FRotator(0.f, 180.f, 0.f);

	PresentationRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PresentationRoot"));
	RootComponent = PresentationRoot;
	MenuChain = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrontEndDominoChain"));
	MenuChain->SetupAttachment(PresentationRoot);
	MenuChain->SetRelativeLocation(FVector(0.f, 0.f, 76.2f));
	MenuChain->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
	MenuChain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MenuChain->SetCastShadow(false);
	MenuChain->SetRelativeScale3D(FVector(1.25f));
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UStaticMeshComponent* Accent = CreateDefaultSubobject<UStaticMeshComponent>(
			*FString::Printf(TEXT("FrontEndDominoAccent%d"), Index));
		Accent->SetupAttachment(PresentationRoot);
		Accent->SetRelativeLocation(Index == 0 ? FVector(-7.f, -17.f, 76.25f) : FVector(12.f, 17.f, 76.25f));
		Accent->SetRelativeRotation(FRotator(0.f, Index == 0 ? 30.f : 145.f, 0.f));
		Accent->SetRelativeScale3D(FVector(0.48f));
		Accent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Accent->SetCastShadow(false);
		MenuChainAccents.Add(Accent);
	}
	MenuTableFill = CreateDefaultSubobject<UPointLightComponent>(TEXT("FrontEndTableFill"));
	MenuTableFill->SetupAttachment(PresentationRoot);
	MenuTableFill->SetRelativeLocation(FVector(20.f, 35.f, 145.f));
	MenuTableFill->SetIntensity(950.f);
	MenuTableFill->SetAttenuationRadius(445.f);
	MenuTableFill->SetUseTemperature(true);
	MenuTableFill->SetTemperature(4400.f);
	MenuTableFill->SetCastShadows(false);
	MenuTableFill->SetVisibility(false);
	MenuPendantLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FrontEndPendantGlow"));
	MenuPendantLight->SetupAttachment(PresentationRoot);
	MenuPendantLight->SetRelativeLocation(FVector(110.f, 0.f, 215.f));
	MenuPendantLight->SetIntensity(850.f);
	MenuPendantLight->SetAttenuationRadius(330.f);
	MenuPendantLight->SetUseTemperature(true);
	MenuPendantLight->SetTemperature(3150.f);
	MenuPendantLight->SetCastShadows(false);
	MenuPendantLight->SetVisibility(false);
	CafeExposure = CreateDefaultSubobject<UPostProcessComponent>(TEXT("CafeExposure"));
	CafeExposure->SetupAttachment(PresentationRoot);
	CafeExposure->bUnbound = true;
	ApplyCafeExposure(CafeExposure->Settings);
	CafeExposure->Settings.bOverride_MotionBlurAmount = true;
	CafeExposure->Settings.MotionBlurAmount = 0.f;
	CafeExposure->Settings.bOverride_BloomIntensity = true;
	CafeExposure->Settings.BloomIntensity = 0.07f;
	CafeExposure->Settings.bOverride_VignetteIntensity = true;
	CafeExposure->Settings.VignetteIntensity = 0.10f;
	CafeExposure->Settings.bOverride_DepthOfFieldFocalDistance = true;
	CafeExposure->Settings.DepthOfFieldFocalDistance = 0.f;
	CafeExposure->Settings.bOverride_SceneFringeIntensity = true;
	CafeExposure->Settings.SceneFringeIntensity = 0.f;

    // Bring the occupied middle ground closer to the seated sightline.
    CreateBox(TEXT("Floor"), FVector(920, 1000, 10), FVector(60, 0, -5), CafeV2Visuals::FloorStone);
    CreateBox(TEXT("Ceiling"), FVector(920, 1000, 10), FVector(60, 0, 320), CafeV2Visuals::WarmPlaster);
    CreateBox(TEXT("RearWall"), FVector(20, 1000, 320), FVector(520, 0, 160), CafeV2Visuals::WarmPlaster);
    CreateBox(TEXT("FrontWall"), FVector(20, 1000, 320), FVector(-400, 0, 160), CafeV2Visuals::WarmPlaster);
    for (int32 Side : {-1, 1})
    {
        const FString P = Side < 0 ? TEXT("Left") : TEXT("Right");
        CreateBox(*(P + TEXT("Wall")), FVector(920, 20, 320), FVector(60, Side * 500, 160), CafeV2Visuals::WarmPlaster);
        CreateBox(*(P + TEXT("Wainscot")), FVector(900, 8, 85), FVector(60, Side * 486, 42), CafeV2Visuals::DarkWood);
        CreateBox(*(P + TEXT("Rail")), FVector(900, 9, 4), FVector(60, Side * 484, 88), CafeV2Visuals::Brass);
        CreateBox(*(P + TEXT("Bench")), FVector(210, 48, 12), FVector(400, Side * 453, 43), CafeV2Visuals::DarkWood);
        CreateBox(*(P + TEXT("BenchBack")), FVector(210, 10, 56), FVector(400, Side * 477, 73), FVector(0.16f, 0.065f, 0.035f));
        CreateBox(*(P + TEXT("WindowFrame")), FVector(170, 10, 155), FVector(60, Side * 483, 187), CafeV2Visuals::DarkWood);
        CreateBox(*(P + TEXT("WindowPane")), FVector(154, 11, 138), FVector(60, Side * 480, 187), FVector(0.09f, 0.073f, 0.058f));
        CreateBox(*(P + TEXT("WindowMullion")), FVector(6, 14, 142), FVector(60, Side * 477, 187), CafeV2Visuals::Brass);
        CreateBox(*(P + TEXT("WindowCross")), FVector(158, 14, 5), FVector(60, Side * 477, 187), CafeV2Visuals::Brass);
    }
    CreateBox(TEXT("RearWainscot"), FVector(8, 980, 85), FVector(506, 0, 42), CafeV2Visuals::DarkWood);
    CreateBox(TEXT("RearRail"), FVector(9, 980, 4), FVector(504, 0, 88), CafeV2Visuals::Brass);
    // ART-004: shallow, framed timber bays add depth without moving the
    // culturally specific woven panels or introducing gameplay collision.
    for (int32 Bay : {-2, -1, 1, 2})
    {
        const float Y = Bay == -2 ? -390.f : Bay == 2 ? 390.f : Bay * 117.f;
        const float Width = FMath::Abs(Bay) == 2 ? 154.f : 78.f;
        const FString Stem = FString::Printf(TEXT("PremiumRearBay%d"), Bay);
        CreateBox(*(Stem + TEXT("Panel")), FVector(5.f, Width, 173.f), FVector(506.f, Y, 187.f), CafeV2Visuals::DarkWood);
        CreateBox(*(Stem + TEXT("Top")), FVector(8.f, Width + 10.f, 4.f), FVector(502.f, Y, 277.f), CafeV2Visuals::Brass);
        CreateBox(*(Stem + TEXT("Bottom")), FVector(8.f, Width + 10.f, 4.f), FVector(502.f, Y, 97.f), CafeV2Visuals::Brass);
        for (int32 Edge : {-1, 1})
            CreateBox(*(Stem + FString::Printf(TEXT("Edge%d"), Edge)), FVector(8.f, 3.f, 176.f),
                FVector(502.f, Y + Edge * (Width * .5f + 4.f), 187.f), CafeV2Visuals::Brass);
    }
    CreateBox(TEXT("PremiumRearCornice"), FVector(22.f, 982.f, 13.f), FVector(500.f, 0.f, 292.f), CafeV2Visuals::DarkWood);
    CreateBox(TEXT("PremiumRearCorniceInlay"), FVector(24.f, 982.f, 2.f), FVector(498.f, 0.f, 282.f), CafeV2Visuals::Brass);
    for (int32 Side : {-1, 1})
    {
        CreateBox(*FString::Printf(TEXT("PremiumSideCornice%d"), Side), FVector(910.f, 15.f, 13.f),
            FVector(60.f, Side * 484.f, 292.f), CafeV2Visuals::DarkWood);
        for (int32 X : {-275, -65, 145, 355})
            CreateBox(*FString::Printf(TEXT("PremiumSidePilaster%d_%d"), Side, X), FVector(10.f, 8.f, 186.f),
                FVector(X, Side * 483.f, 188.f), CafeV2Visuals::DarkWood);
    }
    for (int32 I = -2; I <= 2; ++I)
    {
        CreateBox(*FString::Printf(TEXT("RearPier%d"), I), FVector(14, 12, 310), FVector(500, I * 220, 155), CafeV2Visuals::DarkWood);
        CreateBox(*FString::Printf(TEXT("CeilingBeam%d"), I), FVector(900, 12, 16), FVector(60, I * 220, 310), CafeV2Visuals::DarkWood);
    }
    // Framed geometric carpet panels evoke woven tea-house decor without textures.
    for (int32 I = -1; I <= 1; ++I)
    {
        const float Y = I * 235.f;
        CreateBox(*FString::Printf(TEXT("CarpetFrame%d"), I), FVector(10, 138, 150), FVector(500, Y, 185), CafeV2Visuals::DarkWood);
        CreateBox(*FString::Printf(TEXT("CarpetBorder%d"), I), FVector(11, 126, 138), FVector(496, Y, 185), CafeV2Visuals::Brass);
        CreateBox(*FString::Printf(TEXT("CarpetField%d"), I), FVector(12, 112, 124), FVector(492, Y, 185), FVector(0.22f, 0.032f, 0.027f));
        for (int32 J = -1; J <= 1; ++J)
        {
            CreateBox(*FString::Printf(TEXT("CarpetDiamond%d_%d"), I, J), FVector(3, 28, 28), FVector(484, Y, 185 + J * 37), CafeV2Visuals::Brass, true, FRotator(0, 0, 45));
        }
    }
    for (int32 I = 0; I < 2; ++I)
    {
        const float Z = 125.f + I * 53.f;
        CreateBox(*FString::Printf(TEXT("TeaShelf%d"), I), FVector(30, 150, 5), FVector(485, 380, Z), CafeV2Visuals::DarkWood);
        for (int32 J = 0; J < 4; ++J)
            CreateTeaService(*FString::Printf(TEXT("ShelfTea%d_%d"), I, J), FVector(482, 325 + J * 33, Z + 3));
    }
    CreateBox(TEXT("ServiceCabinet"), FVector(55, 150, 85), FVector(475, 380, 42.5f), CafeV2Visuals::DarkWood);
    // A compact service vignette keeps detail behind the gameplay sightline.
    CreateCylinder(TEXT("ServiceTray"), 28.f, 1.2f, FVector(460, 375, 86), CafeV2Visuals::Brass, true);
    CreateCylinder(TEXT("TeaPotBody"), 8.f, 13.f, FVector(460, 367, 93), FVector(0.17f, 0.11f, 0.065f), true);
    CreateCylinder(TEXT("TeaPotLid"), 7.f, 2.f, FVector(460, 367, 101), CafeV2Visuals::Brass, true);
    CreateCylinder(TEXT("TeaPotKnob"), 2.f, 3.f, FVector(460, 367, 103), CafeV2Visuals::DarkWood, true);
    CreateCylinder(TEXT("TeaPotSpout"), 2.f, 10.f, FVector(460, 354, 97), CafeV2Visuals::Brass, true, FRotator(90, 0, 0));
    CreateCylinder(TEXT("SugarBowl"), 5.f, 5.f, FVector(460, 389, 89), FVector(0.70f, 0.63f, 0.46f), true);
    CreateCylinder(TEXT("SugarBowlLid"), 5.5f, 1.f, FVector(460, 389, 92), CafeV2Visuals::Brass, true);
    CreateCylinder(TEXT("ClockFace"), 22.f, 3.f, FVector(496, -386, 225), FVector(0.66f, 0.56f, 0.39f), true, FRotator(0, 0, 90));
    CreateCylinder(TEXT("ClockHub"), 2.f, 4.f, FVector(493, -386, 225), CafeV2Visuals::DarkWood, true, FRotator(0, 0, 90));
    CreateBox(TEXT("ClockHourHand"), FVector(2, 2, 11), FVector(492, -386, 230), CafeV2Visuals::DarkWood, true);
    CreateBox(TEXT("ClockMinuteHand"), FVector(2, 14, 2), FVector(492, -393, 225), CafeV2Visuals::DarkWood, true);
    CreateBox(TEXT("HeroRugBorder"), FVector(295, 285, 0.6f), FVector(0, 0, 0.4f), FVector(0.12f, 0.073f, 0.028f));
    CreateBox(TEXT("HeroRugField"), FVector(279, 269, 0.7f), FVector(0, 0, 0.8f), FVector(0.15f, 0.034f, 0.025f));

	// 5. HERO TABLE (Approx 110x110, Height 75cm, properly scaled)
	ProceduralHeroFallback.Add(CreateBox(TEXT("TableTop"), FVector(110.f, 110.f, 5.f), FVector(0.f, 0.f, 75.f), CafeV2Visuals::DarkWood));
	ProceduralHeroFallback.Add(CreateBox(TEXT("TableFelt"), FVector(95.f, 95.f, 1.f), FVector(0.f, 0.f, 77.6f), CafeV2Visuals::GreenFelt));
	ProceduralHeroFallback.Add(CreateBox(TEXT("TableLegCentral"), FVector(20.f, 20.f, 75.f), FVector(0.f, 0.f, 37.5f), CafeV2Visuals::DarkWood));
	ProceduralHeroFallback.Add(CreateBox(TEXT("TableBase"), FVector(60.f, 60.f, 5.f), FVector(0.f, 0.f, 2.5f), CafeV2Visuals::DarkWood));
	BlenderHeroTable = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlenderHeroTable"));
	BlenderHeroTable->SetupAttachment(PresentationRoot);
	BlenderHeroTable->SetRelativeLocation(FVector::ZeroVector); // Blender origin is floor-centered.
	BlenderHeroTable->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BlenderHeroTable->SetCastShadow(true);
	BlenderHeroTable->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HeroTableAssetFinder(DominoPremiumTablePresentation::TableAsset);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CafeChairAssetFinder(TEXT("/Game/Art/V2/Furniture/SM_V2_CafeChair_A.SM_V2_CafeChair_A"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TableWoodFinder(TEXT("/Game/Art/V2/Materials/Instances/MI_V2_TableWood.MI_V2_TableWood"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TableFeltFinder(TEXT("/Game/Art/V2/Materials/Instances/MI_V2_TableFelt.MI_V2_TableFelt"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ChairWoodFinder(TEXT("/Game/Art/V2/Materials/Instances/MI_V2_ChairWood.MI_V2_ChairWood"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ChairCushionFinder(TEXT("/Game/Art/V2/Materials/Instances/MI_V2_ChairCushion.MI_V2_ChairCushion"));
	if (HeroTableAssetFinder.Succeeded()) V2HeroTableAsset = HeroTableAssetFinder.Object;
	if (CafeChairAssetFinder.Succeeded()) V2CafeChairAsset = CafeChairAssetFinder.Object;
	if (TableWoodFinder.Succeeded()) V2TableWoodMaterial = TableWoodFinder.Object;
	if (TableFeltFinder.Succeeded()) V2TableFeltMaterial = TableFeltFinder.Object;
	if (ChairWoodFinder.Succeeded()) V2ChairWoodMaterial = ChairWoodFinder.Object;
	if (ChairCushionFinder.Succeeded()) V2ChairCushionMaterial = ChairCushionFinder.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FabRoundTableFinder(TEXT("/Game/Art/V2/Fab/RoundTableAndChairs/Meshes/SM_Fab_RoundTableAndChairs.SM_Fab_RoundTableAndChairs"));
	if (FabRoundTableFinder.Succeeded()) FabBackgroundTableAsset = FabRoundTableFinder.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FabPatron001Finder(TEXT("/Game/Art/V2/Fab/Characters/SittingPeople/Meshes/SM_Fab_Patron_001.SM_Fab_Patron_001"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FabPatron003Finder(TEXT("/Game/Art/V2/Fab/Characters/SittingPeople/Meshes/SM_Fab_Patron_003.SM_Fab_Patron_003"));
	if (FabPatron001Finder.Succeeded()) FabPatronAssets.Add(FabPatron001Finder.Object);
	if (FabPatron003Finder.Succeeded()) FabPatronAssets.Add(FabPatron003Finder.Object);

	auto MakeBlenderChair = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Chair = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Chair->SetupAttachment(PresentationRoot);
		Chair->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Chair->SetCastShadow(true);
		Chair->SetVisibility(false);
		BlenderHeroChairs.Add(Chair);
		return Chair;
	};
	// Measured imported vertices above Z=70 average (0,-18,79.6): back is -Y.
	// Keep that backrest outside the table using ONLY the editable properties;
	// this is deliberately independent from the character mesh's axis fix.
	MakeBlenderChair(TEXT("BlenderChairLocal"));
	MakeBlenderChair(TEXT("BlenderChairAcross"));
	MakeBlenderChair(TEXT("BlenderChairLeft"));
	MakeBlenderChair(TEXT("BlenderChairRight"));
	ApplyChairTransforms();

	// 6. SEATING (Seat Height ~45cm)
	const FVector SeatDim(45.f, 45.f, 5.f);
	const FVector BackDim(5.f, 45.f, 45.f);
	const float SeatZ = 45.f;
	const float PlayerDist = -88.f;

	// Local Chair
	UStaticMeshComponent* LocalSeat = CreateBox(TEXT("LocalSeat"), SeatDim, FVector(PlayerDist, 0.f, SeatZ), CafeV2Visuals::DarkSeating);
	UStaticMeshComponent* LocalBack = CreateBox(TEXT("LocalBack"), BackDim, FVector(PlayerDist - 20.f, 0.f, SeatZ + 22.5f), CafeV2Visuals::DarkWood);
	LocalSeat->SetVisibility(false);
	LocalBack->SetVisibility(false);
	ProceduralHeroFallback.Add(LocalSeat);
	ProceduralHeroFallback.Add(LocalBack);
	// Across Chair
	ProceduralHeroFallback.Add(CreateBox(TEXT("AcrossSeat"), SeatDim, FVector(-PlayerDist, 0.f, SeatZ), CafeV2Visuals::DarkSeating));
	ProceduralHeroFallback.Add(CreateBox(TEXT("AcrossBack"), BackDim, FVector(-PlayerDist + 23.f, 0.f, SeatZ + 22.5f), CafeV2Visuals::DarkWood));
	// Left Chair
	ProceduralHeroFallback.Add(CreateBox(TEXT("LeftSeat"), FVector(45.f, 45.f, 5.f), FVector(0.f, PlayerDist, SeatZ), CafeV2Visuals::DarkSeating));
	ProceduralHeroFallback.Add(CreateBox(TEXT("LeftBack"), FVector(45.f, 5.f, 45.f), FVector(0.f, PlayerDist - 23.f, SeatZ + 22.5f), CafeV2Visuals::DarkWood));
	// Right Chair
	ProceduralHeroFallback.Add(CreateBox(TEXT("RightSeat"), FVector(45.f, 45.f, 5.f), FVector(0.f, -PlayerDist, SeatZ), CafeV2Visuals::DarkSeating));
	ProceduralHeroFallback.Add(CreateBox(TEXT("RightBack"), FVector(45.f, 5.f, 45.f), FVector(0.f, -PlayerDist + 23.f, SeatZ + 22.5f), CafeV2Visuals::DarkWood));

	// 7. PROPS
	CreateTeaService(TEXT("HeroTea"), FVector(52.f, -35.f, 76.f));
	CreateTeaService(TEXT("LocalTea"), FVector(-52.f, 35.f, 76.f));

	// 8. BACKGROUND TABLES (AMBIENCE)
	// Right background table
	CreateBackgroundTable(TEXT("BgTableRight"), FVector(270.f, 240.f, 0.f), FRotator(0.f, 15.f, 0.f), true);
	// Rear left background table
	CreateBackgroundTable(TEXT("BgTableRearLeft"), FVector(310.f, -245.f, 0.f), FRotator(0.f, -25.f, 0.f), true);

	// 9. LIGHTING BLOCKOUT
	// Soft warm interior key
	CreateRectLight(TEXT("TableKeyLight"), FVector(-50.f, 0.f, 220.f), FRotator(-70.f, 0.f, 0.f), 140.f, 140.f, 1750.f, 500.f, FLinearColor::White, 4450.f);

	// Low-intensity background fill
	CreateRectLight(TEXT("BackgroundFill"), FVector(300.f, 0.f, 280.f), FRotator(-65.f, 0.f, 0.f), 300.f, 300.f, 1600.f, 950.f, FLinearColor::White, 4900.f)->SetCastShadows(false);

	// Rect lights are not consistently available in the mobile renderer. One
	// shadowless local fill keeps the felt, hands and nearby walls readable on
	// Android without adding a fourth shadow caster or changing desktop light.
	UPointLightComponent* MobileTableFill = CreateDefaultSubobject<UPointLightComponent>(TEXT("MobileTableFill"));
	MobileTableFill->SetupAttachment(PresentationRoot);
	MobileTableFill->SetMobility(EComponentMobility::Movable);
	MobileTableFill->SetRelativeLocation(FVector(DominoPremiumTablePresentation::MobileTableFillOffsetX, 0.f, DominoPremiumTablePresentation::MobileTableFillHeight));
	MobileTableFill->SetIntensityUnits(ELightUnits::Lumens);
	MobileTableFill->SetUseInverseSquaredFalloff(true);
	MobileTableFill->SetIntensity(DominoPremiumTablePresentation::MobileTableFillLumens);
	MobileTableFill->SetAttenuationRadius(720.f);
	MobileTableFill->SetSourceRadius(28.f);
	MobileTableFill->SetSoftSourceRadius(45.f);
	MobileTableFill->SetUseTemperature(true);
	MobileTableFill->SetTemperature(4250.f);
	MobileTableFill->SetCastShadows(false);
	MobileTableFill->SetVisibility(PLATFORM_ANDROID != 0);
	CafeLights.Add(MobileTableFill);

	auto CreateMobileFillLight = [&](const TCHAR* Name, const FVector& Location, float Lumens, float Radius, float TempK, float SourceRad, float SoftRad)
	{
		UPointLightComponent* Fill = CreateDefaultSubobject<UPointLightComponent>(Name);
		Fill->SetupAttachment(PresentationRoot);
		Fill->SetMobility(EComponentMobility::Movable);
		Fill->SetRelativeLocation(Location);
		Fill->SetIntensityUnits(ELightUnits::Lumens);
		Fill->SetUseInverseSquaredFalloff(true);
		Fill->SetIntensity(Lumens);
		Fill->SetAttenuationRadius(Radius);
		Fill->SetSourceRadius(SourceRad);
		Fill->SetSoftSourceRadius(SoftRad);
		Fill->SetUseTemperature(true);
		Fill->SetTemperature(TempK);
		Fill->SetCastShadows(false);
		Fill->SetVisibility(PLATFORM_ANDROID != 0);
	};
	// Camera-side and lateral plaster-bounce fills replace desktop SeatedFill/Lumen GI on mobile
	// so character faces transition smoothly from warm key to readable shadow without blackouts.
	CreateMobileFillLight(TEXT("MobileSeatedFill"), FVector(-215.f, 0.f, 178.f), DominoPremiumTablePresentation::MobileSeatedFillLumens, 680.f, 4200.f, 36.f, 60.f);
	CreateMobileFillLight(TEXT("MobileLeftWrapFill"), FVector(-85.f, -260.f, 152.f), DominoPremiumTablePresentation::MobileSideWrapFillLumens, 580.f, 3750.f, 32.f, 55.f);
	CreateMobileFillLight(TEXT("MobileRightWrapFill"), FVector(-85.f, 260.f, 152.f), DominoPremiumTablePresentation::MobileSideWrapFillLumens, 580.f, 3750.f, 32.f, 55.f);
	CreateMobileFillLight(TEXT("MobileRearFill"), FVector(235.f, 0.f, 240.f), DominoPremiumTablePresentation::MobileRearFillLumens, 560.f, 3550.f, 30.f, 50.f);

	// Warm practical source (Niche)
	UPointLightComponent* NicheLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("NicheLight"));
	NicheLight->SetupAttachment(PresentationRoot);
	NicheLight->SetRelativeLocation(FVector(435.f, 340.f, 225.f));
	NicheLight->SetIntensity(600.f);
	NicheLight->SetAttenuationRadius(300.f);
	NicheLight->SetUseTemperature(true);
	NicheLight->SetTemperature(3300.f);
	NicheLight->SetCastShadows(false);
	CafeLights.Add(NicheLight);

	// Dimmer practical for the Right Bg Table
	UPointLightComponent* BgRightLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BgRightLight"));
	BgRightLight->SetupAttachment(PresentationRoot);
	BgRightLight->SetRelativeLocation(FVector(270.f, 240.f, 215.f));
	BgRightLight->SetIntensity(750.f);
	BgRightLight->SetAttenuationRadius(410.f);
	BgRightLight->SetUseTemperature(true);
	BgRightLight->SetTemperature(3400.f);
	BgRightLight->SetCastShadows(false);
	CafeLights.Add(BgRightLight);

	// Dimmer practical for the Left Bg Table
	UPointLightComponent* BgLeftLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BgLeftLight"));
	BgLeftLight->SetupAttachment(PresentationRoot);
	BgLeftLight->SetRelativeLocation(FVector(310.f, -245.f, 215.f));
	BgLeftLight->SetIntensity(750.f);
	BgLeftLight->SetAttenuationRadius(410.f);
	BgLeftLight->SetUseTemperature(true);
	BgLeftLight->SetTemperature(3400.f);
	BgLeftLight->SetCastShadows(false);
	CafeLights.Add(BgLeftLight);
    CreateRectLight(TEXT("SeatedFill"), FVector(-220, 0, 210), FRotator(-25, 0, 0), 250, 250, 1550, 900, FLinearColor::White, 5600)->SetCastShadows(false);
    for (int32 I = 0; I < 2; ++I)
    {
        FVector Pos = I == 0 ? FVector(270, 240, 245) : FVector(310, -245, 245);
        CreateCylinder(*FString::Printf(TEXT("Pendant%d"), I), 26, 16, Pos, CafeV2Visuals::Brass);
        CreateCylinder(*FString::Printf(TEXT("PendantStem%d"), I), 1, 65, Pos + FVector(0, 0, 40), CafeV2Visuals::DarkWood);
        CreateDressing(*FString::Printf(TEXT("DressedPendant%d"), I), TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_PendantShade.SM_V2_PendantShade"), Pos);
    }
	CreateDressing(TEXT("TeaCabinetDressed"), TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_TeaCabinet.SM_V2_TeaCabinet"), FVector(465, 360, 0));
	CreateDressing(TEXT("CabinetTeaTray"), TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_TeaTray.SM_V2_TeaTray"), FVector(450, 345, 88.5f));
	CreateDressing(TEXT("LocalSugarDish"), TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_SugarDish.SM_V2_SugarDish"), FVector(-48, -46, 76.2f));
	CreateDressing(TEXT("PlantRearLeft"), TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_CafePlant.SM_V2_CafePlant"), FVector(430, -420, 0));
	CreateDressing(TEXT("PlantRearRight"), TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_CafePlant.SM_V2_CafePlant"), FVector(420, 452, 0), FRotator(0, 67, 0));
	CreateDressing(TEXT("FrontEndPendant"), TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_PendantShade.SM_V2_PendantShade"), FVector(110, 0, 247));
	MenuPendant = DressingMeshes.Last();
	MenuPendant->SetVisibility(false);
	CreateDressing(TEXT("PremiumLoungeChairLeft"), TEXT("/Game/Art/V2/Premium31/Meshes/SM_PM31_LoungeChair.SM_PM31_LoungeChair"),
		FVector(-175.f, -360.f, 0.f), FRotator(0.f, -22.f, 0.f));
	CreateDressing(TEXT("PremiumLoungeChairRight"), TEXT("/Game/Art/V2/Premium31/Meshes/SM_PM31_LoungeChair.SM_PM31_LoungeChair"),
		FVector(115.f, 355.f, 0.f), FRotator(0.f, 150.f, 0.f));
	for (int32 Slot = 0; Slot < 4; ++Slot)
	{
		const FTransform Transform = DominoPremiumTablePresentation::ChairTransform(Slot);
		CreateDressing(DominoPremiumTablePresentation::ChairComponentName(Slot), DominoPremiumTablePresentation::ChairAsset,
			Transform.GetLocation(), Transform.Rotator());
	}
	CreateDressing(TEXT("PremiumSconceLeft"), TEXT("/Game/Art/V2/Premium31/Meshes/SM_PM31_WallSconce.SM_PM31_WallSconce"),
		FVector(502.f, -117.f, 194.f), FRotator(0.f, 90.f, 0.f));
	CreateDressing(TEXT("PremiumSconceRight"), TEXT("/Game/Art/V2/Premium31/Meshes/SM_PM31_WallSconce.SM_PM31_WallSconce"),
		FVector(502.f, 117.f, 194.f), FRotator(0.f, 90.f, 0.f));
	for (int32 Side : {-1, 1})
	{
		UPointLightComponent* Glow = CreateDefaultSubobject<UPointLightComponent>(
			*FString::Printf(TEXT("PremiumSconceGlow%d"), Side));
		Glow->SetupAttachment(PresentationRoot);
		Glow->SetRelativeLocation(FVector(472.f, Side * 117.f, 212.f));
		Glow->SetIntensity(680.f);
		Glow->SetAttenuationRadius(230.f);
		Glow->SetUseTemperature(true);
		Glow->SetTemperature(2850.f);
		Glow->SetCastShadows(false);
		Glow->SetVisibility(false);
	}
}

void ADominoCafeEnvironmentV2::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyChairTransforms();
	ApplyPresentationAssets();
}

void ADominoCafeEnvironmentV2::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	// Serialized component instance data must not compete with the saved seat
	// properties when a placed actor is loaded or reconstructed in the editor.
	ApplyChairTransforms();
}

#if WITH_EDITOR
void ADominoCafeEnvironmentV2::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	// Super can reconstruct and restore cached component transforms. Apply last,
	// including nested Location/Rotation edits from the Details panel.
	ApplyChairTransforms();
}
#endif

void ADominoCafeEnvironmentV2::ApplyChairTransforms()
{
	if (BlenderHeroChairs.Num() != 4) return;
	const FDominoChairTransformV2* ChairTransforms[] =
	{
		&LocalChairTransform,
		&AcrossChairTransform,
		&LeftChairTransform,
		&RightChairTransform
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(ChairTransforms); ++Index)
	{
		if (UStaticMeshComponent* Chair = BlenderHeroChairs[Index])
		{
			Chair->SetRelativeLocationAndRotation(
				ChairTransforms[Index]->Location,
				ChairTransforms[Index]->Rotation);
		}
	}
}

void ADominoCafeEnvironmentV2::ApplyPresentationAssets()
{
	// Older saved instances retain their former decoration heights. Align these
	// non-authoritative props to the measured 79.248 cm Fab tabletop on load.
	for (UStaticMeshComponent* Prop : CuratedProps)
	{
		if (!Prop || !Prop->GetName().StartsWith(TEXT("BgTable"))) continue;
		const FString Name = Prop->GetName();
		FVector Location = Prop->GetRelativeLocation();
		if (Name.Contains(TEXT("_Divider"))) Location.Z = 80.2f;
		else if (Name.Contains(TEXT("_Rack"))) Location.Z = 81.8f;
		else if (Name.Contains(TEXT("_Dom")) || Name.Contains(TEXT("_Chain"))) Location.Z = 79.75f;
		Prop->SetRelativeLocation(Location);
	}
	for (UStaticMeshComponent* Service : TeaServices)
		if (Service && Service->GetName().StartsWith(TEXT("BgTable")))
		{
			FVector Location = Service->GetRelativeLocation(); Location.Z = 79.3f;
			Service->SetRelativeLocation(Location);
		}
	bool bHasDressing = false;
	for (int32 Index = 0; Index < DressingMeshes.Num() && Index < DressingAssetPaths.Num(); ++Index)
	{
		if (UStaticMesh* Asset = LoadObject<UStaticMesh>(nullptr, *DressingAssetPaths[Index]))
		{
			DressingMeshes[Index]->SetStaticMesh(Asset);
			DressingMeshes[Index]->SetVisibility(true);
			bHasDressing = true;
		}
	}
	// Placed V2 actors serialize the pre-3.1 dressing array. Newly compiled
	// default subobjects exist on those actors, but are not appended to that
	// serialized array, so resolve the new meshes by component name.
	TArray<UStaticMeshComponent*> AllCafeMeshes;
	GetComponents(AllCafeMeshes);
	for (UStaticMeshComponent* Mesh : AllCafeMeshes)
	{
		if (!Mesh) continue;
		const FString Name = Mesh->GetName();
		const TCHAR* Path = Name.StartsWith(TEXT("PremiumLounge"))
			? TEXT("/Game/Art/V2/Premium31/Meshes/SM_PM31_LoungeChair.SM_PM31_LoungeChair")
			: Name.StartsWith(TEXT("PremiumSconce"))
			? TEXT("/Game/Art/V2/Premium31/Meshes/SM_PM31_WallSconce.SM_PM31_WallSconce") : nullptr;
		if (!Path) continue;
		if (UStaticMesh* Asset = LoadObject<UStaticMesh>(nullptr, Path))
		{
			Mesh->SetStaticMesh(Asset);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCastShadow(false);
			Mesh->SetVisibility(true);
		}
	}
	// GapInk is also used by plant stems. Share one charcoal override only among
	// the decorative caddies, teapot and pendant shades; never recolor foliage.
	UMaterialInterface* DecorativeInk = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Art/V2/VisualGap/Materials/M_V2_GapInk.M_V2_GapInk"));
	UMaterialInstanceDynamic* DecorativeCharcoal = nullptr;
	for (UStaticMeshComponent* Dressing : DressingMeshes)
	{
		if (!Dressing || !DecorativeInk) continue;
		const FString Name = Dressing->GetName();
		if (Name != TEXT("TeaCabinetDressed") && Name != TEXT("CabinetTeaTray") && !Name.StartsWith(TEXT("DressedPendant"))) continue;
		for (int32 Slot = 0; Slot < Dressing->GetNumMaterials(); ++Slot)
		{
			UMaterialInterface* Current = Dressing->GetMaterial(Slot);
			if (!Current || Current->GetBaseMaterial() != DecorativeInk->GetBaseMaterial()) continue;
			if (!DecorativeCharcoal)
			{
				UMaterialInstanceDynamic* Existing = Cast<UMaterialInstanceDynamic>(Current);
				DecorativeCharcoal = Existing && Existing->GetName().StartsWith(TEXT("CafeDecorativeCharcoal"))
					? Existing : UMaterialInstanceDynamic::Create(DecorativeInk, this, TEXT("CafeDecorativeCharcoal"));
			}
			if (DecorativeCharcoal) Dressing->SetMaterial(Slot, DecorativeCharcoal);
		}
	}
	if (DecorativeCharcoal)
		DecorativeCharcoal->SetVectorParameterValue(TEXT("Color"), FLinearColor(.016f, .014f, .012f));
	if (UStaticMesh* ChainAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/V2/Domino/SM_V2_MenuChain.SM_V2_MenuChain")))
	{
		MenuChain->SetStaticMesh(ChainAsset);
		for (UStaticMeshComponent* Accent : MenuChainAccents) if (Accent) Accent->SetStaticMesh(ChainAsset);
	}
	if (UStaticMesh* TeaAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/V2/Props/SM_V2_ArmuduTea.SM_V2_ArmuduTea")))
	{
		for (UStaticMeshComponent* Service : TeaServices) { Service->SetStaticMesh(TeaAsset); Service->SetVisibility(true); }
		if (auto* GlassTea = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea.SM_Ref_ArmuduTea")))
			for (UStaticMeshComponent* Service : TeaServices) Service->SetStaticMesh(GlassTea);
		for (UStaticMeshComponent* Fallback : TeaServiceFallbacks) Fallback->SetVisibility(false);
	}
	const bool bHasHeroTable = V2HeroTableAsset != nullptr;
	const bool bHasCafeChair = V2CafeChairAsset != nullptr;
	if (BlenderHeroTable && bHasHeroTable)
	{
		BlenderHeroTable->SetStaticMesh(V2HeroTableAsset);
		BlenderHeroTable->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		BlenderHeroTable->SetRelativeScale3D(DominoTablePresentation::TableScale);
		BlenderHeroTable->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BlenderHeroTable->SetCollisionResponseToAllChannels(ECR_Ignore);
		BlenderHeroTable->SetGenerateOverlapEvents(false);
		// Bind only the verified wood slot; keep the original shared instance as fallback.
		const int32 WoodSlot = BlenderHeroTable->GetMaterialIndex(TEXT("M_V2_TableWood"));
		if (WoodSlot != INDEX_NONE)
		{
			UMaterialInterface* PremiumWalnut = LoadObject<UMaterialInterface>(nullptr, DominoPremiumTablePresentation::WalnutAsset);
			UMaterialInterface* HeroWalnut = LoadObject<UMaterialInterface>(nullptr,
				TEXT("/Game/Art/V2/PhaseB/HeroTable/MI_B_HeroWalnut.MI_B_HeroWalnut"));
			BlenderHeroTable->SetMaterial(WoodSlot, PremiumWalnut ? PremiumWalnut : (HeroWalnut ? HeroWalnut : V2TableWoodMaterial.Get()));
		}
		BlenderHeroTable->SetMaterial(1, V2TableFeltMaterial);
		BlenderHeroTable->SetVisibility(true);
	}
	if (bHasCafeChair)
	{
		// Only the four hero seats use the Phase B derivative. Keep the original
		// chair and its materials as the complete load/slot-failure fallback.
		UStaticMesh* ArmrestChair = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Art/V2/PhaseB/HeroChairs/SM_B_HeroArmrestChair.SM_B_HeroArmrestChair"));
		const int32 WalnutSlot = ArmrestChair ? ArmrestChair->GetMaterialIndex(TEXT("M_B_ChairWalnut")) : INDEX_NONE;
		const int32 UpholsterySlot = ArmrestChair ? ArmrestChair->GetMaterialIndex(TEXT("M_B_ChairUpholstery")) : INDEX_NONE;
		const bool bUseArmrestChair = WalnutSlot != INDEX_NONE && UpholsterySlot != INDEX_NONE
			&& ArmrestChair->GetMaterial(WalnutSlot) && ArmrestChair->GetMaterial(UpholsterySlot);
		for (UStaticMeshComponent* Chair : BlenderHeroChairs)
		{
			if (!Chair) continue;
			Chair->SetStaticMesh(bUseArmrestChair ? ArmrestChair : V2CafeChairAsset.Get());
			if (bUseArmrestChair)
			{
				Chair->SetMaterial(WalnutSlot, ArmrestChair->GetMaterial(WalnutSlot));
				Chair->SetMaterial(UpholsterySlot, ArmrestChair->GetMaterial(UpholsterySlot));
			}
			else
			{
				Chair->SetMaterial(0, V2ChairWoodMaterial);
				Chair->SetMaterial(1, V2ChairCushionMaterial);
			}
			Chair->SetVisibility(true);
		}
	}
	const int32 TableFallbackCount = FMath::Min(4, ProceduralHeroFallback.Num());
	for (int32 Index = 0; Index < ProceduralHeroFallback.Num(); ++Index)
	{
		const bool bHideFallback = Index < TableFallbackCount ? bHasHeroTable : bHasCafeChair;
		if (ProceduralHeroFallback[Index]) ProceduralHeroFallback[Index]->SetVisibility(!bHideFallback);
	}
	for (UStaticMeshComponent* Table : FabBackgroundTables)
	{
		if (!Table) continue;
		if (FabBackgroundTableAsset)
		{
			Table->SetStaticMesh(FabBackgroundTableAsset);
			Table->SetVisibility(true);
		}
	}
	for (UStaticMeshComponent* Furniture : ProceduralBackgroundFurniture)
	{
		if (Furniture) Furniture->SetVisibility(!FabBackgroundTableAsset);
	}
	for (int32 Index = 0; Index < FabBackgroundPatrons.Num(); ++Index)
	{
		if (FabBackgroundPatrons[Index] && !FabPatronAssets.IsEmpty())
		{
			// Patron 001 has an extended-leg resting pose that intersects this compact
			// furniture set. Reuse the upright seated 003 without modifying Fab source.
			FabBackgroundPatrons[Index]->SetStaticMesh(FabPatronAssets.Last());
			if (Index == 1 || Index == 3)
			{
				const TCHAR* VariantPath = Index == 1
					? TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_Background_Mature.SM_V2_Background_Mature")
					: TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_Background_Young.SM_V2_Background_Young");
				if (UStaticMesh* Variant = LoadObject<UStaticMesh>(nullptr, VariantPath))
				{
					FabBackgroundPatrons[Index]->SetStaticMesh(Variant);
					if (BackgroundPatronRotations.IsValidIndex(Index)) FabBackgroundPatrons[Index]->SetRelativeRotation(BackgroundPatronRotations[Index] + FRotator(0, -90, 0));
				}
			}
			FabBackgroundPatrons[Index]->SetVisibility(true);
		}
	}
	for (int32 Index = 0; Index < AnimatedBackgroundPatrons.Num(); ++Index)
		AnimatedBackgroundPatrons[Index]->SetRelativeRotation(BackgroundPatronRotations[Index] + FRotator(0, -90, 0));
	BackgroundActivity->Configure(AnimatedBackgroundPatrons);
	for (int32 Index = 0; Index < AnimatedBackgroundPatrons.Num(); ++Index)
		if (AnimatedBackgroundPatrons[Index]->GetSkeletalMeshAsset()) FabBackgroundPatrons[Index]->SetVisibility(false);
	for (UStaticMeshComponent* Proxy : ProceduralBackgroundPatrons)
	{
		if (Proxy) Proxy->SetVisibility(FabPatronAssets.IsEmpty());
	}
	// The editor preview and runtime must share material tints, not recolor the
	// whole cafe only at BeginPlay. Reuse existing MIDs rather than stacking them.
	UMaterialInterface* CafeSurface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/V2/Materials/M_V2_Surface_Master.M_V2_Surface_Master"));
	auto ApplyColors = [CafeSurface](const TArray<TObjectPtr<UStaticMeshComponent>>& Meshes, const TArray<FLinearColor>& Colors)
	{
		for (int32 Index = 0; Index < Meshes.Num() && Index < Colors.Num(); ++Index)
		{
			UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Meshes[Index]->GetMaterial(0));
			if (!Material || (CafeSurface && Material->GetBaseMaterial() != CafeSurface->GetBaseMaterial()))
			{
				if (CafeSurface) Meshes[Index]->SetMaterial(0, CafeSurface);
				Material = Meshes[Index]->CreateAndSetMaterialInstanceDynamic(0);
			}
			if (Material)
			{
				Material->SetVectorParameterValue(TEXT("Color"), Colors[Index]);
				Material->SetScalarParameterValue(TEXT("Roughness"), 0.82f);
				Material->SetScalarParameterValue(TEXT("Specular"), 0.18f);
				Material->SetScalarParameterValue(TEXT("DetailStrength"), 0.18f);
				Material->SetScalarParameterValue(TEXT("TextureTiling"), 4.f);
			}
		}
	};
	ApplyColors(EnvironmentMeshes, EnvironmentColors);
	ApplyColors(CuratedProps, PropColors);
	UMaterialInterface* Plaster = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/V2/VisualGap/Materials/M_V2_GapPlaster.M_V2_GapPlaster"));
	UMaterialInterface* Floor = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/V2/VisualGap/Materials/M_V2_GapFloor.M_V2_GapFloor"));
	UMaterialInterface* Walnut = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/V2/VisualGap/Materials/M_V2_GapWalnut.M_V2_GapWalnut"));
	UMaterialInterface* PremiumWalnut = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Art/V2/Premium31/Materials/M_PM31_Walnut.M_PM31_Walnut"));
	UMaterialInterface* PremiumPanel = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Art/V2/Premium31/Materials/M_PM31_WallPanel.M_PM31_WallPanel"));
	UMaterialInterface* PremiumParquet = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Art/V2/Premium31/Materials/M_PM31_Parquet.M_PM31_Parquet"));
	UMaterialInterface* PremiumBrass = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Art/V2/VisualGap/Materials/M_V2_GapBrass.M_V2_GapBrass"));
	for (UStaticMeshComponent* Mesh : EnvironmentMeshes)
	{
		const FString Name = Mesh->GetName();
		if (Plaster && (Name.EndsWith(TEXT("Wall")) || Name == TEXT("Ceiling"))) Mesh->SetMaterial(0, Plaster);
		else if (Name == TEXT("Floor")) Mesh->SetMaterial(0, PremiumParquet ? PremiumParquet : Floor);
		else if (Name.StartsWith(TEXT("PremiumRearBay")) && Name.EndsWith(TEXT("Panel")))
			Mesh->SetMaterial(0, PremiumPanel ? PremiumPanel : (PremiumWalnut ? PremiumWalnut : Walnut));
		else if (Name.StartsWith(TEXT("PremiumRearBay")) && !Name.EndsWith(TEXT("Panel")))
			Mesh->SetMaterial(0, PremiumBrass ? PremiumBrass : (PremiumWalnut ? PremiumWalnut : Walnut));
		else if (Name == TEXT("PremiumRearCorniceInlay"))
			Mesh->SetMaterial(0, PremiumBrass ? PremiumBrass : Walnut);
		else if (Name.StartsWith(TEXT("Premium")) || Name.Contains(TEXT("Wainscot")) || Name.Contains(TEXT("Pier"))
			|| Name.Contains(TEXT("Beam")) || Name.Contains(TEXT("CarpetFrame")))
			Mesh->SetMaterial(0, PremiumWalnut ? PremiumWalnut : Walnut);
		if (bHasDressing && (Name.StartsWith(TEXT("Pendant")) || Name.StartsWith(TEXT("TeaShelf")) || Name == TEXT("ServiceCabinet"))) Mesh->SetVisibility(false);
	}
	// See the serialized-array note above: the same fallback is required for
	// every new architectural component, or placed cafe actors show white basic
	// cubes even though the material assets load successfully.
	for (UStaticMeshComponent* Mesh : AllCafeMeshes)
	{
		if (!Mesh) continue;
		const FString Name = Mesh->GetName();
		if (!Name.StartsWith(TEXT("Premium"))) continue;
		if (Name.StartsWith(TEXT("PremiumRearBay")) && Name.EndsWith(TEXT("Panel")))
			Mesh->SetMaterial(0, PremiumPanel ? PremiumPanel : (PremiumWalnut ? PremiumWalnut : Walnut));
		else if ((Name.StartsWith(TEXT("PremiumRearBay")) && !Name.EndsWith(TEXT("Panel")))
			|| Name == TEXT("PremiumRearCorniceInlay"))
			Mesh->SetMaterial(0, PremiumBrass ? PremiumBrass : Walnut);
		else if (Name.StartsWith(TEXT("PremiumRearCornice")) || Name.StartsWith(TEXT("PremiumSide")))
			Mesh->SetMaterial(0, PremiumWalnut ? PremiumWalnut : Walnut);
	}
	if (bHasDressing)
	{
		for (UStaticMeshComponent* Mesh : CuratedProps)
			if (Mesh && (Mesh->GetName().StartsWith(TEXT("TeaPot")) || Mesh->GetName().StartsWith(TEXT("SugarBowl")) || Mesh->GetName() == TEXT("ServiceTray"))) Mesh->SetVisibility(false);
		for (UStaticMeshComponent* Service : TeaServices)
			if (Service && Service->GetName().StartsWith(TEXT("ShelfTea"))) Service->SetVisibility(false);
	}
	// The warm variant reuses the authored weave and remaps only its old green
	// motifs. The original material, texture and approved table felt stay intact.
	UMaterialInterface* Carpet = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Art/V2/Palette/M_V2_WarmWovenCarpet.M_V2_WarmWovenCarpet"));
	if (!Carpet) Carpet = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/V2/Materials/M_V2_WovenCarpet.M_V2_WovenCarpet"));
	if (Carpet)
	{
		for (UStaticMeshComponent* Mesh : EnvironmentMeshes)
		{
			if (!Mesh) continue;
			if (Mesh->GetName().StartsWith(TEXT("CarpetField")) || Mesh->GetName().EndsWith(TEXT("BenchBack")) || Mesh->GetName() == TEXT("HeroRugField"))
			{
				Mesh->SetMaterial(0, Carpet);
				if (UMaterialInstanceDynamic* Textile = Mesh->CreateAndSetMaterialInstanceDynamic(0))
					Textile->SetVectorParameterValue(TEXT("Color"), Mesh->GetName().Contains(TEXT("Field0")) ? FLinearColor(.58f,.51f,.42f) : FLinearColor(.60f,.52f,.44f));
			}
		}
		for (UStaticMeshComponent* Mesh : CuratedProps)
			if (Mesh && Mesh->GetName().StartsWith(TEXT("CarpetDiamond"))) Mesh->SetVisibility(false);
	}
	// Apply by component name as placed map actors retain their serialized old prop.
	if (UStaticMesh* Sugar = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/V2/Master10/Meshes/SM_M100_SugarDish.SM_M100_SugarDish"), nullptr, LOAD_NoWarn))
		for (UStaticMeshComponent* Mesh : AllCafeMeshes)
			if (Mesh && Mesh->GetName().StartsWith(TEXT("LocalSugarDish")))
			{
				const bool bCanonical=Mesh->GetName()==TEXT("LocalSugarDish");
				// Older placed actors also serialize LocalSugarDish1 at the exact
				// same transform. Preserve it for rollback, but never draw both.
				Mesh->SetVisibility(bCanonical); Mesh->SetHiddenInGame(!bCanonical);
				Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				if(bCanonical) { Mesh->EmptyOverrideMaterials(); Mesh->SetStaticMesh(Sugar); }
			}
	ApplySharedPremiumChairs();
	ApplyPremiumLighting();
}

void ADominoCafeEnvironmentV2::CreateDressing(const TCHAR* Name, const TCHAR* AssetPath, const FVector& Location, const FRotator& Rotation)
{
	UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Mesh->SetupAttachment(PresentationRoot);
	Mesh->SetRelativeLocationAndRotation(Location, Rotation);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	DressingMeshes.Add(Mesh);
	DressingAssetPaths.Add(AssetPath);
}

void ADominoCafeEnvironmentV2::BeginPlay()
{
	Super::BeginPlay();
	LocalChairTransform.Location.X = -DominoTablePresentation::SeatX;
	AcrossChairTransform.Location.X = DominoTablePresentation::SeatX;
	LeftChairTransform.Location.Y = -DominoTablePresentation::SeatY;
	RightChairTransform.Location.Y = DominoTablePresentation::SeatY;
	ApplyChairTransforms();
	ApplyPresentationAssets();
	BackgroundActivity->Configure(AnimatedBackgroundPatrons);
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UDominoPresentationAudioState* AudioState = GI->GetSubsystem<UDominoPresentationAudioState>())
		{
			AudioState->ReleaseCafePreloadHandle();
		}
	}
}

float ADominoCafeEnvironmentV2::GetPatronAnimationInterval(float DistanceCm, bool bVisible)
{
	return UDominoCafeBackgroundActivity::PoseUpdateInterval(DistanceCm, bVisible);
}

int32 ADominoCafeEnvironmentV2::GetAnimatedBackgroundPatronCount() const
{
	return BackgroundActivity ? BackgroundActivity->GetConfiguredPatronCount() : 0;
}

void ADominoCafeEnvironmentV2::SetFrontEndPresentation(bool bFrontEnd)
{
	bFrontEndPresentation = bFrontEnd;
	ApplySharedPremiumChairs();
	ApplyPremiumLighting();
	if (MenuChain) MenuChain->SetVisibility(bFrontEnd);
	for (UStaticMeshComponent* Accent : MenuChainAccents) if (Accent) Accent->SetVisibility(bFrontEnd);
	if (MenuPendant) MenuPendant->SetVisibility(bFrontEnd);
}

int32 ADominoCafeEnvironmentV2::GetPremiumLightingQuality() const
{
	const UWorld* World = GetWorld();
	const bool bMobileRenderer = PLATFORM_ANDROID
		|| (World && World->GetFeatureLevel() <= ERHIFeatureLevel::ES3_1);
	return bMobileRenderer ? 0 : FMath::Clamp(CVarDominoPremiumLightingQuality.GetValueOnGameThread(), 0, 1);
}

int32 ADominoCafeEnvironmentV2::GetMobileLocalLightTier() const
{
	return FMath::Clamp(CVarDominoMobileLocalLightTier.GetValueOnGameThread(), 0, 2);
}

int32 ADominoCafeEnvironmentV2::GetActiveLocalPointLightCount() const
{
	TArray<UPointLightComponent*> Points;
	GetComponents(Points);
	int32 ActiveCount = 0;
	for (const UPointLightComponent* Light : Points)
	{
		if (Light && Light->IsVisible()) ++ActiveCount;
	}
	return ActiveCount;
}

void ADominoCafeEnvironmentV2::GetPremiumChairVisuals(TArray<UStaticMeshComponent*>& OutChairs) const
{
	OutChairs.Reset();
	TArray<UStaticMeshComponent*> Meshes;
	GetComponents(Meshes);
	for (int32 Slot = 0; Slot < 4; ++Slot)
		for (UStaticMeshComponent* Mesh : Meshes)
			if (Mesh && Mesh->GetFName() == FName(DominoPremiumTablePresentation::ChairComponentName(Slot)))
				OutChairs.Add(Mesh);
}

void ADominoCafeEnvironmentV2::ApplySharedPremiumChairs()
{
	TArray<UStaticMeshComponent*> Chairs;
	GetPremiumChairVisuals(Chairs);
	UStaticMesh* Asset = LoadObject<UStaticMesh>(nullptr, DominoPremiumTablePresentation::ChairAsset);
	const bool bPremiumReady = Asset && Chairs.Num() == 4;
	for (int32 Slot = 0; Slot < Chairs.Num(); ++Slot)
	{
		UStaticMeshComponent* Chair = Chairs[Slot];
		if (Asset) Chair->SetStaticMesh(Asset);
		Chair->SetRelativeTransform(DominoPremiumTablePresentation::ChairTransform(Slot));
		Chair->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Chair->SetCollisionResponseToAllChannels(ECR_Ignore);
		Chair->SetGenerateOverlapEvents(false);
		Chair->SetCastShadow(GetPremiumLightingQuality() > 0);
		Chair->SetVisibility(bPremiumReady);
	}
	for (UStaticMeshComponent* Chair : BlenderHeroChairs)
		if (Chair) Chair->SetVisibility(!bPremiumReady && Chair->GetStaticMesh());
}

void ADominoCafeEnvironmentV2::ApplyPremiumLighting()
{
	const bool bDesktop = GetPremiumLightingQuality() > 0;
	const int32 MobileTier = GetMobileLocalLightTier();
	// Room bounce must not wash the three seated faces or the ivory tiles.
	// Mobile keeps the existing single-channel point-light fallback.
	TArray<UStaticMeshComponent*> RoomMeshes;
	GetComponents(RoomMeshes);
	for (UStaticMeshComponent* Mesh : RoomMeshes)
	{
		const FString Name = Mesh->GetName();
		const bool bHero = Name == TEXT("BlenderHeroTable")
			|| Name.StartsWith(TEXT("FrontEndDomino")) || Name.StartsWith(TEXT("HeroTea"))
			|| Name.StartsWith(TEXT("LocalTea")) || Name == TEXT("LocalSugarDish");
		Mesh->SetLightingChannels(true, bDesktop && !bHero, bDesktop && bHero);
	}
	for (USkeletalMeshComponent* Patron : AnimatedBackgroundPatrons)
		if (Patron) Patron->SetLightingChannels(true,bDesktop,false);
	// Reapply by name: placed map actors retain old serialized light settings.
	TArray<URectLightComponent*> Keys;
	GetComponents(Keys);
	for (URectLightComponent* Light : Keys)
	{
		const FString Name = Light->GetName();
		Light->SetVisibility(bDesktop);
		Light->SetUseTemperature(true);
		Light->SetLightingChannels(Name != TEXT("BackgroundFill"), Name == TEXT("BackgroundFill"), false);
		if (Name == TEXT("TableKeyLight")) { Light->SetIntensity(850.f); Light->SetTemperature(4100.f); }
		else if (Name == TEXT("BackgroundFill")) { Light->SetIntensity(1800.f); Light->SetTemperature(3200.f); }
		else if (Name == TEXT("SeatedFill")) { Light->SetIntensity(480.f); Light->SetTemperature(4100.f); }
	}
	TArray<UPointLightComponent*> Points;
	GetComponents(Points);
	for (UPointLightComponent* Light : Points)
	{
		const FString Name = Light->GetName();
		if (Name == TEXT("FrontEndTableFill"))
		{
			// Shared neutral bounce lifts dark walnut and leather in both modes.
			Light->SetIntensity(780.f); Light->SetTemperature(4100.f);
			Light->SetLightingChannels(false,false,true);
			Light->SetAttenuationRadius(445.f); Light->SetVisibility(bDesktop);
		}
		else if (Name == TEXT("MobileTableFill") || Name == TEXT("MobileSeatedFill")
			|| Name == TEXT("MobileLeftWrapFill") || Name == TEXT("MobileRightWrapFill")
			|| Name == TEXT("MobileRearFill"))
		{
			if (PresentationRoot && Light->GetAttachParent() != PresentationRoot)
				Light->AttachToComponent(PresentationRoot, FAttachmentTransformRules::KeepRelativeTransform);
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetIntensityUnits(ELightUnits::Lumens);
			Light->SetUseInverseSquaredFalloff(true);
			Light->SetUseTemperature(true);
			Light->SetLightingChannels(true, false, false);
			if (Name == TEXT("MobileTableFill"))
			{
				Light->SetRelativeLocation(FVector(DominoPremiumTablePresentation::MobileTableFillOffsetX, 0.f, DominoPremiumTablePresentation::MobileTableFillHeight));
				Light->SetIntensity(DominoPremiumTablePresentation::MobileTableFillLumens);
				Light->SetTemperature(4250.f);
				Light->SetAttenuationRadius(720.f);
				Light->SetSourceRadius(28.f);
				Light->SetSoftSourceRadius(45.f);
			}
			else if (Name == TEXT("MobileSeatedFill"))
			{
				Light->SetRelativeLocation(FVector(-215.f, 0.f, 178.f));
				Light->SetIntensity(DominoPremiumTablePresentation::MobileSeatedFillLumens);
				Light->SetTemperature(4200.f);
				Light->SetAttenuationRadius(680.f);
				Light->SetSourceRadius(36.f);
				Light->SetSoftSourceRadius(60.f);
			}
			else if (Name == TEXT("MobileLeftWrapFill") || Name == TEXT("MobileRightWrapFill"))
			{
				const float SideY = Name == TEXT("MobileLeftWrapFill") ? -260.f : 260.f;
				Light->SetRelativeLocation(FVector(-85.f, SideY, 152.f));
				Light->SetIntensity(DominoPremiumTablePresentation::MobileSideWrapFillLumens);
				Light->SetTemperature(3750.f);
				Light->SetAttenuationRadius(580.f);
				Light->SetSourceRadius(32.f);
				Light->SetSoftSourceRadius(55.f);
			}
			else
			{
				Light->SetRelativeLocation(FVector(235.f, 0.f, 240.f));
				Light->SetIntensity(DominoPremiumTablePresentation::MobileRearFillLumens);
				Light->SetTemperature(3550.f);
				Light->SetAttenuationRadius(560.f);
				Light->SetSourceRadius(30.f);
				Light->SetSoftSourceRadius(50.f);
			}
			if (Name == TEXT("MobileTableFill") || Name == TEXT("MobileSeatedFill"))
				Light->SetVisibility(!bDesktop);
			else if (Name == TEXT("MobileLeftWrapFill") || Name == TEXT("MobileRightWrapFill"))
				Light->SetVisibility(!bDesktop && MobileTier >= 1);
			else
				Light->SetVisibility(!bDesktop && MobileTier >= 2);
		}
		else if (Name.StartsWith(TEXT("PremiumSconceGlow")))
		{
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetUseTemperature(true);
			Light->SetUseInverseSquaredFalloff(true);
			Light->SetIntensityUnits(bDesktop ? ELightUnits::Unitless : ELightUnits::Lumens);
			Light->SetIntensity(bDesktop ? 360.f : DominoPremiumTablePresentation::MobileSconceLumens);
			Light->SetTemperature(bDesktop ? 3100.f : 2950.f);
			Light->SetAttenuationRadius(bDesktop ? 230.f : 265.f);
			Light->SetLightingChannels(!bDesktop, bDesktop, false);
			Light->SetVisibility(bDesktop || MobileTier >= 2);
		}
		else if (Name == TEXT("FrontEndPendantGlow"))
		{
			Light->SetIntensity(450.f); Light->SetTemperature(4000.f);
			Light->SetVisibility(bFrontEndPresentation && bDesktop);
		}
		else if (Name == TEXT("NicheLight") || Name.StartsWith(TEXT("Bg")))
		{
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetUseTemperature(true);
			Light->SetUseInverseSquaredFalloff(true);
			const bool bNiche = Name == TEXT("NicheLight");
			Light->SetTemperature(bDesktop ? 3400.f : (bNiche ? 3200.f : 3300.f));
			const float LegacyIntensity = bNiche ? 550.f : 700.f;
			const float MobileLumens = bNiche
				? DominoPremiumTablePresentation::MobileNicheLumens
				: DominoPremiumTablePresentation::MobileBgTableLumens;
			Light->SetIntensityUnits(bDesktop ? ELightUnits::Unitless : ELightUnits::Lumens);
			Light->SetIntensity(bDesktop ? LegacyIntensity : MobileLumens);
			Light->SetAttenuationRadius(bDesktop ? (bNiche ? 300.f : 410.f) : (bNiche ? 340.f : 440.f));
			Light->SetLightingChannels(!bDesktop,bDesktop,false);
			Light->SetVisibility(bDesktop || MobileTier >= 2);
		}
		Light->SetCastShadows(false);
	}
	if (CafeExposure)
	{
		// Saved map components may still serialize the old Manual + 1/1 lock.
		ApplyCafeExposure(CafeExposure->Settings, GetPremiumLightingQuality());
		CafeExposure->Settings.VignetteIntensity = .055f;
		CafeExposure->Settings.BloomIntensity = .04f;
	}
}

bool ADominoCafeEnvironmentV2::IsPremiumTableAligned() const
{
	return BlenderHeroTable && BlenderHeroTable->GetRelativeLocation().IsNearlyZero(.001f)
		&& BlenderHeroTable->GetRelativeRotation().IsNearlyZero(.001f)
		&& BlenderHeroTable->GetRelativeScale3D().Equals(DominoTablePresentation::TableScale, .001f);
}

bool ADominoCafeEnvironmentV2::IsPremiumFurnitureCollisionSafe() const
{
	TArray<UStaticMeshComponent*> Furniture;
	GetPremiumChairVisuals(Furniture);
	if (BlenderHeroTable) Furniture.Add(BlenderHeroTable);
	if (Furniture.Num() != 5) return false;
	for (const UStaticMeshComponent* Mesh : Furniture)
		if (Mesh->GetCollisionEnabled() != ECollisionEnabled::NoCollision || Mesh->GetGenerateOverlapEvents()) return false;
	return true;
}

FString ADominoCafeEnvironmentV2::GetPremiumVisualDiagnostic() const
{
	TArray<UStaticMeshComponent*> Chairs;
	GetPremiumChairVisuals(Chairs);
	int32 Matching = 0, Visible = 0;
	bool bMaterialsMatch = BlenderHeroTable && BlenderHeroTable->GetMaterial(0) && BlenderHeroTable->GetMaterial(1)
		&& BlenderHeroTable->GetMaterial(0)->GetPathName() == DominoPremiumTablePresentation::WalnutAsset
		&& BlenderHeroTable->GetMaterial(1)->GetPathName() == DominoPremiumTablePresentation::FeltAsset;
	for (const UStaticMeshComponent* Chair : Chairs)
	{
		if (Chair->GetStaticMesh() && Chair->GetStaticMesh()->GetPathName() == DominoPremiumTablePresentation::ChairAsset) ++Matching;
		if (Chair->IsVisible()) ++Visible;
		for (int32 Slot = 0; Slot < Chair->GetNumMaterials(); ++Slot)
			bMaterialsMatch &= Chair->GetStaticMesh() && Chair->GetMaterial(Slot) == Chair->GetStaticMesh()->GetMaterial(Slot);
	}
	return FString::Printf(TEXT("Mode: %s\nTable: %s\nWood: %s\nFelt: %s\nChair: %s\nMatching chairs: %d/4 · visible: %d/4\nShared menu/game material bindings: %s\nTable transform aligned: %s · scale: %s · felt Z: %.2f cm\nFurniture collision/overlap: %s\nLighting: %s · adaptive Histogram exposure +%.2f EV · shadowless point fills"),
		bFrontEndPresentation ? TEXT("MENU") : TEXT("GAMEPLAY"),
		BlenderHeroTable && BlenderHeroTable->GetStaticMesh() ? *BlenderHeroTable->GetStaticMesh()->GetPathName() : TEXT("MISSING"),
		BlenderHeroTable && BlenderHeroTable->GetMaterial(0) ? *BlenderHeroTable->GetMaterial(0)->GetPathName() : TEXT("MISSING"),
		BlenderHeroTable && BlenderHeroTable->GetMaterial(1) ? *BlenderHeroTable->GetMaterial(1)->GetPathName() : TEXT("MISSING"),
		DominoPremiumTablePresentation::ChairAsset, Matching, Visible, bMaterialsMatch && Matching == 4 ? TEXT("PASS") : TEXT("CHECK"),
		IsPremiumTableAligned() ? TEXT("PASS") : TEXT("CHECK"),
		BlenderHeroTable ? *BlenderHeroTable->GetRelativeScale3D().ToString() : TEXT("MISSING"),
		DominoPremiumTablePresentation::FeltSurfaceZ,
		IsPremiumFurnitureCollisionSafe() ? TEXT("DISABLED / SAFE") : TEXT("CHECK"),
		GetPremiumLightingQuality() ? TEXT("DESKTOP SOFT KEY + ROOM-ONLY BOUNCE (CH1)") : TEXT("MOBILE POINT FILL (CH0)"),
		CafeExposure ? CafeExposure->Settings.AutoExposureBias : 0.f);
}

bool ADominoCafeEnvironmentV2::IsUsingBlenderHeroTable() const
{
	return BlenderHeroTable && BlenderHeroTable->GetStaticMesh() != nullptr;
}

int32 ADominoCafeEnvironmentV2::GetBlenderHeroChairCount() const
{
	int32 Count = 0;
	for (const UStaticMeshComponent* Chair : BlenderHeroChairs)
	{
		if (Chair && Chair->GetStaticMesh()) ++Count;
	}
	return Count;
}

int32 ADominoCafeEnvironmentV2::GetFabBackgroundTableCount() const
{
	int32 Count = 0;
	for (const UStaticMeshComponent* Table : FabBackgroundTables)
	{
		if (Table && Table->GetStaticMesh()) ++Count;
	}
	return Count;
}

int32 ADominoCafeEnvironmentV2::GetFabBackgroundPatronCount() const
{
	int32 Count = 0;
	for (const UStaticMeshComponent* Patron : FabBackgroundPatrons)
	{
		if (Patron && Patron->GetStaticMesh()) ++Count;
	}
	return Count;
}


TObjectPtr<UStaticMeshComponent> ADominoCafeEnvironmentV2::CreateBox(
	const TCHAR* Name, const FVector& Dimensions, const FVector& Location,
	const FVector& Color, bool bIsProp, const FRotator& Rotation)
{
	UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Mesh->SetupAttachment(PresentationRoot);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
	if (CubeMesh.Succeeded()) Mesh->SetStaticMesh(CubeMesh.Object);
	if (BasicMaterial.Succeeded()) Mesh->SetMaterial(0, BasicMaterial.Object);
	Mesh->SetRelativeLocation(Location);
	Mesh->SetRelativeRotation(Rotation);
	Mesh->SetRelativeScale3D(Dimensions / 100.f);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(!bIsProp);
	(bIsProp ? CuratedProps : EnvironmentMeshes).Add(Mesh);
	(bIsProp ? PropColors : EnvironmentColors).Add(FLinearColor(Color));
	return Mesh;
}

TObjectPtr<UStaticMeshComponent> ADominoCafeEnvironmentV2::CreateCylinder(
	const TCHAR* Name, float Radius, float Height, const FVector& Location,
	const FVector& Color, bool bIsProp, const FRotator& Rotation)
{
	UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Mesh->SetupAttachment(PresentationRoot);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
	if (CylinderMesh.Succeeded()) Mesh->SetStaticMesh(CylinderMesh.Object);
	if (BasicMaterial.Succeeded()) Mesh->SetMaterial(0, BasicMaterial.Object);
	Mesh->SetRelativeLocation(Location);
	Mesh->SetRelativeRotation(Rotation);
	Mesh->SetRelativeScale3D(FVector(Radius / 50.f, Radius / 50.f, Height / 100.f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(!bIsProp);
	(bIsProp ? CuratedProps : EnvironmentMeshes).Add(Mesh);
	(bIsProp ? PropColors : EnvironmentColors).Add(FLinearColor(Color));
	return Mesh;
}

TObjectPtr<URectLightComponent> ADominoCafeEnvironmentV2::CreateRectLight(
	const TCHAR* Name, const FVector& Location, const FRotator& Rotation,
	float Width, float Height, float Intensity, float Attenuation,
	const FLinearColor& Color, float Temperature)
{
	URectLightComponent* Light = CreateDefaultSubobject<URectLightComponent>(Name);
	Light->SetupAttachment(PresentationRoot);
	Light->SetRelativeLocation(Location);
	Light->SetRelativeRotation(Rotation);
	Light->SetSourceWidth(Width);
	Light->SetSourceHeight(Height);
	Light->SetIntensity(Intensity);
	Light->SetAttenuationRadius(Attenuation);
	Light->SetLightColor(Color);
	Light->SetUseTemperature(true);
	Light->SetTemperature(Temperature);
	Light->SetCastShadows(true);
	RectLights.Add(Light);
	return Light;
}

void ADominoCafeEnvironmentV2::CreateTeaService(const TCHAR* Name, const FVector& Location)
{
	const FString Prefix(Name);
	UStaticMeshComponent* Service = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("%s_Armudu"), *Prefix));
	Service->SetupAttachment(PresentationRoot);
	Service->SetRelativeLocation(Location);
	Service->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Service->SetCastShadow(false);
	TeaServices.Add(Service);
	const int32 FirstFallback = CuratedProps.Num();
	CreateCylinder(*FString::Printf(TEXT("%s_Saucer"), *Prefix), 6.f, 1.f, Location, CafeV2Visuals::Brass, true);
    CreateCylinder(*FString::Printf(TEXT("%s_TeaBowl"), *Prefix), 2.7f, 3.3f, Location + FVector(0, 0, 2.2f), FVector(0.24f, 0.065f, 0.013f), true);
    CreateCylinder(*FString::Printf(TEXT("%s_TeaWaist"), *Prefix), 1.9f, 2.5f, Location + FVector(0, 0, 4.5f), FVector(0.32f, 0.11f, 0.018f), true);
    CreateCylinder(*FString::Printf(TEXT("%s_TeaRim"), *Prefix), 2.5f, 1.5f, Location + FVector(0, 0, 6.4f), CafeV2Visuals::Brass, true);
	for (int32 Index = FirstFallback; Index < CuratedProps.Num(); ++Index) TeaServiceFallbacks.Add(CuratedProps[Index]);
}

void ADominoCafeEnvironmentV2::CreateBackgroundTable(const TCHAR* Name, const FVector& Location, const FRotator& Rotation, bool bIncludeCharacters)
{
	const FString Prefix(Name);
	UStaticMeshComponent* FabSet = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("%s_FabSet"), *Prefix));
	FabSet->SetupAttachment(PresentationRoot);
	FabSet->SetRelativeLocation(Location);
	FabSet->SetRelativeRotation(Rotation);
	FabSet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FabSet->SetCastShadow(false);
	FabSet->SetVisibility(false);
	FabBackgroundTables.Add(FabSet);
	// Dimmer colors for background
	FVector BgWood = CafeV2Visuals::DarkWood * 0.7f;
	FVector BgFelt = CafeV2Visuals::GreenFelt * 0.7f;

	// Table
	ProceduralBackgroundFurniture.Add(CreateBox(*FString::Printf(TEXT("%s_Top"), *Prefix), FVector(100.f, 100.f, 5.f), Location + FVector(0.f, 0.f, 75.f), BgWood, false, Rotation));
	ProceduralBackgroundFurniture.Add(CreateBox(*FString::Printf(TEXT("%s_Felt"), *Prefix), FVector(85.f, 85.f, 1.f), Location + FVector(0.f, 0.f, 77.6f), BgFelt, false, Rotation));
	ProceduralBackgroundFurniture.Add(CreateBox(*FString::Printf(TEXT("%s_Leg"), *Prefix), FVector(16.f, 16.f, 75.f), Location + FVector(0.f, 0.f, 37.5f), BgWood, false, Rotation));

	// Seating
	const float SeatZ = 45.f;
	const float Dist = 80.f;
	// The authored Fab set has diagonal chairs, not the procedural cardinal seats.
	FVector SeatOffsets[4] = { FVector(Dist, 0.f, 0.f), FVector(-55.f, -55.f, 0.f), FVector(53.f, 54.f, 0.f), FVector(0.f, -Dist, 0.f) };
	FRotator SeatRots[4] = { FRotator(0, 180, 0), FRotator(0, 45, 0), FRotator(0, -135, 0), FRotator(0, 90, 0) };

	for (int i = 0; i < 4; ++i)
	{
		FVector LocalOffset = Rotation.RotateVector(SeatOffsets[i]);
		FRotator LocalRot = Rotation + SeatRots[i];
		ProceduralBackgroundFurniture.Add(CreateBox(*FString::Printf(TEXT("%s_Seat%d"), *Prefix, i), FVector(45.f, 45.f, 5.f), Location + LocalOffset + FVector(0.f, 0.f, SeatZ), CafeV2Visuals::DarkSeating, false, LocalRot));
		ProceduralBackgroundFurniture.Add(CreateBox(*FString::Printf(TEXT("%s_Back%d"), *Prefix, i), FVector(5.f, 45.f, 45.f), Location + LocalOffset + Rotation.RotateVector(SeatRots[i].RotateVector(FVector(-20.f, 0.f, 0.f))) + FVector(0.f, 0.f, SeatZ + 22.5f), BgWood, false, LocalRot));
	}

	// Fake Dominoes
	CreateBox(*FString::Printf(TEXT("%s_Dom1"), *Prefix), FVector(5.f, 2.5f, 0.8f), Location + Rotation.RotateVector(FVector(10.f, 5.f, 79.75f)), CafeV2Visuals::Bone, true, Rotation + FRotator(0, 45, 0));
	CreateBox(*FString::Printf(TEXT("%s_Dom2"), *Prefix), FVector(5.f, 2.5f, 0.8f), Location + Rotation.RotateVector(FVector(-5.f, -10.f, 79.75f)), CafeV2Visuals::Bone, true, Rotation + FRotator(0, 15, 0));
	CreateBox(*FString::Printf(TEXT("%s_Dom3"), *Prefix), FVector(2.5f, 5.f, 0.8f), Location + Rotation.RotateVector(FVector(15.f, -15.f, 79.75f)), CafeV2Visuals::Bone, true, Rotation + FRotator(0, -30, 0));

    CreateTeaService(*(Prefix + TEXT("Tea")), Location + Rotation.RotateVector(FVector(30, -30, 79.3f)));
    // A bent chain, upright private racks and dark separators imply a game in progress.
    for (int32 I = 0; I < 8; ++I)
    {
        FVector P(-19 + I * 5.5f, 0, 79.75f);
        CreateBox(*FString::Printf(TEXT("%s_Chain%d"), *Prefix, I), FVector(5, 2.5f, 0.8f), Location + Rotation.RotateVector(P), CafeV2Visuals::Bone, true, Rotation);
        CreateBox(*FString::Printf(TEXT("%s_Divider%d"), *Prefix, I), FVector(0.2f, 2, 0.1f), Location + Rotation.RotateVector(P + FVector(0, 0, 0.45f)), CafeV2Visuals::DarkSeating, true, Rotation);
        for (int32 Side : {-1, 1})
            CreateBox(*FString::Printf(TEXT("%s_Rack%d_%d"), *Prefix, I, Side), FVector(2.5f, 0.8f, 5), Location + Rotation.RotateVector(FVector(-12 + I * 3, Side * 32, 81.8f)), CafeV2Visuals::Bone, true, Rotation);
    }

	if (bIncludeCharacters)
	{
		// Spawn two people at random seats
		CreateBackgroundCharacter(*FString::Printf(TEXT("%s_Char1"), *Prefix), Location + Rotation.RotateVector(SeatOffsets[1]), Rotation + SeatRots[1], FVector(0.3f, 0.2f, 0.2f));
		CreateBackgroundCharacter(*FString::Printf(TEXT("%s_Char2"), *Prefix), Location + Rotation.RotateVector(SeatOffsets[2]), Rotation + SeatRots[2], FVector(0.28f, 0.16f, 0.10f));
	}
}

void ADominoCafeEnvironmentV2::CreateBackgroundCharacter(const TCHAR* Name, const FVector& Location, const FRotator& Rotation, const FVector& ColorTint)
{
	const FString Prefix(Name);
	UStaticMeshComponent* FabPatron = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("%s_FabPatron"), *Prefix));
	FabPatron->SetupAttachment(PresentationRoot);
	FabPatron->SetRelativeLocation(Location);
	FabPatron->SetRelativeRotation(Rotation);
	FabPatron->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FabPatron->SetCastShadow(false);
	FabPatron->SetVisibility(false);
	FabBackgroundPatrons.Add(FabPatron);
	BackgroundPatronRotations.Add(Rotation);
	USkeletalMeshComponent* Animated = CreateDefaultSubobject<USkeletalMeshComponent>(*FString::Printf(TEXT("%s_AnimatedPatron"), *Prefix));
	Animated->SetupAttachment(PresentationRoot);
	Animated->SetRelativeLocation(Location);
	Animated->SetRelativeRotation(Rotation + FRotator(0, -90, 0));
	Animated->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Animated->SetCastShadow(false);
	Animated->SetVisibility(false);
	AnimatedBackgroundPatrons.Add(Animated);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
    DominoSeatedProxyV2::Build([&](const TCHAR* PartName, const FVector& Size, const FVector& Position, const FVector& Color)
    {
        UStaticMeshComponent* Part = CreateBox(*FString::Printf(TEXT("%s_%s"), *Prefix, PartName), Size,
            Location + Rotation.RotateVector(Position), Color, true, Rotation);
        Part->SetStaticMesh(Sphere.Object);
        Part->SetCastShadow(false);
		ProceduralBackgroundPatrons.Add(Part);
    }, ColorTint);
}

void ADominoCafeEnvironmentV2::ApplyTableCloth(const FLinearColor* Color)
{
	if (!BlenderHeroTable || !V2TableFeltMaterial) return;
	if (!Color) { BlenderHeroTable->SetMaterial(1, V2TableFeltMaterial); return; }
	if (!TableClothMaterial) TableClothMaterial = UMaterialInstanceDynamic::Create(V2TableFeltMaterial, this);
	TableClothMaterial->SetVectorParameterValue(TEXT("Color"), *Color);
	BlenderHeroTable->SetMaterial(1, TableClothMaterial);
}

TArray<FSoftObjectPath> ADominoCafeEnvironmentV2::GetPreloadAssetPaths()
{
	static const TCHAR* StaticPaths[] = {
		TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_PendantShade.SM_V2_PendantShade"),
		TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_TeaCabinet.SM_V2_TeaCabinet"),
		TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_TeaTray.SM_V2_TeaTray"),
		TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_SugarDish.SM_V2_SugarDish"),
		TEXT("/Game/Art/V2/VisualGap/Meshes/SM_V2_CafePlant.SM_V2_CafePlant"),
		TEXT("/Game/Art/V2/Premium31/Meshes/SM_PM31_LoungeChair.SM_PM31_LoungeChair"),
		TEXT("/Game/Art/V2/Premium31/Meshes/SM_PM31_WallSconce.SM_PM31_WallSconce"),
		TEXT("/Game/Art/V2/VisualGap/Materials/M_V2_GapInk.M_V2_GapInk"),
		TEXT("/Game/Art/V2/Domino/SM_V2_MenuChain.SM_V2_MenuChain"),
		TEXT("/Game/Art/V2/Props/SM_V2_ArmuduTea.SM_V2_ArmuduTea"),
		TEXT("/Game/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmuduTea.SM_Ref_ArmuduTea"),
		TEXT("/Game/Art/V2/Materials/M_V2_Surface_Master.M_V2_Surface_Master"),
		TEXT("/Game/Art/V2/VisualGap/Materials/M_V2_GapPlaster.M_V2_GapPlaster"),
		TEXT("/Game/Art/V2/VisualGap/Materials/M_V2_GapFloor.M_V2_GapFloor"),
		TEXT("/Game/Art/V2/VisualGap/Materials/M_V2_GapWalnut.M_V2_GapWalnut"),
		TEXT("/Game/Art/V2/Materials/M_V2_WovenCarpet.M_V2_WovenCarpet"),
		TEXT("/Game/Art/V2/Master10/Meshes/SM_M100_SugarDish.SM_M100_SugarDish"),
		TEXT("/Game/Art/V2/Premium31/Materials/M_PM31_Walnut.M_PM31_Walnut"),
		TEXT("/Game/Art/V2/Premium31/Materials/M_PM31_WallPanel.M_PM31_WallPanel"),
		TEXT("/Game/Art/V2/Premium31/Materials/M_PM31_Parquet.M_PM31_Parquet"),
		TEXT("/Game/Art/V2/Premium31/Materials/M_PM31_Brass.M_PM31_Brass"),
		TEXT("/Game/Art/V2/ReferencePolish/Materials/M_Ref_HeroWalnut.M_Ref_HeroWalnut"),
		TEXT("/Game/Art/V2/ReferencePolish/Meshes/SM_Ref_ArmrestChair.SM_Ref_ArmrestChair"),
	};
	TArray<FSoftObjectPath> Out;
	Out.Reserve(UE_ARRAY_COUNT(StaticPaths) + 2);
	auto AddUniquePath = [&Out](const TCHAR* RawPath)
	{
		if (RawPath && *RawPath)
		{
			const FSoftObjectPath Path(RawPath);
			if (Path.IsValid()) Out.AddUnique(Path);
		}
	};
	for (const TCHAR* Raw : StaticPaths) AddUniquePath(Raw);
	AddUniquePath(DominoPremiumTablePresentation::WalnutAsset);
	AddUniquePath(DominoPremiumTablePresentation::ChairAsset);
	return Out;
}
