// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "Domino3DPrototype.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

namespace DominoPackPresentationTest
{
	struct FMaterialSnapshot
	{
		TMap<FName, UTexture*> Textures;
		TMap<FName, FLinearColor> Vectors;
	};

	FMaterialSnapshot CaptureMaterial(UMaterialInterface* Material)
	{
		FMaterialSnapshot Result;
		if (!Material) return Result;
		TArray<FMaterialParameterInfo> Parameters;
		TArray<FGuid> Ids;
		Material->GetAllTextureParameterInfo(Parameters, Ids);
		for (const FMaterialParameterInfo& Parameter : Parameters)
		{
			UTexture* Texture = nullptr;
			if (Material->GetTextureParameterValue(Parameter, Texture))
			{
				Result.Textures.Add(Parameter.Name, Texture);
			}
		}
		Parameters.Reset();
		Ids.Reset();
		Material->GetAllVectorParameterInfo(Parameters, Ids);
		for (const FMaterialParameterInfo& Parameter : Parameters)
		{
			FLinearColor Value;
			if (Material->GetVectorParameterValue(Parameter, Value))
			{
				Result.Vectors.Add(Parameter.Name, Value);
			}
		}
		return Result;
	}

	bool HasDifferentTint(const FMaterialSnapshot& Before, const FMaterialSnapshot& After)
	{
		for (const TPair<FName, FLinearColor>& Parameter : Before.Vectors)
		{
			const FLinearColor* Value = After.Vectors.Find(Parameter.Key);
			if (Value && !Value->Equals(Parameter.Value, .001f)) return true;
		}
		return false;
	}

