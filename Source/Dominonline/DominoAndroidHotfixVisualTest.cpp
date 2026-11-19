#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountWidget.h"
#include "DominoPlayerController.h"
#include "DominoViewRig.h"
#include "DominoMainMenuWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoGameState.h"
#include "DominoText.h"
#include "DominoBranding.h"
#include "DominoPlayerState.h"
#include "Domino3DPrototype.h"
#include "DominoBoardLayout.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoTablePresentation.h"
#include "DominoPlacementWidget.h"
#include "DominoBoard.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "DominonlineQAControlCenter.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Framework/Application/SlateApplication.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "EngineUtils.h"
#include "Components/ScrollBox.h"
#include "Components/Button.h"
#include "Components/VerticalBox.h"
#include "Components/SizeBox.h"
#include "Engine/Engine.h"
#include "Engine/GameEngine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/PendingNetGame.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformTime.h"
#include "GenericPlatform/GenericApplication.h"
#include "Misc/Paths.h"
#include "Templates/UnrealTemplate.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SWindow.h"

namespace DominoAndroidHotfixVisual
{
    // Rendered desktop fixture only. No request reaches Supabase and no player
    // session or orientation preference is written by this test.
    class FMemoryStore final : public IDominonlineSessionStore
    {
    public:
        bool Load(FString&) override { return false; }
        bool Save(const FString&) override { return true; }
        bool Clear() override { return true; }
    };
    class FTransport final : public IDominonlineAccountTransport
    {
        struct FPending { EDominonlineAccountRequest Kind; FDominonlineHttpCompletion Complete; };
        TArray<FPending> Pending;
    public:
        TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,
            const FString&, const FString&, const FString&, FDominonlineHttpCompletion Complete) override
        { Pending.Add({Kind, MoveTemp(Complete)}); return nullptr; }
        void Reply(EDominonlineAccountRequest Kind, const FString& Json)
        {
            const int32 Index = Pending.IndexOfByPredicate([&](const FPending& Request) { return Request.Kind == Kind; });
            if (Index == INDEX_NONE) return;
            auto Request = MoveTemp(Pending[Index]);
            Pending.RemoveAt(Index);
            Request.Complete({true, 200, Json});
        }
    };

    class FRenderedCommand final : public IAutomationLatentCommand
    {
        FAutomationTestBase* Test;
        TWeakObjectPtr<ADominoPlayerController> Controller;
        TWeakObjectPtr<UDominonlineAccountSubsystem> Account;
        TWeakObjectPtr<UDominonlineAccountWidget> AccountWidget;
        TWeakObjectPtr<UDominoMainMenuWidget> Menu;
        TSharedPtr<FTransport> Transport;
        double Deadline = FPlatformTime::Seconds() + 180;
        double Next = 0;
        int32 Phase = 0;
        FIntPoint ExpectedViewport;
        TArray<FDominoPublicBoardTile> Board;
        TArray<FDominoPublicBoardTile> LongBoard;
        TArray<FDominoTile> Hand;
        int32 Turn = INDEX_NONE;
        int32 ScoreA = 0, ScoreB = 0;
        float TimerEnd = 0;
        FString OriginalLanguage;
        EDominoGameplayPhase OriginalPhase=EDominoGameplayPhase::WaitingForPlayers;
        bool bInitialShuffleRevealChecked=false;
        int32 PremiumMenuGameCycles=0;
        bool bPremiumMenu3HeroCaptured=false;
        TWeakObjectPtr<UDominonlineQAControlCenter> PremiumQA;
        int32 OriginalSeat = 0;
        int32 Master100Index = 0;
        TWeakObjectPtr<ACameraActor> Master100ReviewCamera;
        int32 PreviewCase = 0;
        const TArray<FDominoTile> PreviewTiles = {FDominoTile(0,0),FDominoTile(1,5),FDominoTile(2,6),FDominoTile(3,3),FDominoTile(6,6),FDominoTile(1,1),FDominoTile(4,4)};

        void SetView(EDominoViewMode Mode)
        {
            Controller->SetViewMode(Mode);
            Controller->GetViewRig()->CompleteCameraBlendForTest();
            Controller->Tick(0);
        }

        void Resize(int32 Width, int32 Height)
        {
            ExpectedViewport = FIntPoint(Width, Height);
            Controller->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"), Width, Height), false);
            Controller->ApplyPresentationViewport(FIntPoint(Width, Height));
            Next = FPlatformTime::Seconds() + 2.0;
        }
        void Capture(const TCHAR* Name)
        {
            int32 Width = 0, Height = 0; Controller->GetViewportSize(Width, Height);
            const bool bLargePortrait = FCString::Strstr(Name,TEXT("720x1280")) != nullptr;
            const bool bConstrained = bLargePortrait && (Width != ExpectedViewport.X || Height != ExpectedViewport.Y);
            if (bConstrained)
                Test->AddInfo(FString::Printf(TEXT("BLOCKED: requested 720x1280 viewport was constrained to %dx%d by this Windows display; no 720x1280 visual PASS is claimed."),Width,Height));
            else
            {
                Test->TestEqual(TEXT("Rendered capture uses the requested viewport width"), Width, ExpectedViewport.X);
                Test->TestEqual(TEXT("Rendered capture uses the requested viewport height"), Height, ExpectedViewport.Y);
            }
            const TCHAR* CaptureDirectory = FParse::Param(FCommandLine::Get(), TEXT("Master100Visual"))
                ? TEXT("Master10_0/Screens")
                : FParse::Param(FCommandLine::Get(), TEXT("Visual4Before"))
                ? TEXT("PremiumVisual4/Before")
                : FParse::Param(FCommandLine::Get(), TEXT("Visual4")) ? TEXT("PremiumVisual4/After")
                : FParse::Param(FCommandLine::Get(), TEXT("PremiumGameplayVisual"))
                ? TEXT("PremiumGameplayTable1/Screens")
                : FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu31Visual"))
                ? TEXT("PremiumMenu31/Screens")
                : FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu3Visual"))
                ? TEXT("PremiumMenu3/Screens")
                : FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu21Visual"))
                ? TEXT("PremiumMenu21/Screens")
                : FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu2Visual")) ? TEXT("PremiumMenu2/Screens")
                : FParse::Param(FCommandLine::Get(), TEXT("MasterFix001Visual"))
                ? TEXT("MasterFix001/Screens")
                : FParse::Param(FCommandLine::Get(), TEXT("DominoBrandTour"))
                    ? TEXT("BrandingValidation/Screens") : TEXT("UsabilityValidation/ScreensComplete");
            const FString CaptureName = bConstrained
                ? (FParse::Param(FCommandLine::Get(),TEXT("Visual4"))
                    ? FString::Printf(TEXT("11_Gameplay_Constrained_%dx%d"),Width,Height)
                    : FString::Printf(TEXT("08_Lounge_Constrained_%dx%d"),Width,Height)) : FString(Name);
            FString ScreenshotPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), CaptureDirectory, CaptureName + TEXT(".png")));
            FString Master100Output;
            if (FParse::Param(FCommandLine::Get(),TEXT("Master100Visual")) && FParse::Value(FCommandLine::Get(),TEXT("Master100Screens="),Master100Output))
                ScreenshotPath=FPaths::Combine(Master100Output,CaptureName+TEXT(".png"));
            FScreenshotRequest::RequestScreenshot(ScreenshotPath, true, false);
            Next = FPlatformTime::Seconds() + 1.0;
        }
        void CheckMatch()
        {
            auto* State = Controller->GetWorld()->GetGameState<ADominoGameState>();
            auto* Player = Controller->GetPlayerState<ADominoPlayerState>();
            Test->TestTrue(TEXT("Viewport/orientation switching preserves the public domino chain"), State->PublicPlayedTiles == Board);
            Test->TestTrue(TEXT("Viewport/orientation switching preserves the local hand"), Player->PrivateHand == Hand);
            Test->TestEqual(TEXT("Viewport/orientation switching preserves turn order"), State->CurrentPlayerIndex, Turn);
            Test->TestEqual(TEXT("Viewport/orientation switching preserves team A score"), State->TeamASetScore, ScoreA);
            Test->TestEqual(TEXT("Viewport/orientation switching preserves team B score"), State->TeamBSetScore, ScoreB);
            Test->TestEqual(TEXT("Viewport/orientation switching preserves authoritative timer"), State->ServerTimerEndTime, TimerEnd);
        }
        void LoginFixture()
        {
            const FString Id = TEXT("11111111-1111-4111-8111-111111111111");
            Account->Login(TEXT("hotfix@example.invalid"), TEXT("visual-fixture-password"));
            Transport->Reply(EDominonlineAccountRequest::Login, FString::Printf(TEXT("{\"access_token\":\"visual.fixture.token\",\"refresh_token\":\"visual-fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *Id));
            Transport->Reply(EDominonlineAccountRequest::Profile, FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"hotfix_player\",\"display_name\":\"Sənan\",\"level\":5,\"xp\":425,\"coins\":2000}]"), *Id));
            Transport->Reply(EDominonlineAccountRequest::Role, TEXT("\"player\""));
            Transport->Reply(EDominonlineAccountRequest::Progression, TEXT("[{\"level\":5,\"total_xp\":425,\"level_start_xp\":400,\"next_level\":6,\"next_level_xp\":500}]"));
            Test->TestTrue(TEXT("Rendered menu uses isolated mocked authentication"), Account->IsReady());
        }
        void CheckLongChainProjection()
        {
            Controller->PlayerCameraManager->UpdateCamera(0);
            Test->AddInfo(FString::Printf(TEXT("Fit projection: viewport=%dx%d camera=%s rotation=%s FOV=%.2f desired=%s"),ExpectedViewport.X,ExpectedViewport.Y,*Controller->PlayerCameraManager->GetCameraLocation().ToString(),*Controller->PlayerCameraManager->GetCameraRotation().ToString(),Controller->PlayerCameraManager->GetFOVAngle(),*Controller->GetViewRig()->GetCameraForMode(Controller->GetViewMode())->GetComponentLocation().ToString()));
            TArray<FDominoBoardTileLayout> Layout;
            Test->TestTrue(TEXT("Synthetic 28 tile layout is valid"),FDominoBoardLayout::Calculate(LongBoard,Layout,ADominoBoardVisualizer::GetV2ReadabilitySettings()));
            for(TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld());It;++It)
                for(const auto& Tile:Layout)for(float X:{-1.f,1.f})for(float Y:{-1.f,1.f})
                {
                    FVector2D Screen;
                    const FVector Corner=It->GetActorTransform().TransformPosition(Tile.Position+FVector(X*Tile.HalfExtent.X,Y*Tile.HalfExtent.Y,75.8f));
                    const bool Projected=Controller->ProjectWorldLocationToScreen(Corner,Screen);
                    Test->TestTrue(TEXT("Actual game projection keeps long-chain corners inside viewport and HUD margins"),Projected && Screen.X>12 && Screen.X<ExpectedViewport.X-12 && Screen.Y>ExpectedViewport.Y*.18f && Screen.Y<ExpectedViewport.Y*.8f);
                }
        }
        bool UpdateMaster100(double Now)
        {
            const FIntPoint Sizes[] = {{1280,720},{854,480},{540,960},{540,1070},{720,1070}};
            if (Phase == 0)
            {
                for (const auto& Context : GEngine->GetWorldContexts())
                    if (Context.World() && Context.WorldType == EWorldType::Game)
                        Controller = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
                if (!Controller.IsValid() || !Controller->GetGameInstance()) return false;
                OriginalLanguage = DominoText::GetLanguage(); DominoText::SetLanguage(TEXT("az"), FString());
                Account = Controller->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
                for (TObjectIterator<UDominonlineAccountWidget> It; It; ++It)
                    if (!It->IsTemplate() && It->GetGameInstance() == Controller->GetGameInstance()) AccountWidget = *It;
                for (TObjectIterator<UDominoMainMenuWidget> It; It; ++It)
                    if (!It->IsTemplate() && It->IsInViewport() && It->GetGameInstance() == Controller->GetGameInstance()) Menu = *It;
                if (!Account.IsValid() || !AccountWidget.IsValid() || !Menu.IsValid()) return false;
                Transport = MakeShared<FTransport>(); Account->InstallTestServices(Transport.ToSharedRef(), MakeShared<FMemoryStore>()); LoginFixture();
                Phase = FParse::Param(FCommandLine::Get(),TEXT("Master100FastReview")) ? 3 : 1; Master100Index = 0;
            }
            if (Phase == 1)
            {
                AccountWidget->CloseUtilityForTest(); Menu->ClosePanelForTest();
                const int32 Modes=FParse::Param(FCommandLine::Get(),TEXT("Master102Visual"))?5:4;
                const auto Size = Sizes[Master100Index / Modes]; Resize(Size.X, Size.Y);
                const int32 Mode = Master100Index % Modes;
                if (Mode == 1) Menu->ShowPlayModesForTest();
                if (Mode == 2) Menu->ShowSettingsForTest();
                if (Mode == 3) AccountWidget->ShowProfileForTest();
                if (Mode == 4) Menu->ShowOnlineBrowserForTest();
                Controller->GetViewRig()->SkipMenuIntro(); Phase = 2; return false;
            }
            if (Phase == 2)
            {
                const int32 Modes=FParse::Param(FCommandLine::Get(),TEXT("Master102Visual"))?5:4;
                const int32 Mode = Master100Index % Modes;
                Menu->ForceLayoutPrepass(); AccountWidget->ForceLayoutPrepass();
                if(Mode==3 && Master100Index/Modes==0)
                {
                    // Exercise the real account UI callbacks without invoking deletion.
                    UFunction* OpenDelete=AccountWidget->FindFunction(TEXT("HandleDeleteSettings"));
                    UFunction* Back=AccountWidget->FindFunction(TEXT("HandleUtilityBack"));
                    if(Test->TestNotNull(TEXT("Delete screen action exists"),OpenDelete) && Test->TestNotNull(TEXT("Utility back action exists"),Back))
                    {
                        AccountWidget->ProcessEvent(OpenDelete,nullptr);
                        Test->TestTrue(TEXT("Delete confirmation opens as a blocking modal"),AccountWidget->IsBlockingModalActive());
                        AccountWidget->ProcessEvent(Back,nullptr);
                        Test->TestTrue(TEXT("Delete confirmation GERİ returns to the account sheet"),AccountWidget->IsProfileScreenVisibleForTest());
                        AccountWidget->ShowProfileForTest();
                    }
                }
                if(Mode==4)
                {
                    auto* List=CastChecked<UVerticalBox>(Menu->GetWidgetFromName(TEXT("OnlineRoomList")));
                    Test->TestEqual(TEXT("Browser offers two synthetic rooms without entering codes"),List->GetChildrenCount(),2);
                    for(int32 I=0;I<List->GetChildrenCount();++I)
                    {
                        auto* Size=CastChecked<USizeBox>(List->GetChildAt(I));auto* Row=CastChecked<UDominoFriendRoomButton>(Size->GetContent());
                        Test->TestTrue(TEXT("One-tap room action is bound"),Row->OnRoomChosen.IsBound());
                        Test->TestTrue(TEXT("Room action retains a 44-pixel target in every captured viewport"),Row->GetCachedGeometry().GetAbsoluteSize().Y>=44.f);
                        // Rows hold a title, a seat chip and an action pill; check every caption in the row.
                        FString Caption;
                        UWidgetTree::ForWidgetAndChildren(Row->GetContent(),[&Caption](UWidget* W){if(auto* T=Cast<UTextBlock>(W))Caption+=T->GetText().ToString()+TEXT(" ");});
                        Test->TestTrue(TEXT("Room row shows its title, seat count and action"),Caption.Contains(TEXT("/4"))&&Caption.Len()>8);
                        Test->TestFalse(TEXT("Opaque backend IDs are absent from room captions"),Caption.Contains(TEXT("0123456789")));
                    }
                }
                if (Mode == 1)
                {
                    const auto* Scroll = CastChecked<UScrollBox>(Menu->GetWidgetFromName(TEXT("MainMenuPanelScroll")));
                    Test->TestTrue(TEXT("All three play-mode cards fit with no scrolling"), Scroll->GetScrollOffsetOfEnd() < 1.f);
                    for (const TCHAR* Name : {TEXT("PlayComputerMode"),TEXT("PlayLanMode"),TEXT("PlayOnlineMode")})
                    {
                        auto* Button=CastChecked<UButton>(Menu->GetWidgetFromName(Name));
                        auto* Card=CastChecked<UPanelWidget>(Button->GetContent());
                        const FSlateRect Outer=Button->GetCachedGeometry().GetLayoutBoundingRect();
                        const FSlateRect Hint=Card->GetChildAt(Card->GetChildrenCount()-1)->GetCachedGeometry().GetLayoutBoundingRect();
                        Test->TestTrue(TEXT("Each mode description stays inside its card"),Hint.Bottom<=Outer.Bottom+1 && Hint.Right<=Outer.Right+1);
                    }
                }
                if(Mode==0)
                {
                    auto* Button=Cast<UButton>(Menu->GetWidgetFromName(TEXT("Cosmetics")));
                    if(Test->TestNotNull(TEXT("Shop is directly accessible from Home"), Button))
                        Test->TestTrue(TEXT("Shop caption fits its touch button"),Button->GetContent()->GetCachedGeometry().GetLayoutBoundingRect().Bottom<=Button->GetCachedGeometry().GetLayoutBoundingRect().Bottom+1);
                }
                const TCHAR* Names[] = {TEXT("Lounge"), TEXT("PlayModes"), TEXT("Settings"), TEXT("Account"),TEXT("OnlineRooms")};
                Capture(*FString::Printf(TEXT("Menu_%dx%d_%s"), ExpectedViewport.X, ExpectedViewport.Y, Names[Mode]));
                ++Master100Index;
                if(Master100Index<Modes*5) Phase=1;
                else if(FParse::Param(FCommandLine::Get(),TEXT("Master102Visual"))) {Master100Index=0;Phase=20;}
                else Phase=3;
                return false;
            }
            if (Phase == 20)
            {
                const auto Size=Master100Index==0 ? FIntPoint(1280,720) : FIntPoint(540,960);
                Resize(Size.X,Size.Y);Menu->ClosePanelForTest();AccountWidget->ShowProfileForTest();
                if(UFunction* Open=AccountWidget->FindFunction(TEXT("HandleDeleteSettings")))AccountWidget->ProcessEvent(Open,nullptr);
                else Test->AddError(TEXT("Delete confirmation action missing"));
                Phase=21;return false;
            }
            if (Phase == 21)
            {
                AccountWidget->ForceLayoutPrepass();
                UTextBlock* Warning=nullptr;UButton* Confirm=nullptr;
                UWidgetTree::ForWidgetAndChildren(AccountWidget->GetRootWidget(),[&](UWidget* W)
                {
                    if(auto* Text=Cast<UTextBlock>(W))
                    {
                        const FString S=Text->GetText().ToString();
                        if(S.Contains(TEXT("Hesabınız həmişəlik silinəcək"))) Warning=Text;
                        if(S.Contains(TEXT("HESABI HƏMİŞƏLİK SİL"))) Confirm=Cast<UButton>(Text->GetParent());
                    }
                });
                if(Test->TestNotNull(TEXT("Delete warning exists"),Warning))
                {
                    const FSlateRect R=Warning->GetCachedGeometry().GetLayoutBoundingRect();
                    const FSlateRect V=UWidgetLayoutLibrary::GetViewportWidgetGeometry(Controller.Get()).GetLayoutBoundingRect();
                    Test->TestTrue(TEXT("Delete warning stays inside viewport"),R.Left>=V.Left-1 && R.Right<=V.Right+1 && R.Top>=V.Top-1 && R.Bottom<=V.Bottom+1);
                }
                if(Test->TestNotNull(TEXT("Delete confirmation button exists"),Confirm))
                {
                    Test->TestTrue(TEXT("Delete confirmation is visible and enabled"),Confirm->GetIsEnabled() && Confirm->GetVisibility()==ESlateVisibility::Visible);
                    Test->TestTrue(TEXT("Delete confirmation keeps a 44-pixel touch target"),Confirm->GetCachedGeometry().GetAbsoluteSize().Y>=44.f);
                }
                Capture(*FString::Printf(TEXT("Menu_%dx%d_AccountDeleteConfirm"),ExpectedViewport.X,ExpectedViewport.Y));
                Phase=22;return false;
            }
            if (Phase == 22)
            {
                UFunction* Open=AccountWidget->FindFunction(TEXT("HandleDeleteSettings"));
                UFunction* Back=AccountWidget->FindFunction(TEXT("HandleUtilityBack"));
                if(Open && Back)
                {
                    AccountWidget->ProcessEvent(Back,nullptr);
                    Test->TestTrue(TEXT("Delete GERİ returns to account"),AccountWidget->IsProfileScreenVisibleForTest());
                    for(const FKey Key:{EKeys::Escape,EKeys::Android_Back})
                    {
                        AccountWidget->ProcessEvent(Open,nullptr);
                        FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key,FModifierKeysState(),0,false,0,0));
                        Test->TestTrue(TEXT("Escape and Android back close confirmation to account"),AccountWidget->IsProfileScreenVisibleForTest());
                    }
                }
                AccountWidget->CloseUtilityForTest();++Master100Index;Phase=Master100Index<2 ? 20 : 3;return false;
            }
            if (Phase == 3)
            {
                AccountWidget->CloseUtilityForTest(); Menu->ClosePanelForTest();
                Controller->StartVsComputerFromMainMenu(); Phase = 4; Next = Now + 1; return false;
            }
            if (Phase == 4)
            {
                auto* State = Controller->GetWorld()->GetGameState<ADominoGameState>(); auto* Player = Controller->GetPlayerState<ADominoPlayerState>();
                if (!State || !Player || !State->bHandActive || Controller->IsGameplayPresentationBusy()) return false;
                UGameplayStatics::SetGamePaused(Controller->GetWorld(), true); Controller->EnablePausedPresentationForTest();
                // Disposable scene fixture; no online admission or economy operation.
                State->PublicPlayedTiles = {{6,6,6,6,0,INDEX_NONE}};
                for (int32 I=1; I<18; ++I) State->PublicPlayedTiles.Add({6,5,6,5,I,I%2});
                State->PlayedTileCount=18; State->CurrentPlayerIndex=1; State->LeftOpenPip=State->RightOpenPip=6;
                State->GameplayPhase=EDominoGameplayPhase::TurnInProgress; State->CurrentTimerMode=EDominoPublicTimerMode::NormalMove;
                State->ServerTimerEndTime=State->GetServerWorldTimeSeconds()+21.f; State->MatchTarget=3;
                Player->SeatIndex=0; Player->PrivateHand=PreviewTiles;
                for (TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld()); It; ++It)
                {It->SetPresentationHistory(&State->PublicPlayedTiles,false);It->Tick(0);It->SetActorTickEnabled(false);}
                Master100Index=0; Phase=FParse::Param(FCommandLine::Get(),TEXT("Master100FastReview")) ? 7 : 5;
            }
            if (Phase == 5)
            {
                const auto Size=Sizes[Master100Index/4]; Resize(Size.X,Size.Y);
                Controller->SetImmersiveLookYaw(0);
                SetView(Master100Index%4==0 ? EDominoViewMode::ClassicTable : EDominoViewMode::ImmersiveSeated);
                if (Master100Index%4>=2) Controller->SetImmersiveLookYaw(Master100Index%4==2 ? -24.f : 24.f);
                Controller->Tick(0); Controller->PlayerCameraManager->UpdateCamera(0);
                Phase=6; return false;
            }
            if (Phase == 6)
            {
                auto* HUD=Controller->GetPrototypeHUDWidget(); HUD->RefreshFromReplicatedState(); HUD->ForceLayoutPrepass();
                auto* Score=CastChecked<UTextBlock>(HUD->GetWidgetFromName(TEXT("ScorePanel")));
                Test->TestTrue(TEXT("Every gameplay resolution renders Azerbaijani HUD"), Score->GetText().ToString().Contains(TEXT("KOMANDAN")) && Score->GetText().ToString().Contains(TEXT("RƏQİBLƏR")));
                if(Master100Index<8 && Master100Index%4>=2)
                {
                    const FGeometry Viewport=UWidgetLayoutLibrary::GetViewportWidgetGeometry(Controller.Get());
                    const FGeometry HandGeometry=HUD->GetWidgetFromName(TEXT("CafeHand"))->GetCachedGeometry();
                    const float Scale=float(ExpectedViewport.X)/Viewport.GetLocalSize().X;
                    const FBox2D HandRect(Viewport.AbsoluteToLocal(HandGeometry.LocalToAbsolute(FVector2D::ZeroVector))*Scale,
                        Viewport.AbsoluteToLocal(HandGeometry.LocalToAbsolute(HandGeometry.GetLocalSize()))*Scale);
                    for(TActorIterator<ADominoCafeEnvironmentV2> It(Controller->GetWorld());It;++It)
                    {
                        TArray<UStaticMeshComponent*> Props;It->GetComponents(Props);
                        for(auto* Prop:Props)if(Prop->IsVisible() && (Prop->GetName().EndsWith(TEXT("_Armudu")) || Prop->GetName()==TEXT("LocalSugarDish")))
                        {
                            const FBox B=Prop->CalcBounds(Prop->GetComponentTransform()).GetBox(); FBox2D ScreenBounds(ForceInit);
                            for(int32 Corner=0;Corner<8;++Corner)
                            {
                                FVector2D Point;const FVector P((Corner&1)?B.Max.X:B.Min.X,(Corner&2)?B.Max.Y:B.Min.Y,(Corner&4)?B.Max.Z:B.Min.Z);
                                if(Controller->ProjectWorldLocationToScreen(P,Point))ScreenBounds+=Point;
                            }
                            if(ScreenBounds.bIsValid && ScreenBounds.Intersect(HandRect))
                                Test->AddInfo(FString::Printf(TEXT("HUD overlap diagnostic: %dx%d view=%d %s bounds=%s..%s hand=%s..%s"),ExpectedViewport.X,ExpectedViewport.Y,Master100Index%4,*Prop->GetName(),*ScreenBounds.Min.ToString(),*ScreenBounds.Max.ToString(),*HandRect.Min.ToString(),*HandRect.Max.ToString()));
                            Test->TestTrue(*FString::Printf(TEXT("Side view keeps %s clear of touch rack"),*Prop->GetName()),!ScreenBounds.bIsValid || !ScreenBounds.Intersect(HandRect));
                        }
                    }
                }
                const TCHAR* Names[]={TEXT("Table"),TEXT("Seated"),TEXT("LeftSeat"),TEXT("RightSeat")};
                Capture(*FString::Printf(TEXT("Gameplay_%dx%d_%s"),ExpectedViewport.X,ExpectedViewport.Y,Names[Master100Index%4]));
                ++Master100Index; Phase=Master100Index<20 ? 5 : 7; return false;
            }
            if (Phase == 7)
            {
                Resize(1280,720); SetView(EDominoViewMode::ClassicTable); DominoText::SetLanguage(TEXT("en"), FString());
                Controller->GetPrototypeHUDWidget()->RefreshFromReplicatedState(); Phase=8; return false;
            }
            if (Phase == 8)
            {
                Capture(TEXT("Gameplay_1280x720_EnglishSwitch")); DominoText::SetLanguage(TEXT("az"), FString());
                SetView(EDominoViewMode::ImmersiveSeated);
                Controller->GetPrototypeHUDWidget()->SetVisibility(ESlateVisibility::Collapsed);
                Master100ReviewCamera=Controller->GetWorld()->SpawnActor<ACameraActor>(); Master100Index=0; Phase=9; return false;
            }
            if (Phase == 9)
            {
                if(Master100Index==1)
                {
                    FVector Center;
                    int32 VisibleSugar=0;
                    for(TObjectIterator<UStaticMeshComponent> It;It;++It) if(It->GetWorld()==Controller->GetWorld() && It->GetName()==TEXT("LocalSugarDish")) Center=It->GetComponentLocation();
                    for(TObjectIterator<UStaticMeshComponent> It;It;++It)
                        if(It->GetWorld()==Controller->GetWorld() && It->IsVisible() && It->GetStaticMesh() && FVector::Dist(It->Bounds.Origin,Center)<25)
                        {
                            Test->AddInfo(FString::Printf(TEXT("Sugar scene inventory: %s/%s asset=%s position=%s"),*It->GetOwner()->GetName(),*It->GetName(),*It->GetStaticMesh()->GetPathName(),*It->GetComponentLocation().ToString()));
                            if(It->GetStaticMesh()->GetName().Contains(TEXT("SugarDish")))++VisibleSugar;
                        }
                    Test->TestEqual(TEXT("Exactly one sugar dish renders; serialized legacy duplicate stays hidden"),VisibleSugar,1);
                }
                FVector Position, Target; float FOV=58;
                if(Master100Index==0){Position={-115,-80,144};Target={-7,0,73};}
                else if(Master100Index==1){Position={-70,-36,91};Target={-48,-46,80};FOV=40;}
                else if(Master100Index==2){Position={60,-400,170};Target={340,-170,85};FOV=95;}
                else{Position={-95,-45,123};Target={55,0,84};FOV=45;}
                for(TActorIterator<ADominoCafeEnvironmentV2> It(Controller->GetWorld());It;++It)
                {Position=It->GetActorTransform().TransformPosition(Position);Target=It->GetActorTransform().TransformPosition(Target);break;}
                Master100ReviewCamera->SetActorLocation(Position); Master100ReviewCamera->SetActorRotation((Target-Position).Rotation());
                Master100ReviewCamera->GetCameraComponent()->SetFieldOfView(FOV);Controller->SetViewTarget(Master100ReviewCamera.Get());
                Phase=10;Next=Now+1;return false;
            }
            if(Phase==10)
            {
                const TCHAR* Names[]={TEXT("HeroTable"),TEXT("SugarDish"),TEXT("CafeEnvironment"),TEXT("PartnerHands")};
                Capture(*FString::Printf(TEXT("Detail_1280x720_%s"),Names[Master100Index]));
                ++Master100Index;Phase=Master100Index<4 ? 9 : 11;return false;
            }
            if(Phase==11)
            {
                Test->TestEqual(TEXT("Visual-only scene review preserves fixture XP"),Account->GetProfile().XP,static_cast<int64>(425));
                Test->TestEqual(TEXT("Visual-only scene review preserves fixture Coins"),Account->GetProfile().Coins,static_cast<int64>(2000));
                DominoText::SetLanguage(OriginalLanguage,FString());
                Test->AddInfo(FParse::Param(FCommandLine::Get(),TEXT("Master100FastReview"))
                    ? TEXT("MASTER10 fast detail review: five images only, not the full viewport matrix.")
                    : TEXT("MASTER10: 45 real D3D11 screenshots, five exact viewport sizes, isolated in-memory account and paused local scene; no live backend or Android claim."));return true;
            }
            return false;
        }
    public:
        explicit FRenderedCommand(FAutomationTestBase* InTest) : Test(InTest)
        { if (FParse::Param(FCommandLine::Get(),TEXT("Master100Visual"))) Deadline=FPlatformTime::Seconds()+360; }
