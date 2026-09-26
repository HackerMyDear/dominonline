// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoCafeEnvironment.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace DominoCafeVisuals
{
	const FVector Floor(0.045f, 0.026f, 0.018f);
	const FVector Plaster(0.32f, 0.21f, 0.13f);
	const FVector Stone(0.20f, 0.15f, 0.11f);
	const FVector Wood(0.11f, 0.035f, 0.012f);
	const FVector WoodTrim(0.24f, 0.075f, 0.018f);
	const FVector Felt(0.018f, 0.15f, 0.075f);
	const FVector Textile(0.30f, 0.055f, 0.025f);
	const FVector Brass(0.70f, 0.31f, 0.055f);
	const FVector Tea(0.72f, 0.27f, 0.055f);
	const FVector GlassHighlight(0.92f, 0.58f, 0.16f);
	const FVector Window(0.012f, 0.025f, 0.045f);
}

ADominoCafeEnvironment::ADominoCafeEnvironment()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	PresentationRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PresentationRoot"));
	RootComponent = PresentationRoot;

	// The room is deliberately compact: it frames the validated table without
	// creating a large streamed level or a dense collection of decorative actors.
	CreateBox(TEXT("CafeFloor"), FVector(3000.f, 3000.f, 24.f), FVector(380.f, 0.f, -48.f), DominoCafeVisuals::Floor);
	CreateBox(TEXT("RearPlasterWall"), FVector(160.f, 3000.f, 1500.f), FVector(1450.f, 0.f, 700.f), DominoCafeVisuals::Plaster);
	CreateBox(TEXT("LeftPlasterWall"), FVector(2800.f, 140.f, 1500.f), FVector(100.f, -1430.f, 700.f), DominoCafeVisuals::Stone);
	CreateBox(TEXT("RightPlasterWall"), FVector(2800.f, 140.f, 1500.f), FVector(100.f, 1430.f, 700.f), DominoCafeVisuals::Stone);
	CreateBox(TEXT("RearWoodWainscot"), FVector(90.f, 2950.f, 280.f), FVector(1360.f, 0.f, 120.f), DominoCafeVisuals::Wood);

	// Rear architectural framing and a restrained night-window hint.
	CreateBox(TEXT("RearArchLeft"), FVector(100.f, 130.f, 930.f), FVector(1340.f, -980.f, 500.f), DominoCafeVisuals::WoodTrim);
	CreateBox(TEXT("RearArchRight"), FVector(100.f, 130.f, 930.f), FVector(1340.f, 980.f, 500.f), DominoCafeVisuals::WoodTrim);
	CreateBox(TEXT("RearArchTop"), FVector(100.f, 2100.f, 120.f), FVector(1340.f, 0.f, 950.f), DominoCafeVisuals::WoodTrim);
	CreateBox(TEXT("NightWindow"), FVector(18.f, 940.f, 580.f), FVector(1340.f, 0.f, 610.f), DominoCafeVisuals::Window);
	CreateBox(TEXT("WindowMullion"), FVector(24.f, 36.f, 580.f), FVector(1318.f, 0.f, 610.f), DominoCafeVisuals::Brass);
	CreateBox(TEXT("WindowSill"), FVector(55.f, 1040.f, 48.f), FVector(1310.f, 0.f, 310.f), DominoCafeVisuals::WoodTrim);

	// One consistent textile family, kept outside the active domino region.
	CreateBox(TEXT("UnderTableRug"), FVector(1550.f, 1350.f, 10.f), FVector(0.f, 0.f, -34.f), DominoCafeVisuals::Textile);
	CreateBox(TEXT("RugCenterBand"), FVector(1540.f, 150.f, 12.f), FVector(0.f, 0.f, -26.f), DominoCafeVisuals::Brass);
	CreateBox(TEXT("RugSideBand"), FVector(150.f, 1340.f, 12.f), FVector(0.f, 0.f, -25.f), DominoCafeVisuals::Brass);

	// Four low-cost chairs ground the seated character placeholders.
	const FVector ChairColor = DominoCafeVisuals::Wood;
	CreateBox(TEXT("LocalChairSeat"), FVector(260.f, 300.f, 50.f), FVector(-690.f, 0.f, -2.f), ChairColor);
	CreateBox(TEXT("LocalChairBack"), FVector(70.f, 330.f, 450.f), FVector(-835.f, 0.f, 200.f), ChairColor);
	CreateBox(TEXT("AcrossChairSeat"), FVector(260.f, 300.f, 50.f), FVector(690.f, 0.f, -2.f), ChairColor);
	CreateBox(TEXT("AcrossChairBack"), FVector(70.f, 330.f, 450.f), FVector(835.f, 0.f, 200.f), ChairColor);
	CreateBox(TEXT("LeftChairSeat"), FVector(300.f, 260.f, 50.f), FVector(0.f, -690.f, -2.f), ChairColor);
	CreateBox(TEXT("LeftChairBack"), FVector(330.f, 70.f, 450.f), FVector(0.f, -835.f, 200.f), ChairColor);
	CreateBox(TEXT("RightChairSeat"), FVector(300.f, 260.f, 50.f), FVector(0.f, 690.f, -2.f), ChairColor);
	CreateBox(TEXT("RightChairBack"), FVector(330.f, 70.f, 450.f), FVector(0.f, 835.f, 200.f), ChairColor);

	// A small background service area provides depth in the ±65-degree look range.
	CreateBox(TEXT("ServiceTableTop"), FVector(560.f, 300.f, 50.f), FVector(1040.f, -850.f, 150.f), DominoCafeVisuals::WoodTrim);
	CreateBox(TEXT("ServiceTableBase"), FVector(330.f, 180.f, 260.f), FVector(1040.f, -850.f, 0.f), DominoCafeVisuals::Wood);
	CreateBox(TEXT("ShelfBack"), FVector(80.f, 850.f, 900.f), FVector(1190.f, -850.f, 520.f), DominoCafeVisuals::Wood);
	CreateBox(TEXT("ShelfOne"), FVector(90.f, 760.f, 32.f), FVector(1125.f, -850.f, 420.f), DominoCafeVisuals::WoodTrim);
	CreateBox(TEXT("ShelfTwo"), FVector(90.f, 760.f, 32.f), FVector(1125.f, -850.f, 700.f), DominoCafeVisuals::WoodTrim);

	CreateTeaService(TEXT("TeaServiceA"), FVector(1040.f, -850.f, 190.f));
	CreateTeaService(TEXT("TeaServiceB"), FVector(1050.f, 820.f, 48.f));

	CreateLantern(TEXT("LanternLeft"), FVector(820.f, -700.f, 930.f));
	CreateLantern(TEXT("LanternRight"), FVector(820.f, 700.f, 930.f));
	CreateLantern(TEXT("LanternCenter"), FVector(550.f, 0.f, 1080.f));
}

