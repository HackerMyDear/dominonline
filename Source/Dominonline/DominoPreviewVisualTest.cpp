#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Domino3DPrototype.h"
#include "DominoPlacementWidget.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoGameMode.h"
#include "DominoBoard.h"
#include "DominoTablePresentation.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

struct FDominoPreviewTestAccessor
{
    static void Refresh(ADominoPlayerController* PC) { PC->RefreshLocalHandVisuals(); }
    static ADominoTileActor* HandActor(ADominoPlayerController* PC,int32 I) { return PC->LocalHandVisuals[I]; }
    static void Configure(ADominoGameMode* Mode,ADominoGameState* State,const FDominoTile& Tile,int32 Side,bool bBot=false)
    {
        Mode->TestGameStateOverride=State;
        Mode->Board=FDominoBoard{};
        const int32 Other=(Tile.Left+1)%7;
        Mode->Board.PlaceFirstTile(Side==0?FDominoTile(Tile.Left,Other):FDominoTile(Other,Tile.Left));
        Mode->ServerHands={{Tile,FDominoTile((Tile.Left+3)%7,(Tile.Left+4)%7)},
            {FDominoTile(1,1),FDominoTile(2,3)}, {FDominoTile(4,4)}, {FDominoTile(0,6)}};
        Mode->TurnState=FDominoTurnState{}; Mode->TurnState.Initialize(0);
        Mode->Initial13PointRule.ResetForNewMatch(1,0);
        Mode->GameplayPhase=EDominoGameplayPhase::TurnInProgress;
        Mode->bIntentionalBotSeats[0]=bBot;
        Mode->RefreshPublicGameState();
    }
    static void Bot(ADominoGameMode* Mode) { Mode->ExecuteBotAction(); }
    static int32 HandCount(ADominoGameMode* Mode) { return Mode->ServerHands[0].Num(); }
};
namespace PreviewVisualTest
{
const TArray<FDominoTile> Cases={FDominoTile(0,0),FDominoTile(1,5),FDominoTile(2,6),FDominoTile(3,3),FDominoTile(6,6)};
UWorld* MakeWorld()
{
    const FString Name=TEXT("CafeGameplay_V2_Preview_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    UPackage* P=CreatePackage(*(TEXT("/Engine/Transient/")+Name)); P->SetFlags(RF_Transient);
    UWorld* W=NewObject<UWorld>(P,*Name); W->WorldType=EWorldType::GamePreview;
    GEngine->CreateNewWorldContext(W->WorldType).SetCurrentWorld(W);
    W->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
        .CreateNavigation(false).CreateAISystem(false).SetTransactional(false));
    return W;
}
void Drop(UWorld* W) { W->CleanupWorld(); GEngine->DestroyWorldContext(W); W->ReleasePhysicsScene(); }
FString MeshName(int32 A,int32 B) { return FString::Printf(TEXT("SM_Domino_%d%d"),FMath::Min(A,B),FMath::Max(A,B)); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreviewActorLifecycle,"Dominonline.Visual4.Preview.ActorLifecycleAndPooling",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FPreviewActorLifecycle::RunTest(const FString&)
{
    UWorld* W=PreviewVisualTest::MakeWorld();
    for(const auto& Value:PreviewVisualTest::Cases)
    {
        auto* Tile=W->SpawnActor<ADominoTileActor>();
        Tile->SetPips(Value.Left,Value.Right);
        Tile->DispatchBeginPlay();
        TestEqual(TEXT("Pre-BeginPlay identity selects authored face, never default 00"),
            Tile->PackFaceMesh->GetStaticMesh()->GetName(),PreviewVisualTest::MeshName(Value.Left,Value.Right));
    }
    auto* Widget=NewObject<UDominoPlacementWidget>(W); Widget->AddToRoot();
    auto* Board=W->SpawnActor<ADominoBoardVisualizer>();
    ADominoTileActor* Pooled=nullptr;
    for(const auto& Value:PreviewVisualTest::Cases)
    {
        const TArray<FDominoPublicBoardTile> History={{Value.Left,Value.Left,Value.Left,Value.Left,0,INDEX_NONE}};
        for(int32 Side:{0,1})
        {
            FDominoPlacementTarget Target; Target.Side=Side; Target.SelectedTile=Value;
            Target.Corners={{0,0},{40,0},{40,20},{0,20}};
            TestTrue(TEXT("Each selected case has a legal destination"),Board->GetPlacementPreview(History,Value,Side,Target.WorldTransform,Target.NegativePip,Target.PositivePip));
            Widget->SetTargets({Target});
            auto* Actor=Widget->GetPreviewActor(Side);
            if(!Actor->HasActorBegunPlay()) { Actor->DispatchBeginPlay(); Widget->SetTargets({Target}); }
            if(Side==0) { if(Pooled) TestTrue(TEXT("Repeated selections reuse the same safe actor"),Pooled==Actor); Pooled=Actor; }
            TestTrue(TEXT("Pooled preview contains exact ordered pips"),Actor->GetDisplayedTile().Left==Target.NegativePip && Actor->GetDisplayedTile().Right==Target.PositivePip);
            TestEqual(TEXT("Preview uses exact authored face asset"),Actor->PackFaceMesh->GetStaticMesh()->GetName(),PreviewVisualTest::MeshName(Value.Left,Value.Right));
            TestTrue(TEXT("Preview has the final board transform and normal scale"),Actor->GetActorTransform().Equals(Target.WorldTransform,.001f)
                && Actor->GetActorScale3D().Equals(FVector(DominoTablePresentation::PlacedTileScale,DominoTablePresentation::PlacedTileScale,1),.001f));
            TestFalse(TEXT("Preview is not an input blocker"),Actor->GetActorEnableCollision());
            TestTrue(TEXT("Only the authored face is visible"),Actor->PackFaceMesh->IsVisible() && !Actor->TileMesh->IsVisible() && !Actor->CenterDivider->IsVisible());
            Widget->SetTargets({});
            TestTrue(TEXT("Cancelling selection hides preview"),Actor->IsHidden());
        }
    }
    Widget->ReleaseSlateResources(true); Widget->RemoveFromRoot();
    PreviewVisualTest::Drop(W); return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreviewSameCount,"Dominonline.Visual4.Preview.SameCountHandRefresh",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FPreviewSameCount::RunTest(const FString&)
{
    UWorld* W=PreviewVisualTest::MakeWorld();
    auto* PC=W->SpawnActor<ADominoPlayerController>(); auto* PS=W->SpawnActor<ADominoPlayerState>(); PC->SetPlayerState(PS);
    PS->PrivateHand=PreviewVisualTest::Cases; FDominoPreviewTestAccessor::Refresh(PC);
    ADominoTileActor* Original=FDominoPreviewTestAccessor::HandActor(PC,0);
    PS->PrivateHand={FDominoTile(6,6),FDominoTile(2,6),FDominoTile(1,5),FDominoTile(0,0),FDominoTile(3,3)};
    FDominoPreviewTestAccessor::Refresh(PC);
    TestTrue(TEXT("Same-count refresh does not respawn hand"),Original==FDominoPreviewTestAccessor::HandActor(PC,0));
    for(int32 I=0;I<5;++I) TestTrue(TEXT("Every reused hand actor updates identity"),
        FDominoPreviewTestAccessor::HandActor(PC,I)->GetDisplayedTile()==PS->PrivateHand[I]);
    PreviewVisualTest::Drop(W); return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreviewAuthoritativeMatrix,"Dominonline.Visual4.Preview.AuthoritativePlacementMatrix",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FPreviewAuthoritativeMatrix::RunTest(const FString&)
{
    UWorld* W=PreviewVisualTest::MakeWorld(); auto* State=W->SpawnActor<ADominoGameState>(); W->SetGameState(State);
    auto* Mode=W->SpawnActor<ADominoGameMode>(); auto* Visual=W->SpawnActor<ADominoBoardVisualizer>();
    for(const auto& Value:PreviewVisualTest::Cases) for(int32 Side:{0,1})
    {
        FDominoPreviewTestAccessor::Configure(Mode,State,Value,Side);
        const auto Before=State->PublicPlayedTiles;
        FTransform Preview,Final; int32 A=0,B=0,C=0,D=0,Sequence=0;
        TestTrue(TEXT("Legal preview is available"),Visual->GetPlacementPreview(Before,Value,Side,Preview,A,B));
        const auto Result=Mode->TryPlayTile(0,0,Side==0?EDominoBoardSide::Left:EDominoBoardSide::Right);
        TestTrue(TEXT("Authoritative placement accepts selected identity"),Result.IsSuccess());
        TestEqual(TEXT("Exactly one physical tile is removed"),FDominoPreviewTestAccessor::HandCount(Mode),1);
        TestEqual(TEXT("Authoritative board contains the placed tile"),State->PublicPlayedTiles.Num(),2);
        const auto& Placed=Side==0?State->PublicPlayedTiles[0]:State->PublicPlayedTiles.Last();
        TestTrue(TEXT("Game state retains both exact values"),FDominoTile(Placed.LeftPip,Placed.RightPip)==Value);
        TestTrue(TEXT("Final board transform and pips match preview"),Visual->GetLatestTilePresentation(State->PublicPlayedTiles,Final,C,D,Sequence)
            && Final.Equals(Preview,.001f) && A==C && B==D);
        TestEqual(TEXT("Successful placement advances to next seat"),State->CurrentPlayerIndex,1);
        FDominoPreviewTestAccessor::Configure(Mode,State,Value,Side,true);
        FDominoPreviewTestAccessor::Bot(Mode);
        TestEqual(TEXT("Practice bot places its only legal exact tile"),State->PublicPlayedTiles.Num(),2);
        const bool Found=State->PublicPlayedTiles.ContainsByPredicate([&](const auto& T){ return T.PlacementSequence==1 && FDominoTile(T.LeftPip,T.RightPip)==Value; });
        TestTrue(TEXT("Bot representation preserves pip identity"),Found);
    }
    FDominoPreviewTestAccessor::Configure(Mode,State,FDominoTile(1,5),0);
    FTransform Invalid; int32 A=0,B=0;
    TestFalse(TEXT("Illegal tile creates no preview"),Visual->GetPlacementPreview(State->PublicPlayedTiles,FDominoTile(6,6),0,Invalid,A,B));
    const auto Before=State->PublicPlayedTiles;
    TestFalse(TEXT("Wrong-end confirmation is rejected"),Mode->TryPlayTile(0,0,EDominoBoardSide::Right).IsSuccess());
    TestTrue(TEXT("Illegal confirmation preserves board and turn"),Before==State->PublicPlayedTiles && State->CurrentPlayerIndex==0);
    PreviewVisualTest::Drop(W); return true;
}
#endif
