#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoGameMode.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoPlayerState.h"
#include "DominoPresentationTiming.h"
#include "DominoPlacementWidget.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"

struct FDominoIntegrationTestAccessor
{
    static void PrepareLastMove(ADominoGameMode* Mode,ADominoGameState* State)
    {
        Mode->TestGameStateOverride=State;
        Mode->StartDominoMatch(3,FRandomStream(114));
        Mode->Board=FDominoBoard{}; Mode->Board.PlaceFirstTile(FDominoTile(6,6));
        Mode->ServerHands={{FDominoTile(6,2)},{FDominoTile(4,3)},{FDominoTile(4,1)},{FDominoTile(3,0)}};
        Mode->TurnState=FDominoTurnState{}; Mode->TurnState.Initialize(0); Mode->GameplayPhase=EDominoGameplayPhase::TurnInProgress;
        Mode->RefreshPublicGameState();
    }
    static void PrepareBothEnds(ADominoGameMode* Mode,ADominoGameState* State)
    {
        PrepareLastMove(Mode,State);
        Mode->Board=FDominoBoard{}; Mode->Board.PlaceFirstTile(FDominoTile(6,3));
        Mode->ServerHands={{FDominoTile(6,3),FDominoTile(1,1)}, {FDominoTile(3,2)}, {FDominoTile(6,4)}, {FDominoTile(6,1)}};
        Mode->RefreshPublicGameState();
    }
    static float Delay(ADominoGameMode* Mode) { return Mode->GetWorld()->GetTimerManager().GetTimerRemaining(Mode->HandPresentationTimer); }
    static void Finish(ADominoGameMode* Mode) { Mode->GetWorld()->GetTimerManager().ClearTimer(Mode->HandPresentationTimer); Mode->FinishHandPresentation(); }
    static int32 Seed(ADominoGameMode* Mode) { return Mode->DealRandomStream.GetCurrentSeed(); }
};
static UWorld* IntegrationWorld(const TCHAR* Name)
{
    UPackage* Package=CreatePackage(Name);
    UWorld* World=NewObject<UWorld>(Package,FName(*FPackageName::GetShortName(Name)));
    World->WorldType=EWorldType::GamePreview;
    GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
    World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
        .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false));
    return World;
}
static void DestroyIntegrationWorld(UWorld* World)
{ World->EndPlay(EEndPlayReason::Quit); GEngine->DestroyWorldContext(World); World->DestroyWorld(false); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoHandBarrierTest,"Dominonline.CafeV2.AuthoritativeHandBarrier",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoHandBarrierTest::RunTest(const FString&)
{
    UWorld* World=IntegrationWorld(TEXT("/Engine/Transient/CafeGameplay_V2_HandBarrier"));
    auto* Mode=World->SpawnActor<ADominoGameMode>();
    auto* State=World->SpawnActor<ADominoGameState>(); World->SetGameState(State);
    World->GetTimerManager().Tick(.001f);
    FDominoIntegrationTestAccessor::PrepareLastMove(Mode,State);
    const int32 Seed=FDominoIntegrationTestAccessor::Seed(Mode);
    TestTrue(TEXT("Winning move remains authoritative"),Mode->TryPlayTile(0,0,EDominoBoardSide::Left).IsSuccess());
    TestEqual(TEXT("Result is held before redeal"),Mode->GetGameplayPhase(),EDominoGameplayPhase::ResolvingHand);
    TestEqual(TEXT("Final chain remains public"),State->PublicPlayedTiles.Num(),2);
    TestEqual(TEXT("Winning hand remains empty during presentation"),Mode->GetServerHandTileCount(0),0);
    TestEqual(TEXT("No active gameplay timer while shuffling"),State->CurrentTimerMode,EDominoPublicTimerMode::None);
    TestEqual(TEXT("Visual hold does not consume deal RNG"),FDominoIntegrationTestAccessor::Seed(Mode),Seed);
    TestFalse(TEXT("Input cannot cross the hand barrier"),Mode->TryPlayTile(1,0,EDominoBoardSide::Right).IsSuccess());
    TestTrue(TEXT("Server delay covers result and shuffle"),FDominoIntegrationTestAccessor::Delay(Mode)>=DominoPresentationTiming::Transition);
    TestEqual(TEXT("No early deal or bot action"),Mode->GetServerHandTileCount(0),0);
    FDominoIntegrationTestAccessor::Finish(Mode);
    TestEqual(TEXT("Existing authoritative dealer gets all 28 tiles"),Mode->GetTotalServerTileCount(),28);
    TestEqual(TEXT("Fresh board after shuffle"),State->PublicPlayedTiles.Num(),0);
    TestEqual(TEXT("Completed hand snapshot survives next deal"),State->LastHandResult.FinalBoard.Num(),2);
    DestroyIntegrationWorld(World); return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoDestinationStateTest,"Dominonline.CafeV2.DestinationStateLifecycle",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoDestinationStateTest::RunTest(const FString&)
{
    UWorld* World=IntegrationWorld(TEXT("/Engine/Transient/CafeGameplay_V2_DestinationState"));
    auto* State=World->SpawnActor<ADominoGameState>();
    auto* Player=World->SpawnActor<ADominoPlayerState>(); Player->SeatIndex=0;
    Player->PrivateHand={FDominoTile(6,2),FDominoTile(4,3),FDominoTile(6,3),FDominoTile(1,5)};
    State->GameplayPhase=EDominoGameplayPhase::TurnInProgress; State->CurrentPlayerIndex=0;
    State->LeftOpenPip=6; State->RightOpenPip=3; State->PlayedTileCount=2;
    State->PublicPlayedTiles={{6,6,6,6,0,INDEX_NONE},{6,3,6,3,1,1}};
    auto* HUD=NewObject<UDominoPrototypeHUDWidget>(World);
    HUD->Initialize(); HUD->InitializeWithState(nullptr,State,Player); HUD->TakeWidget();
    HUD->TrySelectHandIndex(0); TestTrue(TEXT("Left-only exposes left legality"),HUD->IsPlayLeftLegal());
    TestFalse(TEXT("Left-only has no fake right option"),HUD->IsPlayRightLegal());
    HUD->TrySelectHandIndex(1); TestFalse(TEXT("Right-only has no left option"),HUD->IsPlayLeftLegal());
    TestTrue(TEXT("Right-only exposes right legality"),HUD->IsPlayRightLegal());
    HUD->TrySelectHandIndex(2); TestTrue(TEXT("Both ends legal for same physical tile"),HUD->IsPlayLeftLegal()&&HUD->IsPlayRightLegal());
    HUD->TrySelectHandIndex(2); TestEqual(TEXT("Second tap deselects"),HUD->GetSelectedHandIndex(),INDEX_NONE);
    TestFalse(TEXT("Deselect clears both choices"),HUD->IsPlayLeftLegal()||HUD->IsPlayRightLegal());
    HUD->TrySelectHandIndex(3); TestFalse(TEXT("Unplayable tile exposes no choice"),HUD->IsPlayLeftLegal()||HUD->IsPlayRightLegal());
    HUD->TrySelectHandIndex(2); State->CurrentPlayerIndex=1; HUD->RefreshFromReplicatedState();
    TestEqual(TEXT("Turn loss clears old selected tile"),HUD->GetSelectedHandIndex(),INDEX_NONE);
    TestFalse(TEXT("Turn loss clears destinations"),HUD->IsPlayLeftLegal()||HUD->IsPlayRightLegal());
    State->CurrentPlayerIndex=0; HUD->RefreshFromReplicatedState(); HUD->TrySelectHandIndex(2);
    State->GameplayPhase=EDominoGameplayPhase::ResolvingHand; HUD->RefreshFromReplicatedState();
    TestEqual(TEXT("Hand end clears selection"),HUD->GetSelectedHandIndex(),INDEX_NONE);
    TestFalse(TEXT("Hand end cannot expose active targets"),HUD->IsGameplayInputEnabled());
    TestEqual(TEXT("Old placement controls remain hidden"),HUD->GetWidgetFromName(TEXT("PlayLeft"))->GetVisibility(),ESlateVisibility::Collapsed);
    DestroyIntegrationWorld(World); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoBothEndsAuthorityTest,"Dominonline.CafeV2.BothEndsAuthoritativePlacement",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoBothEndsAuthorityTest::RunTest(const FString&)
{
    UWorld* World=IntegrationWorld(TEXT("/Engine/Transient/CafeGameplay_V2_BothEnds"));
    auto* Mode=World->SpawnActor<ADominoGameMode>();
    auto* State=World->SpawnActor<ADominoGameState>(); World->SetGameState(State);
    for (auto Side : {EDominoBoardSide::Left,EDominoBoardSide::Right})
    {
        FDominoIntegrationTestAccessor::PrepareBothEnds(Mode,State);
        TestTrue(TEXT("Same tile is legal at left"),Mode->GetAuthoritativeBoard().CanPlace(FDominoTile(6,3),EDominoBoardSide::Left));
        TestTrue(TEXT("Same tile is legal at right"),Mode->GetAuthoritativeBoard().CanPlace(FDominoTile(6,3),EDominoBoardSide::Right));
        TestTrue(TEXT("Chosen side commits through existing rules"),Mode->TryPlayTile(0,0,Side).IsSuccess());
        TestEqual(TEXT("Exactly one tile consumed"),Mode->GetServerHandTileCount(0),1);
        const int32 Expected=Side==EDominoBoardSide::Left?3:6;
        TestEqual(TEXT("Chosen left board end correct"),State->LeftOpenPip,Expected);
        TestEqual(TEXT("Chosen right board end correct"),State->RightOpenPip,Expected);
        const auto& Played=State->PublicPlayedTiles;
        const auto& Latest=Side==EDominoBoardSide::Left?Played[0]:Played.Last();
        TestEqual(TEXT("Public endpoint records chosen direction"),Latest.PlacementSide,static_cast<int32>(Side));
    }
    DestroyIntegrationWorld(World); return true;
}
#endif
