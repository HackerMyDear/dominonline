#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "Tests/AutomationEditorCommon.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Editor.h"
#include "DominoGameMode.h"
#include "DominoGameState.h"
#include "DominoPlayerState.h"
#include "DominoPlayerController.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoPlacementWidget.h"
#include "Domino3DPrototype.h"
#include "DominoBoard.h"
#include "DominoTablePresentation.h"
#include "DominoViewRig.h"
#include "DominonlineAccountSubsystem.h"
#include "Components/PanelWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"

struct FDominoDragTestAccessor
{
    static void Configure(ADominoGameMode* Mode, int32 A)
    {
        Mode->Board=FDominoBoard{};
        const int32 C=(A+1)%7, D=(A+2)%7;
        Mode->Board.PlaceFirstTile(FDominoTile(A,C));
        Mode->Board.PlaceTile(FDominoTile(C,D),EDominoBoardSide::Right);
        Mode->Board.PlaceTile(FDominoTile(D,A),EDominoBoardSide::Right);
        Mode->ServerHands={{FDominoTile(0,0),FDominoTile(1,5),FDominoTile(2,6),FDominoTile(3,3),FDominoTile(6,6),FDominoTile(1,1),FDominoTile(4,4)}, {}, {}, {}};
        // Use every physical tile exactly once. In particular, double 00/33
        // must not immediately lock an artificially sparse opponent fixture.
        int32 NextSeat=1;
        for(int32 L=0;L<=6;++L) for(int32 R=L;R<=6;++R)
        {
            const FDominoTile Tile(L,R);
            if(Mode->ServerHands[0].Contains(Tile) ||
                Mode->Board.GetPlayedTiles().ContainsByPredicate([&](const auto& T){return T.PhysicalTile==Tile;})) continue;
            Mode->ServerHands[NextSeat].Add(Tile); NextSeat=NextSeat%3+1;
        }
        Mode->TurnState=FDominoTurnState{}; Mode->TurnState.Initialize(0);
        Mode->Initial13PointRule.ResetForNewMatch(1,0);
        Mode->GameplayPhase=EDominoGameplayPhase::TurnInProgress;
        Mode->ActiveHandStart.RequiredStartingDouble.Reset();
        Mode->RefreshPublicGameState(); Mode->SyncPlayerStatesFromServerHands();
        Mode->ClearAllTimers();
    }
    static void FreezeTimers(ADominoGameMode* Mode){Mode->ClearAllTimers();}
};
namespace DominoDragPIE
{
class FStore final : public IDominonlineSessionStore
{
public:
    bool Load(FString&) override {return false;}
    bool Save(const FString&) override {return true;}
    bool Clear() override {return true;}
};
class FTransport final : public IDominonlineAccountTransport
{
    struct FPending { EDominonlineAccountRequest Kind; FDominonlineHttpCompletion Callback; };
    TArray<FPending> Pending;
public:
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,const FString&,const FString&,const FString&,FDominonlineHttpCompletion Callback) override
    {Pending.Add({Kind,MoveTemp(Callback)});return nullptr;}
    void Reply(EDominonlineAccountRequest Kind,const FString& Body)
    {
        const int32 I=Pending.IndexOfByPredicate([&](const auto& P){return P.Kind==Kind;});
        if(I==INDEX_NONE)return;
        auto P=MoveTemp(Pending[I]);Pending.RemoveAt(I);P.Callback({true,200,Body});
    }
};
class FInteraction final : public IAutomationLatentCommand
{
    FAutomationTestBase* Test;
    // Map loading collects transient objects before PIE starts. Keep the
    // per-run settings alive without changing the user's config/CDO.
    TStrongObjectPtr<ULevelEditorPlaySettings> PlaySettings;
    double Deadline=FPlatformTime::Seconds()+240, Next=0;
    int32 Phase=0, Case=0;
    TWeakObjectPtr<ADominoPlayerController> PC;
    TSharedPtr<FTransport> Transport;
    FVector2D Pointer=FVector2D::ZeroVector;
    bool bDown=false;
    FTransform Expected;
    int32 ExpectedA=0,ExpectedB=0,RequestBefore=0;
    const TArray<FDominoTile> Cases={FDominoTile(0,0),FDominoTile(1,5),FDominoTile(2,6),FDominoTile(3,3),FDominoTile(6,6)};
    UDominoPrototypeHUDWidget* HUD() const {return PC->GetPrototypeHUDWidget();}
    ADominoGameState* State() const {return PC->GetWorld()->GetGameState<ADominoGameState>();}
    UDominoPlacementWidget* Targets() const {return Cast<UDominoPlacementWidget>(HUD()->GetWidgetFromName(TEXT("TablePlacementTargets")));}
    ADominoTileActor* DragActor() const
    {
        for(TActorIterator<ADominoTileActor> It(PC->GetWorld());It;++It) if(It->ActorHasTag(TEXT("DominoDragPreview"))) return *It;
        return nullptr;
    }
    void Mouse(FVector2D Position,int32 Button=0)
    {
        auto& App=FSlateApplication::Get();
        const FVector2D Previous=Pointer; Pointer=Position;
        if(Button==1)bDown=true; if(Button==2)bDown=false;
        TSet<FKey> Buttons; if(bDown)Buttons.Add(EKeys::LeftMouseButton);
        const FPointerEvent Event(FSlateApplication::CursorPointerIndex,Position,Previous,Buttons,Button?EKeys::LeftMouseButton:EKeys::Invalid,0,FModifierKeysState());
        if(Button==0)App.SetCursorPos(Position);
        if(Button==1)
        {
            const auto Window=App.FindWidgetWindow(HUD()->GetCachedWidget().ToSharedRef());
            if(Window) {Window->BringToFront(true); App.ProcessMouseButtonDownEvent(Window->GetNativeWindow(),Event);}
        }
        else if(Button==2) App.ProcessMouseButtonUpEvent(Event);
        else App.ProcessMouseMoveEvent(Event,false);
    }
    FVector2D HandPoint(int32 I) const
    {
        auto* Row=Cast<UPanelWidget>(HUD()->GetWidgetFromName(TEXT("HandButtons")));
        const int32 Order=HUD()->GetPresentationSlotForHandIndex(I);
        const auto& G=Row->GetChildAt(Order)->GetCachedGeometry();
        return G.LocalToAbsolute(G.GetLocalSize()*.5f);
    }
    void Capture(const TCHAR* Stage)
    {
        const FDominoTile Tile=Cases[Case/2];
        const FString Name=FString::Printf(TEXT("After_%d%d_%s_%s.png"),Tile.Left,Tile.Right,Case%2?TEXT("Right"):TEXT("Left"),Stage);
        FString EvidenceRoot=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("P0DragPreview/PIE"));
        FParse::Value(FCommandLine::Get(),TEXT("DominoDragEvidenceRoot="),EvidenceRoot);
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::Combine(EvidenceRoot,Name)),true,false);
        Next=FPlatformTime::Seconds()+.5;
    }
    void CheckActor(bool bSnapped)
    {
        auto* Actor=DragActor(); const auto Tile=Cases[Case/2];
        Test->TestTrue(TEXT("Real routed drag displays a visible actor"),Actor && !Actor->IsHidden());
        if(!Actor)return;
        Test->TestTrue(TEXT("Dragged face preserves selected identity"),Actor->GetDisplayedTile()==Tile);
        Test->TestTrue(TEXT("Dragged face uses authored mesh and initialized material"),Actor->IsUsingPackTileAsset() && Actor->PackFaceMesh->IsVisible() && Actor->PackFaceMesh->GetMaterial(0));
        Test->TestEqual(TEXT("Dragged authored mesh is selected value"),Actor->PackFaceMesh->GetStaticMesh()->GetName(),FString::Printf(TEXT("SM_Domino_%d%d"),Tile.Left,Tile.Right));
        Test->TestTrue(TEXT("Drag has normal placed scale"),Actor->GetActorScale3D().Equals(Expected.GetScale3D(),.001f));
        if(bSnapped) Test->TestTrue(TEXT("Endpoint change matches full placed pose and ordered pips"),Actor->GetActorTransform().Equals(Expected,.001f) && Actor->GetDisplayedTile().Left==ExpectedA && Actor->GetDisplayedTile().Right==ExpectedB);
        Test->TestTrue(TEXT("Oversized Slate ghost is removed"),HUD()->GetWidgetFromName(TEXT("HandDragGhost"))==nullptr);
    }