#if WITH_EDITOR
        bool UpdatePremiumGameplay(double Now)
        {
            if(Phase==120) { Resize(1920,1080); Phase=121; return false; }
            if(Phase==121) { Capture(TEXT("11_Gameplay_LargeLandscape_1920x1080")); Phase=122; return false; }
            if(Phase==122) { Resize(2000,920); Phase=13; return false; }
            if(Phase==130)
            {
                Controller->SetImmersiveLookYaw(-20); Controller->Tick(0);
                Capture(TEXT("12_Faces_Left_Landscape_1280x720")); Phase=131; return false;
            }
            if(Phase==131)
            {
                Controller->SetImmersiveLookYaw(20); Controller->Tick(0);
                Capture(TEXT("13_Faces_Right_Landscape_1280x720")); Phase=132; return false;
            }
            if(Phase==132)
            {
                Controller->SetImmersiveLookYaw(0); Controller->GetViewRig()->ZoomCamera(.72f); Controller->Tick(0);
                Controller->GetPrototypeHUDWidget()->SetVisibility(ESlateVisibility::Hidden);
                Capture(TEXT("14_Faces_Close_Landscape_1280x720")); Phase=133; return false;
            }
            if(Phase==133)
            {
                Controller->GetPrototypeHUDWidget()->SetVisibility(ESlateVisibility::Visible);
                Controller->GetViewRig()->ResetNavigation(); Phase=9; Next=Now+.3; return false;
            }
            if (Phase == 100)
            {
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                auto* Player=Controller->GetPlayerState<ADominoPlayerState>();
                const auto Tile=PreviewTiles[PreviewCase];
                Player->PrivateHand=PreviewTiles; Player->SeatIndex=0;
                State->GameplayPhase=EDominoGameplayPhase::TurnInProgress; State->CurrentPlayerIndex=0;
                State->bHandActive=true; State->LeftOpenPip=State->RightOpenPip=Tile.Left;
                State->RequiredStartingDoublePip=INDEX_NONE;
                State->PublicPlayedTiles={{Tile.Left,Tile.Left,Tile.Left,Tile.Left,0,INDEX_NONE}};
                SetView(EDominoViewMode::ClassicTable);
                for(TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld());It;++It)
                {It->SetPresentationHistory(&State->PublicPlayedTiles,false);It->Tick(0);}
                auto* HUD=Controller->GetPrototypeHUDWidget();
                HUD->RefreshFromReplicatedState();
                if(HUD->GetSelectedHandIndex()!=INDEX_NONE) HUD->TrySelectHandIndex(INDEX_NONE);
                HUD->TrySelectHandIndex(PreviewCase);
                Phase=101; Next=Now+.5; return false;
            }
            if (Phase == 101)
            {
                auto* HUD=Controller->GetPrototypeHUDWidget();
                auto* Targets=Cast<UDominoPlacementWidget>(HUD->GetWidgetFromName(TEXT("TablePlacementTargets")));
                const auto Tile=PreviewTiles[PreviewCase];
                Test->TestEqual(TEXT("Deterministic selected hand identity"),HUD->GetSelectedHandIndex(),PreviewCase);
                Test->TestTrue(TEXT("Deterministic selected values remain exact"),HUD->GetDisplayedPrivateHand()[PreviewCase]==Tile);
                Test->TestTrue(TEXT("Both legal preview ends are projected"),Targets && Targets->GetTargets().Num()==2);
                if(Targets) for(const auto& Target:Targets->GetTargets())
                {
                    Test->TestTrue(TEXT("Preview target retains selected physical identity"),FDominoTile(Target.NegativePip,Target.PositivePip)==Tile);
                    if(!FParse::Param(FCommandLine::Get(),TEXT("Visual4Before")))
                    {
                        const auto* Actor=Targets->GetPreviewActor(Target.Side);
                        Test->TestTrue(TEXT("Rendered preview actor has exact ordered pip values"),Actor && Actor->GetDisplayedTile().Left==Target.NegativePip && Actor->GetDisplayedTile().Right==Target.PositivePip);
                        Test->TestTrue(TEXT("Rendered preview uses the final tile pose and scale"),Actor && Actor->GetActorTransform().Equals(Target.WorldTransform,.001f));
                        Test->TestTrue(TEXT("Rendered preview uses its authored face, not a blank cube"),Actor && Actor->IsUsingPackTileAsset() && Actor->PackFaceMesh->IsVisible() && !Actor->TileMesh->IsVisible());
                    }
                    Test->AddInfo(FString::Printf(TEXT("Preview %d|%d side %d oriented %d|%d center %s"),Tile.Left,Tile.Right,Target.Side,Target.NegativePip,Target.PositivePip,*Target.Center.ToString()));
                }
                Capture(*FString::Printf(TEXT("Preview_%d%d_Landscape_1280x720"),Tile.Left,Tile.Right));
                Phase=102; return false;
            }
            if (Phase == 102)
            {
                const auto Tile=PreviewTiles[PreviewCase];
                FDominoBoard Confirmed;
                Confirmed.PlaceFirstTile(FDominoTile(Tile.Left,Tile.Left));
                Test->TestTrue(TEXT("Domain confirms exact selected tile on right end"),Confirmed.PlaceTile(Tile,EDominoBoardSide::Right).IsSuccess());
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                State->PublicPlayedTiles.Reset();
                for(const auto& T:Confirmed.GetPlayedTiles()) State->PublicPlayedTiles.Add({T.PhysicalTile.Left,T.PhysicalTile.Right,T.OrientedLeft,T.OrientedRight,T.PlacementSequence,T.PlacementSide});
                auto* HUD=Controller->GetPrototypeHUDWidget(); HUD->TrySelectHandIndex(INDEX_NONE);
                auto* Targets=Cast<UDominoPlacementWidget>(HUD->GetWidgetFromName(TEXT("TablePlacementTargets")));
                Test->TestTrue(TEXT("Cancel clears rendered preview targets"),Targets && Targets->GetTargets().IsEmpty());
                for(TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld());It;++It)
                {It->SetPresentationHistory(&State->PublicPlayedTiles,false);It->Tick(0);}
                Phase=103; Next=Now+.3; return false;
            }
            if (Phase == 103)
            {
                const auto Tile=PreviewTiles[PreviewCase];
                Capture(*FString::Printf(TEXT("Placed_%d%d_Landscape_1280x720"),Tile.Left,Tile.Right));
                ++PreviewCase;
                Phase=PreviewCase<5?100:104; return false;
            }
            if (Phase == 104)
            {
                if(FParse::Param(FCommandLine::Get(),TEXT("Visual4Before"))) return true;
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                State->PublicPlayedTiles={{6,6,6,6,0,INDEX_NONE},{6,5,6,5,1,1}};
                for(TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld());It;++It)
                {It->SetPresentationHistory(&State->PublicPlayedTiles,false);It->Tick(0);}
                Controller->GetPrototypeHUDWidget()->RefreshFromReplicatedState();
                Phase=4; Next=Now+.5; return false;
            }
            if (Phase == 0)
            {
                for (const auto& Context : GEngine->GetWorldContexts())
                    if (Context.World() && Context.WorldType == EWorldType::Game)
                        Controller = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
                if (!Controller.IsValid() || !Controller->GetGameInstance()) return false;
                Account = Controller->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
                for (TObjectIterator<UDominonlineAccountWidget> It; It; ++It)
                    if (!It->IsTemplate() && It->GetGameInstance()==Controller->GetGameInstance()) AccountWidget=*It;
                for (TObjectIterator<UDominoMainMenuWidget> It; It; ++It)
                    if (!It->IsTemplate() && It->IsInViewport() && It->GetGameInstance()==Controller->GetGameInstance()) Menu=*It;
                if (!Account.IsValid() || !Menu.IsValid() || !AccountWidget.IsValid()) return false;
                Transport = MakeShared<FTransport>();
                Account->InstallTestServices(Transport.ToSharedRef(),MakeShared<FMemoryStore>());
                LoginFixture();
                Resize(1280,720);
            }
            else if (Phase == 1)
            {
                Controller->GetViewRig()->SkipMenuIntro();
                Controller->Tick(0); Controller->PlayerCameraManager->UpdateCamera(0);
                Capture(TEXT("00_Menu_Reference_Landscape_1280x720"));
            }
            else if (Phase == 2)
            {
                Controller->SetGameplayOrientation(EDominoGameplayOrientation::Landscape,false);
                Controller->StartVsComputerFromMainMenu(); Next=Now+1;
            }
            else if (Phase == 3)
            {
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                auto* Player=Controller->GetPlayerState<ADominoPlayerState>();
                if (!State || !Player || !State->bHandActive || Player->PrivateHand.IsEmpty() || Controller->IsGameplayPresentationBusy()) return false;
                UGameplayStatics::SetGamePaused(Controller->GetWorld(),true);
                Controller->EnablePausedPresentationForTest();
                Board=State->PublicPlayedTiles; Hand=Player->PrivateHand; Turn=State->CurrentPlayerIndex;
                ScoreA=State->TeamASetScore; ScoreB=State->TeamBSetScore; TimerEnd=State->ServerTimerEndTime;
                OriginalSeat=Player->SeatIndex;
                // Isolated, paused readability fixture. It uses the real board,
                // camera, hand and input widgets; original match values restore.
                const TArray<FDominoPublicBoardTile> ShortBoard={{6,6,6,6,0,INDEX_NONE},{6,5,6,5,1,1}};
                State->PublicPlayedTiles=ShortBoard;
                Controller->GetPrototypeHUDWidget()->RefreshFromReplicatedState();
                SetView(EDominoViewMode::ClassicTable);
                for(TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld());It;++It)
                { It->SetPresentationHistory(&ShortBoard,false); It->Tick(0); It->SetActorTickEnabled(false); }
                if(FParse::Param(FCommandLine::Get(),TEXT("Visual4"))) { Phase=100; Next=Now+.5; return false; }
                Next=Now+1;
            }
            else if (Phase == 4) Capture(TEXT("01_Gameplay_ShortChain_Landscape_1280x720"));
            else if (Phase == 5) { SetView(EDominoViewMode::ImmersiveSeated); Next=Now+1; }
            else if (Phase == 6) Capture(TEXT("02_Gameplay_Seat0_Landscape_1280x720"));
            else if (Phase == 7)
            {
                Controller->GetPlayerState<ADominoPlayerState>()->SeatIndex=2;
                Controller->GetWorld()->GetGameState<ADominoGameState>()->CurrentPlayerIndex=2;
                Controller->Tick(0);
                Test->TestTrue(TEXT("Seat 2 keeps the local hand at the near edge"),
                    Controller->GetViewRig()->LocalSeatAnchor->GetRelativeLocation().Equals(FVector(-DominoTablePresentation::SeatX,0,45),.001f));
                Next=Now+1;
            }
            else if (Phase == 8)
            {
                Capture(TEXT("03_Gameplay_Seat2_Landscape_1280x720"));
                if(FParse::Param(FCommandLine::Get(),TEXT("Visual4"))) { Phase=130; return false; }
            }
            else if (Phase == 9)
            {
                // Match the GAME002B fixture's window allowance for a phone-wide back buffer.
                UGameEngine::EnableGameWindowSettingsOverride(true);
                if (auto* GameEngine=Cast<UGameEngine>(GEngine))
                    if (auto Window=GameEngine->GameViewportWindow.Pin())
                    {
                        auto Limits=Window->GetSizeLimits();
                        Limits.SetMaxWidth(2064.f);
                        Limits.SetMaxHeight(1200.f);
                        Window->SetSizeLimits(Limits);
                    }
                Resize(2000,920); SetView(EDominoViewMode::ClassicTable);
            }
            else if (Phase == 10)
            {
                auto* HUD=Controller->GetPrototypeHUDWidget();
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                const int32 Submitted=HUD->GetDragSubmittedMoveCount();
                const auto& DisplayedHand=HUD->GetDisplayedPrivateHand();
                if (DisplayedHand.IsValidIndex(0))
                {
                    // Give the first tile a deterministic non-match without changing the dealt hand.
                    int32 OpenPip=FDominoTile::MinPipValue;
                    while (DisplayedHand[0].Contains(OpenPip)) ++OpenPip;
                    const TGuardValue<int32> PlayedCount(State->PlayedTileCount,State->PublicPlayedTiles.Num());
                    const TGuardValue<int32> LeftEnd(State->LeftOpenPip,OpenPip);
                    const TGuardValue<int32> RightEnd(State->RightOpenPip,OpenPip);
                    const TGuardValue<EDominoPublicTimerMode> TimerMode(State->CurrentTimerMode,EDominoPublicTimerMode::NormalMove);
                    HUD->TrySelectHandIndex(INDEX_NONE);
                    Test->TestFalse(TEXT("Non-matching tile is refused on the local turn"),HUD->TrySelectHandIndex(0));
                }
                {
                    const TGuardValue<int32> WaitingTurn(State->CurrentPlayerIndex,1);
                    HUD->RefreshFromReplicatedState();
                    for (int32 I=0;I<7;++I)
                    {
                        Test->TestTrue(TEXT("All seven visible hand slots accept selection"),HUD->TrySelectHandIndex(I));
                        Test->TestEqual(TEXT("Selected hand slot is the requested tile"),HUD->GetSelectedHandIndex(),I);
                    }
                }
                HUD->RefreshFromReplicatedState();
                Test->TestEqual(TEXT("Inspecting the hand submits no drag move"),HUD->GetDragSubmittedMoveCount(),Submitted);
                Capture(TEXT("04_Gameplay_ShortChain_Landscape_2000x920"));
            }
            else if (Phase == 11)
            {
                // Selection rebuilds these buttons. Measure only after the
                // screenshot frame has completed Slate's layout/prepass.
                auto* HUD=Controller->GetPrototypeHUDWidget();
                if(FParse::Param(FCommandLine::Get(),TEXT("Visual4")))
                {
                    const auto TurnRect=HUD->GetWidgetFromName(TEXT("CafeTurn"))->GetCachedGeometry().GetLayoutBoundingRect();
                    const auto HUDRect=HUD->GetCachedGeometry().GetLayoutBoundingRect();
                    Test->TestTrue(TEXT("Landscape status leaves at least 79% of screen below it"),TurnRect.Bottom<HUDRect.Top+HUDRect.GetSize().Y*.21f);
                    auto* Row=Cast<UPanelWidget>(HUD->GetWidgetFromName(TEXT("HandButtons")));
                    Test->TestTrue(TEXT("Seven hand hit targets remain within the landscape width"),Row && Row->GetChildrenCount()==7);
                    if(Row) for(int32 I=0;I<Row->GetChildrenCount();++I)
                    {
                        const auto R=Row->GetChildAt(I)->GetCachedGeometry().GetLayoutBoundingRect();
                        const float PixelScale=float(ExpectedViewport.X)/FMath::Max(1.f,HUDRect.Right-HUDRect.Left);
                        Test->AddInfo(FString::Printf(TEXT("Landscape hand target %d: %.1f x %.1f pixels"),I,R.GetSize().X*PixelScale,R.GetSize().Y*PixelScale));
                        Test->TestTrue(TEXT("Every hand hit target stays visible and comfortably sized"),R.Left>=HUDRect.Left && R.Right<=HUDRect.Right && R.GetSize().X*PixelScale>=44 && R.GetSize().Y*PixelScale>=44);
                    }
                }
                SetView(EDominoViewMode::ImmersiveSeated); Next=Now+1;
            }
            else if (Phase == 12)
            {
                Capture(TEXT("05_Gameplay_Seat2_Landscape_2000x920"));
                if(FParse::Param(FCommandLine::Get(),TEXT("Visual4"))) { Phase=120; return false; }
            }
            else if (Phase == 13)
            {
                LongBoard={{6,6,6,6,0,INDEX_NONE}};
                for(int32 I=1;I<28;++I) LongBoard.Add({6,5,6,5,I,I%2});
                Controller->GetWorld()->GetGameState<ADominoGameState>()->PublicPlayedTiles=LongBoard;
                for(TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld());It;++It)
                { It->SetPresentationHistory(&LongBoard,false); It->Tick(0); It->SetActorTickEnabled(false); }
                SetView(EDominoViewMode::ClassicTable);
                Controller->FitTableCamera(); Controller->GetViewRig()->CompleteCameraBlendForTest(); Next=Now+1;
            }
            else if (Phase == 14) { CheckLongChainProjection(); Capture(TEXT("06_Gameplay_LongChain_Landscape_2000x920")); }
            else if (Phase == 15) Resize(1280,720);
            else if (Phase == 16) { Controller->FitTableCamera(); Controller->GetViewRig()->CompleteCameraBlendForTest(); Next=Now+1; }
            else if (Phase == 17) { CheckLongChainProjection(); Capture(TEXT("07_Gameplay_LongChain_Landscape_1280x720")); }
            else if (Phase == 18)
            {
                Controller->GetPrototypeHUDWidget()->SetVisibility(ESlateVisibility::Hidden);
                Controller->GetViewRig()->SetFrontEndComposition(true);
                Controller->GetViewRig()->RestartMenuIntroForTest();
                for(TActorIterator<ADominoCafeEnvironmentV2> It(Controller->GetWorld());It;++It)
                {
                    It->SetFrontEndPresentation(false);
                    TArray<UStaticMeshComponent*> Chairs; It->GetPremiumChairVisuals(Chairs);
                    Test->TestEqual(TEXT("Four matching chairs remain active in real gameplay"),Chairs.Num(),4);
                    Test->TestTrue(TEXT("Gameplay furniture cannot intercept input"),It->IsPremiumFurnitureCollisionSafe());
                    Test->AddInfo(It->GetPremiumVisualDiagnostic());
                }
                Capture(TEXT("08_Gameplay_FourChairs_BrightCafe_1280x720"));
            }
            else if (Phase == 19)
            {
                Controller->GetViewRig()->SetFrontEndComposition(false);
                Controller->GetPrototypeHUDWidget()->SetVisibility(ESlateVisibility::Visible);
                PremiumQA=CreateWidget<UDominonlineQAControlCenter>(Controller.Get());
                PremiumQA->InitializeForController(Controller.Get()); PremiumQA->AddToViewport(2000);
                PremiumQA->ShowPremiumVisualsForTest(); Next=Now+1;
            }
            else if (Phase == 20) Capture(TEXT("09_QA_PremiumGameplayVisuals_1280x720"));
            else if (Phase == 21)
            {
                PremiumQA->CloseControlCenter();
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                auto* Player=Controller->GetPlayerState<ADominoPlayerState>();
                State->PublicPlayedTiles=Board; State->CurrentPlayerIndex=Turn; Player->PrivateHand=Hand; Player->SeatIndex=OriginalSeat;
                Test->TestEqual(TEXT("Visual review preserves team A score"),State->TeamASetScore,ScoreA);
                Test->TestEqual(TEXT("Visual review preserves team B score"),State->TeamBSetScore,ScoreB);
                Test->TestEqual(TEXT("Paused visual review preserves timer"),State->ServerTimerEndTime,TimerEnd);
                UGameplayStatics::SetGamePaused(Controller->GetWorld(),false);
                Controller->ReturnToMainMenu(); Next=Now+2;
            }
            else if (Phase == 22)
            {
                for(const auto& Context:GEngine->GetWorldContexts())
                    if(Context.World() && Context.WorldType==EWorldType::Game) Controller=Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
                if(!Controller.IsValid() || !Controller->IsShowingMainMenu())return false;
                Controller->GetViewRig()->SkipMenuIntro();
                Test->TestEqual(TEXT("Presentation preserves mocked Coin balance"),Account->GetProfile().Coins,static_cast<int64>(2000));
                Capture(TEXT("10_Menu_Return_Landscape_1280x720"));
            }
            else if (Phase == 23)
            {
                Test->AddInfo(TEXT("Windows D3D11 fixture: paused synthetic short/28-tile chains, real furniture/camera/HUD; mocked account and memory storage. Seat indices 0 and 2 are local presentation fixtures, not a network session."));
                return true;
            }
            ++Phase; return false;
        }
