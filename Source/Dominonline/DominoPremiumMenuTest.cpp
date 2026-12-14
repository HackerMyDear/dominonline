#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoMainMenuWidget.h"
#include "DominoText.h"
#include "DominonlineAccountWidget.h"
#include "DominoViewRig.h"
#include "DominoGameState.h"
#include "DominoMobilePresentation.h"
#include "DominoPresentationStyle.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Layout/ArrangedChildren.h"
#include "Widgets/SWidget.h"

struct FDominoPremiumMenuTestAccessor
{
    // These fixtures exercise native layout and route bindings without an auth
    // overlay. Account.Visual.OfflineGuestNavigation and Palette.Visual.Surfaces
    // separately exercise the complete account gate with in-memory sessions.
    static void BuildSurface(UDominoMainMenuWidget* Menu) { Menu->BuildCafeWidgetTree(); }
    static void OpenPlay(UDominoMainMenuWidget* Menu) { Menu->HandlePlayClicked(); }
    static void OpenSettings(UDominoMainMenuWidget* Menu) { Menu->HandleSettingsClicked(); }
    static void OpenRules(UDominoMainMenuWidget* Menu) { Menu->HandleHowToPlayClicked(); }
    static void OpenComputerLevels(UDominoMainMenuWidget* Menu) { Menu->ShowComputerLevels(); }
    static void Back(UDominoMainMenuWidget* Menu) { Menu->HandleBackClicked(); }
    static void OpenOnline(UDominoMainMenuWidget* Menu) { Menu->ShowPanel(TEXT("ONLAYN OYUN"), TEXT("test")); }
    static void OpenLan(UDominoMainMenuWidget* Menu) { Menu->ShowPanel(TEXT("YERLİ ŞƏBƏKƏ (LAN)"), TEXT("test")); }
    static void Close(UDominoMainMenuWidget* Menu) { Menu->ReturnToMainPanel(); }
    static void Resize(UDominoMainMenuWidget* Menu, FIntPoint Viewport) { Menu->UpdateResponsiveLayout(Viewport); }
    static UBorder* Logo(UDominoMainMenuWidget* Menu) { return Menu->CafeLogoBorder; }
    static UTextBlock* Wordmark(UDominoMainMenuWidget* Menu) { return Menu->CafeWordmark; }
    static UBorder* Actions(UDominoMainMenuWidget* Menu) { return Menu->CafeActionsBorder; }
    static UBorder* Modal(UDominoMainMenuWidget* Menu) { return Menu->PanelBorder; }
    static UBorder* Primary(UDominoMainMenuWidget* Menu) { return Menu->CafePrimaryBorder; }
    static UVerticalBox* Friends(UDominoMainMenuWidget* Menu) { return Menu->StitchFriendsControls; }
    static const TArray<TObjectPtr<USizeBox>>& ModeSizes(UDominoMainMenuWidget* Menu) { return Menu->StitchModeSizes; }
    static UVerticalBox* Modes(UDominoMainMenuWidget* Menu) { return Menu->PlayModeControls; }
    static UVerticalBox* Online(UDominoMainMenuWidget* Menu) { return Menu->OnlineControls; }
    static UVerticalBox* Lan(UDominoMainMenuWidget* Menu) { return Menu->LanModeControls; }
    static UCanvasPanel* Canvas(UDominoMainMenuWidget* Menu) { return Menu->CafeCanvas; }
};