public:
    FInteraction(FAutomationTestBase* InTest,ULevelEditorPlaySettings* InSettings):Test(InTest),PlaySettings(InSettings){}
    bool Update() override
    {
        const double Now=FPlatformTime::Seconds();
        if(Now>Deadline){Test->AddError(FString::Printf(TEXT("PIE mouse fixture timeout phase %d case %d"),Phase,Case));return true;}
        if(Now<Next)return false;
        for(const auto& C:GEngine->GetWorldContexts()) if(C.WorldType==EWorldType::PIE && C.World())
            if(auto* P=Cast<ADominoPlayerController>(C.World()->GetFirstPlayerController()))PC=P;
        if(!PC.IsValid())return false;
        if(Phase==0)
        {
            auto* Account=PC->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
            if(!Account || !PC->IsShowingMainMenu())return false;
            Transport=MakeShared<FTransport>(); Account->InstallTestServices(Transport.ToSharedRef(),MakeShared<FStore>());
            const FString Id=TEXT("11111111-1111-4111-8111-111111111111");
            Account->Login(TEXT("drag@example.invalid"),TEXT("drag-fixture-only"));
            Transport->Reply(EDominonlineAccountRequest::Login,FString::Printf(TEXT("{\"access_token\":\"visual.fixture.token\",\"refresh_token\":\"visual-fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),*Id));
            Transport->Reply(EDominonlineAccountRequest::Profile,FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"drag_fixture\",\"display_name\":\"Sənan\",\"level\":5,\"xp\":425,\"coins\":2000}]"),*Id));
            Transport->Reply(EDominonlineAccountRequest::Role,TEXT("\"player\""));
            Transport->Reply(EDominonlineAccountRequest::Progression,TEXT("[{\"level\":5,\"total_xp\":425,\"level_start_xp\":400,\"next_level\":6,\"next_level_xp\":500}]"));
            Test->TestTrue(TEXT("PIE uses isolated mock account"),Account->IsReady());
            PC->StartVsComputerFromMainMenu(); Phase=1;Next=Now+1;return false;
        }
        if(Phase==1)
        {
            if(PC->IsShowingMainMenu() || !State() || !State()->bHandActive || PC->IsGameplayPresentationBusy())return false;
            PC->SetViewMode(EDominoViewMode::ClassicTable);PC->GetViewRig()->CompleteCameraBlendForTest();
            Phase=2;
        }
        if(Phase==2)
        {
            const int32 Index=Case/2;
            FDominoDragTestAccessor::Configure(PC->GetWorld()->GetAuthGameMode<ADominoGameMode>(),Cases[Index].Left);
            HUD()->RefreshFromReplicatedState();
            PC->GetBoardVisualizer()->SetPresentationHistory(&State()->PublicPlayedTiles,false);
            PC->GetBoardVisualizer()->Tick(0);
            RequestBefore=PC->GetHUDRequestRevision();
            Phase=3;Next=Now+.5;return false;
        }
        if(Phase==3)
        {
            // Let the OS cursor warp/hover messages settle before the press.
            // Otherwise a queued move from the previous drop can classify the
            // next press as a horizontal reorder before our upward movement.
            Mouse(HandPoint(Case/2));Phase=31;Next=Now+.3;return false;
        }
        if(Phase==31)
        {
            Mouse(Pointer,1);
            Test->TestEqual(TEXT("Mouse down routed through real hand overlay"),HUD()->GetHandGestureStateName(),FString(TEXT("PRESSED")));
            Phase=4;Next=Now+.2;return false;
        }
        if(Phase==4)
        {
            Mouse(Pointer+FVector2D(0,-160));
            Test->TestEqual(TEXT("Mouse move captures actual board drag"),HUD()->GetHandGestureStateName(),FString(TEXT("BOARD DRAG")));
            Phase=5;Next=Now+.4;return false;
        }
        if(Phase==5)
        {
            const auto Tile=Cases[Case/2];
            Test->TestEqual(TEXT("Dragged selected hand identity"),HUD()->GetSelectedHandIndex(),Case/2);
            Test->TestTrue(TEXT("Real PIE context, not standalone fixture"),PC->GetWorld()->WorldType==EWorldType::PIE);
            Test->TestTrue(TEXT("Exact legal target exists"),PC->GetBoardVisualizer()->GetPlacementPreview(State()->PublicPlayedTiles,Tile,Case%2,Expected,ExpectedA,ExpectedB));
            CheckActor(false);Capture(TEXT("FreeDrag"));Phase=6;return false;
        }
        if(Phase==6)
        {
            // Visit both ends while holding the same press, then finish on the tested end.
            FVector2D Center;
            if(!Targets()->GetDestinationCenter(1-Case%2,Center)){Test->AddError(TEXT("Other legal end is not available"));return true;}
            Mouse(Targets()->GetCachedGeometry().LocalToAbsolute(Center));
            Phase=7;Next=Now+.3;return false;
        }
        if(Phase==7)
        {
            FVector2D Center;Targets()->GetDestinationCenter(Case%2,Center);
            Mouse(Targets()->GetCachedGeometry().LocalToAbsolute(Center));
            Phase=8;Next=Now+.4;return false;
        }
        if(Phase==8){CheckActor(true);Capture(TEXT("Endpoint"));Phase=9;return false;}
        if(Phase==9)
        {
            Mouse(Pointer,2);
            FDominoDragTestAccessor::FreezeTimers(PC->GetWorld()->GetAuthGameMode<ADominoGameMode>());
            Phase=10;Next=Now+.6;return false;
        }
        if(Phase==10)
        {
            HUD()->RefreshFromReplicatedState();
            Test->TestEqual(TEXT("Release routes exactly one actual placement request"),PC->GetHUDRequestRevision(),RequestBefore+1);
            Test->TestEqual(TEXT("Authoritative PIE board adds exactly one tile"),State()->PublicPlayedTiles.Num(),4);
            const auto* Placed=State()->PublicPlayedTiles.FindByPredicate([](const auto& T){return T.PlacementSequence==3;});
            Test->TestTrue(TEXT("Actual placed state retains selected values"),Placed && FDominoTile(Placed->LeftPip,Placed->RightPip)==Cases[Case/2]);
            Test->TestTrue(TEXT("Release clears dragged mesh"),DragActor() && DragActor()->IsHidden());
            Test->TestEqual(TEXT("Successful move advances authoritative turn"),State()->CurrentPlayerIndex,1);
            // Refresh the real visualizer from the authoritative placed history.
            auto* Board=PC->GetBoardVisualizer(); Board->SetPresentationHistory(&State()->PublicPlayedTiles,false);Board->Tick(0);
            Phase=11;Next=Now+.4;return false;
        }
        if(Phase==11)
        {
            Capture(TEXT("Placed"));
            ++Case;Phase=Case<10?2:12;return false;
        }
        if(Phase==12)
        {
            FDominoDragTestAccessor::Configure(PC->GetWorld()->GetAuthGameMode<ADominoGameMode>(),2);
            HUD()->RefreshFromReplicatedState();RequestBefore=PC->GetHUDRequestRevision();
            Phase=13;Next=Now+.5;return false;
        }
        if(Phase==13){Mouse(HandPoint(4));Phase=131;Next=Now+.3;return false;}
        if(Phase==131){Mouse(Pointer,1);Phase=14;Next=Now+.2;return false;}
        if(Phase==14){Mouse(Pointer+FVector2D(0,-170));Phase=15;Next=Now+.3;return false;}
        if(Phase==15)
        {
            Test->TestTrue(TEXT("Illegal 66 has no legal destinations on open 2"),Targets()->GetTargets().IsEmpty());
            Mouse(Pointer,2);Phase=16;Next=Now+.3;return false;
        }
        if(Phase==16)
        {
            Test->TestEqual(TEXT("Illegal drag submits no request"),PC->GetHUDRequestRevision(),RequestBefore);
            Test->TestEqual(TEXT("Illegal drag does not change authoritative board"),State()->PublicPlayedTiles.Num(),3);
            Test->TestTrue(TEXT("Invalid release clears dragged mesh"),DragActor() && DragActor()->IsHidden());
            Phase=17;Next=Now+.3;return false;
        }
        if(Phase==17){Mouse(HandPoint(2));Phase=171;Next=Now+.3;return false;}
        if(Phase==171){Mouse(Pointer,1);Phase=18;Next=Now+.2;return false;}
        if(Phase==18){Mouse(Pointer+FVector2D(0,-170));Phase=19;Next=Now+.3;return false;}
        if(Phase==19)
        {
            FSlateApplication::Get().ReleaseAllPointerCapture();bDown=false;
            Test->TestEqual(TEXT("Capture loss cancels actual hand surface"),HUD()->GetHandGestureStateName(),FString(TEXT("IDLE")));
            Test->TestTrue(TEXT("Cancelled drag hides its mesh"),DragActor() && DragActor()->IsHidden());
            Test->TestEqual(TEXT("Cancel never submits a request"),PC->GetHUDRequestRevision(),RequestBefore);
            Test->AddInfo(TEXT("PIE D3D11: real Slate mouse down/move/capture/up dispatched to hand surface; no direct Begin/Move/EndHandPointer calls. Five deterministic values x both ends, endpoint switching, actual authoritative release, illegal release and capture-loss cancel. Physical Android/network session not tested."));
            return true;
        }
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoDragPIETest,"Dominonline.P0.DragPreview.PIE",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ProductFilter)
bool FDominoDragPIETest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("DominoDragPIE"))) {AddError(TEXT("Requires explicit -DominoDragPIE -d3d11 in the Editor (no -game)."));return false;}
    if(GEditor->PlayWorld){AddError(TEXT("PIE already active; this fixture will not replace a user's active play session."));return false;}
    auto* Settings=DuplicateObject<ULevelEditorPlaySettings>(GetDefault<ULevelEditorPlaySettings>(),GetTransientPackage());
    Settings->NewWindowWidth=1280;Settings->NewWindowHeight=720;Settings->CenterNewWindow=true;
    Settings->SetPlayNetMode(PIE_Standalone);Settings->SetPlayNumberOfClients(1);Settings->SetRunUnderOneProcess(true);
    FRequestPlaySessionParams Params;Params.EditorPlaySettings=Settings;Params.bAllowOnlineSubsystem=false;
    Params.GlobalMapOverride=TEXT("/Game/Maps/CafeGameplay_V2");
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Maps/CafeGameplay_V2")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIEForAutomationCommand(Params));
    ADD_LATENT_AUTOMATION_COMMAND(DominoDragPIE::FInteraction(this,Settings));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
