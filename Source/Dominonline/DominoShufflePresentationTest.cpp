// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
#include "DominoShufflePresentation.h"
#include "DominoPresentationTiming.h"
#include "Domino3DPrototype.h"
#include "DominoBoardLayout.h"
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoShuffleSelectionTest, "Dominonline.CafeV2.ShuffleLosingTeam",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoShuffleSelectionTest::RunTest(const FString& Parameters)
{
    TArray<bool> Available = {true,true,true,true};
    TestEqual(TEXT("Team A loses -> seat 2"), ADominoShufflePresentation::ChooseLoserSeat(1, Available, INDEX_NONE), 2);
    TestEqual(TEXT("Next Team A loss alternates to seat 0"), ADominoShufflePresentation::ChooseLoserSeat(1, Available, 2), 0);
    TestEqual(TEXT("Team B loses -> seat 1"), ADominoShufflePresentation::ChooseLoserSeat(0, Available, INDEX_NONE), 1);
    TestEqual(TEXT("Next Team B loss alternates to seat 3"), ADominoShufflePresentation::ChooseLoserSeat(0, Available, 1), 3);
    Available[0] = false;
    TestEqual(TEXT("Disconnected member uses available losing teammate"), ADominoShufflePresentation::ChooseLoserSeat(1, Available, 2), 2);
    Available[2] = false;
    TestEqual(TEXT("No available loser never chooses a winning-team player"), ADominoShufflePresentation::ChooseLoserSeat(1, Available, 2), INDEX_NONE);
    TestEqual(TEXT("Tie never invents a loser"), ADominoShufflePresentation::ChooseLoserSeat(INDEX_NONE, Available, 1), INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoShuffleFlowTest, "Dominonline.CafeV2.ShufflePresentationFlow",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoShuffleFlowTest::RunTest(const FString& Parameters)
{
    UPackage* Package = CreatePackage(TEXT("/Engine/Transient/CafeGameplay_V2_ShuffleTest"));
    Package->SetFlags(RF_Transient);
    UWorld* World = NewObject<UWorld>(Package, TEXT("CafeGameplay_V2_ShuffleTest"));
    World->WorldType = EWorldType::GamePreview;
    GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
    World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
        .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
    auto* State = World->SpawnActor<ADominoGameState>(); World->SetGameState(State);
    auto* Shuffle = World->SpawnActor<ADominoShufflePresentation>(); Shuffle->DispatchBeginPlay();
    State->PublicSeatConnected = {true,false,false,false}; State->PublicSeatBotControlled = {false,true,true,true};
    State->TeamASetScore = 35; State->PlayedTileCount = 1;
    State->PublicPlayedTiles = {{6,6,6,6,0,INDEX_NONE}};
    Shuffle->Observe(*State);
    Shuffle->StartInitial(2);
    TestEqual(TEXT("Initial fixed pool has all 28 face-down stones"), Shuffle->GetPoolCount(), 28);
    Shuffle->Tick(1.1f);
    for (int32 Index=0; Index<28; ++Index)
    {
        FTransform T; Shuffle->Stones->GetInstanceTransform(Index,T,false);
        TestTrue(TEXT("Pool stays inside hero felt"), FMath::Abs(T.GetLocation().X)<42 && FMath::Abs(T.GetLocation().Y)<42);
        TestTrue(TEXT("Pool never flies above table plane"), FMath::IsNearlyEqual(T.GetLocation().Z,75.5));
    }
    Shuffle->Tick(1.2f);
    TestEqual(TEXT("Pool cleaned before next deal view"), Shuffle->GetPoolCount(), 0);
    TestFalse(TEXT("Initial presentation is finished"), Shuffle->IsPresenting());
    State->LastHandResult.Serial = 1; State->LastHandResult.WinningTeam = 1;
    State->LastHandResult.Points = 30; State->LastHandResult.FinalBoard = {{3,3,3,3,0,INDEX_NONE},{3,4,3,4,1,1}};
    Shuffle->Observe(*State);
    TestTrue(TEXT("Result retained before mixing"), Shuffle->GetStage() == EDominoShuffleStage::ResultHold);
    TestEqual(TEXT("Exact final result board snapshot retained"), Shuffle->GetResult().FinalBoard.Num(),2);
    TestEqual(TEXT("Authoritative losing Team A picks seat 2"),Shuffle->GetShuffleSeat(),2);
    Shuffle->Observe(*State);
    TestTrue(TEXT("Same result serial does not retrigger"), Shuffle->GetStage() == EDominoShuffleStage::ResultHold);
    Shuffle->Tick(DominoPresentationTiming::ResultHold+.05f); TestEqual(TEXT("Loser shuffle pool"),Shuffle->GetPoolCount(),28);
    Shuffle->Tick(2.3f); TestEqual(TEXT("Loser shuffle cleans pool"),Shuffle->GetPoolCount(),0);
    TestEqual(TEXT("Presentation leaves score unchanged"),State->TeamASetScore,35);
    TestEqual(TEXT("Presentation leaves live next-hand count unchanged"),State->PlayedTileCount,1);
    TestEqual(TEXT("Presentation leaves next-hand public board unchanged"),State->PublicPlayedTiles.Num(),1);
    State->LastHandResult.Serial = 2; State->LastHandResult.WinningTeam=0; Shuffle->Observe(*State);
    TestEqual(TEXT("Other losing team picks seat 1"),Shuffle->GetShuffleSeat(),1);
    Shuffle->Tick(1.3f); Shuffle->Cancel(); TestEqual(TEXT("Cancel/travel cleanup"),Shuffle->GetPoolCount(),0);
    State->LastHandResult.Serial=3; State->bMatchComplete=true; Shuffle->Observe(*State);
    TestFalse(TEXT("Final match result does not shuffle away"),Shuffle->IsPresenting());
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoV2ReadableBoardTest,"Dominonline.CafeV2.ReadableBoardLayout",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoV2ReadableBoardTest::RunTest(const FString& Parameters)
{
    const auto Settings=ADominoBoardVisualizer::GetV2ReadabilitySettings();
    FRandomStream R(77531);
    for(int32 Run=0;Run<300;++Run) for(int32 Side=0;Side<3;++Side)
    {
        TArray<FDominoPublicBoardTile> History; History.Add({6,6,6,6,0,INDEX_NONE});
        int32 Doubles=1;
        for(int32 I=1;I<28;++I)
        {
            const bool bDouble=Run>0 && Doubles<7 && R.RandRange(0,5)==0; Doubles+=bDouble;
            History.Add({6,bDouble?6:5,6,bDouble?6:5,I,Side==2?I%2:Side});
        }
        TArray<FDominoBoardTileLayout> Layout;
        if(!TestTrue(FString::Printf(TEXT("Larger 28-tile V2 board fits run%d side%d"),Run,Side),FDominoBoardLayout::Calculate(History,Layout,Settings))) return false;
        for(int32 I=0;I<Layout.Num();++I)
            for(int32 J=0;J<I;++J) if(!TestFalse(TEXT("Readable tile footprints never overlap"),FDominoBoardLayout::Overlaps(Layout[I],Layout[J]))) return false;
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoShuffleArmsAssetTest,"Dominonline.CafeV2.OwnerShuffleArms",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoShuffleArmsAssetTest::RunTest(const FString& Parameters)
{
    auto* Arms=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms.SK_Ref_ShuffleArms"));
    auto* Body=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_Young.SK_V2_Seated_Young"));
    if(!TestNotNull(TEXT("Owner arms imported"),Arms)||!TestNotNull(TEXT("Compatible main body"),Body)) return false;
    TestEqual(TEXT("Arms reuse existing skeleton"),Arms->GetSkeleton(),Body->GetSkeleton());
    TestEqual(TEXT("No additional bones"),Arms->GetRefSkeleton().GetNum(),101);
    for(int32 I=0;I<Arms->GetRefSkeleton().GetNum();++I)
    {
        const int32 J=Body->GetRefSkeleton().FindBoneIndex(Arms->GetRefSkeleton().GetBoneName(I));
        if(!TestTrue(TEXT("Original rest bone exists"),J>=0)) return false;
        TestTrue(TEXT("Arm derivative preserves compatible rest pose"),Arms->GetRefSkeleton().GetRefBonePose()[I].Equals(Body->GetRefSkeleton().GetRefBonePose()[J],.01f));
    }
    const auto* Render=Arms->GetResourceForRendering();
    if(!TestTrue(TEXT("Owner arms have mobile LOD"),Render&&Render->LODRenderData.Num()>=2)) return false;
    uint32 Triangles=0;
    for(const auto& Section:Render->LODRenderData[0].RenderSections) Triangles+=Section.NumTriangles;
    TestTrue(TEXT("Owner view avoids the full 33k body cost"),Triangles>1000&&Triangles<10000);
    AddInfo(FString::Printf(TEXT("Owner shuffle arms rendered triangles: %u"),Triangles));
    return true;
}
#endif
