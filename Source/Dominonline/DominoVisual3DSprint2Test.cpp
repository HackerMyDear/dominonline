#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Domino3DPrototype.h"
#include "DominoBoardLayout.h"
#include "DominoViewRig.h"
#include "DominoCharacterPresentation.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/MorphTarget.h"
#include "DominoCafeEnvironmentV2.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/Material.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "SceneView.h"
#include "UObject/Package.h"

namespace Visual3DSprint2
{
UWorld* MakeWorld()
{
    const FString Name=TEXT("CafeGameplay_V2_Visual3DSprint2_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    UPackage* Package=CreatePackage(*(TEXT("/Engine/Transient/")+Name));
    Package->SetFlags(RF_Transient);
    UWorld* World=NewObject<UWorld>(Package,*Name);
    World->WorldType=EWorldType::GamePreview;
    GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
    World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false)
        .ShouldSimulatePhysics(false).SetTransactional(false));
    return World;
}
void DropWorld(UWorld* World)
{
    World->CleanupWorld(); GEngine->DestroyWorldContext(World); World->ReleasePhysicsScene();
}
TArray<FDominoPublicBoardTile> Chain(int32 Side)
{
    TArray<FDominoPublicBoardTile> History={{6,6,6,6,0,INDEX_NONE}};
    for(int32 I=1;I<28;++I) History.Add({6,5,6,5,I,Side==2?I%2:Side});
    return History;
}
FMatrix Projection(FMinimalViewInfo View,FIntPoint Size)
{
    FSceneViewProjectionData Data;
    const FIntRect Rect(0,0,Size.X,Size.Y);
    Data.SetViewRectangle(Rect); Data.ViewOrigin=View.Location;
    Data.ViewRotationMatrix=FInverseRotationMatrix(View.Rotation)*FMatrix(
        FPlane(0,0,1,0),FPlane(1,0,0,0),FPlane(0,1,0,0),FPlane(0,0,0,1));
    FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle(View,
        Size.Y>Size.X?AspectRatio_MaintainYFOV:AspectRatio_MaintainXFOV,Rect,Data);
    return Data.ComputeViewProjectionMatrix();
}
}

// Catches a camera that fits the felt/world but clips enlarged tiles behind
// viewport edges or the top 160 / bottom 200 design-pixel HUD reservations.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVisual3DSafeChainTest,
    "Dominonline.Visual3D.Sprint2.WholeChainSafeViewport",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoVisual3DSafeChainTest::RunTest(const FString&)
{
    using namespace Visual3DSprint2;
    UWorld* World=MakeWorld();
    auto* Board=World->SpawnActor<ADominoBoardVisualizer>();
    auto* Rig=World->SpawnActor<ADominoViewRig>();Rig->DispatchBeginPlay();
    const auto Settings=ADominoBoardVisualizer::GetV2ReadabilitySettings();
    for(const FIntPoint Size:{FIntPoint(720,1070),FIntPoint(1280,720),FIntPoint(2000,920)})
    for(int32 Side:{0,1,2})
    {
        const auto History=Chain(Side);Board->SetPresentationHistory(&History,false);
        TArray<FDominoBoardTileLayout> Layout;
        if(!TestTrue(TEXT("28-tile fixture fits the physical felt"),FDominoBoardLayout::Calculate(History,Layout,Settings)))continue;
        Rig->SetPresentationViewport(Size);Rig->CompleteCameraBlendForTest();
        FMinimalViewInfo View;Rig->CalcCamera(0,View);
        const FMatrix Matrix=Projection(View,Size);
        // Literal reference HUD canvases, independent of the fitting code.
        const float DesignHeight=Size.X==720?1070.f:Size.X==2000?800.f:720.f;
        const float Top=160.f/DesignHeight*Size.Y,Bottom=(1.f-200.f/DesignHeight)*Size.Y;
        bool bSafe=true;
        FBox2D Screen(ForceInit);
        for(const auto& Tile:Layout)for(int32 Corner=0;Corner<8;++Corner)
        {
            const FVector Point=Board->GetActorTransform().TransformPosition(Tile.Position+FVector(
                (Corner&1)?Tile.HalfExtent.X:-Tile.HalfExtent.X,
                (Corner&2)?Tile.HalfExtent.Y:-Tile.HalfExtent.Y,(Corner&4)?76.f:74.9f));
            FVector2D Pixel;
            const bool bFront=FSceneView::ProjectWorldToScreen(Point,FIntRect(0,0,Size.X,Size.Y),Matrix,Pixel);
            Screen+=Pixel;
            const float SideMargin=Size.X==720?48.f:12.f;
            bSafe &= bFront && Pixel.X>=SideMargin && Pixel.X<=Size.X-SideMargin && Pixel.Y>=Top && Pixel.Y<=Bottom;
        }
        TestTrue(*FString::Printf(TEXT("28 tiles stay inside HUD-safe %dx%d, side=%d; screen=%s..%s"),
            Size.X,Size.Y,Side,*Screen.Min.ToString(),*Screen.Max.ToString()),bSafe);
    }
    DropWorld(World);return true;
}

