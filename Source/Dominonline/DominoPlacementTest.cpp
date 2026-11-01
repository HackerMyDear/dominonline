#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoPlacementWidget.h"
#include "DominoTablePresentation.h"
#include "Domino3DPrototype.h"
#include "DominoTile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoPlacementTouchTest, "Dominonline.CafeV2.TablePlacementTouch",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoPlacementTouchTest::RunTest(const FString&)
{
    FDominoPlacementTarget Left,Right;
    Left.Side=0; Left.Center=FVector2D(400,300);
    Right.Side=1; Right.Center=FVector2D(460,300);
    const TArray<FDominoPlacementTarget> Both{Left,Right};
    TestEqual(TEXT("Touch near left goes left"),UDominoPlacementWidget::FindNearestSide(Both,{410,305}),0);
    TestEqual(TEXT("Overlapping touch areas choose nearest right"),UDominoPlacementWidget::FindNearestSide(Both,{440,300}),1);
    TestEqual(TEXT("Off-table tap does nothing"),UDominoPlacementWidget::FindNearestSide(Both,{800,300}),INDEX_NONE);
    TestEqual(TEXT("No legal destination does nothing"),UDominoPlacementWidget::FindNearestSide({},{400,300}),INDEX_NONE);
    TestEqual(TEXT("Only legal end is actionable"),UDominoPlacementWidget::FindNearestSide({Left},{460,300}),INDEX_NONE);
    TestTrue(TEXT("All four seats have identical edge clearance"),FMath::IsNearlyEqual(
        DominoTablePresentation::SeatX-56.f*DominoTablePresentation::TableScale.X,
        DominoTablePresentation::SeatY-56.f*DominoTablePresentation::TableScale.Y, .0001f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoPlacementPreviewTest, "Dominonline.CafeV2.TablePlacementPreview",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoPlacementPreviewTest::RunTest(const FString&)
{
    UPackage* Package=CreatePackage(TEXT("/Engine/Transient/CafeGameplay_V2_PlacementTest"));
    UWorld* World=NewObject<UWorld>(Package,TEXT("CafeGameplay_V2_PlacementTest"));
    World->WorldType=EWorldType::GamePreview;
    World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false));
    GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
    ADominoBoardVisualizer* Board=World->SpawnActor<ADominoBoardVisualizer>();
    Board->SetActorTransform(FTransform(FRotator(0,37,0),FVector(20,-12,9)));
    const TArray<FDominoPublicBoardTile> History{{6,6,6,6,0,INDEX_NONE},{6,3,6,3,1,1}};
    const auto Original=History;
    FTransform Preview,Confirmed; int32 A=0,B=0,C=0,D=0,Sequence=0;
    TestFalse(TEXT("Unmatched tile has no destination"),Board->GetPlacementPreview(History,FDominoTile(4,2),1,Preview,A,B));
    for(int32 Side=0;Side<2;++Side)
    {
        const FDominoTile Tile(Side==0?6:3,2);
        TestTrue(TEXT("Legal endpoint has a preview"),Board->GetPlacementPreview(History,Tile,Side,Preview,A,B));
        auto Future=History;
        if(Side==0) Future.Insert({6,2,2,6,2,0},0); else Future.Add({3,2,3,2,2,1});
        TestTrue(TEXT("Confirmed move renders"),Board->GetLatestTilePresentation(Future,Confirmed,C,D,Sequence));
        TestTrue(TEXT("Tap destination matches confirmed rotated world transform"),Preview.Equals(Confirmed,.001f));
        TestEqual(TEXT("Preview pip orientation matches confirmed negative half"),A,C);
        TestEqual(TEXT("Preview pip orientation matches confirmed positive half"),B,D);
    }
    TestTrue(TEXT("Preview never mutates public history"),History==Original);
    TestTrue(TEXT("Double opening has a destination"),Board->GetPlacementPreview({},FDominoTile(5,5),0,Preview,A,B));
    TestFalse(TEXT("Invalid direction rejected"),Board->GetPlacementPreview(History,FDominoTile(6,2),2,Preview,A,B));
    GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
    return true;
}
#endif
