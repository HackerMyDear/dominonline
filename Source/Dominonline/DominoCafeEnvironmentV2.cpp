// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoCafeEnvironmentV2.h"
#include "DominoSeatedProxyV2.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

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
	CafeExposure = CreateDefaultSubobject<UPostProcessComponent>(TEXT("CafeExposure"));
	CafeExposure->SetupAttachment(PresentationRoot);
	CafeExposure->bUnbound = true;
	CafeExposure->Settings.bOverride_AutoExposureBias = true;
	CafeExposure->Settings.AutoExposureBias = -1.5f;
	CafeExposure->Settings.bOverride_MotionBlurAmount = true;
	CafeExposure->Settings.MotionBlurAmount = 0.f;

    // A compact 11m x 10m tea-house, with activity within the seated sightlines.
    CreateBox(TEXT("Floor"), FVector(1100, 1000, 10), FVector(150, 0, -5), CafeV2Visuals::FloorStone);
    CreateBox(TEXT("Ceiling"), FVector(1100, 1000, 10), FVector(150, 0, 320), CafeV2Visuals::WarmPlaster);
    CreateBox(TEXT("RearWall"), FVector(20, 1000, 320), FVector(700, 0, 160), CafeV2Visuals::WarmPlaster);
    CreateBox(TEXT("FrontWall"), FVector(20, 1000, 320), FVector(-400, 0, 160), CafeV2Visuals::WarmPlaster);
    for (int32 Side : {-1, 1})
    {
        const FString P = Side < 0 ? TEXT("Left") : TEXT("Right");
        CreateBox(*(P + TEXT("Wall")), FVector(1100, 20, 320), FVector(150, Side * 500, 160), CafeV2Visuals::WarmPlaster);
        CreateBox(*(P + TEXT("Wainscot")), FVector(1080, 8, 85), FVector(150, Side * 486, 42), CafeV2Visuals::DarkWood);
        CreateBox(*(P + TEXT("Rail")), FVector(1080, 9, 4), FVector(150, Side * 484, 88), CafeV2Visuals::Brass);
        CreateBox(*(P + TEXT("Bench")), FVector(210, 48, 12), FVector(400, Side * 453, 43), CafeV2Visuals::DarkWood);
        CreateBox(*(P + TEXT("BenchBack")), FVector(210, 10, 56), FVector(400, Side * 477, 73), FVector(0.16f, 0.065f, 0.035f));
        CreateBox(*(P + TEXT("WindowFrame")), FVector(170, 10, 155), FVector(60, Side * 483, 187), CafeV2Visuals::DarkWood);
        CreateBox(*(P + TEXT("WindowPane")), FVector(154, 11, 138), FVector(60, Side * 480, 187), FVector(0.13f, 0.26f, 0.29f));
        CreateBox(*(P + TEXT("WindowMullion")), FVector(6, 14, 142), FVector(60, Side * 477, 187), CafeV2Visuals::Brass);
        CreateBox(*(P + TEXT("WindowCross")), FVector(158, 14, 5), FVector(60, Side * 477, 187), CafeV2Visuals::Brass);
    }
    CreateBox(TEXT("RearWainscot"), FVector(8, 980, 85), FVector(686, 0, 42), CafeV2Visuals::DarkWood);
    CreateBox(TEXT("RearRail"), FVector(9, 980, 4), FVector(684, 0, 88), CafeV2Visuals::Brass);
    for (int32 I = -2; I <= 2; ++I)
    {
        CreateBox(*FString::Printf(TEXT("RearPier%d"), I), FVector(14, 12, 310), FVector(680, I * 220, 155), CafeV2Visuals::DarkWood);
        CreateBox(*FString::Printf(TEXT("CeilingBeam%d"), I), FVector(1080, 12, 16), FVector(150, I * 220, 310), CafeV2Visuals::DarkWood);
    }
    // Framed geometric carpet panels evoke woven tea-house decor without textures.
    for (int32 I = -1; I <= 1; ++I)
    {
        const float Y = I * 235.f;
        CreateBox(*FString::Printf(TEXT("CarpetFrame%d"), I), FVector(10, 138, 150), FVector(680, Y, 185), CafeV2Visuals::DarkWood);
        CreateBox(*FString::Printf(TEXT("CarpetBorder%d"), I), FVector(11, 126, 138), FVector(676, Y, 185), CafeV2Visuals::Brass);
        CreateBox(*FString::Printf(TEXT("CarpetField%d"), I), FVector(12, 112, 124), FVector(672, Y, 185), FVector(0.22f, 0.032f, 0.027f));
        for (int32 J = -1; J <= 1; ++J)
        {
            CreateBox(*FString::Printf(TEXT("CarpetDiamond%d_%d"), I, J), FVector(3, 28, 28), FVector(664, Y, 185 + J * 37), CafeV2Visuals::Brass, true, FRotator(0, 0, 45));
        }
    }
    for (int32 I = 0; I < 2; ++I)
    {
        const float Z = 125.f + I * 53.f;
        CreateBox(*FString::Printf(TEXT("TeaShelf%d"), I), FVector(30, 150, 5), FVector(665, 380, Z), CafeV2Visuals::DarkWood);
        for (int32 J = 0; J < 4; ++J)
            CreateTeaService(*FString::Printf(TEXT("ShelfTea%d_%d"), I, J), FVector(662, 325 + J * 33, Z + 3));
    }
    CreateBox(TEXT("ServiceCabinet"), FVector(55, 150, 85), FVector(655, 380, 42.5f), CafeV2Visuals::DarkWood);
    // A compact service vignette keeps detail behind the gameplay sightline.
    CreateCylinder(TEXT("ServiceTray"), 28.f, 1.2f, FVector(640, 375, 86), CafeV2Visuals::Brass, true);
    CreateCylinder(TEXT("TeaPotBody"), 8.f, 13.f, FVector(640, 367, 93), FVector(0.17f, 0.11f, 0.065f), true);
    CreateCylinder(TEXT("TeaPotLid"), 7.f, 2.f, FVector(640, 367, 101), CafeV2Visuals::Brass, true);
    CreateCylinder(TEXT("TeaPotKnob"), 2.f, 3.f, FVector(640, 367, 103), CafeV2Visuals::DarkWood, true);
    CreateCylinder(TEXT("TeaPotSpout"), 2.f, 10.f, FVector(640, 354, 97), CafeV2Visuals::Brass, true, FRotator(90, 0, 0));
    CreateCylinder(TEXT("SugarBowl"), 5.f, 5.f, FVector(640, 389, 89), FVector(0.70f, 0.63f, 0.46f), true);
    CreateCylinder(TEXT("SugarBowlLid"), 5.5f, 1.f, FVector(640, 389, 92), CafeV2Visuals::Brass, true);
    CreateCylinder(TEXT("ClockFace"), 22.f, 3.f, FVector(676, -386, 225), FVector(0.66f, 0.56f, 0.39f), true, FRotator(0, 0, 90));
    CreateCylinder(TEXT("ClockHub"), 2.f, 4.f, FVector(673, -386, 225), CafeV2Visuals::DarkWood, true, FRotator(0, 0, 90));
    CreateBox(TEXT("ClockHourHand"), FVector(2, 2, 11), FVector(672, -386, 230), CafeV2Visuals::DarkWood, true);
    CreateBox(TEXT("ClockMinuteHand"), FVector(2, 14, 2), FVector(672, -393, 225), CafeV2Visuals::DarkWood, true);
    CreateBox(TEXT("HeroRugBorder"), FVector(295, 285, 0.6f), FVector(0, 0, 0.4f), CafeV2Visuals::Brass);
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
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HeroTableAssetFinder(TEXT("/Game/Art/V2/Furniture/SM_V2_DominoTable_Hero.SM_V2_DominoTable_Hero"));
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
	CreateTeaService(TEXT("HeroTea"), FVector(35.f, -35.f, 77.5f));

	// 8. BACKGROUND TABLES (AMBIENCE)
	// Right background table
	CreateBackgroundTable(TEXT("BgTableRight"), FVector(310.f, 240.f, 0.f), FRotator(0.f, 15.f, 0.f), true);
	// Rear left background table
	CreateBackgroundTable(TEXT("BgTableRearLeft"), FVector(390.f, -245.f, 0.f), FRotator(0.f, -25.f, 0.f), true);

	// 9. LIGHTING BLOCKOUT
	// Soft warm interior key
	CreateRectLight(TEXT("TableKeyLight"), FVector(-50.f, 0.f, 220.f), FRotator(-70.f, 0.f, 0.f), 140.f, 140.f, 1900.f, 500.f, FLinearColor::White, 4500.f);

	// Low-intensity background fill
	CreateRectLight(TEXT("BackgroundFill"), FVector(300.f, 0.f, 280.f), FRotator(-65.f, 0.f, 0.f), 300.f, 300.f, 2400.f, 950.f, FLinearColor::White, 5500.f);

	// Warm practical source (Niche)
	UPointLightComponent* NicheLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("NicheLight"));
	NicheLight->SetupAttachment(PresentationRoot);
	NicheLight->SetRelativeLocation(FVector(610.f, 340.f, 225.f));
	NicheLight->SetIntensity(600.f);
	NicheLight->SetAttenuationRadius(300.f);
	NicheLight->SetUseTemperature(true);
	NicheLight->SetTemperature(3800.f);
	NicheLight->SetCastShadows(false);
	CafeLights.Add(NicheLight);

	// Dimmer practical for the Right Bg Table
	UPointLightComponent* BgRightLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BgRightLight"));
	BgRightLight->SetupAttachment(PresentationRoot);
	BgRightLight->SetRelativeLocation(FVector(310.f, 240.f, 215.f));
	BgRightLight->SetIntensity(650.f);
	BgRightLight->SetAttenuationRadius(410.f);
	BgRightLight->SetUseTemperature(true);
	BgRightLight->SetTemperature(3500.f);
	BgRightLight->SetCastShadows(false);
	CafeLights.Add(BgRightLight);

	// Dimmer practical for the Left Bg Table
	UPointLightComponent* BgLeftLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BgLeftLight"));
	BgLeftLight->SetupAttachment(PresentationRoot);
	BgLeftLight->SetRelativeLocation(FVector(390.f, -245.f, 215.f));
	BgLeftLight->SetIntensity(650.f);
	BgLeftLight->SetAttenuationRadius(410.f);
	BgLeftLight->SetUseTemperature(true);
	BgLeftLight->SetTemperature(3500.f);
	BgLeftLight->SetCastShadows(false);
	CafeLights.Add(BgLeftLight);
    CreateRectLight(TEXT("SeatedFill"), FVector(-220, 0, 210), FRotator(-25, 0, 0), 250, 250, 1100, 900, FLinearColor::White, 4800)->SetCastShadows(false);
    for (int32 I = 0; I < 2; ++I)
    {
        FVector Pos = I == 0 ? FVector(310, 240, 245) : FVector(390, -245, 245);
        CreateCylinder(*FString::Printf(TEXT("Pendant%d"), I), 26, 16, Pos, CafeV2Visuals::Brass);
        CreateCylinder(*FString::Printf(TEXT("PendantStem%d"), I), 1, 65, Pos + FVector(0, 0, 40), CafeV2Visuals::DarkWood);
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
	const bool bHasHeroTable = V2HeroTableAsset != nullptr;
	const bool bHasCafeChair = V2CafeChairAsset != nullptr;
	if (BlenderHeroTable && bHasHeroTable)
	{
		BlenderHeroTable->SetStaticMesh(V2HeroTableAsset);
		BlenderHeroTable->SetMaterial(0, V2TableWoodMaterial);
		BlenderHeroTable->SetMaterial(1, V2TableFeltMaterial);
		BlenderHeroTable->SetVisibility(true);
	}
	if (bHasCafeChair)
	{
		for (UStaticMeshComponent* Chair : BlenderHeroChairs)
		{
			if (!Chair) continue;
			Chair->SetStaticMesh(V2CafeChairAsset);
			Chair->SetMaterial(0, V2ChairWoodMaterial);
			Chair->SetMaterial(1, V2ChairCushionMaterial);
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
			FabBackgroundPatrons[Index]->SetVisibility(true);
		}
	}
	for (UStaticMeshComponent* Proxy : ProceduralBackgroundPatrons)
	{
		if (Proxy) Proxy->SetVisibility(FabPatronAssets.IsEmpty());
	}
	// The editor preview and runtime must share material tints, not recolor the
	// whole cafe only at BeginPlay. Reuse existing MIDs rather than stacking them.
	auto ApplyColors = [](const TArray<TObjectPtr<UStaticMeshComponent>>& Meshes, const TArray<FLinearColor>& Colors)
	{
		for (int32 Index = 0; Index < Meshes.Num() && Index < Colors.Num(); ++Index)
		{
			UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Meshes[Index]->GetMaterial(0));
			if (!Material) Material = Meshes[Index]->CreateAndSetMaterialInstanceDynamic(0);
			if (Material)
			{
				Material->SetVectorParameterValue(TEXT("Color"), Colors[Index]);
			}
		}
	};
	ApplyColors(EnvironmentMeshes, EnvironmentColors);
	ApplyColors(CuratedProps, PropColors);
}

