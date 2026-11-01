#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Domino3DPrototype.h"
#include "DominoBoardLayout.h"
#include "DominoViewRig.h"
#include "DominoCharacterPresentation.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "UObject/Package.h"

namespace Visual3DTest
{
UWorld* MakeWorld()
{
    const FString Name=TEXT("CafeGameplay_V2_Visual3D_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    UPackage* Package=CreatePackage(*(TEXT("/Engine/Transient/")+Name));
    Package->SetFlags(RF_Transient);
    UWorld* World=NewObject<UWorld>(Package,*Name);
    World->WorldType=EWorldType::GamePreview;
    GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
    World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false)
        .ShouldSimulatePhysics(false).SetTransactional(false));
    return World;
}
void DropWorld(UWorld* World)
{
    World->CleanupWorld();
    GEngine->DestroyWorldContext(World);
    World->ReleasePhysicsScene();
}
}

// A one-sided chain exposed the opening-tile anchoring bug. Check its physical
// bounds, not the location of a particular logical tile or an exact art scale.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVisual3DCenteredChainTest,
    "Dominonline.Visual3D.CenteredChain",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVisual3DCenteredChainTest::RunTest(const FString&)
{
    const auto Settings = ADominoBoardVisualizer::GetV2ReadabilitySettings();
    FRandomStream Random(7183);
    for (int32 Run = 0; Run < 100; ++Run)
    for (int32 Side = 0; Side < 3; ++Side)
    for (int32 Count : {1, 7, 18, 28})
    {
        TArray<FDominoPublicBoardTile> History;
        History.Add({6,6,6,6,0,INDEX_NONE});
        for (int32 I=1; I<Count; ++I)
        {
            const int32 Pip = Run == 0 ? 5 : Run == 1 ? 6 : Random.RandRange(5,6);
            History.Add({6,Pip,6,Pip,I,Side == 2 ? I%2 : Side});
        }
        TArray<FDominoBoardTileLayout> Layout;
        if (!TestTrue(TEXT("All 28 tiles fit even with one-sided/double-heavy growth"),
            FDominoBoardLayout::Calculate(History,Layout,Settings))) return false;
        FBox Bounds(ForceInit);
        for (int32 I=0; I<Layout.Num(); ++I)
        {
            const auto& Tile = Layout[I];
            const FVector Extent(Tile.HalfExtent,0);
            Bounds += Tile.Position-Extent; Bounds += Tile.Position+Extent;
            TestTrue(TEXT("Tile stays within the felt and outside the racks"),
                FMath::Abs(Tile.Position.X)+Tile.HalfExtent.X <= 43.f &&
                FMath::Abs(Tile.Position.Y)+Tile.HalfExtent.Y <= 56.f);
            for (int32 J=0; J<I; ++J)
                TestFalse(TEXT("Readable tiles never overlap"),FDominoBoardLayout::Overlaps(Tile,Layout[J]));
        }
        if (!TestTrue(TEXT("Whole chain bounds remain centered on the felt"),
            FVector2D(Bounds.GetCenter().X,Bounds.GetCenter().Y).IsNearlyZero(.01f))) return false;
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVisual3DWideSeatedTest,
    "Dominonline.Visual3D.WideSeatedCamera",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVisual3DWideSeatedTest::RunTest(const FString&)
{
    UWorld* World=Visual3DTest::MakeWorld();
    ADominoViewRig* Rig=World->SpawnActor<ADominoViewRig>();
    Rig->DispatchBeginPlay();
    Rig->SetPresentationViewport({1600,900});
    const float DesktopFOV=Rig->ImmersiveCamera->FieldOfView;
    const FVector DesktopLocation=Rig->ImmersiveLookPivot->GetRelativeLocation();
    TestTrue(TEXT("16:9 seated FOV remains comfortable"),DesktopFOV>=80.f && DesktopFOV<=100.f);
    Rig->SetPresentationViewport({2000,920});
    // Maintain a useful vertical frame on phones while increasing table pixel
    // coverage. A fixed 100 degree FOV leaves too much room at these aspects.
    const float PhoneFOV=Rig->ImmersiveCamera->FieldOfView;
    TestTrue(TEXT("Wide phone brings the table closer in the frame"),PhoneFOV < 96.f && PhoneFOV > 80.f);
    Rig->SetPresentationViewport({2400,1080});
    TestTrue(TEXT("Wider phone remains within the composed seated FOV"),Rig->ImmersiveCamera->FieldOfView >= 80.f);
    Rig->SetPresentationViewport({1600,900});
    TestEqual(TEXT("Landscape resize restores desktop FOV"),Rig->ImmersiveCamera->FieldOfView,DesktopFOV);
    TestTrue(TEXT("Landscape resize restores desktop seat"),Rig->ImmersiveLookPivot->GetRelativeLocation().Equals(DesktopLocation,.001f));
    Rig->SetPresentationViewport({720,1560});
    TestTrue(TEXT("Portrait keeps the existing portrait framing"),Rig->ImmersiveCamera->FieldOfView < 81.f);
    Visual3DTest::DropWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVisual3DContactTest,
    "Dominonline.Visual3D.ContactAndPublicRacks",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVisual3DContactTest::RunTest(const FString&)
{
    UWorld* World=Visual3DTest::MakeWorld();
    auto* Tile=World->SpawnActor<ADominoTileActor>();
    Tile->DispatchBeginPlay();
    Tile->SetOnTableSurface();
    TArray<UStaticMeshComponent*> Parts;
    Tile->GetComponents(Parts);
    auto* const* Contact=Parts.FindByPredicate([](const UStaticMeshComponent* Part){return Part->GetFName()==TEXT("BoardContact");});
    if (TestTrue(TEXT("Placed tile has its contact lobe"), Contact!=nullptr))
    {
        TestTrue(TEXT("Contact lobe renders on a placed tile"),(*Contact)->IsVisible());
        TestTrue(TEXT("Contact lobe does not block interaction"),(*Contact)->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        TestTrue(TEXT("Contact stays just above the felt beneath the tile"),(*Contact)->GetRelativeLocation().Z>-.45f && (*Contact)->GetRelativeLocation().Z<-.40f);
        Tile->SetAsHandTile();
        TestFalse(TEXT("A lifted hand tile does not carry a floating shadow plane"),(*Contact)->IsVisible());
    }
    auto* Character=World->SpawnActor<ADominoCharacterPresentation>();
    Character->DispatchBeginPlay();
    Character->SetPublicHandCount(7);
    auto* Racks=Character->FindComponentByClass<UInstancedStaticMeshComponent>();
    if(TestNotNull(TEXT("Opponent uses one public rack component"),Racks))
    {
        TestEqual(TEXT("Seven public tiles without private pip data"),Racks->GetInstanceCount(),7);
        TestTrue(TEXT("Rack backs load the two-tone presentation material"),Racks->GetMaterial(0)
            && Racks->GetMaterial(0)->GetName()==TEXT("M_V3D_TileBack"));
        Character->SetPublicHandCount(2);
        TestEqual(TEXT("Public count reduction removes the excess backs"),Racks->GetInstanceCount(),2);
        Character->SetPublicHandCount(0);
        TestEqual(TEXT("Empty hand clears all backs"),Racks->GetInstanceCount(),0);
    }
    Visual3DTest::DropWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVisual3DPreviewJoinTest,
    "Dominonline.Visual3D.PreviewJoinsDisplayedChain",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoVisual3DPreviewJoinTest::RunTest(const FString&)
{
    UWorld* World=Visual3DTest::MakeWorld();
    auto* Board=World->SpawnActor<ADominoBoardVisualizer>();
    Board->SetActorTransform(FTransform(FRotator(0,37,0),FVector(20,-12,9)));
    const TArray<FDominoPublicBoardTile> History={{6,6,6,6,0,INDEX_NONE}};
    TArray<FDominoBoardTileLayout> Current;
    const auto Settings=ADominoBoardVisualizer::GetV2ReadabilitySettings();
    TestTrue(TEXT("Current opening has a displayed layout"),FDominoBoardLayout::Calculate(History,Current,Settings));
    for(int32 Side : {0,1})
    {
        FTransform Preview,Landing;
        int32 A=0,B=0,C=0,D=0,Sequence=0;
        TestTrue(TEXT("Legal endpoint offers a preview"),Board->GetPlacementPreview(History,FDominoTile(6,5),Side,Preview,A,B));
        FDominoBoardTileLayout Ghost;
        Ghost.Position=Board->GetActorTransform().InverseTransformPosition(Preview.GetLocation());
        Ghost.HalfExtent=FVector2D(Settings.TileWidth*.5f,Settings.TileLength*.5f);
        TestFalse(TEXT("Preview never intersects the currently visible opening"),FDominoBoardLayout::Overlaps(Current[0],Ghost));
        auto Future=History;
        if(Side==0)Future.Insert({6,5,5,6,1,0},0);else Future.Add({6,5,6,5,1,1});
        TestTrue(TEXT("Confirmed landing remains available"),Board->GetLatestTilePresentation(Future,Landing,C,D,Sequence));
        TestTrue(TEXT("The hand lands on the advertised preview before the chain recenters"),Preview.Equals(Landing,.001f));
    }
    Visual3DTest::DropWorld(World);
    return true;
}
#endif