	bool HasSameTint(const FMaterialSnapshot& Before, const FMaterialSnapshot& After)
	{
		if (Before.Vectors.Num() != After.Vectors.Num()) return false;
		for (const TPair<FName, FLinearColor>& Parameter : Before.Vectors)
		{
			const FLinearColor* Value = After.Vectors.Find(Parameter.Key);
			if (!Value || !Value->Equals(Parameter.Value, .001f)) return false;
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoPackPresentationTest,
	"Dominonline.CafeV2.DominoPackPresentation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoPackPresentationTest::RunTest(const FString& Parameters)
{
	using namespace DominoPackPresentationTest;
	int32 ImportedCount = 0;
	for (int32 Left = 0; Left <= 6; ++Left)
	{
		for (int32 Right = Left; Right <= 6; ++Right)
		{
			const FString AssetPath = FString::Printf(
				TEXT("/Game/Art/V2/Domino/PackRev1/SM_Domino_%d%d.SM_Domino_%d%d"),
				Left, Right, Left, Right);
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *AssetPath);
			if (!TestNotNull(FString::Printf(TEXT("Authored %d|%d mesh is cooked and loadable"), Left, Right), Mesh))
			{
				continue;
			}
			++ImportedCount;
			const FBox Bounds = Mesh->GetBoundingBox();
			TestTrue(FString::Printf(TEXT("Authored %d|%d retains the V2 footprint"), Left, Right),
				Bounds.GetSize().Equals(FVector(5.f, 2.5f, .9f), .02f));
			TestTrue(FString::Printf(TEXT("Authored %d|%d pivot is centered"), Left, Right),
				Bounds.GetCenter().IsNearlyZero(.02f));
#if WITH_EDITOR
			TestTrue(TEXT("Palette mesh retains its authored UV channel"), Mesh->GetNumUVChannels(0) >= 1);
#endif
			TestEqual(TEXT("Palette mesh has one material slot"), Mesh->GetStaticMaterials().Num(), 1);
			TestNotNull(TEXT("Palette mesh material is assigned"), Mesh->GetMaterial(0));
		}
	}
	TestEqual(TEXT("The complete double-six pack has 28 unique faces"), ImportedCount, 28);

	// Presentation chooses V2 by the map package name, not the world object name.
	UPackage* Package = CreatePackage(TEXT("/Engine/Transient/CafeGameplay_V2_PackTest"));
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("DominoPackPresentation_V2"), Package);
	if (!TestNotNull(TEXT("V2 pack validation world initializes"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	FURL URL;
	World->InitializeActorsForPlay(URL);
	World->BeginPlay();

	ADominoTileActor* Tile = World->SpawnActor<ADominoTileActor>();
	if (!TestNotNull(TEXT("V2 tile actor spawns"), Tile)
		|| !TestNotNull(TEXT("Authored face component exists"), Tile->PackFaceMesh.Get()))
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		return false;
	}
	// This isolated world has no GameMode to dispatch actor BeginPlay.
	if (!Tile->HasActorBegunPlay()) Tile->DispatchBeginPlay();
	TestTrue(TEXT("V2 gameplay activates the imported pack"), Tile->IsUsingPackTileAsset());
	Tile->HandIndex = 4;
	Tile->SetActorTransform(FTransform(FRotator(0.f, 37.f, 0.f),
		FVector(123.f, 21.f, 9.f), FVector(1.2f, 1.2f, 1.f)));
	const FTransform OriginalTransform = Tile->GetActorTransform();
	for (int32 Left = 0; Left <= 6; ++Left)
	{
		for (int32 Right = 0; Right <= 6; ++Right)
		{
			Tile->SetPips(Left, Right);
			const int32 Low = FMath::Min(Left, Right);
			const int32 High = FMath::Max(Left, Right);
			const FString ExpectedPath = FString::Printf(
				TEXT("/Game/Art/V2/Domino/PackRev1/SM_Domino_%d%d.SM_Domino_%d%d"),
				Low, High, Low, High);
			UStaticMesh* Face = Tile->PackFaceMesh->GetStaticMesh();
			if (TestNotNull(FString::Printf(TEXT("Ordered %d|%d has an authored face"), Left, Right), Face))
			{
				TestEqual(TEXT("Ordered values select their canonical authored mesh"), Face->GetPathName(), ExpectedPath);
			}
			const float ExpectedYaw = Left > Right ? 180.f : 0.f;
			TestTrue(TEXT("Reversed values rotate only the authored face"), FMath::IsNearlyZero(
				FMath::FindDeltaAngleDegrees(Tile->PackFaceMesh->GetRelativeRotation().Yaw, ExpectedYaw), .01f));
			TestTrue(TEXT("Authored face remains flat with its face axis up"),
				FMath::IsNearlyZero(Tile->PackFaceMesh->GetRelativeRotation().Pitch, .01f)
				&& FMath::IsNearlyZero(Tile->PackFaceMesh->GetRelativeRotation().Roll, .01f));
			TestTrue(TEXT("Face swaps preserve the layout and hand transform"),
				Tile->GetActorTransform().Equals(OriginalTransform, .001f));
			TestEqual(TEXT("Face swaps preserve private hand identity"), Tile->HandIndex, 4);
			TestTrue(TEXT("Authored face is visible"), Tile->PackFaceMesh->IsVisible());
			TestFalse(TEXT("Layout root body is not rendered over the authored face"), Tile->TileMesh->IsVisible());
			TestFalse(TEXT("Procedural divider does not duplicate the authored divider"), Tile->CenterDivider->IsVisible());
			for (UStaticMeshComponent* Pip : Tile->PipMeshes)
			{
				TestFalse(TEXT("Procedural marks do not duplicate authored pips"), Pip && Pip->IsVisible());
			}
		}
	}

	Tile->SetPips(3, 5);
	UStaticMesh* CanonicalFace = Tile->PackFaceMesh->GetStaticMesh();
	const FMaterialSnapshot Unselected = CaptureMaterial(Tile->PackFaceMesh->GetMaterial(0));
	bool bHasPalette = false;
	for (const TPair<FName, UTexture*>& Texture : Unselected.Textures) bHasPalette |= Texture.Value != nullptr;
	TestTrue(TEXT("Authored face material samples the imported palette"), bHasPalette);
	Tile->SetSelected(true);
	const FTransform SelectedTransform = Tile->GetActorTransform();
	const FMaterialSnapshot Selected = CaptureMaterial(Tile->PackFaceMesh->GetMaterial(0));
	TestTrue(TEXT("Selection changes the authored face tint"), HasDifferentTint(Unselected, Selected));
	for (const TPair<FName, UTexture*>& Texture : Unselected.Textures)
	{
		UTexture* const* SelectedTexture = Selected.Textures.Find(Texture.Key);
		TestTrue(TEXT("Selection preserves the authored black/white palette texture"),
			SelectedTexture && *SelectedTexture == Texture.Value);
	}
	Tile->SetSelected(true);
	TestTrue(TEXT("Repeated selection does not accumulate tile lift"),
		Tile->GetActorTransform().Equals(SelectedTransform, .001f));
	Tile->SetPips(5, 3);
	Tile->SetPips(5, 3);
	TestTrue(TEXT("Reversed values reuse the canonical face mesh"), Tile->PackFaceMesh->GetStaticMesh() == CanonicalFace);
	TestTrue(TEXT("Repeated face swaps preserve selection and its transform"), Tile->bIsSelected
		&& Tile->GetActorTransform().Equals(SelectedTransform, .001f));
	TestTrue(TEXT("Face swaps retain selected tint"),
		HasSameTint(Selected, CaptureMaterial(Tile->PackFaceMesh->GetMaterial(0))));
	Tile->SetSelected(false);
	Tile->SetSelected(false);
	TestTrue(TEXT("Deselect restores the original transform without drift"),
		Tile->GetActorTransform().Equals(OriginalTransform, .001f));
	TestTrue(TEXT("Deselect restores the original authored tint"),
		HasSameTint(Unselected, CaptureMaterial(Tile->PackFaceMesh->GetMaterial(0))));
	TestEqual(TEXT("Authored face does not introduce collision over the layout root"),
		Tile->PackFaceMesh->GetCollisionEnabled(), ECollisionEnabled::NoCollision);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