void ADominoCafeEnvironmentV2::BeginPlay()
{
	Super::BeginPlay();
	ApplyChairTransforms();
	ApplyPresentationAssets();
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
	CreateCylinder(*FString::Printf(TEXT("%s_Saucer"), *Prefix), 6.f, 1.f, Location, CafeV2Visuals::Brass, true);
    CreateCylinder(*FString::Printf(TEXT("%s_TeaBowl"), *Prefix), 2.7f, 3.3f, Location + FVector(0, 0, 2.2f), FVector(0.24f, 0.065f, 0.013f), true);
    CreateCylinder(*FString::Printf(TEXT("%s_TeaWaist"), *Prefix), 1.9f, 2.5f, Location + FVector(0, 0, 4.5f), FVector(0.32f, 0.11f, 0.018f), true);
    CreateCylinder(*FString::Printf(TEXT("%s_TeaRim"), *Prefix), 2.5f, 1.5f, Location + FVector(0, 0, 6.4f), CafeV2Visuals::Brass, true);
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
	FVector SeatOffsets[4] = { FVector(Dist, 0.f, 0.f), FVector(-Dist, 0.f, 0.f), FVector(0.f, Dist, 0.f), FVector(0.f, -Dist, 0.f) };
	FRotator SeatRots[4] = { FRotator(0, 180, 0), FRotator(0, 0, 0), FRotator(0, -90, 0), FRotator(0, 90, 0) };

	for (int i = 0; i < 4; ++i)
	{
		FVector LocalOffset = Rotation.RotateVector(SeatOffsets[i]);
		FRotator LocalRot = Rotation + SeatRots[i];
		ProceduralBackgroundFurniture.Add(CreateBox(*FString::Printf(TEXT("%s_Seat%d"), *Prefix, i), FVector(45.f, 45.f, 5.f), Location + LocalOffset + FVector(0.f, 0.f, SeatZ), CafeV2Visuals::DarkSeating, false, LocalRot));
		ProceduralBackgroundFurniture.Add(CreateBox(*FString::Printf(TEXT("%s_Back%d"), *Prefix, i), FVector(5.f, 45.f, 45.f), Location + LocalOffset + Rotation.RotateVector(SeatRots[i].RotateVector(FVector(-20.f, 0.f, 0.f))) + FVector(0.f, 0.f, SeatZ + 22.5f), BgWood, false, LocalRot));
	}

	// Fake Dominoes
	CreateBox(*FString::Printf(TEXT("%s_Dom1"), *Prefix), FVector(5.f, 2.5f, 0.8f), Location + Rotation.RotateVector(FVector(10.f, 5.f, 78.f)), CafeV2Visuals::Bone, true, Rotation + FRotator(0, 45, 0));
	CreateBox(*FString::Printf(TEXT("%s_Dom2"), *Prefix), FVector(5.f, 2.5f, 0.8f), Location + Rotation.RotateVector(FVector(-5.f, -10.f, 78.f)), CafeV2Visuals::Bone, true, Rotation + FRotator(0, 15, 0));
	CreateBox(*FString::Printf(TEXT("%s_Dom3"), *Prefix), FVector(2.5f, 5.f, 0.8f), Location + Rotation.RotateVector(FVector(15.f, -15.f, 78.f)), CafeV2Visuals::Bone, true, Rotation + FRotator(0, -30, 0));

    CreateTeaService(*(Prefix + TEXT("Tea")), Location + Rotation.RotateVector(FVector(30, -30, 78)));
    // A bent chain, upright private racks and dark separators imply a game in progress.
    for (int32 I = 0; I < 8; ++I)
    {
        FVector P(-19 + I * 5.5f, 0, 78.5f);
        CreateBox(*FString::Printf(TEXT("%s_Chain%d"), *Prefix, I), FVector(5, 2.5f, 0.8f), Location + Rotation.RotateVector(P), CafeV2Visuals::Bone, true, Rotation);
        CreateBox(*FString::Printf(TEXT("%s_Divider%d"), *Prefix, I), FVector(0.2f, 2, 0.1f), Location + Rotation.RotateVector(P + FVector(0, 0, 0.45f)), CafeV2Visuals::DarkSeating, true, Rotation);
        for (int32 Side : {-1, 1})
            CreateBox(*FString::Printf(TEXT("%s_Rack%d_%d"), *Prefix, I, Side), FVector(2.5f, 0.8f, 5), Location + Rotation.RotateVector(FVector(-12 + I * 3, Side * 32, 80)), CafeV2Visuals::Bone, true, Rotation);
    }

	if (bIncludeCharacters)
	{
		// Spawn two people at random seats
		CreateBackgroundCharacter(*FString::Printf(TEXT("%s_Char1"), *Prefix), Location + Rotation.RotateVector(SeatOffsets[1]), Rotation + SeatRots[1], FVector(0.3f, 0.2f, 0.2f));
		CreateBackgroundCharacter(*FString::Printf(TEXT("%s_Char2"), *Prefix), Location + Rotation.RotateVector(SeatOffsets[2]), Rotation + SeatRots[2], FVector(0.2f, 0.3f, 0.2f));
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
