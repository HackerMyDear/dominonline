#include "DominoSeasonCafeDecor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DominoPlayerController.h"
#include "DominoSeason.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* const KeySnowfall = TEXT("snowfall");
	const TCHAR* const KeyFrost = TEXT("frost_windows");
	const TCHAR* const KeyYolka = TEXT("yolka");
	const TCHAR* const KeyGarland = TEXT("garland");
	const TCHAR* const KeyGlobe = TEXT("snow_globe");

#define NY_ASSET(Folder, Name) TEXT("/Game/Art/V2/Seasonal/NewYear/" Folder "/" Name "." Name)
	const TCHAR* const MeshYolka = NY_ASSET("Meshes", "SM_NY_Yolka");
	const TCHAR* const MeshGifts = NY_ASSET("Meshes", "SM_NY_Gifts");
	const TCHAR* const MeshGlobe = NY_ASSET("Meshes", "SM_NY_SnowGlobe");
	const TCHAR* const MeshCard = NY_ASSET("Meshes", "SM_NY_Card");
	const TCHAR* const MeshBulb = NY_ASSET("Meshes", "SM_NY_Bulb");
	const TCHAR* const MeshWire = NY_ASSET("Meshes", "SM_NY_Wire");
	const TCHAR* const MatSnow = NY_ASSET("Materials", "M_NY_WindowSnow");
	const TCHAR* const MatFrost = NY_ASSET("Materials", "M_NY_Frost");
	const TCHAR* const BulbMaterials[] = {
		NY_ASSET("Materials", "MI_NY_Bulb_Gold"), NY_ASSET("Materials", "MI_NY_Bulb_Red"),
		NY_ASSET("Materials", "MI_NY_Bulb_Green"), NY_ASSET("Materials", "MI_NY_Bulb_Blue"),
	};
#undef NY_ASSET

	// V2 cafe (DominoCafeEnvironmentV2.cpp): side window panes at X 60, Y +-480, 154 x 138 cm around Z 187.
	// The cards sit between the pane (inner face +-474.5) and the brass mullion (inner face +-470).
	constexpr float WindowX = 60.f, WindowZ = 187.f, WindowW = 154.f, WindowH = 138.f;
	constexpr float SnowY = 473.5f, FrostY = 472.2f;
	// Rodin and procedural props face Blender -Y = Unreal +Y; yaw 90 turns them toward the seated camera (-X).
	const FRotator FaceCamera(0.f, 90.f, 0.f);
	// 2 cm bulbs read as specks on a phone at cafe distance; 1.8x keeps them readable.
	constexpr float BulbScale = 1.8f;

	/** Bulb swags (actor space). Each inner array is one swag polyline from anchor to anchor. */
	TArray<TArray<FVector>> GarlandSwags()
	{
		TArray<TArray<FVector>> Swags;
		auto Add = [&Swags](const FVector& A, const FVector& B, float Sag)
		{
			const int32 Steps = FMath::Max(3, FMath::RoundToInt(FVector::Dist(A, B) / 22.f));
			TArray<FVector>& Line = Swags.AddDefaulted_GetRef();
			for (int32 I = 0; I <= Steps; ++I)
			{
				const float T = (float)I / Steps;
				Line.Add(FMath::Lerp(A, B, T) - FVector(0.f, 0.f, Sag * 4.f * T * (1.f - T)));
			}
		};
		// Rear wall, draped over the carpet frames so the seated menu view catches the swags.
		for (int32 I = 0; I < 8; ++I)
			Add(FVector(486.f, -440.f + I * 110.f, 266.f), FVector(486.f, -330.f + I * 110.f, 266.f), 20.f);
		// Side walls, between the pilasters under the side cornices.
		for (int32 Side : {-1, 1})
			for (int32 I = 0; I < 6; ++I)
				Add(FVector(-275.f + I * 105.f, Side * 473.f, 277.f), FVector(-170.f + I * 105.f, Side * 473.f, 277.f), 16.f);
		return Swags;
	}

	// Rear wall, left of the centre carpet: in the menu view, clear of the background tables.
	const FVector YolkaSpot(440.f, -150.f, 0.f);

	/** Warm fairy lights spiralling up the yolka (relative to its foot). Tiers: r 0.50 m at 0.36 m -> tip 1.64 m. */
	TArray<FVector> TreeLightPoints()
	{
		TArray<FVector> Points;
		constexpr int32 Count = 44;
		constexpr float Turns = 5.5f, Bottom = 42.f, Top = 150.f;
		for (int32 I = 0; I < Count; ++I)
		{
			const float T = (float)I / (Count - 1);
			const float Z = FMath::Lerp(Bottom, Top, T);
			const float Radius = 50.f * (164.f - Z) / (164.f - 36.f) * .82f + 2.f;
			const float Angle = T * Turns * UE_TWO_PI;
			Points.Add(FVector(Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle), Z));
		}
		return Points;
	}
}

