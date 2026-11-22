// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoVenues.h"

#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoVenueContent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
const TCHAR* VenueConfigSection = TEXT("Dominonline.Venue");
const TCHAR* VenueConfigKey = TEXT("Selected");

const DominoVenues::FVenueInfo Venues[] = {
	{ FName(TEXT("Classic")), TEXT("Classic Café"), nullptr },
	{ FName(TEXT("Atelye")), TEXT("Atelye"), TEXT("/Game/Venues/Atelye/SM_Venue_Atelye.SM_Venue_Atelye") },
	{ FName(TEXT("GolSahili")), TEXT("Lake Shore"), TEXT("/Game/Venues/GolSahili/SM_Venue_GolSahili.SM_Venue_GolSahili") },
	{ FName(TEXT("NarHeyeti")), TEXT("Pomegranate Courtyard"), TEXT("/Game/Venues/NarHeyeti/SM_Venue_NarHeyeti.SM_Venue_NarHeyeti") },
};

ADominoVenueBackdrop* FindBackdrop(const ADominoCafeEnvironmentV2* Environment)
{
	if (!Environment || !Environment->GetWorld()) return nullptr;
	for (TActorIterator<ADominoVenueBackdrop> It(Environment->GetWorld()); It; ++It)
		if (IsValid(*It) && It->GetEnvironment() == Environment) return *It;
	return nullptr;
}

/** True when the component reaches outside the table zone (walls, floor, background tables, patrons). */
bool IsOutsideTableZone(const ADominoCafeEnvironmentV2* Environment, const UPrimitiveComponent* Component)
{
	const FBox Box = Component->Bounds.GetBox();
	if (!Box.IsValid) return false;
	const FTransform& Space = Environment->GetActorTransform();
	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		const FVector World(Corner & 1 ? Box.Max.X : Box.Min.X, Corner & 2 ? Box.Max.Y : Box.Min.Y, Corner & 4 ? Box.Max.Z : Box.Min.Z);
		const FVector Local = Space.InverseTransformPosition(World);
		if (FVector2D(Local.X, Local.Y).Size() > DominoVenues::KeepRadius || Local.Z < -2.f) return true;
	}
	return false;
}
}

TConstArrayView<DominoVenues::FVenueInfo> DominoVenues::All()
{
	return MakeArrayView(Venues);
}

const DominoVenues::FVenueInfo* DominoVenues::Find(FName Id)
{
	for (const FVenueInfo& Venue : Venues)
		if (Venue.Id == Id) return &Venue;
	return nullptr;
}

FName DominoVenues::DefaultId()
{
	return Venues[0].Id;
}

FName DominoVenues::GetSelected()
{
	FString Saved;
	if (GConfig && !GGameUserSettingsIni.IsEmpty()
		&& GConfig->GetString(VenueConfigSection, VenueConfigKey, Saved, GGameUserSettingsIni))
		if (const FVenueInfo* Venue = Find(FName(*Saved)); Venue && FDominoVenueContent::Get().IsVenueInstalled(Venue->Id)) return Venue->Id;
	return DefaultId();
}

