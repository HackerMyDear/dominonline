#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoPremiumTablePresentation.h"
#include "Domino3DPrototype.h"
#include "DominoBoardLayout.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace PremiumGameplayTest
{
UWorld* MakeWorld()
{
    const FString Name = TEXT("CafeGameplay_V2_PremiumGameplay_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    UPackage* Package = CreatePackage(*(TEXT("/Engine/Transient/") + Name));
    Package->SetFlags(RF_Transient);
    UWorld* World = NewObject<UWorld>(Package, *Name);
    World->WorldType = EWorldType::GamePreview;
    GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
    World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreatePhysicsScene(false).RequiresHitProxies(false).CreateNavigation(false)
        .CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
    return World;
}
void DropWorld(UWorld* World)
{
    World->CleanupWorld();
    GEngine->DestroyWorldContext(World);
    World->ReleasePhysicsScene();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPremiumGameplayFurniture, "Dominonline.PremiumGameplay.FurnitureAndTransitions",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FPremiumGameplayFurniture::RunTest(const FString&)
{
    UWorld* World = PremiumGameplayTest::MakeWorld();
    auto* Cafe = World->SpawnActor<ADominoCafeEnvironmentV2>();
    auto* Table = Cafe->GetPremiumTableVisual();
    TestTrue(TEXT("Actual menu table asset loads"), Table && Table->GetStaticMesh()
        && Table->GetStaticMesh()->GetPathName() == DominoPremiumTablePresentation::TableAsset);
    const FTransform Original = Table->GetRelativeTransform();
    UMaterialInterface* Wood = Table->GetMaterial(0);
    UMaterialInterface* Felt = Table->GetMaterial(1);
    TestTrue(TEXT("Premium walnut is bound"), Wood && Wood->GetPathName() == DominoPremiumTablePresentation::WalnutAsset);
    TestTrue(TEXT("Original emerald felt is bound"), Felt && Felt->GetPathName() == DominoPremiumTablePresentation::FeltAsset);
    for (bool bMenu : {true,false,true,false})
    {
        Cafe->SetFrontEndPresentation(bMenu);
        TArray<UStaticMeshComponent*> Chairs;
        Cafe->GetPremiumChairVisuals(Chairs);
        TestEqual(TEXT("Four premium physical seats exist in both modes"), Chairs.Num(), 4);
        for (int32 Slot=0;Slot<Chairs.Num();++Slot)
        {
            const auto* Chair = Chairs[Slot];
            TestTrue(TEXT("Premium chair is visible with the same imported mesh"), Chair->IsVisible() && Chair->GetStaticMesh()
                && Chair->GetStaticMesh()->GetPathName() == DominoPremiumTablePresentation::ChairAsset);
            TestTrue(TEXT("Chair placement follows physical presentation slot"),
                Chair->GetRelativeTransform().Equals(DominoPremiumTablePresentation::ChairTransform(Slot), .001f));
            const FVector Inward = -Chair->GetRelativeLocation().GetSafeNormal();
            TestTrue(TEXT("Imported +Y chair front points into the table"),
                FVector::DotProduct(Chair->GetRelativeRotation().RotateVector(FVector::YAxisVector), Inward) > .999f);
            TestTrue(TEXT("Furniture ignores visibility and camera sweeps"),
                Chair->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Ignore
                && Chair->GetCollisionResponseToChannel(ECC_WorldStatic)==ECR_Ignore);
        }
        TestTrue(TEXT("Visual table remains aligned and cannot block input"), Cafe->IsPremiumTableAligned() && Cafe->IsPremiumFurnitureCollisionSafe());
        TestTrue(TEXT("Mode transitions preserve table geometry and both materials"),
            Table->GetRelativeTransform().Equals(Original,.001f) && Table->GetMaterial(0)==Wood && Table->GetMaterial(1)==Felt);
        TArray<UStaticMeshComponent*> All;
        Cafe->GetComponents(All);
        for (const auto* Mesh : All)
            if (Mesh->GetName().StartsWith(TEXT("BlenderChair"))) TestFalse(TEXT("Legacy chair does not overlap premium chair"), Mesh->IsVisible());
    }
    PremiumGameplayTest::DropWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPremiumGameplayAlignment, "Dominonline.PremiumGameplay.PlacementAlignment",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FPremiumGameplayAlignment::RunTest(const FString&)
{
    UWorld* World = PremiumGameplayTest::MakeWorld();
    auto* Board = World->SpawnActor<ADominoBoardVisualizer>();
    const TArray<FDominoPublicBoardTile> Short = {{6,6,6,6,0,INDEX_NONE},{6,5,6,5,1,1}};
    FTransform Preview;
    int32 A=0,B=0;
    TestTrue(TEXT("Left playable endpoint retains its placement preview"), Board->GetPlacementPreview(Short,FDominoTile(3,6),0,Preview,A,B));
    const float TileHalfHeight = ADominoBoardVisualizer::GetV2ReadabilitySettings().TileHeight * .5f;
    TestTrue(TEXT("Left preview bottom stays on the existing felt plane"), FMath::IsNearlyEqual(Preview.GetLocation().Z-TileHalfHeight,74.9f,.001f));
    TestTrue(TEXT("Right playable endpoint retains its placement preview"), Board->GetPlacementPreview(Short,FDominoTile(5,4),1,Preview,A,B));
    TestTrue(TEXT("Right preview bottom stays on the existing felt plane"), FMath::IsNearlyEqual(Preview.GetLocation().Z-TileHalfHeight,74.9f,.001f));
    TArray<FDominoPublicBoardTile> Long = Short;
    for (int32 I=2;I<28;++I) Long.Add({6,5,6,5,I,I%2});
    TArray<FDominoBoardTileLayout> Layout;
    TestTrue(TEXT("Existing 28-tile presentation layout remains valid"),
        FDominoBoardLayout::Calculate(Long,Layout,ADominoBoardVisualizer::GetV2ReadabilitySettings()));
    const FVector2D FeltExtent(49.f*DominoTablePresentation::TableScale.X,49.f*DominoTablePresentation::TableScale.Y);
    for (const auto& Tile : Layout)
    {
        TestTrue(TEXT("Long-chain tile footprint stays within the actual shared felt"),
            FMath::Abs(Tile.Position.X)+Tile.HalfExtent.X<=FeltExtent.X+.01f
            && FMath::Abs(Tile.Position.Y)+Tile.HalfExtent.Y<=FeltExtent.Y+.01f);
    }
    PremiumGameplayTest::DropWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPremiumGameplayLighting, "Dominonline.PremiumGameplay.LightingScalability",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FPremiumGameplayLighting::RunTest(const FString&)
{
    UWorld* World = PremiumGameplayTest::MakeWorld();
    auto* Cafe = World->SpawnActor<ADominoCafeEnvironmentV2>();
    IConsoleVariable* Quality = IConsoleManager::Get().FindConsoleVariable(TEXT("domino.PremiumLightingQuality"));
    const int32 Previous = Quality->GetInt();
    for (int32 Profile : {0,1})
    {
        Quality->Set(Profile,ECVF_SetByCode);
        for (bool bMenu : {true,false})
        {
            Cafe->SetFrontEndPresentation(bMenu);
            TestEqual(TEXT("Shared exposure within quality profile prevents a dark gameplay lighting switch"),
                Cafe->CafeExposure->Settings.AutoExposureBias, DominoPremiumTablePresentation::ExposureBiasForQuality(Profile));
            TArray<UPointLightComponent*> Points;
            Cafe->GetComponents(Points);
            for (const auto* Light : Points)
            {
                const FString Name = Light->GetName();
                if (Name==TEXT("MobileTableFill") || Name==TEXT("MobileSeatedFill")
                    || Name==TEXT("MobileLeftWrapFill") || Name==TEXT("MobileRightWrapFill")
                    || Name==TEXT("MobileRearFill"))
                    TestEqual(TEXT("Mobile point-fill rig is available exclusively with low lighting quality"),Light->IsVisible(),Profile==0);
                TestFalse(TEXT("Point fills add no dynamic shadow casters"),Light->CastShadows);
            }
            TArray<URectLightComponent*> Rects;
            Cafe->GetComponents(Rects);
            for (const auto* Light : Rects) TestEqual(TEXT("Rect lights scale out at low quality"),Light->IsVisible(),Profile==1);
        }
    }
    Quality->Set(Previous,ECVF_SetByCode);
    PremiumGameplayTest::DropWorld(World);
    return true;
}
#endif