namespace PremiumMenuTest
{
    UWorld* MakeWorld()
    {
        const FString Name = TEXT("CafeGameplay_V2_PremiumMenu_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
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

    bool FindGeometry(const FArrangedWidget& Parent, const SWidget& Target, FGeometry& Out)
    {
        if (&Parent.Widget.Get() == &Target)
        {
            Out = Parent.Geometry;
            return true;
        }
        FArrangedChildren Children(EVisibility::All);
        Parent.Widget->ArrangeChildren(Parent.Geometry, Children);
        for (int32 Index = 0; Index < Children.Num(); ++Index)
            if (Children[Index].Widget->GetVisibility().IsVisible()
                && FindGeometry(Children[Index], Target, Out)) return true;
        return false;
    }

    void CheckTextFit(FAutomationTestBase& Test, UWidget* Widget, const FArrangedWidget& Row,
        const FGeometry& ButtonGeometry, FIntPoint Viewport, int32& Count)
    {
        if (auto* Text = Cast<UTextBlock>(Widget))
        {
            ++Count;
            FGeometry TextGeometry, ParentGeometry;
            const bool bArranged = FindGeometry(Row, Text->TakeWidget().Get(), TextGeometry)
                && FindGeometry(Row, Text->GetParent()->TakeWidget().Get(), ParentGeometry);
            const FString Label = FString::Printf(TEXT("%dx%d %s"), Viewport.X, Viewport.Y, *Text->GetText().ToString());
            if (!Test.TestTrue(Label + TEXT(" is arranged"), bArranged)) return;
            const FVector2D Desired = Text->GetDesiredSize();
            const FVector2D Available = TextGeometry.GetLocalSize();
            const FVector2D ParentSize = ParentGeometry.GetLocalSize();
            const FVector2D TextStart = ButtonGeometry.AbsoluteToLocal(TextGeometry.LocalToAbsolute(FVector2D::ZeroVector));
            const FVector2D TextEnd = ButtonGeometry.AbsoluteToLocal(TextGeometry.LocalToAbsolute(Available));
            const FVector2D ButtonSize = ButtonGeometry.GetLocalSize();
            Test.AddInfo(FString::Printf(TEXT("%s desired=%s avail=%s parent=%s start=%s end=%s button=%s"), *Label,
                *Desired.ToString(), *Available.ToString(), *ParentSize.ToString(), *TextStart.ToString(), *TextEnd.ToString(), *ButtonSize.ToString()));
            Test.TestTrue(Label + TEXT(" fits its slot, parent and button"),
                Desired.X <= FMath::Min(Available.X, ParentSize.X) + .5
                && Desired.Y <= FMath::Min(Available.Y, ParentSize.Y) + .5
                && TextStart.X >= -.5 && TextStart.Y >= -.5
                && TextEnd.X <= ButtonSize.X + .5 && TextEnd.Y <= ButtonSize.Y + .5);
        }
        else if (auto* Panel = Cast<UPanelWidget>(Widget))
        {
            for (UWidget* Child : Panel->GetAllChildren()) CheckTextFit(Test, Child, Row, ButtonGeometry, Viewport, Count);
        }
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWave6MenuModeAvailability, "Dominonline.Menu.Wave6.ModeAvailability",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FWave6MenuModeAvailability::RunTest(const FString&)
{
    UWorld* World = PremiumMenuTest::MakeWorld();
    auto* Menu = NewObject<UDominoMainMenuWidget>(World);
    Menu->AddToRoot();
    Menu->Initialize();
    FDominoPremiumMenuTestAccessor::BuildSurface(Menu);
    auto* Quick = Cast<UButton>(Menu->GetWidgetFromName(TEXT("QuickPlay")));
    auto* Friends = Cast<UButton>(Menu->GetWidgetFromName(TEXT("FriendsVsBots")));
    auto* Tutorial = Cast<UButton>(Menu->GetWidgetFromName(TEXT("PrimaryTutorial")));
    auto* Play = Cast<UButton>(Menu->GetWidgetFromName(TEXT("Play")));
    TestNotNull(TEXT("Quick Play is present"), Quick);
    TestNotNull(TEXT("Friends versus bots is present"), Friends);
    TestNotNull(TEXT("Interactive tutorial is present"), Tutorial);
    Menu->ApplyOnlineModeStatusForTest(false, 404);
    Menu->ApplyOnlineModeStatusForTest(true, 404);
    // Mode cards are icon + title + hint; the title is the first text block inside the card.
    auto FirstText = [](UButton* Button) -> UTextBlock*
    {
        UTextBlock* Found = nullptr;
        TFunction<void(UWidget*)> Visit = [&](UWidget* W)
        {
            if (Found || !W) return;
            if (auto* T = Cast<UTextBlock>(W)) { Found = T; return; }
            if (auto* P = Cast<UPanelWidget>(W)) for (UWidget* Child : P->GetAllChildren()) Visit(Child);
        };
        Visit(Button ? Button->GetContent() : nullptr);
        return Found;
    };
    auto* QuickLabel = FirstText(Quick);
    auto* FriendsLabel = FirstText(Friends);
    if (TestNotNull(TEXT("Quick Play has a status caption"), QuickLabel))
        TestTrue(TEXT("Disabled Quick Play announces availability"), QuickLabel->GetText().ToString().Contains(TEXT("Tezliklə")));
    if (TestNotNull(TEXT("Friends versus bots has a status caption"), FriendsLabel))
        TestTrue(TEXT("Disabled friends mode announces availability"), FriendsLabel->GetText().ToString().Contains(TEXT("Tezliklə")));
    const auto Shown = [](UWidget* W) { return W && W->GetParent() && W->GetVisibility() == ESlateVisibility::Visible
        && W->GetParent()->GetVisibility() != ESlateVisibility::Collapsed && W->GetParent()->GetVisibility() != ESlateVisibility::Hidden; };
    for (const FIntPoint Size : {FIntPoint(720, 1280), FIntPoint(1280, 720)})
    {
        Menu->ApplyOnlineModeStatusForTest(false, 404);
        Menu->ApplyOnlineModeStatusForTest(true, 404);
        FDominoPremiumMenuTestAccessor::Resize(Menu, Size);
        if (Quick) TestTrue(TEXT("Quick Play remains visible and disabled"), Shown(Quick) && !Quick->GetIsEnabled());
        if (Friends) TestTrue(TEXT("Friends versus bots remains visible and disabled"), Shown(Friends) && !Friends->GetIsEnabled());
        if (Tutorial) TestTrue(TEXT("Tutorial remains visible and bound"), Shown(Tutorial) && Tutorial->OnClicked.IsBound());
        for (bool bAvailable : {false, true})
        {
            Menu->ApplyOnlineModeStatusForTest(false, bAvailable ? 200 : 404);
            Menu->ApplyOnlineModeStatusForTest(true, bAvailable ? 200 : 404);
            UCanvasPanel* Canvas = FDominoPremiumMenuTestAccessor::Canvas(Menu);
            const TSharedRef<SWidget> SlateCanvas = Canvas->TakeWidget();
            SlateCanvas->SlatePrepass(1.f);
            const FVector2D DesignSize = DominoMobilePresentation::DesignSize(Size);
            const FArrangedWidget Arrangement(SlateCanvas, FGeometry::MakeRoot(DesignSize, FSlateLayoutTransform()));
            int32 Count = 0;
            for (UButton* Button : {Play, Quick, Friends, Tutorial})
            {
                FGeometry ButtonGeometry;
                if (TestTrue(TEXT("Primary button is arranged"),
                    Button && PremiumMenuTest::FindGeometry(Arrangement, Button->TakeWidget().Get(), ButtonGeometry)))
                {
                    const FVector2D Start = ButtonGeometry.LocalToAbsolute(FVector2D::ZeroVector);
                    const FVector2D End = ButtonGeometry.LocalToAbsolute(ButtonGeometry.GetLocalSize());
                    TestTrue(TEXT("Primary button fits on the menu canvas"), Start.X >= -.5 && Start.Y >= -.5
                        && End.X <= DesignSize.X + .5 && End.Y <= DesignSize.Y + .5);
                    PremiumMenuTest::CheckTextFit(*this, Button, Arrangement, ButtonGeometry, Size, Count);
                }
            }
            TestEqual(TEXT("Every mode card title and hint is measured"), Count, 8);
        }
    }
    Menu->RemoveFromRoot();
    PremiumMenuTest::DropWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWave7VariantMenu, "Dominonline.Variants.Menu.CardsAndRules",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FWave7VariantMenu::RunTest(const FString&)
{
    UWorld* World = PremiumMenuTest::MakeWorld();
    auto* Menu = NewObject<UDominoMainMenuWidget>(World);
    Menu->AddToRoot();
    Menu->Initialize();
    FDominoPremiumMenuTestAccessor::BuildSurface(Menu);
    FDominoPremiumMenuTestAccessor::OpenPlay(Menu);
    if (auto* Entry = Cast<UButton>(Menu->GetWidgetFromName(TEXT("VariantModes"))))
        Entry->OnClicked.Broadcast();
    TestEqual(TEXT("Variant picker opens under Play"), Menu->GetLastPanelName(), FString(TEXT("Yeni oyun növləri")));
    for (const TCHAR* Prefix : {TEXT("Draw"), TEXT("Block"), TEXT("AllFives")})
    {
        auto* Start = Cast<UButton>(Menu->GetWidgetFromName(FName(*(FString(Prefix) + TEXT("Start")))));
        auto* Rules = Cast<UButton>(Menu->GetWidgetFromName(FName(*(FString(Prefix) + TEXT("Rules")))));
        TestTrue(TEXT("Card has a bound Start action"), Start && Start->OnClicked.IsBound());
        if (TestNotNull(TEXT("Card has a Rules action"), Rules))
        {
            Rules->OnClicked.Broadcast();
            TestEqual(TEXT("Rules open a readable panel"), Menu->GetLastPanelName(), FString(TEXT("Oyun növünün qaydaları")));
            FDominoPremiumMenuTestAccessor::Back(Menu);
            TestEqual(TEXT("Back returns to variant cards"), Menu->GetLastPanelName(), FString(TEXT("Yeni oyun növləri")));
        }
    }
    FDominoPremiumMenuTestAccessor::Back(Menu);
    TestEqual(TEXT("Back returns to Play"), Menu->GetLastPanelName(), FString(TEXT("PLAY MODES")));
    Menu->RemoveFromRoot();
    PremiumMenuTest::DropWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPremiumMenuNavigation, "Dominonline.PremiumMenu2.Navigation",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FPremiumMenuNavigation::RunTest(const FString&)
{
    UWorld* World = PremiumMenuTest::MakeWorld();
    ADominoGameState* State = World->SpawnActor<ADominoGameState>();
    World->SetGameState(State);
    State->CurrentPlayerIndex = 2;
    UDominoMainMenuWidget* Menu = NewObject<UDominoMainMenuWidget>(World);
    Menu->AddToRoot();
    Menu->Initialize();
    FDominoPremiumMenuTestAccessor::BuildSurface(Menu);
    Menu->TakeWidget();
    TestEqual(TEXT("Home offers one play entry and six distinct destinations"), Menu->GetPrimaryActionCount(), 7);
    TestTrue(TEXT("Menu root accepts UIOnly focus"), Menu->IsFocusable());
    TestTrue(TEXT("Play mode panel exists"), Menu->HasPlayModeNavigation());
    TestNotNull(TEXT("Stitch header retains the readable Azerbaijani wordmark"), FDominoPremiumMenuTestAccessor::Wordmark(Menu));
    if (auto* Wordmark=FDominoPremiumMenuTestAccessor::Wordmark(Menu))
        TestEqual(TEXT("Menu wordmark reads DOMINONLINE"), Wordmark->GetText().ToString(), FString(TEXT("DOMINONLINE")));
    for (const TCHAR* Name : { TEXT("Play"), TEXT("Friends"), TEXT("HowToPlay"),
        TEXT("Tournaments"), TEXT("Cosmetics"), TEXT("Daily"), TEXT("Achievements"), TEXT("Exit"),
        TEXT("PlayComputerMode"), TEXT("PlayLanMode"), TEXT("PlayOnlineMode"),
        TEXT("OnlineCreate"), TEXT("OnlineJoin"), TEXT("HostGame"), TEXT("JoinGame"),
        TEXT("HeaderSettings") })
    {
        UButton* Control = Cast<UButton>(Menu->GetWidgetFromName(Name));
        TestNotNull(FString::Printf(TEXT("Route %s is present"), Name), Control);
        if (Control) TestTrue(FString::Printf(TEXT("Route %s is bound"), Name), Control->OnClicked.IsBound());
    }
    TestNull(TEXT("Duplicate bottom navigation is removed"), Menu->GetWidgetFromName(TEXT("StitchBottomNavigation")));
    auto* CafeTint = Cast<UBorder>(Menu->GetWidgetFromName(TEXT("CafeBackdropTint")));
    TestNotNull(TEXT("Translucent cafe backdrop exists"), CafeTint);
    if (CafeTint) TestTrue(TEXT("Cafe tint lets the 3D scene remain visible"), CafeTint->GetBrushColor().A > .20f && CafeTint->GetBrushColor().A <= .35f);
    auto* PlayCard = Cast<UButton>(Menu->GetWidgetFromName(TEXT("Play")));
    auto* ShopCard = Cast<UButton>(Menu->GetWidgetFromName(TEXT("Cosmetics")));
    for (const TCHAR* Duplicate : { TEXT("OnlineGame"), TEXT("LocalNetwork"), TEXT("SoloPractice") })
        TestNull(FString::Printf(TEXT("%s stays in the Play flow"), Duplicate), Menu->GetWidgetFromName(Duplicate));
    if (TestNotNull(TEXT("Play hero card exists"), PlayCard))
        TestTrue(TEXT("Play hero retains a visible gold surface"), PlayCard->GetStyle().Normal.TintColor.GetSpecifiedColor().A > .9f);
    if (TestNotNull(TEXT("Shop glass card exists"), ShopCard))
    {
        const float Alpha = ShopCard->GetStyle().Normal.TintColor.GetSpecifiedColor().A;
        TestTrue(TEXT("Shop card has a translucent surface"), Alpha >= .70f && Alpha <= .80f);
    }

    TestTrue(TEXT("A valid lowercase Cloudflare invite id is accepted before a request"),
        Menu->IsOnlineInviteCodeValidForTest(TEXT("0123456789abcdef0123456789abcdef")));
    TestFalse(TEXT("An uppercase invite id cannot enter the online route"),
        Menu->IsOnlineInviteCodeValidForTest(TEXT("0123456789ABCDEF0123456789ABCDEF")));
    TestFalse(TEXT("A short invite id cannot enter the online route"),
        Menu->IsOnlineInviteCodeValidForTest(TEXT("0123456789abcdef")));
    UDominonlineAccountWidget* Header=NewObject<UDominonlineAccountWidget>(World);
    Header->AddToRoot(); Header->Initialize(); Header->TakeWidget();
    TestTrue(TEXT("Compact account header provides the settings route"), Header->HasMenuSettingsShortcut());
    if (auto* Settings=Cast<UButton>(Header->GetWidgetFromName(TEXT("ProfileSettingsShortcut"))))
        TestTrue(TEXT("Settings shortcut is bound"), Settings->OnClicked.IsBound());
    else AddError(TEXT("Settings shortcut was not built"));

    FDominoPremiumMenuTestAccessor::OpenOnline(Menu);
    TestEqual(TEXT("Online root opens its authenticated room flow"), Menu->GetLastPanelName(), FString(TEXT("ONLAYN OYUN")));
    TestEqual(TEXT("Online room controls are visible only in the online panel"),
        FDominoPremiumMenuTestAccessor::Online(Menu)->GetVisibility(), ESlateVisibility::Visible);
    TestEqual(TEXT("LAN choices are hidden while online room controls are visible"),
        FDominoPremiumMenuTestAccessor::Lan(Menu)->GetVisibility(), ESlateVisibility::Collapsed);
    FDominoPremiumMenuTestAccessor::Close(Menu);

    FDominoPremiumMenuTestAccessor::OpenLan(Menu);
    TestEqual(TEXT("LAN root opens only the local network choices"), Menu->GetLastPanelName(), FString(TEXT("YERLİ ŞƏBƏKƏ (LAN)")));
    TestEqual(TEXT("LAN create and join choices are visible in their own panel"),
        FDominoPremiumMenuTestAccessor::Lan(Menu)->GetVisibility(), ESlateVisibility::Visible);
    TestEqual(TEXT("Online room controls stay hidden in the LAN panel"),
        FDominoPremiumMenuTestAccessor::Online(Menu)->GetVisibility(), ESlateVisibility::Collapsed);
    FDominoPremiumMenuTestAccessor::Close(Menu);
    for (int32 Cycle = 0; Cycle < 3; ++Cycle)
    {
        FDominoPremiumMenuTestAccessor::OpenPlay(Menu);
        TestEqual(TEXT("Primary play opens actual mode navigation"), Menu->GetLastPanelName(), FString(TEXT("PLAY MODES")));
        TestEqual(TEXT("Three mode choices remain visible"), FDominoPremiumMenuTestAccessor::Modes(Menu)->GetVisibility(), ESlateVisibility::Visible);
        FDominoPremiumMenuTestAccessor::OpenComputerLevels(Menu);
        FDominoPremiumMenuTestAccessor::Back(Menu);
        TestEqual(TEXT("Back from computer levels returns to Play"), Menu->GetLastPanelName(), FString(TEXT("PLAY MODES")));
        FDominoPremiumMenuTestAccessor::Back(Menu);
        TestFalse(TEXT("Back from Play reaches Home"), Menu->IsShowingSubPanel());
        FDominoPremiumMenuTestAccessor::OpenSettings(Menu);
        TestEqual(TEXT("Settings opens"), Menu->GetLastPanelName(), FString(TEXT("SETTINGS")));
        FDominoPremiumMenuTestAccessor::Close(Menu);
        FDominoPremiumMenuTestAccessor::OpenRules(Menu);
        TestEqual(TEXT("Rules open"), Menu->GetLastPanelName(), FString(TEXT("HOW TO PLAY")));
        FDominoPremiumMenuTestAccessor::Close(Menu);
        TestFalse(TEXT("Each cycle returns to root"), Menu->IsShowingSubPanel());
        TestEqual(TEXT("Menu navigation leaves authoritative turn untouched"), State->CurrentPlayerIndex, 2);
    }
    Header->RemoveFromRoot(); Menu->RemoveFromRoot();
    PremiumMenuTest::DropWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPremiumMenuResponsive, "Dominonline.PremiumMenu2.Responsive",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FPremiumMenuResponsive::RunTest(const FString&)
{
    UWorld* World = PremiumMenuTest::MakeWorld();
    UDominoMainMenuWidget* Menu = NewObject<UDominoMainMenuWidget>(World);
    Menu->AddToRoot(); Menu->Initialize();
    FDominoPremiumMenuTestAccessor::BuildSurface(Menu);
    Menu->TakeWidget();
    for (const FIntPoint Viewport : { FIntPoint(540,960), FIntPoint(540,1070), FIntPoint(720,1070), FIntPoint(720,1280), FIntPoint(1280,720), FIntPoint(854,480) })
    {
        FDominoPremiumMenuTestAccessor::Resize(Menu, Viewport);
        const UCanvasPanelSlot* Logo = Cast<UCanvasPanelSlot>(FDominoPremiumMenuTestAccessor::Logo(Menu)->Slot);
        const UCanvasPanelSlot* Actions = Cast<UCanvasPanelSlot>(FDominoPremiumMenuTestAccessor::Actions(Menu)->Slot);
        TestNotNull(TEXT("Logo retains a canvas slot"), Logo);
        TestNotNull(TEXT("Navigation retains a canvas slot"), Actions);
        if (!Logo || !Actions) continue;
        TestEqual(TEXT("Root navigation remains visible after viewport changes"),
            FDominoPremiumMenuTestAccessor::Actions(Menu)->GetVisibility(), ESlateVisibility::Visible);
        const FVector2D Design = DominoMobilePresentation::DesignSize(Viewport);
        TestTrue(TEXT("Logo is inside design canvas"), Logo->GetPosition().X >= 0 && Logo->GetPosition().Y >= 0
            && Logo->GetPosition().X + Logo->GetSize().X <= Design.X + 1);
        TestTrue(TEXT("Scrollable home cards fit between header and bottom navigation"),
            Actions->GetPosition().X >= 0 && Actions->GetPosition().X + Actions->GetSize().X <= Design.X + 1
            && Actions->GetPosition().Y >= Logo->GetPosition().Y + Logo->GetSize().Y
            && Actions->GetPosition().Y + Actions->GetSize().Y <= Design.Y + 1);
        auto* HomeScroll = Cast<UScrollBox>(Menu->GetWidgetFromName(TEXT("StitchHomeScroll")));
        if (TestNotNull(TEXT("All home cards stay reachable through a touch scroll surface"), HomeScroll))
        {
            TestEqual(TEXT("Home scrolling clips cards at the viewport boundary"), HomeScroll->GetClipping(), EWidgetClipping::ClipToBounds);
            TestEqual(TEXT("Home has no decorative white scroll rail"), HomeScroll->GetScrollBarVisibility(), ESlateVisibility::Collapsed);
        }
        if (Viewport.Y > Viewport.X)
            TestTrue(TEXT("Portrait logo clears navigation"), Logo->GetPosition().Y + Logo->GetSize().Y < Actions->GetPosition().Y);
        else
        {
            const auto* Play = CastChecked<UCanvasPanelSlot>(FDominoPremiumMenuTestAccessor::Primary(Menu)->Slot);
            TestTrue(TEXT("Landscape play CTA fits between the header and scrollable cards"),
                Play->GetPosition().Y >= Logo->GetPosition().Y + Logo->GetSize().Y
                && Play->GetPosition().X >= 0 && Play->GetPosition().X + Play->GetSize().X <= Design.X + 1
                && Play->GetPosition().Y + Play->GetSize().Y < Actions->GetPosition().Y);
        }
        FDominoPremiumMenuTestAccessor::OpenPlay(Menu);
        FDominoPremiumMenuTestAccessor::Resize(Menu, Viewport);
        const UCanvasPanelSlot* Modal = Cast<UCanvasPanelSlot>(FDominoPremiumMenuTestAccessor::Modal(Menu)->Slot);
        TestNotNull(TEXT("Play modes retains a canvas slot"), Modal);
        if (Modal)
        {
            TestTrue(TEXT("Play modes stays within the safe design canvas"), Modal->GetPosition().X >= 0 && Modal->GetPosition().Y >= 0
                && Modal->GetPosition().X + Modal->GetSize().X <= Design.X + 1
                && Modal->GetPosition().Y + Modal->GetSize().Y <= Design.Y + 1);
            TestTrue(TEXT("Play modes uses most of the screen for readable choices"), Modal->GetSize().Y >= Design.Y * .75f);
        }
        for (const auto& Mode : FDominoPremiumMenuTestAccessor::ModeSizes(Menu))
            TestTrue(TEXT("Each game mode retains an accessible touch area"),
                Mode && Mode->GetWidthOverride() >= DominoPresentationStyle::MobileControlHeight
                && Mode->GetHeightOverride() >= DominoPresentationStyle::MobileControlHeight);
        auto* Scroll = CastChecked<UScrollBox>(Menu->GetWidgetFromName(TEXT("MainMenuPanelScroll")));
        TestEqual(TEXT("No distracting white scroll rail in play modes"), Scroll->GetScrollBarVisibility(), ESlateVisibility::Collapsed);
        TestEqual(TEXT("Full-screen modal backdrop is active"), Menu->GetWidgetFromName(TEXT("CafeModalDimmer"))->GetVisibility(), ESlateVisibility::Visible);
        FDominoPremiumMenuTestAccessor::Close(Menu);
        FDominoPremiumMenuTestAccessor::Resize(Menu, Viewport);
        TestEqual(TEXT("Closing modal restores clear cafe"), Menu->GetWidgetFromName(TEXT("CafeModalDimmer"))->GetVisibility(), ESlateVisibility::Collapsed);
    }
    Menu->RemoveFromRoot(); PremiumMenuTest::DropWorld(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPremiumMenuCamera, "Dominonline.PremiumMenu2.CameraSeparation",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FPremiumMenuCamera::RunTest(const FString&)
{
    UWorld* World = PremiumMenuTest::MakeWorld();
    ADominoViewRig* Rig = World->SpawnActor<ADominoViewRig>();
    const FRotator ActorRotation = Rig->GetActorRotation();
    Rig->SetFrontEndComposition(true);
    TestTrue(TEXT("Menu has a dedicated front-end composition"), Rig->IsFrontEndComposition());
    Rig->RestartMenuIntroForTest();
    TestEqual(TEXT("New menu visit begins with a wide establishing state"),
        Rig->GetMenuCameraState(), EDominoMenuCameraState::Establishing);
    Rig->SkipMenuIntro();
    TestEqual(TEXT("Immediate input starts a short camera completion"),
        Rig->GetMenuCameraState(), EDominoMenuCameraState::Approaching);
    Rig->SetMenuModeSelection(true);
    TestEqual(TEXT("Mode selection remains an explicit transition"),
        Rig->GetMenuCameraState(), EDominoMenuCameraState::Approaching);
    Rig->SetMenuModeSelection(false);
    Rig->SetFrontEndComposition(false);
    TestFalse(TEXT("Gameplay composition restores"), Rig->IsFrontEndComposition());
    TestEqual(TEXT("Gameplay clears menu camera state"), Rig->GetMenuCameraState(), EDominoMenuCameraState::Off);
    TestTrue(TEXT("Front-end does not rotate authoritative world anchors"), Rig->GetActorRotation().Equals(ActorRotation));
    PremiumMenuTest::DropWorld(World);
    return true;
}
#endif