bool DominoVenues::SetSelected(FName Id, UWorld* World)
{
	// Optional venues must be downloaded first; the classic café is always available.
	if (!Find(Id) || !FDominoVenueContent::Get().IsVenueInstalled(Id)) return false;
	if (GConfig && !GGameUserSettingsIni.IsEmpty())
	{
		GConfig->SetString(VenueConfigSection, VenueConfigKey, *Id.ToString(), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	if (World) ApplySelected(World);
	return true;
}

void DominoVenues::ApplySelected(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer) return;
	const FName Selected = GetSelected();
	TArray<ADominoCafeEnvironmentV2*> Environments;
	for (TActorIterator<ADominoCafeEnvironmentV2> It(World); It; ++It)
		if (IsValid(*It)) Environments.Add(*It);
	for (ADominoCafeEnvironmentV2* Environment : Environments) Apply(Environment, Selected);
}

ADominoVenueBackdrop* DominoVenues::Apply(ADominoCafeEnvironmentV2* Environment, FName Id)
{
	if (!Environment || !Environment->GetWorld()) return nullptr;
	const FVenueInfo* Venue = Find(Id);
	// A venue that is not on this device (or was removed) always falls back to the classic café.
	if (Venue && Venue->MeshPath && !FDominoVenueContent::Get().IsVenueInstalled(Venue->Id)) Venue = Find(DefaultId());
	ADominoVenueBackdrop* Existing = FindBackdrop(Environment);
	if (Existing && Venue && Existing->GetVenueId() == Venue->Id) return Existing;
	if (Existing)
	{
		Existing->RestoreCafe();
		Existing->Destroy();
	}
	if (!Venue || !Venue->MeshPath) return nullptr;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADominoVenueBackdrop* Backdrop = Environment->GetWorld()->SpawnActor<ADominoVenueBackdrop>(
		Environment->GetActorLocation(), Environment->GetActorRotation(), Params);
	if (!Backdrop) return nullptr;
	if (!Backdrop->Configure(Environment, Venue->Id))
	{
		UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE_MISSING Venue=%s Path=%s; keeping the classic café."), *Venue->Id.ToString(), Venue->MeshPath);
		Backdrop->Destroy();
		return nullptr;
	}
	UE_LOG(LogTemp, Display, TEXT("DOMINO_VENUE_APPLIED Venue=%s Hidden=%d"), *Venue->Id.ToString(), Backdrop->GetHiddenCafeComponentCount());
	return Backdrop;
}

ADominoVenueBackdrop::ADominoVenueBackdrop()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetCanBeDamaged(false);
	VenueMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VenueMesh"));
	RootComponent = VenueMesh;
	VenueMesh->SetMobility(EComponentMobility::Movable);
	VenueMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VenueMesh->SetGenerateOverlapEvents(false);
	VenueMesh->SetCanEverAffectNavigation(false);
	VenueMesh->bReceivesDecals = false;
	// The baked room uses the café background channel. Keep the playing lights on the furniture.
	VenueMesh->SetLightingChannels(false, true, false);
	VenueMesh->SetCastShadow(false);

	TableFill = CreateDefaultSubobject<UPointLightComponent>(TEXT("VenueTableFill"));
	TableFill->SetupAttachment(VenueMesh);
	TableFill->SetRelativeLocation(FVector(-20.f, -12.f, 195.f));
	TableFill->SetMobility(EComponentMobility::Movable);
	TableFill->SetIntensityUnits(ELightUnits::Lumens);
	TableFill->SetIntensity(820.f);
	TableFill->SetAttenuationRadius(255.f);
	TableFill->SetSourceRadius(32.f);
	TableFill->SetUseTemperature(true);
	TableFill->SetTemperature(4450.f);
	TableFill->SetCastShadows(false);
	TableFill->SetVisibility(false);
}

bool ADominoVenueBackdrop::Configure(ADominoCafeEnvironmentV2* InEnvironment, FName InVenueId)
{
	const DominoVenues::FVenueInfo* Venue = DominoVenues::Find(InVenueId);
	if (!InEnvironment || !Venue || !Venue->MeshPath) return false;
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Venue->MeshPath);
	if (!Mesh) return false;

	RestoreCafe();
	Environment = InEnvironment;
	VenueId = Venue->Id;
	VenueMesh->SetStaticMesh(Mesh);
	TableFill->SetVisibility(true);
	SetActorTransform(InEnvironment->GetActorTransform());
	AttachToActor(InEnvironment, FAttachmentTransformRules::KeepWorldTransform);

	// The playing furniture always stays, whatever its bounds.
	TSet<const UPrimitiveComponent*> Keep;
	Keep.Add(InEnvironment->GetPremiumTableVisual());
	TArray<UStaticMeshComponent*> Chairs;
	InEnvironment->GetPremiumChairVisuals(Chairs);
	for (const UStaticMeshComponent* Chair : Chairs) Keep.Add(Chair);

	TArray<UPrimitiveComponent*> Components;
	InEnvironment->GetComponents(Components);
	for (UPrimitiveComponent* Component : Components)
	{
		if (!Component || Component->bHiddenInGame || Keep.Contains(Component) || !IsOutsideTableZone(InEnvironment, Component)) continue;
		Component->SetHiddenInGame(true);
		HiddenCafeComponents.Add(Component);
		UE_LOG(LogTemp, Verbose, TEXT("DOMINO_VENUE_HIDE %s"), *Component->GetName());
	}
	return true;
}

void ADominoVenueBackdrop::RestoreCafe()
{
	TableFill->SetVisibility(false);
	for (const TWeakObjectPtr<UPrimitiveComponent>& Component : HiddenCafeComponents)
		if (Component.IsValid()) Component->SetHiddenInGame(false);
	HiddenCafeComponents.Reset();
}

void ADominoVenueBackdrop::EndPlay(const EEndPlayReason::Type Reason)
{
	RestoreCafe();
	Super::EndPlay(Reason);
}

void ADominoVenueBackdrop::Destroyed()
{
	RestoreCafe();
	Super::Destroyed();
}

namespace
{
FAutoConsoleCommandWithWorldAndArgs VenueCommand(
	TEXT("Domino.Venue"),
	TEXT("Domino.Venue <Classic|Atelye|GolSahili|NarHeyeti>: saves and applies the local café venue (cosmetic only)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() == 0)
		{
			UE_LOG(LogTemp, Display, TEXT("DOMINO_VENUE Selected=%s"), *DominoVenues::GetSelected().ToString());
			return;
		}
		if (!DominoVenues::SetSelected(FName(*Args[0]), World))
			UE_LOG(LogTemp, Warning, TEXT("DOMINO_VENUE Unknown venue %s"), *Args[0]);
	}));
}