// Catches a seated camera pulled so far back that a full chain is a narrow
// stripe, or zoomed so far forward that side/across heads leave the frame.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVisual3DSeatedCoverageTest,
    "Dominonline.Visual3D.Sprint2.SeatedChainCoverage",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoVisual3DSeatedCoverageTest::RunTest(const FString&)
{
    using namespace Visual3DSprint2;
    UWorld* World=MakeWorld();auto* Rig=World->SpawnActor<ADominoViewRig>();Rig->DispatchBeginPlay();
    Rig->ApplyViewMode(EDominoViewMode::ImmersiveSeated);
    for(const FIntPoint Size:{FIntPoint(1280,720),FIntPoint(2000,920)})
    {
        Rig->SetPresentationViewport(Size);Rig->CompleteCameraBlendForTest();
        FMinimalViewInfo View;Rig->CalcCamera(0,View);const FMatrix Matrix=Projection(View,Size);
        FVector2D Left,Right;
        FSceneView::ProjectWorldToScreen(FVector(0,-52,76),FIntRect(0,0,Size.X,Size.Y),Matrix,Left);
        FSceneView::ProjectWorldToScreen(FVector(0,52,76),FIntRect(0,0,Size.X,Size.Y),Matrix,Right);
        const float Coverage=FMath::Abs(Right.X-Left.X)/Size.X;
        AddInfo(FString::Printf(TEXT("Seated %dx%d chain width fraction %.3f"),Size.X,Size.Y,Coverage));
        TestTrue(TEXT("Chain occupies at least 31% of 16:9 and 35% of wide phone width"),Coverage>=(Size.X==1280?.31f:.35f));
        // Seated root is Z45; the standing-source head is lowered 98cm.
        for(const FVector Head:{FVector(0,-102,115),FVector(86,0,115),FVector(0,102,115)})
        {
            FVector2D Pixel;const bool bFront=FSceneView::ProjectWorldToScreen(Head,FIntRect(0,0,Size.X,Size.Y),Matrix,Pixel);
            TestTrue(TEXT("All three opponent heads remain in frame"),bFront && Pixel.X>12 && Pixel.X<Size.X-12 && Pixel.Y>12 && Pixel.Y<Size.Y-12);
        }
    }
    DropWorld(World);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVisual3DFacialReactionTest,
    "Dominonline.Visual3D.Sprint2.FacialReactions",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoVisual3DFacialReactionTest::RunTest(const FString&)
{
    using namespace Visual3DSprint2;
    UWorld* World=MakeWorld();
    for(const EDominoCharacterRole Role:{EDominoCharacterRole::Left,EDominoCharacterRole::Across,EDominoCharacterRole::Right})
    {
        auto* Character=World->SpawnActor<ADominoCharacterPresentation>();
        Character->SetPresentationRole(Role,1);Character->DispatchBeginPlay();
        auto* Mesh=Character->FindComponentByClass<USkeletalMeshComponent>();
        if(!TestNotNull(TEXT("Visible opponent has a skeletal mesh"),Mesh))continue;
        auto* Asset=Mesh->GetSkeletalMeshAsset();
        for(const auto& Slot:Asset->GetMaterials())
            if(Slot.MaterialSlotName==TEXT("M_Stage5_Skin") || Slot.MaterialSlotName==TEXT("M_Stage5_Hair"))
                TestTrue(TEXT("Morph sections persist their material usage for cooked builds"),Slot.MaterialInterface && Slot.MaterialInterface->GetMaterial()->GetUsageByFlag(MATUSAGE_MorphTargets));
        for(const FName Name:{FName(TEXT("V3D_Think")),FName(TEXT("V3D_Joy")),FName(TEXT("V3D_Disappointed"))})
            if(auto* Morph=Asset->FindMorphTarget(Name))
            {
                TestTrue(TEXT("Expressions survive both authored LODs"),Morph->HasDataForLOD(0) && Morph->HasDataForLOD(1));
            }
            else TestNotNull(*FString::Printf(TEXT("%s carries %s facial geometry"),*Asset->GetName(),*Name.ToString()),Morph);
        Character->UpdateState(true,true);Character->Tick(.3f);
        TestTrue(TEXT("Active public turn blends into thinking face"),Mesh->GetMorphTarget(TEXT("V3D_Think"))>.1f);
        Character->TriggerResultReaction(true);Character->Tick(.3f);
        TestTrue(TEXT("Win blends into joy face"),Mesh->GetMorphTarget(TEXT("V3D_Joy"))>.1f);
        Character->TriggerResultReaction(false);Character->Tick(.3f);
        TestTrue(TEXT("Loss blends into disappointed face"),Mesh->GetMorphTarget(TEXT("V3D_Disappointed"))>.1f);
        Character->UpdateState(true,false);Character->Tick(2.f);Character->Tick(1.f);
        TestTrue(TEXT("Finished reaction settles back to neutral face"),
            Mesh->GetMorphTarget(TEXT("V3D_Think"))<.01f && Mesh->GetMorphTarget(TEXT("V3D_Joy"))<.01f && Mesh->GetMorphTarget(TEXT("V3D_Disappointed"))<.01f);
        Character->Destroy();
    }
    DropWorld(World);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVisual3DFitNavigationTest,
    "Dominonline.Visual3D.Sprint2.FittedNavigationContinuity",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoVisual3DFitNavigationTest::RunTest(const FString&)
{
    using namespace Visual3DSprint2;
    UWorld* World=MakeWorld();auto* Board=World->SpawnActor<ADominoBoardVisualizer>();
    const auto History=Chain(0);Board->SetPresentationHistory(&History,false);
    auto* Rig=World->SpawnActor<ADominoViewRig>();Rig->DispatchBeginPlay();Rig->SetPresentationViewport({720,1070});
    const FVector Pivot(0,0,75.8f);
    FMinimalViewInfo Before,After;Rig->CalcCamera(0,Before);
    Rig->ZoomCamera(1.001f);Rig->CalcCamera(0,After);
    TestTrue(TEXT("Tiny zoom-out starts from the fitted view without a jump"),FVector::Distance(Before.Location,After.Location)<2.f);
    TestTrue(TEXT("Zoom-out moves away from the board, not toward it"),FVector::Distance(After.Location,Pivot)>FVector::Distance(Before.Location,Pivot));
    Rig->ResetNavigation();Rig->CompleteCameraBlendForTest();Rig->CalcCamera(0,Before);
    Rig->ZoomCamera(.999f);Rig->CalcCamera(0,After);
    TestTrue(TEXT("Tiny zoom-in starts from the fitted view without a jump"),FVector::Distance(Before.Location,After.Location)<2.f);
    TestTrue(TEXT("Zoom-in moves closer to the board"),FVector::Distance(After.Location,Pivot)<FVector::Distance(Before.Location,Pivot));
    Rig->ResetNavigation();Rig->CompleteCameraBlendForTest();Rig->CalcCamera(0,Before);
    Rig->PanCamera(FVector2D(1,0));Rig->CalcCamera(0,After);
    TestTrue(TEXT("First one-pixel pan keeps fitted distance and lens"),
        FVector::Distance(Before.Location,After.Location)<1.f && FMath::IsNearlyEqual(Before.FOV,After.FOV,.01f));
    DropWorld(World);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoVisual3DSidePropsTest,
    "Dominonline.Visual3D.Sprint2.SidePropsClearTouchRack",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoVisual3DSidePropsTest::RunTest(const FString&)
{
    using namespace Visual3DSprint2;
    UWorld* World=MakeWorld();auto* Cafe=World->SpawnActor<ADominoCafeEnvironmentV2>();Cafe->SetFrontEndPresentation(false);
    auto* Rig=World->SpawnActor<ADominoViewRig>();Rig->DispatchBeginPlay();Rig->ApplyViewMode(EDominoViewMode::ImmersiveSeated);
    for(const FIntPoint Size:{FIntPoint(1280,720),FIntPoint(854,480)})for(float Yaw:{-24.f,24.f})
    {
        Rig->SetPresentationViewport(Size);Rig->SetCameraOrbitYaw(Yaw);Rig->CompleteCameraBlendForTest();
        FMinimalViewInfo View;Rig->CalcCamera(0,View);const FMatrix Matrix=Projection(View,Size);
        const float Scale=float(Size.X)/1280.f;
        const FBox2D Hand(FVector2D(348.f,536.f)*Scale,FVector2D(932.f,704.f)*Scale);
        TArray<UStaticMeshComponent*> Props;Cafe->GetComponents(Props);
        for(auto* Prop:Props)if(Prop->IsVisible() && (Prop->GetName().EndsWith(TEXT("_Armudu")) || Prop->GetName()==TEXT("LocalSugarDish")))
        {
            const FBox Bounds=Prop->CalcBounds(Prop->GetComponentTransform()).GetBox();FBox2D Screen(ForceInit);
            for(int32 I=0;I<8;++I)
            {
                const FVector P((I&1)?Bounds.Max.X:Bounds.Min.X,(I&2)?Bounds.Max.Y:Bounds.Min.Y,(I&4)?Bounds.Max.Z:Bounds.Min.Z);
                FVector2D Pixel;if(FSceneView::ProjectWorldToScreen(P,FIntRect(0,0,Size.X,Size.Y),Matrix,Pixel))Screen+=Pixel;
            }
            TestTrue(*FString::Printf(TEXT("%s stays outside touch rack at yaw%.0f %dx%d"),*Prop->GetName(),Yaw,Size.X,Size.Y),!Screen.bIsValid || !Screen.Intersect(Hand));
        }
    }
    DropWorld(World);return true;
}
#endif
