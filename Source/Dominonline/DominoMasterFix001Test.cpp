#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoGameState.h"
#include "DominoViewRig.h"
#include "Domino3DPrototype.h"
#include "DominoTablePresentation.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoMainMenuWidget.h"
#include "DominonlineAccountWidget.h"
#include "DominoPlacementWidget.h"
#include "DominoHandGestureWidget.h"
#include "Components/Overlay.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

struct FDominoMasterFixTestAccessor
{
    static void SetRig(ADominoPlayerController* Controller, ADominoViewRig* Rig) { Controller->ViewRig = Rig; }
    static void SetBoard(ADominoPlayerController* Controller, ADominoBoardVisualizer* Board) { Controller->BoardVisualizer = Board; }
    static void UpdateSeats(ADominoPlayerController* Controller) { Controller->UpdateCharacterPresentation(); }
    static void SetCafeHUD(UDominoPrototypeHUDWidget* HUD) { HUD->bCafeLayout = true; }
    static void SetAccountLayer(UDominoMainMenuWidget* Menu, UDominonlineAccountWidget* Account) { Menu->AccountWidget = Account; }
    static void Reconcile(UDominoPrototypeHUDWidget* HUD, const TArray<FDominoTile>& Hand)
    {
        HUD->ReconcileHandPresentation(Hand);
        HUD->DisplayedPrivateHand = Hand;
    }
};

