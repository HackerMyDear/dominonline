#if WITH_DEV_AUTOMATION_TESTS
#include "DominoMobilePresentation.h"
#include "DominoPresentationStyle.h"
#include "DominoPlayerController.h"
#include "DominoMainMenuWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoPlayerState.h"
#include "DominoViewRig.h"
#include "Camera/CameraComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/WrapBox.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

struct FDominoMobilePresentationTestAccessor
{
    static void Bind(ADominoPlayerController& Controller, ADominoViewRig& Rig)
    { Controller.ViewRig = &Rig; Controller.bInMainMenu = false; }
    static void Layout(UDominoPrototypeHUDWidget& HUD, FIntPoint Viewport) { HUD.UpdateResponsiveLayout(Viewport); }
    static void Layout(UDominoMainMenuWidget& Menu, FIntPoint Viewport) { Menu.UpdateResponsiveLayout(Viewport); }
    static void BuildMenu(UDominoMainMenuWidget& Menu) { Menu.BuildCafeWidgetTree(); }
    static bool MenuPrimaryInMobileGrid(const UDominoMainMenuWidget& Menu)
    { return Menu.CafePrimaryActionSize && Menu.CafePrimaryActionSize->GetParent() == Menu.CafeActionWrap.Get(); }
    static bool MenuPrimaryIsFirstInMobileGrid(const UDominoMainMenuWidget& Menu)
    { return Menu.CafeActionWrap && Menu.CafeActionWrap->GetChildAt(0) == Menu.CafePrimaryActionSize.Get(); }
    static bool MenuPrimaryIsSeparate(const UDominoMainMenuWidget& Menu)
    { return Menu.CafePrimaryActionSize && Menu.CafePrimaryBorder && Menu.CafePrimaryBorder->GetContent() == Menu.CafePrimaryActionSize.Get(); }
    static void ResetMenu(UDominoMainMenuWidget& Menu) { Menu.ReturnToMainPanel(); }
    static bool MenuRegionsDoNotOverlap(const UDominoMainMenuWidget& Menu, FIntPoint Viewport)
    {
        auto SlotOf = [](const UWidget* Widget) { return Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr; };
        auto Overlap = [](const UCanvasPanelSlot* A, const UCanvasPanelSlot* B)
        {
            if (!A || !B) return true;
            const FVector2D AP = A->GetPosition(), AS = A->GetSize();
            const FVector2D BP = B->GetPosition(), BS = B->GetSize();
            return AP.X < BP.X + BS.X && AP.X + AS.X > BP.X && AP.Y < BP.Y + BS.Y && AP.Y + AS.Y > BP.Y;
        };
        const UCanvasPanelSlot* Logo = SlotOf(Menu.CafeLogoBorder.Get());
        const UCanvasPanelSlot* Actions = SlotOf(Menu.CafeActionsBorder.Get());
        if (!Logo || !Actions) return false;
        if (DominoMobilePresentation::IsPortrait(Viewport)) return !Overlap(Logo, Actions);
        const UCanvasPanelSlot* Primary = SlotOf(Menu.CafePrimaryBorder.Get());
        return Primary && !Overlap(Logo, Primary) && !Overlap(Primary, Actions) && !Overlap(Logo, Actions);
    }
    static bool MenuCardsMeetMobileTouchMinimum(const UDominoMainMenuWidget& Menu)
    {
        auto Accessible = [](const USizeBox* Size)
        {
            return Size && Size->GetWidthOverride() >= DominoPresentationStyle::MobileControlHeight
                && Size->GetHeightOverride() >= DominoPresentationStyle::MobileControlHeight;
        };
        if (!Accessible(Menu.CafePrimaryActionSize.Get())) return false;
        for (const auto& Size : Menu.CafeActionSizes) if (!Accessible(Size.Get())) return false;
        return true;
    }
    static FVector2D Design(const UDominoPrototypeHUDWidget& HUD)
    { return FVector2D(HUD.CafeDesignSize->GetWidthOverride(), HUD.CafeDesignSize->GetHeightOverride()); }
    static FVector2D Design(const UDominoMainMenuWidget& Menu)
    { return FVector2D(Menu.CafeDesignSize->GetWidthOverride(), Menu.CafeDesignSize->GetHeightOverride()); }
    static void SimulateHorizontalPointerDrag(ADominoPlayerController& Controller, float Pixels, float DeltaTime)
    { Controller.ApplyCameraPointerDelta(Pixels, DeltaTime); }
};