const TArray<FString>& DominoSeasonCafeDecor::KnownKeys()
{
	static const TArray<FString> Keys = {KeySnowfall, KeyFrost, KeyYolka, KeyGarland, KeyGlobe};
	return Keys;
}

FBox DominoSeasonCafeDecor::TableKeepOut()
{
	// Hero table is ~110 x 143 cm at Z 76; the board, hands and tile flights stay well inside this box.
	return FBox(FVector(-120.f, -140.f, 55.f), FVector(120.f, 140.f, 240.f));
}

TArray<FVector> DominoSeasonCafeDecor::GarlandBulbPoints()
{
	TArray<FVector> Points;
	for (const TArray<FVector>& Swag : GarlandSwags())
		for (int32 I = 1; I < Swag.Num() - 1; ++I) Points.Add(Swag[I]);
	return Points;
}

FTransform DominoSeasonCafeDecor::SnowGlobeTransform(bool bMainMenu)
{
	// Menu: beside the house tea on the empty hero table. Match: on the tea cabinet tray, off the table.
	return bMainMenu ? FTransform(FaceCamera, FVector(-30.f, 40.f, 76.2f))
		: FTransform(FaceCamera + FRotator(0.f, 20.f, 0.f), FVector(462.f, 392.f, 89.f), FVector(1.5f));
}

ADominoSeasonCafeDecor::ADominoSeasonCafeDecor()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto MakeMesh = [this](const TCHAR* Name, const FTransform& Transform)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Root);
		Mesh->SetRelativeTransform(Transform);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetVisibility(false);
		return Mesh;
	};
	Yolka = MakeMesh(TEXT("NewYearYolka"), FTransform(FaceCamera, YolkaSpot));
	Gifts = MakeMesh(TEXT("NewYearGifts"), FTransform(FaceCamera, YolkaSpot));
	TreeLights = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("NewYearTreeLights"));
	TreeLights->SetupAttachment(Root);
	TreeLights->SetRelativeLocation(YolkaSpot);
	TreeLights->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TreeLights->SetCastShadow(false);
	TreeLights->SetVisibility(false);
	SnowGlobe = MakeMesh(TEXT("NewYearSnowGlobe"), DominoSeasonCafeDecor::SnowGlobeTransform(true));
	for (int32 Side : {-1, 1})
	{
		const FRotator Inward(0.f, Side < 0 ? 0.f : 180.f, 0.f);
		const FVector Scale(WindowW / 100.f, 1.f, WindowH / 100.f);
		UStaticMeshComponent* Snow = MakeMesh(Side < 0 ? TEXT("NewYearSnowLeft") : TEXT("NewYearSnowRight"),
			FTransform(Inward, FVector(WindowX, Side * SnowY, WindowZ), Scale));
		UStaticMeshComponent* Frost = MakeMesh(Side < 0 ? TEXT("NewYearFrostLeft") : TEXT("NewYearFrostRight"),
			FTransform(Inward, FVector(WindowX, Side * FrostY, WindowZ), Scale));
		Snow->SetCastShadow(false);
		Frost->SetCastShadow(false);
		WindowSnow.Add(Snow);
		WindowFrost.Add(Frost);
	}
	for (int32 I = 0; I < UE_ARRAY_COUNT(BulbMaterials); ++I)
	{
		auto* Bulbs = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("NewYearBulbs%d"), I));
		Bulbs->SetupAttachment(Root);
		Bulbs->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bulbs->SetCastShadow(false);
		Bulbs->SetVisibility(false);
		GarlandBulbs.Add(Bulbs);
	}
	GarlandWire = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("NewYearGarlandWire"));
	GarlandWire->SetupAttachment(Root);
	GarlandWire->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GarlandWire->SetCastShadow(false);
	GarlandWire->SetVisibility(false);
}

void ADominoSeasonCafeDecor::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) return;
	if (UGameInstance* GameInstance = GetGameInstance())
		if (UDominoSeasonSubsystem* Season = GameInstance->GetSubsystem<UDominoSeasonSubsystem>())
			SeasonHandle = Season->OnSeasonChanged.AddUObject(this, &ThisClass::RefreshFromSeason);
	RefreshFromSeason();
	GetWorldTimerManager().SetTimer(MenuPoll, this, &ThisClass::PollMainMenu, .5f, true, 0.f);
}

void ADominoSeasonCafeDecor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameInstance* GameInstance = GetGameInstance())
		if (UDominoSeasonSubsystem* Season = GameInstance->GetSubsystem<UDominoSeasonSubsystem>())
			Season->OnSeasonChanged.Remove(SeasonHandle);
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(MenuPoll);
	Super::EndPlay(Reason);
}