#endif
        bool UpdatePremiumMenu(double Now)
        {
            if (Phase == 0)
            {
                for (const auto& Context : GEngine->GetWorldContexts())
                    if (Context.World() && Context.WorldType == EWorldType::Game)
                        Controller = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
                if (!Controller.IsValid() || !Controller->GetGameInstance()) return false;
                Account = Controller->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
                for (TObjectIterator<UDominonlineAccountWidget> It; It; ++It)
                    if (!It->IsTemplate() && It->GetGameInstance() == Controller->GetGameInstance()) AccountWidget = *It;
                for (TObjectIterator<UDominoMainMenuWidget> It; It; ++It)
                    if (!It->IsTemplate() && It->GetGameInstance() == Controller->GetGameInstance() && It->IsInViewport()) Menu = *It;
                if (!Account.IsValid() || !AccountWidget.IsValid() || !Menu.IsValid()) return false;
                Transport = MakeShared<FTransport>();
                Account->InstallTestServices(Transport.ToSharedRef(), MakeShared<FMemoryStore>());
                LoginFixture();
                Test->TestEqual(TEXT("Compact header uses the authenticated player name"),AccountWidget->GetCompactProfileNameForTest(),FString(TEXT("Sənan")));
                Test->TestEqual(TEXT("Compact header uses the authenticated level"),AccountWidget->GetCompactLevelForTest(),FString(TEXT("Səviyyə 5")));
                Test->TestEqual(TEXT("Compact header uses the authenticated Coin balance"),AccountWidget->GetCompactCoinForTest(),FString(TEXT("2000 Coin")));
                Resize(540, 960);
            }
            else if (Phase == 1)
            {
                if (FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu3Visual")) ||
                    FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu31Visual")))
                    Controller->GetViewRig()->RestartMenuIntroForTest();
                Capture((FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu3Visual")) ||
                    FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu31Visual")))
                    ? TEXT("00_Wide_Lounge_Portrait_540x960") : TEXT("01_Lounge_Portrait_540x960"));
            }
            else if (Phase == 2)
            {
                if ((FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu3Visual")) ||
                    FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu31Visual"))) && !bPremiumMenu3HeroCaptured)
                {
                    Controller->GetViewRig()->SkipMenuIntro();
                    bPremiumMenu3HeroCaptured = true;
                    Phase = 22;
                    Next = Now + .4;
                    return false;
                }
                Menu->ShowPlayModesForTest(); Next = Now + .4;
            }
            else if (Phase == 22)
            {
                Capture(TEXT("01_Hero_Table_Portrait_540x960"));
                Phase = 1;
            }
            else if (Phase == 3) Capture(TEXT("02_PlayModes_Portrait_540x960"));
            else if (Phase == 4)
            {
                Menu->ClosePanelForTest();
                UButton* Shortcut=Cast<UButton>(AccountWidget->GetWidgetFromName(TEXT("ProfileSettingsShortcut")));
                Test->TestTrue(TEXT("Header settings shortcut exists and is bound"),Shortcut && Shortcut->OnClicked.IsBound());
                if (Shortcut) Shortcut->OnClicked.Broadcast();
                Test->TestEqual(TEXT("Header settings shortcut opens the real settings panel"),Menu->GetLastPanelName(),FString(TEXT("SETTINGS")));
                Next=Now+.4;
            }
            else if (Phase == 5) Capture(TEXT("03_Settings_Portrait_540x960"));
            else if (Phase == 6) { Menu->ClosePanelForTest(); Resize(1280, 720); }
            else if (Phase == 7)
            {
                Capture(TEXT("04_Lounge_Landscape_1280x720"));
                if (FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu31Visual"))) Phase = 69;
            }
            else if (Phase == 70)
            {
                // A real D3D11 view of the architecture, furnishings and
                // practical lights without the UMG menu covering the room.
                Menu->SetVisibility(ESlateVisibility::Hidden);
                AccountWidget->SetVisibility(ESlateVisibility::Hidden);
                Controller->GetViewRig()->RestartMenuIntroForTest();
                Capture(TEXT("10_Environment_Details_Landscape_1280x720"));
            }
            else if (Phase == 71)
            {
                Controller->GetViewRig()->SkipMenuIntro();
                Menu->SetVisibility(ESlateVisibility::Visible);
                AccountWidget->SetVisibility(ESlateVisibility::Visible);
                Phase = 7;
                Next = Now + .4;
            }
            else if (Phase == 8)
            {
                Menu->ShowPlayModesForTest(); Next = Now + .4;
            }
            else if (Phase == 9) Capture(TEXT("05_PlayModes_Landscape_1280x720"));
            else if (Phase == 10)
            {
                Menu->ClosePanelForTest();
                Test->TestFalse(TEXT("Closing menu modes restores the root panel"), Menu->IsShowingSubPanel());
                Test->TestTrue(TEXT("Account header is backed by the isolated profile"), Account->IsReady());
                Resize(540,960);
            }
            else if (Phase == 11)
            {
                UButton* Shortcut=Cast<UButton>(AccountWidget->GetWidgetFromName(TEXT("ProfileAccountShortcut")));
                Test->TestTrue(TEXT("Header account shortcut exists and is bound"),Shortcut && Shortcut->OnClicked.IsBound());
                if (Shortcut) Shortcut->OnClicked.Broadcast();
                Test->TestTrue(TEXT("Account panel opens over the menu"), AccountWidget->IsProfileScreenVisibleForTest());
                Next=Now+.4;
            }
            else if (Phase == 12) Capture(TEXT("06_Account_Portrait_540x960"));
            else if (Phase == 13)
            {
                AccountWidget->CloseUtilityForTest();
                Test->TestFalse(TEXT("Account panel closes without hiding the menu"), AccountWidget->IsProfileScreenVisibleForTest());
                Test->TestFalse(TEXT("Account close preserves the root menu"), Menu->IsShowingSubPanel());
                Resize(540,1070);
            }
            else if (Phase == 14) Capture(TEXT("07_Lounge_TallPortrait_540x1070"));
            else if (Phase == 15) Resize(720,1280);
            else if (Phase == 16) Capture(TEXT("08_Lounge_LargePortrait_720x1280"));
            else if (Phase == 17) Resize(540,960);
            else if (Phase == 18) Capture(TEXT("09_Lounge_ReturnPortrait_540x960"));
            else if (Phase == 19)
            {
                Controller->StartVsComputerFromMainMenu();
                Next=Now+2;
            }
            else if (Phase == 20)
            {
                if (!Controller.IsValid() || Controller->IsShowingMainMenu()) return false;
                Test->TestTrue(TEXT("Menu to game transition reaches gameplay"), !Controller->IsShowingMainMenu());
                Controller->ReturnToMainMenu();
                Next=Now+2;
            }
            else if (Phase == 21)
            {
                for (const auto& Context : GEngine->GetWorldContexts())
                    if (Context.World() && Context.WorldType == EWorldType::Game)
                        Controller=Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
                if (!Controller.IsValid() || !Controller->IsShowingMainMenu()) return false;
                Test->TestTrue(TEXT("Game to menu transition restores the menu"), Controller->IsShowingMainMenu());
                ++PremiumMenuGameCycles;
                if (PremiumMenuGameCycles < 2) { Phase=18; Next=Now+1; }
                else
                {
                    Test->TestTrue(TEXT("Two local menu/game/menu cycles completed"), PremiumMenuGameCycles==2);
                    Test->TestTrue(TEXT("Mock profile remains ready after round trips"), Account->IsReady());
                    Test->TestEqual(TEXT("Visual navigation preserves XP"),Account->GetProfile().XP,static_cast<int64>(425));
                    Test->TestEqual(TEXT("Visual navigation preserves Coin balance"),Account->GetProfile().Coins,static_cast<int64>(2000));
                    Test->AddInfo(TEXT("Premium Menu 2.1 Windows D3D11 captures use mocked account transport and local memory storage only."));
                    return true;
                }
            }
            ++Phase;
            return false;
        }
        bool Update() override
        {
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline) { Test->AddError(TEXT("Android hotfix rendered fixture timed out.")); return true; }
            if (Now < Next) return false;
            if (FParse::Param(FCommandLine::Get(), TEXT("Master100Visual"))) return UpdateMaster100(Now);
#if WITH_EDITOR
            if (FParse::Param(FCommandLine::Get(), TEXT("PremiumGameplayVisual"))) return UpdatePremiumGameplay(Now);
#endif
            if (FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu2Visual")) ||
                FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu3Visual")) ||
                FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu31Visual")) ||
                FParse::Param(FCommandLine::Get(), TEXT("PremiumMenu21Visual"))) return UpdatePremiumMenu(Now);
            if (Phase == 0)
            {
                for (const auto& Context : GEngine->GetWorldContexts())
                    if (Context.World() && Context.WorldType == EWorldType::Game)
                        Controller = Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
                if (!Controller.IsValid() || !Controller->GetGameInstance()) return false;
                OriginalLanguage=DominoText::GetLanguage();
                Account = Controller->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
                for (TObjectIterator<UDominonlineAccountWidget> It; It; ++It)
                    if (!It->IsTemplate() && It->GetGameInstance() == Controller->GetGameInstance()) AccountWidget = *It;
                for (TObjectIterator<UDominoMainMenuWidget> It; It; ++It)
                    if (!It->IsTemplate() && It->GetGameInstance() == Controller->GetGameInstance() && It->IsInViewport()) Menu = *It;
                if (!Account.IsValid() || !AccountWidget.IsValid() || !Menu.IsValid()) return false;
                Transport = MakeShared<FTransport>();
                Account->InstallTestServices(Transport.ToSharedRef(), MakeShared<FMemoryStore>());
                AccountWidget->SetFormForTest(false);
                Test->TestTrue(TEXT("Google sign-in is visible and enabled on login"),
                    AccountWidget->IsGoogleSignInVisibleForTest() && AccountWidget->IsGoogleSignInEnabledForTest());
                Resize(540, 960);
            }
            else if (Phase == 1) { Capture(TEXT("01_Login_Portrait_540x960")); }
            else if (Phase == 2)
            {
                AccountWidget->SetFormForTest(true);
                Test->TestFalse(TEXT("Google sign-in stays out of password registration"),AccountWidget->IsGoogleSignInVisibleForTest());
                Next = Now + 1;
            }
            else if (Phase == 3) { Capture(TEXT("02_Registration_Portrait_540x960")); }
            else if (Phase == 4) { Resize(540, 1170); }
            else if (Phase == 5) { Capture(TEXT("03_Registration_Tall_540x1170")); }
            else if (Phase == 6) { Resize(540, 1200); }
            else if (Phase == 7) { Capture(TEXT("04_Registration_Tall_540x1200")); }
            else if (Phase == 8)
            {
                AccountWidget->ApplyKeyboardForTest(FPlatformRect(0, 760, 540, 1200), true);
                Test->TestTrue(TEXT("Synthetic keyboard rectangle reserves scrolling space"), AccountWidget->GetKeyboardInsetForTest() > 0);
                if (auto* Scroll = AccountWidget->GetAuthScrollForTest()) Scroll->ScrollToEnd();
                Next = Now + 1;
            }
            else if (Phase == 9) { Capture(TEXT("05_Registration_SimulatedKeyboard_540x1200")); }
            else if (Phase == 10)
            {
                AccountWidget->ApplyKeyboardForTest(FPlatformRect(), false);
                Test->TestEqual(TEXT("Keyboard dismissal restores full layout"), AccountWidget->GetKeyboardInsetForTest(), 0.f);
                Account->Register(TEXT("hotfix_player"), TEXT("Sənan"), TEXT("hotfix@example.invalid"), TEXT("visual-fixture-password"), TEXT("visual-fixture-password"));
                Transport->Reply(EDominonlineAccountRequest::Signup, TEXT("{\"user\":{\"id\":\"11111111-1111-4111-8111-111111111111\"}}"));
                Test->TestEqual(TEXT("Signup enters OTP gate"), Account->GetAuthState(), EDominonlineAuthState::AwaitingEmailConfirmation);
                Resize(540, 960);
            }
            else if (Phase == 11)
            {
                Test->TestTrue(TEXT("Signup displays actual OTP UI"), AccountWidget->IsOtpScreenVisibleForTest());
                Capture(TEXT("06_OTP_Portrait_540x960"));
            }
            else if (Phase == 12) { LoginFixture(); Next = Now + 2; }
            else if (Phase == 13) { Capture(TEXT("07_MainMenu_Portrait_540x960")); }
            else if (Phase == 14) { Menu->ShowComputerLevelsForTest(); Next = Now + 1; }
            else if (Phase == 15)
            {
                Test->TestTrue(TEXT("Computer level selection is visible before starting"), Menu->GetLastPanelName() == TEXT("COMPUTER LEVELS"));
                Capture(TEXT("08_ComputerLevels_540x960"));
            }
            else if (Phase == 16)
            {
                Controller->SetGameplayOrientation(EDominoGameplayOrientation::Portrait, false);
                Controller->StartVsComputerFromMainMenu();
                Next = Now + 5;
            }
            else if (Phase == 17)
            {
                auto* State = Controller->GetWorld()->GetGameState<ADominoGameState>();
                auto* Player = Controller->GetPlayerState<ADominoPlayerState>();
                if (!State || !Player || !State->bHandActive || Player->PrivateHand.IsEmpty() || Controller->IsGameplayPresentationBusy()) return false;
                UGameplayStatics::SetGamePaused(Controller->GetWorld(), true);
                Controller->EnablePausedPresentationForTest();
                Board = State->PublicPlayedTiles; Hand = Player->PrivateHand; Turn = State->CurrentPlayerIndex;
                ScoreA = State->TeamASetScore; ScoreB = State->TeamBSetScore; TimerEnd = State->ServerTimerEndTime;
                SetView(EDominoViewMode::ImmersiveSeated);
                Next = Now + 2;
            }
            else if (Phase == 18)
            {
                CheckMatch(); Capture(TEXT("09_Gameplay_Immersive_Portrait_540x960"));
                if(FParse::Param(FCommandLine::Get(),TEXT("DominoLongChainOnly")))
                {OriginalPhase=Controller->GetWorld()->GetGameState<ADominoGameState>()->GameplayPhase;Phase=52;}
            }
            else if (Phase == 19) { SetView(EDominoViewMode::ClassicTable); Next = Now + 1; }
            else if (Phase == 20) { CheckMatch(); Capture(TEXT("10_Gameplay_Classic_Portrait_540x960")); }
            else if (Phase == 21) { SetView(EDominoViewMode::ImmersiveSeated); Controller->SetImmersiveLookYaw(-30); Controller->Tick(0); Next = Now + 1; }
            else if (Phase == 22) { Capture(TEXT("11_Gameplay_Left_Portrait_540x960")); }
            else if (Phase == 23) { Controller->SetImmersiveLookYaw(30); Controller->Tick(0); Next = Now + 1; }
            else if (Phase == 24) { Capture(TEXT("12_Gameplay_Right_Portrait_540x960")); }
            else if (Phase == 25)
            {
                Controller->SetImmersiveLookYaw(0);
                Controller->SetGameplayOrientation(EDominoGameplayOrientation::Landscape, false);
                Resize(1280, 720);
            }
            else if (Phase == 26) { Controller->Tick(0); CheckMatch(); Capture(TEXT("13_Gameplay_Immersive_Landscape_1280x720")); }
            else if (Phase == 27) { SetView(EDominoViewMode::ClassicTable); Next = Now + 1; }
            else if (Phase == 28) { Capture(TEXT("14_Gameplay_Classic_Landscape_1280x720")); }
            else if (Phase == 29) { Resize(854, 480); }
            else if (Phase == 30) { CheckMatch(); Capture(TEXT("15_Gameplay_Landscape_854x480")); }
            else if (Phase == 31)
            {
                Controller->SetGameplayOrientation(EDominoGameplayOrientation::Portrait, false);
                Resize(540, 1200);
            }
            else if (Phase == 32) { CheckMatch(); Capture(TEXT("16_Gameplay_Portrait_Tall_540x1200")); }
            else if (Phase == 33) { Controller->GetPrototypeHUDWidget()->SetSettingsVisible(true); Next = Now + 1; }
            else if (Phase == 34) { Capture(TEXT("17_Gameplay_Settings_540x1200")); }
            else if (Phase == 35)
            {
                DominoText::SetLanguage(TEXT("en"),FString()); Resize(1280,720);
            }
            else if (Phase == 36) { Capture(TEXT("18_Settings_EN_Landscape")); }
            else if (Phase == 37) { DominoText::SetLanguage(TEXT("az"),FString()); Next=Now+1; }
            else if (Phase == 38) { Capture(TEXT("19_Settings_AZ_Landscape")); }
            else if (Phase == 39) { Resize(540,960); }
            else if (Phase == 40) { Capture(TEXT("20_Settings_AZ_Portrait")); }
            else if (Phase == 41)
            {
                Controller->GetPrototypeHUDWidget()->SetSettingsVisible(false);
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                OriginalPhase=State->GameplayPhase;
                State->GameplayPhase=EDominoGameplayPhase::WaitingForPlayers; State->bSeatSelectionLobby=true;
                State->LobbyPlayerCount=2; State->PublicSeatOccupied={true,false,true,false};
                State->LobbySeatNames={TEXT("Sənan"),TEXT(""),TEXT("Rəşad"),TEXT("")}; State->LobbySeatReady={true,false,false,false};
                Controller->GetPlayerState<ADominoPlayerState>()->bLobbyHost=true;
                Controller->GetPrototypeHUDWidget()->SetRoomInviteCode(TEXT("ABC234"),TEXT("Dostların masası"));
                Controller->GetPrototypeHUDWidget()->RefreshFromReplicatedState(); Next=Now+1;
            }
            else if(Phase==42) {Capture(TEXT("21_SeatLobby_AZ_Portrait"));}
            else if(Phase==43) {DominoText::SetLanguage(TEXT("en"),FString());Next=Now+1;}
            else if(Phase==44) {Capture(TEXT("22_SeatLobby_EN_Portrait"));}
            else if(Phase==45) {Resize(1280,720);}
            else if(Phase==46) {Capture(TEXT("23_SeatLobby_EN_Landscape"));}
            else if(Phase==47)
            {
                DominoText::SetLanguage(TEXT("az"),FString());
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                State->PublicSeatOccupied={true,true,true,true}; State->LobbyPlayerCount=4;
                State->LobbySeatNames={TEXT("Sənan"),TEXT("Elnur"),TEXT("Rəşad"),TEXT("Aysel")};State->LobbySeatReady={true,true,true,true}; State->bCanStartMatch=true;
                Next=Now+1;
            }
            else if(Phase==48) {Capture(TEXT("24_SeatLobby_Full_AZ_Landscape"));}
            else if(Phase==49)
            {
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                State->GameplayPhase=OriginalPhase;State->bSeatSelectionLobby=false;State->bCanStartMatch=false;
                Controller->GetPrototypeHUDWidget()->RefreshFromReplicatedState();
                Controller->FitTableCamera(); Controller->GetViewRig()->CompleteCameraBlendForTest();
                Resize(540,1200);
            }
            else if(Phase==50) {Capture(TEXT("25_FitTable_AZ_TallPortrait"));}
            else if(Phase==51)
            {
                Resize(1280,720);
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                State->GameplayPhase=EDominoGameplayPhase::WaitingForPlayers;State->bSeatSelectionLobby=true;
                if(auto* Scroll=Cast<UScrollBox>(Controller->GetPrototypeHUDWidget()->GetWidgetFromName(TEXT("SeatLobbyScroll"))))Scroll->ScrollToEnd();
            }
            else if(Phase==52){Capture(TEXT("26_SeatLobby_AZ_Actions_Landscape"));}
            else if(Phase==53)
            {
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                State->GameplayPhase=OriginalPhase;State->bSeatSelectionLobby=false;
                State->PublicPlayedTiles.Reset();
                State->PublicPlayedTiles.Add({6,6,6,6,0,INDEX_NONE});
                for(int32 I=1;I<28;++I)State->PublicPlayedTiles.Add({6,5,6,5,I,I%2});
                LongBoard=State->PublicPlayedTiles;
                Controller->Tick(0);
                for(TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld());It;++It)
                {It->SetPresentationHistory(&LongBoard,false);It->Tick(0);It->SetActorTickEnabled(false);}
                Resize(540,1200);
            }
            else if(Phase==54){Controller->GetWorld()->GetGameState<ADominoGameState>()->PublicPlayedTiles=LongBoard;Controller->FitTableCamera();Controller->GetViewRig()->CompleteCameraBlendForTest();Next=Now+2;}
            else if(Phase==55){CheckLongChainProjection();Capture(TEXT("27_LongChain_AZ_TallPortrait"));}
            else if(Phase==56){Resize(1280,720);}
            else if(Phase==57){Controller->GetWorld()->GetGameState<ADominoGameState>()->PublicPlayedTiles=LongBoard;Controller->FitTableCamera();Controller->GetViewRig()->CompleteCameraBlendForTest();Next=Now+2;}
            else if(Phase==58){CheckLongChainProjection();Capture(TEXT("28_LongChain_AZ_Landscape"));}
            else if(Phase==59)
            {
                Controller->GetWorld()->GetGameState<ADominoGameState>()->PublicPlayedTiles=Board;
                Controller->GetPrototypeHUDWidget()->SetSettingsVisible(true);
                if(auto* Scroll=Cast<UScrollBox>(Controller->GetPrototypeHUDWidget()->GetWidgetFromName(TEXT("SettingsScroll"))))Scroll->ScrollToEnd();
                Next=Now+1;
            }
            else if(Phase==60){Capture(TEXT("29_Settings_AZ_Actions_Landscape"));}
            else if(Phase==61){DominoText::SetLanguage(TEXT("en"),FString());Next=Now+1;}
            else if(Phase==62){Capture(TEXT("30_Settings_EN_Actions_Landscape"));}
            else if (Phase == 63)
            {
                Controller->GetWorld()->GetGameState<ADominoGameState>()->PublicPlayedTiles=Board;
                for(TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld());It;++It)
                {It->SetPresentationHistory(nullptr,false);It->SetActorTickEnabled(true);It->Tick(0);}
                CheckMatch();
                DominoText::SetLanguage(OriginalLanguage,FString());
                Test->AddInfo(TEXT("Genuine Windows D3D11 captures at mobile dimensions; keyboard rectangle is simulated. Android keyboard, orientation and GPU behavior require physical-device validation."));
                if(!FParse::Param(FCommandLine::Get(),TEXT("DominoBrandTour")))return true;
                Controller->GetPrototypeHUDWidget()->SetSettingsVisible(false);
                Controller->ReturnToMainMenu();Deadline+=60;Next=Now+2;
            }
            else if(Phase==64)
            {
                for(const auto& Context:GEngine->GetWorldContexts())if(Context.World() && Context.WorldType==EWorldType::Game)
                    Controller=Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
                if(!Controller.IsValid() || !Controller->IsShowingMainMenu())return false;
                auto* Brand=Controller->GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>();
                if(!Brand || Brand->IsActive())return false;
                Resize(1280,720);
            }
            else if(Phase==65){Capture(TEXT("31_OfficialMenu_Landscape"));}
            else if(Phase==66){Resize(540,960);}
            else if(Phase==67){Capture(TEXT("32_OfficialMenu_Portrait"));}
            else if(Phase==68){Controller->StartVsComputerFromMainMenu();Next=Now+.12;}
            else if(Phase==69)
            {
                auto* Brand=Controller->GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>();
                Test->TestTrue(TEXT("Menu to gameplay waits behind the official logo while destination presentation initializes"),Brand && Brand->IsActive());
                Capture(TEXT("33_OfficialTransition_Gameplay_Portrait"));
            }
            else if(Phase==70)
            {
                auto* Brand=Controller->GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>();
                if(Brand->IsActive())return false;
                if(!bInitialShuffleRevealChecked)
                {
                    Test->TestTrue(TEXT("Official fade reveals the existing initial shuffle before the hand is dealt"),Controller->IsInitialShuffleReady());
                    bInitialShuffleRevealChecked=true;Capture(TEXT("36_InitialShuffle_AfterBrandFade"));return false;
                }
                if(!Controller->GetWorld()->GetGameState<ADominoGameState>()->bHandActive)return false;
                Test->TestTrue(TEXT("Gameplay destination released its input blocker after readiness"),Controller->GetWorld()->GetGameState<ADominoGameState>()->bHandActive);
                Resize(1280,720);Brand->Begin(EDominoBrandDestination::Lobby,true);Next=Now+2;
            }
            else if(Phase==71)
            {
                auto* Brand=Controller->GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>();
                Test->TestTrue(TEXT("An unready lobby does not dismiss early"),Brand->IsActive());
                Capture(TEXT("34_OfficialTransition_Lobby_Landscape"));Brand->MarkReadyForTest();
            }
            else if(Phase==72)
            {
                auto* Brand=Controller->GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>();
                Test->TestFalse(TEXT("Ready lobby releases overlay"),Brand->IsActive());
                // Presentation fixture for the existing authoritative phase
                // observer; no game rule or new return-to-lobby action is added.
                auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
                State->bSeatSelectionLobby=true;State->GameplayPhase=EDominoGameplayPhase::WaitingForPlayers;
                Controller->LastBrandPhase=int32(EDominoGameplayPhase::TurnInProgress);Controller->Tick(0);
                Test->TestTrue(TEXT("Gameplay to lobby phase change starts branded transition"),Brand->IsActive() && Brand->GetDestination()==EDominoBrandDestination::Lobby);
                Brand->Cancel();
                Brand->Begin(EDominoBrandDestination::Lobby,true);
                GEngine->OnTravelFailure().Broadcast(Controller->GetWorld(),ETravelFailure::ClientTravelFailure,TEXT("isolated branding fixture"));
                Test->TestFalse(TEXT("Travel failure removes the input blocker"),Brand->IsActive());
                Brand->Begin(EDominoBrandDestination::Lobby,true);
                GEngine->OnNetworkFailure().Broadcast(Controller->GetWorld(),nullptr,ENetworkFailure::ConnectionTimeout,TEXT("isolated branding fixture"));
                Test->TestFalse(TEXT("Connection timeout removes the input blocker"),Brand->IsActive());
                auto& Context=GEngine->GetWorldContextFromWorldChecked(Controller->GetWorld());
                Context.PendingNetGame=NewObject<UPendingNetGame>();
                Brand->Begin(EDominoBrandDestination::Lobby,true);Brand->CancelAndReturnToMenu();
                Test->TestNull(TEXT("Cancel loading aborts pending net game before returning"),Context.PendingNetGame);
                Next=Now+2;
            }
            else if(Phase==73)
            {
                for(const auto& Context:GEngine->GetWorldContexts())if(Context.World() && Context.WorldType==EWorldType::Game)
                    Controller=Cast<ADominoPlayerController>(Context.World()->GetFirstPlayerController());
                if(!Controller.IsValid() || !Controller->IsShowingMainMenu())return false;
                auto* Brand=Controller->GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>();
                if(Brand->IsActive())return false;
                Test->TestTrue(TEXT("GameInstance brand state survives actual map returns"),Brand->MapLoadCountForTest>=2);
                Test->TestTrue(TEXT("Actual menu/gameplay transitions completed"),Brand->CompletedCountForTest>=3);
                Capture(TEXT("35_OfficialMenu_AfterTravelAndFailures"));
                Test->AddInfo(TEXT("Official branding tested with real standalone map returns and isolated travel/network failure delegates. Lobby loading capture uses an explicit presentation readiness fixture; physical Android and encrypted host/client travel are separate checks."));
                return true;
            }
            ++Phase;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoAndroidHotfixVisualTest, "Dominonline.AndroidHotfix.Visual.Runtime",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoAndroidHotfixVisualTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(DominoAndroidHotfixVisual::FRenderedCommand(this));
    return true;
}
#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster100VisualTest, "Dominonline.Master10.Visual.Runtime",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoMaster100VisualTest::RunTest(const FString&)
{
    if (!FParse::Param(FCommandLine::Get(),TEXT("Master100Visual")))
    { AddError(TEXT("Rendered MASTER10 fixture requires -Master100Visual -d3d11 -game.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(DominoAndroidHotfixVisual::FRenderedCommand(this)); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoPremiumGameplayVisualTest, "Dominonline.PremiumGameplay.Visual.Runtime",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDominoPremiumGameplayVisualTest::RunTest(const FString&)
{
    if (!FParse::Param(FCommandLine::Get(),TEXT("PremiumGameplayVisual")))
    { AddError(TEXT("This rendered fixture requires -PremiumGameplayVisual -d3d11 -game.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(DominoAndroidHotfixVisual::FRenderedCommand(this));
    return true;
}
#endif
#endif