TObjectPtr<UStaticMeshComponent> ADominoCafeEnvironment::CreateBox(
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
	Mesh->SetCastShadow(true);
	Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), Color);
	(bIsProp ? CuratedProps : EnvironmentMeshes).Add(Mesh);
	return Mesh;
}

TObjectPtr<UStaticMeshComponent> ADominoCafeEnvironment::CreateCylinder(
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
	Mesh->SetCastShadow(true);
	Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), Color);
	(bIsProp ? CuratedProps : EnvironmentMeshes).Add(Mesh);
	return Mesh;
}

void ADominoCafeEnvironment::CreateTeaService(const TCHAR* Name, const FVector& Location)
{
	const FString Prefix(Name);
	CreateCylinder(*FString::Printf(TEXT("%s_Saucer"), *Prefix), 62.f, 12.f, Location, DominoCafeVisuals::Brass, true);
	CreateCylinder(*FString::Printf(TEXT("%s_Glass"), *Prefix), 30.f, 72.f, Location + FVector(0.f, 0.f, 42.f), DominoCafeVisuals::GlassHighlight, true);
	CreateCylinder(*FString::Printf(TEXT("%s_Tea"), *Prefix), 21.f, 52.f, Location + FVector(0.f, 0.f, 53.f), DominoCafeVisuals::Tea, true);
	CreateCylinder(*FString::Printf(TEXT("%s_Pot"), *Prefix), 78.f, 82.f, Location + FVector(105.f, 0.f, 50.f), DominoCafeVisuals::Brass, true);
	CreateBox(*FString::Printf(TEXT("%s_Handle"), *Prefix), FVector(18.f, 150.f, 18.f), Location + FVector(170.f, 0.f, 58.f), DominoCafeVisuals::Brass, true);
}

void ADominoCafeEnvironment::CreateLantern(const TCHAR* Name, const FVector& Location)
{
	CreateCylinder(*FString::Printf(TEXT("%s_Body"), Name), 54.f, 115.f, Location, DominoCafeVisuals::Brass, true);
	CreateCylinder(*FString::Printf(TEXT("%s_Glow"), Name), 36.f, 72.f, Location + FVector(0.f, 0.f, -6.f), DominoCafeVisuals::GlassHighlight, true);
	CreateBox(*FString::Printf(TEXT("%s_Cap"), Name), FVector(120.f, 120.f, 22.f), Location + FVector(0.f, 0.f, 68.f), DominoCafeVisuals::Wood, true);

	UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(
		*FString::Printf(TEXT("%s_Light"), Name));
	Light->SetupAttachment(PresentationRoot);
	Light->SetRelativeLocation(Location);
	Light->SetIntensity(2800.f);
	Light->SetAttenuationRadius(720.f);
	Light->SetLightColor(FLinearColor(1.0f, 0.46f, 0.16f));
	Light->SetUseTemperature(true);
	Light->SetTemperature(3000.f);
	Light->SetCastShadows(false);
	CafeLights.Add(Light);
}

bool ADominoCafeEnvironment::HasCoreCafeSpace() const
{
	return EnvironmentMeshes.Num() >= 20 && CuratedProps.Num() >= 19 && CafeLights.Num() == 3;
}