namespace DominoMobilePresentationTests
{
    UWorld* CreateWorld()
    {
        const FString WorldName = FString::Printf(TEXT("CafeGameplay_V2_MobileLayoutTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
        UPackage* Package = CreatePackage(*(TEXT("/Engine/Transient/") + WorldName));
        Package->SetFlags(RF_Transient);
        UWorld* World = NewObject<UWorld>(Package, *WorldName);
        World->WorldType = EWorldType::GamePreview;
        GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
        World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
            .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
        return World;
    }
    void DestroyWorld(UWorld* World) { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoOrientationPreferenceTest, "Dominonline.AndroidHotfix.Unit.Preference",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoOrientationPreferenceTest::RunTest(const FString&)
{
    const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("AndroidTestBuild/Hotfix/Tests") /
        FString::Printf(TEXT("Orientation-%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
    FFileHelper::SaveStringToFile(TEXT("[Dominonline.MobilePresentation]\n"), *Path);
    GConfig->LoadFile(Path);
    TestEqual(TEXT("Unconfigured preference keeps the working landscape gameplay default"),
        DominoMobilePresentation::LoadPreference(Path), EDominoGameplayOrientation::Landscape);
    DominoMobilePresentation::SavePreference(EDominoGameplayOrientation::Portrait, Path);
    GConfig->UnloadFile(Path); GConfig->LoadFile(Path);
    TestEqual(TEXT("Portrait persists through a new config read"), DominoMobilePresentation::LoadPreference(Path), EDominoGameplayOrientation::Portrait);
    DominoMobilePresentation::SavePreference(EDominoGameplayOrientation::Landscape, Path);
    GConfig->UnloadFile(Path); GConfig->LoadFile(Path);
    TestEqual(TEXT("Landscape persists through a new config read"), DominoMobilePresentation::LoadPreference(Path), EDominoGameplayOrientation::Landscape);
    GConfig->SetString(TEXT("Dominonline.MobilePresentation"), TEXT("GameplayOrientation"), TEXT("Invalid"), Path);
    TestEqual(TEXT("Unexpected values fall back safely"), DominoMobilePresentation::LoadPreference(Path), EDominoGameplayOrientation::Landscape);
    GConfig->SetBool(TEXT("Dominonline.CameraControls"), TEXT("GyroscopeEnabled"), true, Path);
    TestFalse(TEXT("Gyroscope stays off until the player opts in, even after the old always-on default was saved"),
        DominoMobilePresentation::LoadCameraControlPreference(Path).bGyroscopeEnabled);
    FDominoCameraControlPreference CameraPreference;
    CameraPreference.bGyroscopeEnabled = true;
    CameraPreference.GyroscopeSensitivity = .85f;
    CameraPreference.TouchSensitivity = 1.15f;
    DominoMobilePresentation::SaveCameraControlPreference(CameraPreference, Path);
    GConfig->UnloadFile(Path); GConfig->LoadFile(Path);
    const FDominoCameraControlPreference ReloadedCamera = DominoMobilePresentation::LoadCameraControlPreference(Path);
    TestTrue(TEXT("Gyroscope opt-in persists locally"), ReloadedCamera.bGyroscopeEnabled);
    TestTrue(TEXT("Gyroscope sensitivity persists locally"), FMath::IsNearlyEqual(ReloadedCamera.GyroscopeSensitivity, .85f));
    TestTrue(TEXT("Touch sensitivity persists locally"), FMath::IsNearlyEqual(ReloadedCamera.TouchSensitivity, 1.15f));
    GConfig->UnloadFile(Path);
    TestFalse(TEXT("Tests never address the owner's real preference path"), Path == GGameUserSettingsIni);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoOrientationStateTest, "Dominonline.AndroidHotfix.Unit.OrientationState",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoOrientationStateTest::RunTest(const FString&)
{
    UWorld* World = DominoMobilePresentationTests::CreateWorld();
    auto* Controller = World->SpawnActor<ADominoPlayerController>();
    auto* Rig = World->SpawnActor<ADominoViewRig>();
    auto* State = World->SpawnActor<ADominoGameState>();
    auto* Player = World->SpawnActor<ADominoPlayerState>();
    FDominoMobilePresentationTestAccessor::Bind(*Controller, *Rig);
    Rig->SetFrontEndComposition(false);
    const FTransform ClassicLandscape = Rig->ClassicCamera->GetRelativeTransform();
    const FTransform ImmersiveLandscape = Rig->ImmersiveLookPivot->GetRelativeTransform();
    const float LandscapeFOV = Rig->ClassicCamera->FieldOfView;
    const FTransform Seat = Rig->LocalSeatAnchor->GetRelativeTransform();
    State->PublicPlayedTiles = {{6,6,6,6,0,INDEX_NONE},{6,4,6,4,1,1}};
    State->TeamASetScore = 37; State->CurrentPlayerIndex = 2; State->ServerTimerEndTime = 123.f;
    Player->PrivateHand = {FDominoTile(2,3), FDominoTile(5,5)};
    const auto BoardBefore = State->PublicPlayedTiles;
    const auto HandBefore = Player->PrivateHand;
    const int32 Revision = Controller->GetHUDRequestRevision();
    for (int32 Cycle = 0; Cycle < 4; ++Cycle)
    {
        Controller->SetGameplayOrientation(EDominoGameplayOrientation::Portrait, false);
        TestEqual(TEXT("Legacy portrait requests leave the game in landscape"), Controller->GetGameplayOrientation(), EDominoGameplayOrientation::Landscape);
        Controller->ApplyPresentationViewport(FIntPoint(720, 1280));
        TestTrue(TEXT("Actual portrait viewport activates a distinct framed camera"), Rig->IsPortraitPresentation() &&
            !Rig->ClassicCamera->GetRelativeTransform().Equals(ClassicLandscape) && Rig->ClassicCamera->bOverrideAspectRatioAxisConstraint);
        TestEqual(TEXT("Portrait preserves vertical table scale"), Rig->ClassicCamera->AspectRatioAxisConstraint.GetValue(), AspectRatio_MaintainYFOV);
        TestTrue(TEXT("Portrait camera is physically closer to the table than landscape"),
            Rig->ClassicCamera->GetRelativeLocation().Size() < ClassicLandscape.GetLocation().Size());
        Controller->SetGameplayOrientation(EDominoGameplayOrientation::Landscape, false);
        // A request alone cannot invent dimensions before Android's resize arrives.
        TestTrue(TEXT("Requested rotation waits for the actual viewport"), Controller->IsPortraitPresentation());
        Controller->ApplyPresentationViewport(FIntPoint(1280, 720));
        TestTrue(TEXT("Landscape restores authored camera and pivot exactly"),
            Rig->ClassicCamera->GetRelativeTransform().Equals(ClassicLandscape) &&
            Rig->ImmersiveLookPivot->GetRelativeTransform().Equals(ImmersiveLandscape) && Rig->ClassicCamera->FieldOfView == LandscapeFOV &&
            !Rig->ClassicCamera->bOverrideAspectRatioAxisConstraint);
    }
    TestTrue(TEXT("Same world, rig, board and hand survive repeated switching"), Controller->GetWorld() == World &&
        Controller->GetViewRig() == Rig && State->PublicPlayedTiles == BoardBefore && Player->PrivateHand == HandBefore);
    TestTrue(TEXT("No turn, score, timer or chair anchor changes"), State->CurrentPlayerIndex == 2 &&
        State->TeamASetScore == 37 && State->ServerTimerEndTime == 123.f && Rig->LocalSeatAnchor->GetRelativeTransform().Equals(Seat));
    TestEqual(TEXT("No gameplay RPC is routed"), Controller->GetHUDRequestRevision(), Revision);
    Controller->ApplyPresentationViewport(FIntPoint(0,0));
    TestEqual(TEXT("Transient zero viewport is ignored"), Controller->GetPresentationViewport(), FIntPoint(1280,720));
    DominoMobilePresentationTests::DestroyWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoCameraControlMathTest, "Dominonline.AndroidHotfix.Unit.CameraControlMath",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoCameraControlMathTest::RunTest(const FString&)
{
    TestTrue(TEXT("Portrait yaw uses the screen-relative Z motion axis"), FMath::IsNearlyEqual(
        DominoMobilePresentation::HorizontalTiltRadians(FVector(0.f, 0.f, -.2f), true, false), .2f));
    TestTrue(TEXT("Landscape-left yaw uses the Y motion axis"), FMath::IsNearlyEqual(
        DominoMobilePresentation::HorizontalTiltRadians(FVector(0.f, .2f, 0.f), false, false), .2f));
    TestTrue(TEXT("Landscape-right sensor sign is normalized"), FMath::IsNearlyEqual(
        DominoMobilePresentation::HorizontalTiltRadians(FVector(0.f, -.2f, 0.f), false, true), .2f));
    TestEqual(TEXT("Small sensor noise is removed by the dead zone"),
        DominoMobilePresentation::ApplyAngularDeadZone(.01f, .02f), 0.f);
    TestTrue(TEXT("Motion outside the dead zone remains continuous"), FMath::IsNearlyEqual(
        DominoMobilePresentation::ApplyAngularDeadZone(.05f, .02f), .03f));

    UWorld* World = DominoMobilePresentationTests::CreateWorld();
    auto* Controller = World->SpawnActor<ADominoPlayerController>();
    auto* Rig = World->SpawnActor<ADominoViewRig>();
    FDominoMobilePresentationTestAccessor::Bind(*Controller, *Rig);
    Rig->SetFrontEndComposition(false);
    Controller->ApplyPresentationViewport(FIntPoint(720, 1280));
    const FTransform SeatBefore = Rig->LocalSeatAnchor->GetRelativeTransform();
    const FVector ClassicBefore = Rig->ClassicCamera->GetRelativeLocation();
    FDominoMobilePresentationTestAccessor::SimulateHorizontalPointerDrag(*Controller, 72.f, 1.f / 60.f);
    TestTrue(TEXT("Mouse/touch shared drag path orbits the Classic camera"),
        Controller->GetCameraOrbitYaw() > 0.f && !Rig->ClassicCamera->GetRelativeLocation().Equals(ClassicBefore));
    TestTrue(TEXT("Camera orbit does not move table seat anchors"), Rig->LocalSeatAnchor->GetRelativeTransform().Equals(SeatBefore));
    Controller->SetImmersiveLookYaw(100.f);
    TestTrue(TEXT("V2 camera orbit is clamped to a restrained angle"), FMath::IsNearlyEqual(Controller->GetCameraOrbitYaw(), 30.f));
    Controller->ResetCameraOrbit();
    TestTrue(TEXT("Reset camera recenters the local orbit"), FMath::IsNearlyZero(Controller->GetCameraOrbitYaw(), .1f));
    DominoMobilePresentationTests::DestroyWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoResponsiveLayoutTest, "Dominonline.AndroidHotfix.Unit.ResponsiveLayout",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoResponsiveLayoutTest::RunTest(const FString&)
{
    UWorld* World = DominoMobilePresentationTests::CreateWorld();
    auto* State = World->SpawnActor<ADominoGameState>();
    auto* Player = World->SpawnActor<ADominoPlayerState>();
    Player->PrivateHand = {FDominoTile(6,6),FDominoTile(6,4),FDominoTile(2,3),FDominoTile(3,5),FDominoTile(1,2),FDominoTile(4,4),FDominoTile(0,2)};
    auto* HUD = NewObject<UDominoPrototypeHUDWidget>(World);
    HUD->AddToRoot();
    HUD->Initialize(); HUD->InitializeWithState(nullptr, State, Player); HUD->TakeWidget();
    auto* Menu = NewObject<UDominoMainMenuWidget>(World);
    Menu->AddToRoot();
    Menu->Initialize(); FDominoMobilePresentationTestAccessor::BuildMenu(*Menu);
    const FIntPoint Sizes[] = {FIntPoint(1920,1080), FIntPoint(1600,900), FIntPoint(1366,768), FIntPoint(1280,720),
        FIntPoint(2560,1440), FIntPoint(3440,1440), FIntPoint(854,480), FIntPoint(720,1280),
        FIntPoint(720,1560), FIntPoint(720,1600), FIntPoint(1080,1920),
        FIntPoint(2848,1312), FIntPoint(1312,2848), FIntPoint(1563,720)};
    for (FIntPoint Viewport : Sizes)
    {
        FDominoMobilePresentationTestAccessor::ResetMenu(*Menu);
        FDominoMobilePresentationTestAccessor::Layout(*HUD, Viewport);
        FDominoMobilePresentationTestAccessor::Layout(*Menu, Viewport);
        const FVector2D Design = DominoMobilePresentation::DesignSize(Viewport);
        const FVector2D HudDesign = DominoMobilePresentation::HudDesignSize(Viewport);
        TestTrue(TEXT("HUD design follows portrait and tall-phone dimensions"), FDominoMobilePresentationTestAccessor::Design(*HUD).Equals(HudDesign));
        if (!DominoMobilePresentation::IsPortrait(Viewport))
            TestTrue(FString::Printf(TEXT("Landscape HUD canvas matches the screen shape at %dx%d"), Viewport.X, Viewport.Y),
                FMath::IsNearlyEqual(HudDesign.X / HudDesign.Y, FMath::Max(16.f / 9.f, static_cast<float>(Viewport.X) / Viewport.Y), .01f));
        TestTrue(TEXT("Main-menu design follows the responsive canvas dimensions"), FDominoMobilePresentationTestAccessor::Design(*Menu).Equals(Design));
        const bool bPortrait = DominoMobilePresentation::IsPortrait(Viewport);
        TestEqual(FString::Printf(TEXT("Primary play action uses %s composition at %dx%d"), bPortrait ? TEXT("scrollable mobile cards") : TEXT("landscape primary card"), Viewport.X, Viewport.Y),
            FDominoMobilePresentationTestAccessor::MenuPrimaryInMobileGrid(*Menu), bPortrait);
        TestEqual(TEXT("Landscape play CTA remains in its own card"),
            FDominoMobilePresentationTestAccessor::MenuPrimaryIsSeparate(*Menu), !bPortrait);
        if (bPortrait)
            TestTrue(FString::Printf(TEXT("Mobile primary CTA is the first action at %dx%d"), Viewport.X, Viewport.Y),
                FDominoMobilePresentationTestAccessor::MenuPrimaryIsFirstInMobileGrid(*Menu));
        TestTrue(FString::Printf(TEXT("Menu brand, primary action and navigation regions do not overlap at %dx%d"), Viewport.X, Viewport.Y),
            FDominoMobilePresentationTestAccessor::MenuRegionsDoNotOverlap(*Menu, Viewport));
        TestTrue(FString::Printf(TEXT("Home cards retain at least a 48dp touch area at the 360dp reference width at %dx%d"), Viewport.X, Viewport.Y),
            FDominoMobilePresentationTestAccessor::MenuCardsMeetMobileTouchMinimum(*Menu));
        {
            for (const TCHAR* Name : {TEXT("CafeLogo"), TEXT("PrimaryPlayCard"), TEXT("CafeActions")})
            {
                UWidget* Widget = Menu->GetWidgetFromName(Name);
                if (bPortrait && Widget == Menu->GetWidgetFromName(TEXT("PrimaryPlayCard"))) continue;
                auto* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
                if (!TestNotNull(FString::Printf(TEXT("Menu card %s exists"), Name), Slot)) continue;
                TestTrue(FString::Printf(TEXT("Menu card %s fits design at %dx%d"), Name, Viewport.X, Viewport.Y),
                    Slot->GetPosition().X >= 0.f && Slot->GetPosition().Y >= 0.f &&
                    Slot->GetPosition().X + Slot->GetSize().X <= Design.X && Slot->GetPosition().Y + Slot->GetSize().Y <= Design.Y);
            }
        }
        const TCHAR* Names[] = {TEXT("CafeView"),TEXT("CafeScore"),TEXT("CafeTurn"),TEXT("CafeHand"),TEXT("CafeLook"),TEXT("InGameSettings")};
        for (const TCHAR* Name : Names)
        {
            UWidget* Widget = HUD->GetWidgetFromName(Name);
            auto* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
            if (!TestNotNull(FString::Printf(TEXT("%s exists"), Name), Slot)) continue;
            TestTrue(FString::Printf(TEXT("%s stays inside safe-area design at %dx%d"), Name, Viewport.X, Viewport.Y),
                Slot->GetPosition().X >= 0 && Slot->GetPosition().Y >= 0 &&
                Slot->GetPosition().X + Slot->GetSize().X <= HudDesign.X && Slot->GetPosition().Y + Slot->GetSize().Y <= HudDesign.Y);
        }
        if (!DominoMobilePresentation::IsPortrait(Viewport))
            if (auto* View = Cast<UCanvasPanelSlot>(HUD->GetWidgetFromName(TEXT("CafeView"))->Slot))
                TestTrue(FString::Printf(TEXT("Game buttons sit at the right edge at %dx%d"), Viewport.X, Viewport.Y),
                    HudDesign.X - (View->GetPosition().X + View->GetSize().X) <= 24.f);
        auto* Hand = Cast<UCanvasPanelSlot>(HUD->GetWidgetFromName(TEXT("CafeHand"))->Slot);
        TestTrue(TEXT("All seven readable 52-unit hand faces fit without overlapping touch targets"), Hand->GetSize().X >= 7.f * 72.f);
        TestEqual(TEXT("Responsive changes retain the displayed private hand"), HUD->GetDisplayedPrivateHand(), Player->PrivateHand);
        TestNull(TEXT("Main menu does not offer portrait switching"), Menu->GetWidgetFromName(TEXT("GameplayPortrait")));
        TestNull(TEXT("In-game menu does not offer portrait switching"), HUD->GetWidgetFromName(TEXT("InGamePortrait")));
        HUD->SetSettingsVisible(true); TestTrue(TEXT("In-game settings opens locally"), HUD->IsSettingsVisible());
        auto* Glass = HUD->GetWidgetFromName(TEXT("InGameGlassBlur"));
        auto* GlassSlot = Glass ? Cast<UCanvasPanelSlot>(Glass->Slot) : nullptr;
        auto* MenuPanel = HUD->GetWidgetFromName(TEXT("InGameSettings"));
        auto* MenuSlot = MenuPanel ? Cast<UCanvasPanelSlot>(MenuPanel->Slot) : nullptr;
        if (TestNotNull(TEXT("The settings panel has a blur surface"), GlassSlot) && MenuSlot)
        {
            TestEqual(TEXT("Frosted glass matches the settings bounds"), GlassSlot->GetSize(), MenuSlot->GetSize());
            TestTrue(TEXT("Frosted glass is behind the settings controls"), GlassSlot->GetZOrder() < MenuSlot->GetZOrder());
            TestEqual(TEXT("Frosted glass cannot intercept input"), Glass->GetVisibility(), ESlateVisibility::HitTestInvisible);
        }
        TestNotNull(TEXT("Camera and audio settings are grouped side by side"), HUD->GetWidgetFromName(TEXT("GameMenuColumns")));
        TestFalse(TEXT("Settings modal blocks camera gestures"), HUD->IsCameraOrbitStartAllowed(
            FVector2D(Viewport.X * .5f, Viewport.Y * .5f), Viewport));
        HUD->SetSettingsVisible(false); TestFalse(TEXT("Resume dismisses settings without a match reload"), HUD->IsSettingsVisible());
        const FVector2D TopHUDInteriorPoint(40.f * Viewport.X / Design.X, 40.f * Viewport.Y / Design.Y);
        TestFalse(TEXT("Top HUD blocks camera gestures"), HUD->IsCameraOrbitStartAllowed(TopHUDInteriorPoint, Viewport));
        const FVector2D HandInteriorPoint(Viewport.X * .5f, (Design.Y - 48.f) * Viewport.Y / Design.Y);
        TestFalse(TEXT("Hand HUD blocks camera gestures"), HUD->IsCameraOrbitStartAllowed(HandInteriorPoint, Viewport));
        TestTrue(TEXT("Open table region accepts camera gestures"), HUD->IsCameraOrbitStartAllowed(
            FVector2D(Viewport.X * .5f, Viewport.Y * .5f), Viewport));
    }
    Menu->RemoveFromRoot();
    HUD->RemoveFromRoot();
    DominoMobilePresentationTests::DestroyWorld(World);
    return true;
}
#endif