namespace MasterFixTest
{
    UWorld* MakeWorld(bool bV2 = false)
    {
        const FString Name = FString::Printf(TEXT("%s_%s"), bV2 ? TEXT("CafeGameplay_V2_MasterFix001") : TEXT("MasterFix001"),
            *FGuid::NewGuid().ToString(EGuidFormats::Digits));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMasterFixCameraSeats,
    "Dominonline.MasterFix001.Camera.FourSeatLocalPresentation",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FMasterFixCameraSeats::RunTest(const FString&)
{
    UWorld* World = MasterFixTest::MakeWorld(true);
    ADominoGameState* State = World->SpawnActor<ADominoGameState>();
    World->SetGameState(State);
    State->CurrentPlayerIndex = 2;
    State->PublicSeatBotControlled.SetNumZeroed(4);
    State->PublicSeatHandCounts.SetNumZeroed(4);
    ADominoBoardVisualizer* Board = World->SpawnActor<ADominoBoardVisualizer>();
    const FTransform BoardTransform(FRotator(0, 17, 0), FVector(21, -9, 3));
    Board->SetActorTransform(BoardTransform);
    for (int32 SeatIndex = 0; SeatIndex < 4; ++SeatIndex)
    {
        ADominoPlayerController* Controller = World->SpawnActor<ADominoPlayerController>();
        ADominoPlayerState* Player = World->SpawnActor<ADominoPlayerState>();
        ADominoViewRig* Rig = World->SpawnActor<ADominoViewRig>();
        Controller->SetPlayerState(Player);
        Player->SeatIndex = SeatIndex;
        FDominoMasterFixTestAccessor::SetRig(Controller, Rig);
        FDominoMasterFixTestAccessor::SetBoard(Controller, Board);
        FDominoMasterFixTestAccessor::UpdateSeats(Controller);
        TestTrue(FString::Printf(TEXT("Seat %d uses fixed V2 view direction"), SeatIndex),
            Rig->GetActorRotation().Equals(FRotator::ZeroRotator, .001f));
        TestTrue(FString::Printf(TEXT("Seat %d hand remains at near edge"), SeatIndex),
            Rig->LocalSeatAnchor->GetRelativeLocation().Equals(FVector(-DominoTablePresentation::SeatX, 0, 45), .001f));
        TestTrue(FString::Printf(TEXT("Seat %d teammate remains across"), SeatIndex),
            Controller->GetPlayerState<ADominoPlayerState>()->SeatIndex == SeatIndex);
        TestEqual(TEXT("Authoritative turn unchanged"), State->CurrentPlayerIndex, 2);
        TestTrue(TEXT("Board/world input transform unchanged"), Board->GetActorTransform().Equals(BoardTransform, .001f));
    }
    MasterFixTest::DropWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMasterFixMenuLayer,
    "Dominonline.MasterFix001.Menu.PassThrough",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FMasterFixMenuLayer::RunTest(const FString&)
{
    UWorld* World = MasterFixTest::MakeWorld(true);
    UDominoMainMenuWidget* Menu = NewObject<UDominoMainMenuWidget>(World);
    Menu->AddToRoot();
    Menu->Initialize();
    Menu->TakeWidget();
    TestTrue(TEXT("Menu root accepts restored UIOnly focus"), Menu->IsFocusable());
    // Headless automation has no owning local player, so CreateWidget cannot
    // construct the account overlay. Inject that presentation layer only.
    UDominonlineAccountWidget* Account = NewObject<UDominonlineAccountWidget>(World);
    Account->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    FDominoMasterFixTestAccessor::SetAccountLayer(Menu, Account);
    TestTrue(TEXT("Account structural layer passes through to menu"), Menu->IsAccountLayerPassThrough());
    for (int32 Repeat = 0; Repeat < 3; ++Repeat)
    {
        Menu->ShowSettingsForTest();
        TestTrue(TEXT("Settings opens"), Menu->IsShowingSubPanel());
        Menu->ClosePanelForTest();
        TestFalse(TEXT("Settings closes"), Menu->IsShowingSubPanel());
        TestTrue(TEXT("Account layer remains pass-through"), Menu->IsAccountLayerPassThrough());
    }
    Menu->RemoveFromRoot();
    MasterFixTest::DropWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMasterFixHandOrder,
    "Dominonline.MasterFix001.Hand.LocalOrder",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FMasterFixHandOrder::RunTest(const FString&)
{
    UDominoPrototypeHUDWidget* HUD = NewObject<UDominoPrototypeHUDWidget>();
    const TArray<FDominoTile> Original{FDominoTile(6,5), FDominoTile(3,3), FDominoTile(1,1), FDominoTile(4,2)};
    FDominoMasterFixTestAccessor::Reconcile(HUD, Original);
    TestTrue(TEXT("Reorder changes local slot only"), HUD->ReorderHandLocally(2, 0));
    TestEqual(TEXT("Chosen tile is first"), HUD->GetPresentationSlotForHandIndex(2), 0);
    TestTrue(TEXT("Authoritative hand value order is intact"), HUD->GetDisplayedPrivateHand() == Original);
    TestFalse(TEXT("No move is submitted by reorder"), HUD->GetDragSubmittedMoveCount() > 0);
    FDominoMasterFixTestAccessor::Reconcile(HUD, Original);
    TestEqual(TEXT("Refresh preserves chosen slot"), HUD->GetPresentationSlotForHandIndex(2), 0);
    const TArray<FDominoTile> AfterPlay{Original[0], Original[2], Original[3]};
    FDominoMasterFixTestAccessor::Reconcile(HUD, AfterPlay);
    TestEqual(TEXT("Played tile removed, chosen tile stays first"), HUD->GetPresentationSlotForHandIndex(1), 0);
    TestEqual(TEXT("Remaining hand count"), HUD->GetDisplayedPrivateHand().Num(), 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMasterFixDragClassification,
    "Dominonline.MasterFix001.Drag.GestureClassification",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FMasterFixDragClassification::RunTest(const FString&)
{
    using D = EDominoHandDragDecision;
    TestEqual(TEXT("Tap stays a tap"), UDominoPrototypeHUDWidget::ClassifyDrag(FVector2D(3, -4)), D::None);
    TestEqual(TEXT("Horizontal movement reorders"), UDominoPrototypeHUDWidget::ClassifyDrag(FVector2D(46, -8)), D::Reorder);
    TestEqual(TEXT("Upward movement places"), UDominoPrototypeHUDWidget::ClassifyDrag(FVector2D(7, -48)), D::BoardPlacement);
    TestEqual(TEXT("Ambiguous diagonal waits"), UDominoPrototypeHUDWidget::ClassifyDrag(FVector2D(30, -29)), D::None);
    FDominoPlacementTarget Left, Right;
    Left.Side = 0; Left.Center = FVector2D(400, 300);
    Right.Side = 1; Right.Center = FVector2D(500, 300);
    TestEqual(TEXT("Left drop chooses left"), UDominoPlacementWidget::FindNearestSide({Left, Right}, FVector2D(405, 300)), 0);
    TestEqual(TEXT("Right drop chooses right"), UDominoPlacementWidget::FindNearestSide({Left, Right}, FVector2D(495, 300)), 1);
    TestEqual(TEXT("Invalid drop chooses no end"), UDominoPlacementWidget::FindNearestSide({Left, Right}, FVector2D(700, 300)), INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMasterFixDragSingleRoute,
    "Dominonline.MasterFix001.Drag.SingleRoute",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FMasterFixDragSingleRoute::RunTest(const FString&)
{
    UWorld* World = MasterFixTest::MakeWorld(true);
    ADominoGameState* State = World->SpawnActor<ADominoGameState>();
    ADominoPlayerState* Player = World->SpawnActor<ADominoPlayerState>();
    ADominoPlayerController* Controller = World->SpawnActor<ADominoPlayerController>();
    Controller->SetAsLocalPlayerController();
    Controller->SetPlayerState(Player);
    World->SetGameState(State);
    Player->SeatIndex = 0;
    Player->PrivateHand = { FDominoTile(6, 6) };
    const TArray<FDominoTile> Original = Player->PrivateHand;
    State->CurrentPlayerIndex = 0;
    State->GameplayPhase = EDominoGameplayPhase::WaitingForOpeningMove;
    State->RequiredStartingDoublePip = 6;
    UDominoPrototypeHUDWidget* HUD = NewObject<UDominoPrototypeHUDWidget>(World);
    HUD->AddToRoot();
    HUD->InitializeWithState(Controller, State, Player);
    HUD->Initialize();
    HUD->TakeWidget();
    UWidget* HandRow = HUD->GetWidgetFromName(TEXT("HandButtons"));
    UOverlay* HandInput = HandRow ? Cast<UOverlay>(HandRow->GetParent()) : nullptr;
    TestNotNull(TEXT("Real cafe HUD has a hand input overlay"), HandInput);
    if (HandInput) TestNotNull(TEXT("Hand overlay owns a Slate touch/mouse surface"),
        Cast<UDominoHandGestureWidget>(HandInput->GetChildAt(1)));
    TestTrue(TEXT("Tap selection remains available"), HUD->TrySelectHandIndex(0));
    const int32 Before = Controller->GetHUDRequestRevision();
    TestTrue(TEXT("One validated route submits"), HUD->RequestPlayLeft());
    TestEqual(TEXT("First route increments one request"), Controller->GetHUDRequestRevision(), Before + 1);
    TestFalse(TEXT("Pending move cannot submit twice"), HUD->RequestPlayLeft());
    TestEqual(TEXT("No duplicate request"), Controller->GetHUDRequestRevision(), Before + 1);
    TestTrue(TEXT("Request does not mutate local authoritative hand"), Player->PrivateHand == Original);
    HUD->RemoveFromRoot();
    MasterFixTest::DropWorld(World);
    return true;
}

#endif