void ADominoSeasonCafeDecor::RefreshFromSeason()
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UDominoSeasonSubsystem* Season = GameInstance ? GameInstance->GetSubsystem<UDominoSeasonSubsystem>() : nullptr;
	ApplyKeys(Season ? DominoSeason::ActiveCafeDecor(Season->GetStatus()) : TArray<FString>());
}

void ADominoSeasonCafeDecor::PollMainMenu()
{
	const auto* Controller = GetWorld() ? Cast<ADominoPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr;
	if (Controller) SetMainMenu(Controller->IsShowingMainMenu());
}

void ADominoSeasonCafeDecor::SetMainMenu(bool bInMainMenu)
{
	if (bMainMenu == bInMainMenu) return;
	bMainMenu = bInMainMenu;
	SnowGlobe->SetRelativeTransform(DominoSeasonCafeDecor::SnowGlobeTransform(bMainMenu));
}

void ADominoSeasonCafeDecor::ShowMesh(UStaticMeshComponent* Mesh, bool bShow, const TCHAR* MeshPath, const TCHAR* MaterialPath)
{
	if (bShow && !Mesh->GetStaticMesh())
	{
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MeshPath));
		if (MaterialPath) Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, MaterialPath));
	}
	Mesh->SetVisibility(bShow && Mesh->GetStaticMesh() != nullptr);
}

void ADominoSeasonCafeDecor::BuildGarland()
{
	if (bGarlandBuilt) return;
	bGarlandBuilt = true;
	UStaticMesh* Bulb = LoadObject<UStaticMesh>(nullptr, MeshBulb);
	UStaticMesh* Wire = LoadObject<UStaticMesh>(nullptr, MeshWire);
	for (int32 I = 0; I < GarlandBulbs.Num(); ++I)
	{
		GarlandBulbs[I]->SetStaticMesh(Bulb);
		GarlandBulbs[I]->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, BulbMaterials[I]));
	}
	GarlandWire->SetStaticMesh(Wire);
	int32 Index = 0;
	for (const TArray<FVector>& Swag : GarlandSwags())
	{
		for (int32 I = 0; I + 1 < Swag.Num(); ++I)
		{
			// SM_NY_Wire is 100 cm along +X: stretch and aim it at the next point.
			const FVector Delta = Swag[I + 1] - Swag[I];
			GarlandWire->AddInstance(FTransform(Delta.Rotation(), Swag[I], FVector(Delta.Size() / 100.f, 1.f, 1.f)));
			if (I > 0) GarlandBulbs[Index++ % GarlandBulbs.Num()]->AddInstance(FTransform(FRotator::ZeroRotator, Swag[I], FVector(BulbScale)));
		}
	}
}

void ADominoSeasonCafeDecor::ApplyKeys(const TArray<FString>& Keys)
{
	Shown.Reset();
	for (const FString& Key : Keys)
		if (DominoSeasonCafeDecor::KnownKeys().Contains(Key)) Shown.AddUnique(Key);

	const bool bYolka = IsShowing(KeyYolka);
	ShowMesh(Yolka, bYolka, MeshYolka);
	ShowMesh(Gifts, bYolka, MeshGifts);
	if (bYolka && !TreeLights->GetStaticMesh())
	{
		TreeLights->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MeshBulb));
		TreeLights->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, BulbMaterials[0]));
		for (const FVector& Point : TreeLightPoints()) TreeLights->AddInstance(FTransform(FRotator::ZeroRotator, Point, FVector(BulbScale)));
	}
	TreeLights->SetVisibility(bYolka && TreeLights->GetStaticMesh());
	ShowMesh(SnowGlobe, IsShowing(KeyGlobe), MeshGlobe);
	for (UStaticMeshComponent* Snow : WindowSnow) ShowMesh(Snow, IsShowing(KeySnowfall), MeshCard, MatSnow);
	for (UStaticMeshComponent* Frost : WindowFrost) ShowMesh(Frost, IsShowing(KeyFrost), MeshCard, MatFrost);
	const bool bGarland = IsShowing(KeyGarland);
	if (bGarland) BuildGarland();
	for (UInstancedStaticMeshComponent* Bulbs : GarlandBulbs) Bulbs->SetVisibility(bGarland && Bulbs->GetStaticMesh());
	GarlandWire->SetVisibility(bGarland && GarlandWire->GetStaticMesh());
}

void ADominoSeasonCafeDecor::GetVisibleDecor(TArray<UPrimitiveComponent*>& Out) const
{
	TArray<UPrimitiveComponent*> All;
	GetComponents(All);
	for (UPrimitiveComponent* Primitive : All)
		if (Primitive && Primitive->IsVisible()) Out.Add(Primitive);
}

int32 ADominoSeasonCafeDecor::GetGarlandBulbCount() const
{
	int32 Count = 0;
	for (const UInstancedStaticMeshComponent* Bulbs : GarlandBulbs) Count += Bulbs->GetInstanceCount();
	return Count;
}
