#include "DominoGameMode.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoViewRig.h"
#include "DominoText.h"
#include "DominoBoardLayout.h"
#include "Domino3DPrototype.h"
#include "DominoPresentationAudio.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Camera/CameraComponent.h"

#if WITH_DEV_AUTOMATION_TESTS
struct FDominoSeatSelectionTestAccessor
{
    static void Setup(ADominoGameMode& Mode,ADominoGameState& State){Mode.TestGameStateOverride=&State;Mode.bSeatSelectionTestOverride=true;Mode.RefreshPublicGameState();}
    static void Join(ADominoGameMode& Mode,ADominoGameState& State,ADominoPlayerController& PC,ADominoPlayerState& PS)
    {PC.SetPlayerState(&PS);State.AddPlayerState(&PS);Mode.HandleControllerJoined(&PC);}
    static void Host(ADominoGameMode& Mode,ADominoPlayerController& PC){Mode.LobbyHost=&PC;}
    static void Leave(ADominoGameMode& Mode,ADominoGameState& State,ADominoPlayerController& PC,ADominoPlayerState& PS)
    {Mode.HandleControllerLeaving(&PC);State.RemovePlayerState(&PS);}
    static void Turn(ADominoGameMode& Mode, bool bPlayable)
    {
        Mode.Board=FDominoBoard{}; Mode.Board.PlaceFirstTile(FDominoTile(6,6));
        Mode.ServerHands={{bPlayable?FDominoTile(6,3):FDominoTile(1,2),FDominoTile(2,3)},
            {FDominoTile(6,1),FDominoTile(3,4)},{FDominoTile(6,2)},{FDominoTile(6,4)}};
        Mode.TurnState=FDominoTurnState{};Mode.TurnState.Initialize(0);
        Mode.GameplayPhase=EDominoGameplayPhase::TurnInProgress;Mode.RefreshPublicGameState();
    }
};
namespace
{
    UWorld* SeatTestWorld()
    {
        const FString Name=TEXT("CafeGameplay_V2_Usability_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
        UPackage* Package=CreatePackage(*(TEXT("/Engine/Transient/")+Name)); Package->SetFlags(RF_Transient);
        UWorld* World=NewObject<UWorld>(Package,*Name);
        World->WorldType=EWorldType::GamePreview;
        GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
        World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
            .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
        return World;
    }
    void CloseSeatTestWorld(UWorld* World){World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSeatSelectionTest,"Dominonline.MobileUsability.SeatAuthority",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoSeatSelectionTest::RunTest(const FString&)
{
    UWorld* World=SeatTestWorld();
    auto* Mode=World->SpawnActor<ADominoGameMode>();auto* State=World->SpawnActor<ADominoGameState>();
    FDominoSeatSelectionTestAccessor::Setup(*Mode,*State);
    TArray<ADominoPlayerController*> PC;TArray<ADominoPlayerState*> PS;
    for(int32 I=0;I<4;++I)
    {
        PC.Add(World->SpawnActor<ADominoPlayerController>());PS.Add(World->SpawnActor<ADominoPlayerState>());
        PS[I]->SetPlayerName(FString::Printf(TEXT("Friend%d"),I)); PS[I]->SeatIndex=3;
        FDominoSeatSelectionTestAccessor::Join(*Mode,*State,*PC[I],*PS[I]);
        TestEqual(TEXT("Connection never silently chooses a team"),PS[I]->SeatIndex,INDEX_NONE);
    }
    FDominoSeatSelectionTestAccessor::Host(*Mode,*PC[0]);
    TestEqual(TEXT("Four unseated humans still count toward room capacity"),Mode->GetLobbyPlayerCount(),4);
    TestFalse(TEXT("Unseated humans cannot start"),Mode->CanStartMatchFromLobby());
    TestFalse(TEXT("Friend room cannot be filled with computer players"),Mode->TryStartVsComputerFromLobby(PC[0],3,FRandomStream(3)).IsSuccess());
    TestTrue(TEXT("First claimant wins contested seat"),Mode->RequestLobbySeat(PC[0],2));
    TestFalse(TEXT("Second serialized simultaneous claimant is rejected"),Mode->RequestLobbySeat(PC[1],2));
    TestTrue(TEXT("Choose a different seat"),Mode->RequestLobbySeat(PC[1],1));
    TestFalse(TEXT("Occupied-seat change rejected"),Mode->RequestLobbySeat(PC[1],2));
    TestEqual(TEXT("Rejected change preserves the old seat"),PS[1]->SeatIndex,1);
    TestTrue(TEXT("Atomic successful change"),Mode->RequestLobbySeat(PC[0],0));
    TestFalse(TEXT("Previous seat is released"),Mode->IsLobbySeatOccupied(2));
    TestTrue(TEXT("Stand up"),Mode->RequestLobbySeat(PC[1],INDEX_NONE));
    TestEqual(TEXT("Standing keeps connected capacity"),Mode->GetLobbyPlayerCount(),4);
    for(int32 I=0;I<4;++I)
    {
        TestTrue(TEXT("Explicit seat choice"),Mode->RequestLobbySeat(PC[I],I));
        TestEqual(TEXT("Team mapping is 0,1,0,1"),PS[I]->DominoTeamIndex,I%2);
        TestTrue(TEXT("Ready accepted for a seated player"),Mode->SetLobbyReady(PC[I],true));
    }
    TestTrue(TEXT("Four connected seated ready humans can start"),Mode->CanStartMatchFromLobby());
    TestFalse(TEXT("A client cannot start even when full"),Mode->TryStartMatchForController(PC[1],3,FRandomStream(4)).IsSuccess());
    FDominoSeatSelectionTestAccessor::Leave(*Mode,*State,*PC[3],*PS[3]);
    TestFalse(TEXT("Disconnect releases lobby seat"),Mode->IsLobbySeatOccupied(3));
    TestEqual(TEXT("Disconnected member removed"),Mode->GetLobbyPlayerCount(),3);
    TestFalse(TEXT("Disconnect blocks start"),Mode->CanStartMatchFromLobby());
    auto* Reconnect=World->SpawnActor<ADominoPlayerController>();auto* RePS=World->SpawnActor<ADominoPlayerState>();
    FDominoSeatSelectionTestAccessor::Join(*Mode,*State,*Reconnect,*RePS);
    TestEqual(TEXT("Reconnect must explicitly choose its team again"),RePS->SeatIndex,INDEX_NONE);
    Mode->RequestLobbySeat(Reconnect,3); Mode->SetLobbyReady(Reconnect,true);
    TestTrue(TEXT("Host starts four-human match"),Mode->TryStartMatchForController(PC[0],3,FRandomStream(7)).IsSuccess());
    TestEqual(TEXT("Existing deal retained"),Mode->GetTotalServerTileCount(),28);
    TestFalse(TEXT("In-match seat change blocked"),Mode->RequestLobbySeat(PC[0],2));
    TestFalse(TEXT("In-match stand-up blocked"),Mode->RequestLobbySeat(PC[0],INDEX_NONE));
    FDominoSeatSelectionTestAccessor::Leave(*Mode,*State,*Reconnect,*RePS);
    TestFalse(TEXT("A disconnected friend is never silently replaced by a bot"),State->PublicSeatBotControlled[3]);
    TestFalse(TEXT("A human room never schedules a bot turn"),Mode->ShouldBotActForCurrentTurn(3));
    CloseSeatTestWorld(World);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoUsabilityCameraTest,"Dominonline.MobileUsability.CameraBounds",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoUsabilityCameraTest::RunTest(const FString&)
{
    UWorld* World=SeatTestWorld(); auto* Rig=World->SpawnActor<ADominoViewRig>();
    Rig->DispatchBeginPlay(); Rig->SetFrontEndComposition(false);
    for(const FIntPoint Viewport:{FIntPoint(720,1280),FIntPoint(1080,2400),FIntPoint(1280,720)})
    {
        Rig->SetPresentationViewport(Viewport);
        Rig->ZoomCamera(.001f);TestTrue(TEXT("Zoom-in is clamped"),Rig->GetZoomScale()>=.72f);
        Rig->ZoomCamera(10000);TestTrue(TEXT("Zoom-out is clamped"),Rig->GetZoomScale()<=2.8f);
        Rig->PanCamera(FVector2D(100000,-100000));TestTrue(TEXT("Pan stays inside table navigation bounds"),Rig->GetPanOffset().Size()<=68);
        Rig->SetCameraOrbitYaw(10000);TestTrue(TEXT("Orbit has a safe limit"),FMath::Abs(Rig->GetCameraOrbitYaw())<=30.f);
        Rig->ResetNavigation();Rig->SetCameraOrbitYaw(0);
        FBox Bounds(FVector(-48,-48,75),FVector(48,48,81));
        Bounds+=FVector(-48,-12,82);
        Rig->FitLocalBounds(Bounds);Rig->CompleteCameraBlendForTest();
        FMinimalViewInfo View;Rig->CalcCamera(.1f,View);
        const FTransform Inverse=Rig->GetActorTransform().Inverse();
        TestTrue(TEXT("Camera stays above the table and below the non-colliding ceiling"),Inverse.TransformPosition(View.Location).Z>=108 && Inverse.TransformPosition(View.Location).Z<=290);
        const auto* Camera=Rig->GetCameraForMode(Rig->GetViewMode());
        const FVector Forward=View.Rotation.Vector(),Right=View.Rotation.RotateVector(FVector::YAxisVector),Up=View.Rotation.RotateVector(FVector::ZAxisVector);
        const float Aspect=float(Viewport.X)/Viewport.Y, Tan=FMath::Tan(FMath::DegreesToRadians(View.FOV*.5f));
        const float TanV=Rig->IsPortraitPresentation()?Tan/Camera->AspectRatio:Tan/Aspect;
        const float TanH=Rig->IsPortraitPresentation()?TanV*Aspect:Tan;
        for(int32 I=0;I<8;++I)
        {
            const FVector P((I&1)?Bounds.Max.X:Bounds.Min.X,(I&2)?Bounds.Max.Y:Bounds.Min.Y,(I&4)?Bounds.Max.Z:Bounds.Min.Z);
            const FVector Delta=Rig->GetActorTransform().TransformPosition(P)-View.Location;
            const float Depth=FVector::DotProduct(Delta,Forward);
            TestTrue(TEXT("Fit keeps every edge in front and inside horizontal viewport"),Depth>0 && FMath::Abs(FVector::DotProduct(Delta,Right))<Depth*TanH);
            TestTrue(TEXT("Fit reserves vertical room for HUD and hand"),FMath::Abs(FVector::DotProduct(Delta,Up))<Depth*TanV*.6f);
        }
        Rig->ResetNavigation();TestEqual(TEXT("Reset restores preferred zoom"),Rig->GetZoomScale(),1.f);
    }
    CloseSeatTestWorld(World);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoBilingualTest,"Dominonline.MobileUsability.LanguagePersistence",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoBilingualTest::RunTest(const FString&)
{
    const FString Previous=DominoText::GetLanguage();
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Tests")/(TEXT("UsabilityLanguage-")+FGuid::NewGuid().ToString(EGuidFormats::Digits)+TEXT(".ini")));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    FFileHelper::SaveStringToFile(TEXT("[Dominonline.Localization]\n"),*Path); GConfig->LoadFile(Path);
    const FText Live=DominoText::Text(TEXT("CHOOSE YOUR SEAT"));
    TestTrue(TEXT("Select Azerbaijani"),DominoText::SetLanguage(TEXT("az"),Path));
    TestEqual(TEXT("Unreal live text changes without rebuilding widgets"),Live.ToString(),FString(TEXT("YERİNİ SEÇ")));
    TestEqual(TEXT("AZ format keeps username intact"),DominoText::Format(TEXT("Seat %d · Team %d\n%s\n%s"),2,0,TEXT("EnglishName"),TEXT("Hazırdır")),FString(TEXT("Yer 2 · Komanda 0\nEnglishName\nHazırdır")));
    TestTrue(TEXT("Select English"),DominoText::SetLanguage(TEXT("en"),Path));
    TestEqual(TEXT("English live caption"),Live.ToString(),FString(TEXT("CHOOSE YOUR SEAT")));
    const TCHAR* CoreCaptions[]={TEXT("CHOOSE YOUR SEAT"),TEXT("READY"),TEXT("PASS"),TEXT("START MATCH"),
        TEXT("FIT TABLE / SHOW ENTIRE CHAIN"),TEXT("RESET CAMERA"),TEXT("Cannot pass: you have a playable tile"),
        TEXT("Room name: %s\nInvite code: %s\nOpen Join Friend and enter the code and password.")};
    for(const auto* Caption:CoreCaptions)TestTrue(TEXT("Core authored UI is centrally localized"),DominoText::HasTranslation(Caption));
    TestTrue(TEXT("Player input is preserved even when it equals a caption"),
        DominoText::Format(TEXT("Seat %d · Team %d\n%s\n%s"),0,0,TEXT("READY"),TEXT("")) .Contains(TEXT("READY")));
    FString Saved;GConfig->GetString(TEXT("Dominonline.Localization"),TEXT("Language"),Saved,Path);
    TestEqual(TEXT("Language persisted independently"),Saved,FString(TEXT("en")));
    TestFalse(TEXT("Unknown language rejected"),DominoText::SetLanguage(TEXT("xx"),Path));
    DominoText::SetLanguage(Previous,FString());
    GConfig->UnloadFile(Path);IFileManager::Get().Delete(*Path);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoPassGestureTest,"Dominonline.MobileUsability.PassGestureAuthority",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FDominoPassGestureTest::RunTest(const FString&)
{
    FDominoTableDoubleTap Gesture;
    TestFalse(TEXT("One table tap does not pass"),Gesture.Tap(FVector2D(200,400),1,0,30));
    TestTrue(TEXT("Second nearby tap recognizes two knocks"),Gesture.Tap(FVector2D(206,402),1.2,0,30));
    TestFalse(TEXT("Third tap cannot repeat the pass"),Gesture.Tap(FVector2D(200,400),1.3,0,30));
    Gesture.Cancel();Gesture.Tap(FVector2D(200,400),2,0,30);
    TestFalse(TEXT("Camera drag distance does not count"),Gesture.Tap(FVector2D(300,400),2.2,0,30));
    Gesture.Cancel();Gesture.Tap(FVector2D(200,400),3,0,30);
    TestFalse(TEXT("Slow taps do not count"),Gesture.Tap(FVector2D(200,400),3.5,0,30));
    Gesture.Cancel();Gesture.Tap(FVector2D(200,400),4,0,30);Gesture.Cancel();
    TestFalse(TEXT("Pinch/UI/tile cancellation breaks the sequence"),Gesture.Tap(FVector2D(200,400),4.2,0,30));
    TestFalse(TEXT("A new timer epoch breaks the sequence"),Gesture.Tap(FVector2D(200,400),4.3,0,40));
    TestFalse(TEXT("Other player's turn breaks the sequence"),Gesture.Tap(FVector2D(200,400),4.4,1,40));
    UWorld* World=SeatTestWorld();auto* Mode=World->SpawnActor<ADominoGameMode>();auto* State=World->SpawnActor<ADominoGameState>();
    auto* PC=World->SpawnActor<ADominoPlayerController>();auto* PS=World->SpawnActor<ADominoPlayerState>();
    World->SetGameState(State);
    FDominoSeatSelectionTestAccessor::Setup(*Mode,*State);FDominoSeatSelectionTestAccessor::Join(*Mode,*State,*PC,*PS);
    Mode->RequestLobbySeat(PC,0);FDominoSeatSelectionTestAccessor::Turn(*Mode,true);
    TestFalse(TEXT("Authoritative rules reject pass with a legal tile"),Mode->TryPassForController(PC).IsSuccess());
    TestEqual(TEXT("Illegal pass preserves turn"),Mode->GetCurrentPlayerIndex(),0);
    TestEqual(TEXT("Illegal pass cannot announce successful sound"),State->ConfirmedPassSerial,0);
    FDominoSeatSelectionTestAccessor::Turn(*Mode,false);
    const float OriginalDeadline=State->ServerTimerEndTime;
    TestTrue(TEXT("Current pass snapshot accepted"),PC->IsPassTurnSnapshotCurrent(0,1,OriginalDeadline));
    State->ServerTimerEndTime+=20;
    TestFalse(TEXT("Timeout epoch rejects stale request even for same seat"),PC->IsPassTurnSnapshotCurrent(0,1,OriginalDeadline));
    TestTrue(TEXT("Authoritative legal pass advances once"),Mode->TryPassForController(PC).IsSuccess());
    TestEqual(TEXT("Successful pass announces one authoritative sound event"),State->ConfirmedPassSerial,1);
    TestEqual(TEXT("Turn advances to next player"),Mode->GetCurrentPlayerIndex(),1);
    TestFalse(TEXT("Duplicate pass from previous player is rejected"),Mode->TryPassForController(PC).IsSuccess());
    TestEqual(TEXT("Duplicate cannot announce another sound event"),State->ConfirmedPassSerial,1);
    TestEqual(TEXT("Duplicate keeps next player's turn"),Mode->GetCurrentPlayerIndex(),1);
    TestEqual(TEXT("Passing never changes played tile count"),Mode->GetAuthoritativeBoard().GetPlayedTileCount(),1);
    CloseSeatTestWorld(World);return true;
}
#endif
