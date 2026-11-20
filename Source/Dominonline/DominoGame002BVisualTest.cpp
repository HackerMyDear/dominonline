#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoGameState.h"
#include "DominoMainMenuWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoHandEndWidget.h"
#include "DominoMatchEndWidget.h"
#include "DominoHandEndSummary.h"
#include "DominoHandOutcomeRules.h"
#include "DominoViewRig.h"
#include "Domino3DPrototype.h"
#include "EngineUtils.h"
#include "DominoText.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountWidget.h"
#include "DominonlineRewardWidget.h"
#include "DominonlineQAControlCenter.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameEngine.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "DynamicRHI.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"

struct FDominoCoachReviewAccessor
{
    static void SeedStep(UDominoPrototypeHUDWidget& HUD, EDominoCoachStep Step)
    {
        HUD.CoachStep = Step;
        HUD.CoachStepStart = FPlatformTime::Seconds();
        HUD.CoachPlayedCount = INDEX_NONE;
    }
};

namespace Game002BVisual
{
class FStore final : public IDominonlineSessionStore
{
public:
    int32 Writes = 0;
    bool Load(FString&) override { return false; }
    bool Save(const FString&) override { ++Writes; return true; }
    bool Clear() override { return true; }
};
class FTransport final : public IDominonlineAccountTransport
{
    struct FPending { EDominonlineAccountRequest Kind; FDominonlineHttpCompletion Complete; };
    TArray<FPending> Pending;
public:
    int32 Sends = 0;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString&, const FString&, const FString&, FDominonlineHttpCompletion Complete) override
    { ++Sends; Pending.Add({Kind,MoveTemp(Complete)}); return nullptr; }
    bool HasPending(EDominonlineAccountRequest Kind) const
    { return Pending.ContainsByPredicate([Kind](const FPending& P){ return P.Kind == Kind; }); }
    void Reply(EDominonlineAccountRequest Kind, const FString& Json)
    {
        const int32 Index = Pending.IndexOfByPredicate([&](const FPending& P){return P.Kind == Kind;});
        if (Index == INDEX_NONE) return;
        auto Request = MoveTemp(Pending[Index]); Pending.RemoveAt(Index);
        Request.Complete({true,200,Json});
    }
};

class FReview final : public IAutomationLatentCommand
{
    FAutomationTestBase* Test;
    TWeakObjectPtr<ADominoPlayerController> Controller;
    TWeakObjectPtr<UDominonlineAccountSubsystem> Account;
    TWeakObjectPtr<UDominonlineAccountWidget> AccountUI;
    TWeakObjectPtr<UDominoMainMenuWidget> Menu;
    TWeakObjectPtr<UDominoHandEndWidget> HandEnd;
    TWeakObjectPtr<UDominoMatchEndWidget> MatchEnd;
    TWeakObjectPtr<UDominonlineRewardWidget> Reward;
    TWeakObjectPtr<UDominonlineQAControlCenter> QA;
    TSharedRef<FStore> Store = MakeShared<FStore>();
    TSharedRef<FTransport> Http = MakeShared<FTransport>();
    double Deadline = FPlatformTime::Seconds()+300, Next = 0;
    int32 Stage=0, Step=0, AfterScrollStage=0;
    FString Output, LastScreenshot, Manifest;
    FDominonlinePlayerProfile Profile;
    TArray<FDominoPublicBoardTile> ReviewBoard;
    int32 StoreWrites=0, NetworkSends=0;
    // 2000x920 is a 19.5:9 phone in landscape, where the HUD canvas widens to the screen.
    const FIntPoint Sizes[4] = {{1280,720},{1600,900},{1920,1080},{2000,920}};
    const TCHAR* Names[13] = {TEXT("MainMenu"),TEXT("Profile"),TEXT("MainSettings"),TEXT("OverheadHUD"),TEXT("SeatedHUD"),TEXT("InGameSettings"),TEXT("HandEnd"),TEXT("Victory"),TEXT("Defeat"),TEXT("LevelUp"),TEXT("QAControlCenter"),TEXT("MatchEnd"),TEXT("ComputerLevels")};
    FIntPoint Expected;
    int32 Screen=0;
    float TimerDeadline=0, TimerNow=0;
    bool bFullscreenReviewed=false;
    enum : int32 { PrepareCoachFrame = 14, ReviewCoachFrame, VerifyCoachScreenshot };

    void SetupCoach(EDominoCoachStep CoachStep)
    {
        auto* HUD = Controller->GetPrototypeHUDWidget();
        auto* State = Controller->GetWorld()->GetGameState<ADominoGameState>();
        auto* Player = Controller->GetPlayerState<ADominoPlayerState>();
        const bool bPlaced = CoachStep == EDominoCoachStep::WellDone;
        State->CurrentPlayerIndex = bPlaced ? (Player->SeatIndex + 1) % 4 : Player->SeatIndex;
        State->CurrentTimerMode = EDominoPublicTimerMode::NormalMove;
        State->ServerTimerEndTime = State->GetServerWorldTimeSeconds() + 20.f;
        FDominoBoard Board;
        Board.PlaceFirstTile(FDominoTile(6, 6));
        if (bPlaced) Board.PlaceTile(FDominoTile(6, 5), EDominoBoardSide::Right);
        ReviewBoard.Reset();
        for (const auto& Tile : Board.GetPlayedTiles())
            ReviewBoard.Add({Tile.PhysicalTile.Left, Tile.PhysicalTile.Right, Tile.OrientedLeft, Tile.OrientedRight, Tile.PlacementSequence, Tile.PlacementSide});
        State->PublicPlayedTiles = ReviewBoard;
        State->PlayedTileCount = ReviewBoard.Num();
        State->LeftOpenPip = Board.GetLeftOpenPip();
        State->RightOpenPip = Board.GetRightOpenPip();
        Player->PrivateHand = {{6, 5}, {6, 4}, {4, 4}, {4, 3}, {3, 2}, {2, 1}, {1, 0}};
        if (bPlaced) Player->PrivateHand.RemoveAt(0);
        State->PublicSeatHandCounts = {7, 7, 7, 7};
        State->PublicSeatHandCounts[(Player->SeatIndex + 3) % 4] = 6;
        State->PublicSeatHandCounts[Player->SeatIndex] = Player->PrivateHand.Num();
        if (auto* Visualizer = Controller->GetBoardVisualizer())
        {
            // Build the settled board while paused so the latest tile has no pending drop to advance.
            const TArray<FDominoPublicBoardTile> EmptyBoard;
            Visualizer->SetPresentationHistory(&EmptyBoard, true);
            Visualizer->Tick(0);
            Visualizer->SetPresentationHistory(&ReviewBoard, true);
            Visualizer->Tick(0);
            Visualizer->SetPresentationHistory(&ReviewBoard, false);
        }
        // Start from a known step without reading or updating the player's onboarding preference.
        FDominoCoachReviewAccessor::SeedStep(*HUD, bPlaced ? CoachStep : EDominoCoachStep::ChooseTile);
        HUD->TrySelectHandIndex(INDEX_NONE);
        if (CoachStep == EDominoCoachStep::PlaceTile)
            Test->TestTrue(TEXT("Coach fixture selects a playable tile"), HUD->TrySelectHandIndex(0));
        HUD->SetFeedbackText(TEXT("This tile does not match either end"));
    }

    void CheckCoach(EDominoCoachStep CoachStep, const TCHAR* Name)
    {
        auto* HUD = Controller->GetPrototypeHUDWidget();
        auto* Coach = HUD->GetWidgetFromName(TEXT("CafeCoach"));
        auto* Text = Cast<UTextBlock>(HUD->GetWidgetFromName(TEXT("CafeCoachText")));
        auto* Hint = HUD->GetWidgetFromName(TEXT("LegalMoveHint"));
        auto* Feedback = HUD->GetWidgetFromName(TEXT("Feedback"));
        if (!Test->TestNotNull(TEXT("Coach bubble exists"), Coach)
            || !Test->TestNotNull(TEXT("Coach text exists"), Text)
            || !Test->TestNotNull(TEXT("Hand instruction exists"), Hint)
            || !Test->TestNotNull(TEXT("Hand feedback exists"), Feedback)) return;

        const FString Case = FString::Printf(TEXT("%dx%d %s %s"), Expected.X, Expected.Y, *DominoText::GetLanguage(), Name);
        Test->TestTrue(Case + TEXT(" displays the coach"), Coach->IsVisible());
        Test->TestEqual(Case + TEXT(" displays the current step"),
            Text->GetText().ToString(), DominoText::String(DominoOnboarding::Message(CoachStep)));
        Test->TestEqual(Case + TEXT(" collapses the hand instruction"), Hint->GetVisibility(), ESlateVisibility::Collapsed);
        Test->TestEqual(Case + TEXT(" collapses duplicate feedback after refresh"), Feedback->GetVisibility(), ESlateVisibility::Collapsed);
        const FSlateRect Bounds = Coach->GetCachedGeometry().GetLayoutBoundingRect();
        // The local seat has no separate panel. Its hand is checked below.
        const FName LocalSeatPanel(*FString::Printf(TEXT("SeatPanel%d"), Controller->GetPlayerState<ADominoPlayerState>()->SeatIndex));
        for (const TCHAR* PanelName : {TEXT("CafeHand"), TEXT("HandButtons"), TEXT("CafeTurn"), TEXT("CafeScore"),
                                      TEXT("SeatPanel0"), TEXT("SeatPanel1"), TEXT("SeatPanel2"), TEXT("SeatPanel3")})
        {
            auto* Panel = HUD->GetWidgetFromName(PanelName);
            if (!Test->TestNotNull(PanelName, Panel) || Panel->GetFName() == LocalSeatPanel) continue;
            Test->TestTrue(Case + TEXT(" displays ") + PanelName, Panel->IsVisible());
            const FSlateRect Other = Panel->GetCachedGeometry().GetLayoutBoundingRect();
            Test->TestTrue(Case + TEXT(" arranges ") + PanelName, Other.Right > Other.Left && Other.Bottom > Other.Top);
            Test->TestTrue(Case + TEXT(" clears ") + PanelName,
                Bounds.Right <= Other.Left || Bounds.Left >= Other.Right || Bounds.Bottom <= Other.Top || Bounds.Top >= Other.Bottom);
            if (FCString::Strcmp(PanelName, TEXT("CafeHand")) == 0)
                Test->TestTrue(Case + TEXT(" leaves a gap above the hand"), Bounds.Bottom < Other.Top);
        }

        // The quick-reaction button lives in its own widget tree, above the hand's right edge.
        if (auto* Reactions = Cast<UUserWidget>(HUD->GetWidgetFromName(TEXT("QuickReactions"))))
            if (auto* Entry = Reactions->GetWidgetFromName(TEXT("SocialReactionEntry")); Entry && Entry->IsVisible())
            {
                const FSlateRect Other = Entry->GetCachedGeometry().GetLayoutBoundingRect();
                Test->TestTrue(Case + TEXT(" clears the quick-reaction button"),
                    Bounds.Right <= Other.Left || Bounds.Left >= Other.Right || Bounds.Bottom <= Other.Top || Bounds.Top >= Other.Bottom);
            }

        const FVector2D Desired = Text->GetDesiredSize();
        const FVector2D TextSlot = Text->GetCachedGeometry().GetLocalSize();
        const FVector2D BubbleSlot = Coach->GetCachedGeometry().GetLocalSize();
        Test->TestTrue(Case + TEXT(" measures non-empty text"), !Text->GetText().IsEmpty() && Desired.Y > 0.f);
        Test->TestTrue(Case + TEXT(" fits its text and button slots"),
            Desired.X <= TextSlot.X + 1.f && Desired.Y <= TextSlot.Y + 1.f &&
            Coach->GetDesiredSize().X <= BubbleSlot.X + 1.f && Coach->GetDesiredSize().Y <= BubbleSlot.Y + 1.f);
        const TSharedRef<STextBlock> SingleLine = SNew(STextBlock).Font(Text->GetFont()).Text(FText::FromString(TEXT("Əla!")));
        SingleLine->SlatePrepass(Text->GetCachedGeometry().GetAccumulatedLayoutTransform().GetScale());
        // Two lines plus line spacing stay well below three; the prepass height can differ slightly from the laid-out line.
        Test->TestTrue(Case + TEXT(" fits in at most two lines"), Desired.Y < 2.5f * SingleLine->GetDesiredSize().Y);

        HUD->SetFeedbackText(TEXT("Illegal move"));
        HUD->RefreshFromReplicatedState();
        Test->TestTrue(Case + TEXT(" keeps distinct error feedback visible"), Feedback->IsVisible());
        HUD->SetFeedbackText(TEXT("This tile does not match either end"));
        Test->TestEqual(Case + TEXT(" immediately collapses duplicate feedback"), Feedback->GetVisibility(), ESlateVisibility::Collapsed);
    }

    void FinishCoachReview()
    {
        auto* HUD = Controller->GetPrototypeHUDWidget();
        FDominoCoachReviewAccessor::SeedStep(*HUD, EDominoCoachStep::Finished);
        HUD->RefreshFromReplicatedState();
        if (const auto* Hint = HUD->GetWidgetFromName(TEXT("LegalMoveHint")))
            Test->TestTrue(TEXT("Completing the coach restores the hand instruction"), Hint->IsVisible());
        if (const auto* Feedback = HUD->GetWidgetFromName(TEXT("Feedback")))
            Test->TestTrue(TEXT("Completing the coach restores unexpired hand feedback"), Feedback->IsVisible());
        HUD->SetFeedbackText(FString());
    }

    /** The fixed control may be a footer below the scroll or a header button above it; it must never cover scrolled content. */
    void CheckModal(UUserWidget* Widget, const TCHAR* FrameName, const TCHAR* ScrollName, const TCHAR* FooterName)
    {
        UWidget* Frame = Widget ? Widget->GetWidgetFromName(FrameName) : nullptr;
        UWidget* Scroll = Widget ? Widget->GetWidgetFromName(ScrollName) : nullptr;
        UWidget* Footer = Widget ? Widget->GetWidgetFromName(FooterName) : nullptr;
        if (!Test->TestNotNull(TEXT("Actual modal frame exists"),Frame) || !Test->TestNotNull(TEXT("Actual modal scroll exists"),Scroll) || !Test->TestNotNull(TEXT("Actual fixed footer exists"),Footer)) return;
        const FSlateRect F = Frame->GetCachedGeometry().GetLayoutBoundingRect();
        const FSlateRect S = Scroll->GetCachedGeometry().GetLayoutBoundingRect();
        const FSlateRect B = Footer->GetCachedGeometry().GetLayoutBoundingRect();
        Test->TestTrue(TEXT("Rendered modal footer has a positive height"), B.Bottom>B.Top);
        Test->TestTrue(TEXT("Rendered scroll does not overlap its fixed navigation"), S.Bottom<=B.Top+2.f || S.Top>=B.Bottom-2.f);
        Test->TestTrue(TEXT("Rendered fixed navigation stays inside its modal"),
            B.Top>=F.Top-1.f && B.Bottom<=F.Bottom+1.f && B.Left>=F.Left-1.f && B.Right<=F.Right+1.f);
    }
    void Resize(FIntPoint Size)
    {
        Expected=Size;
        UGameEngine::EnableGameWindowSettingsOverride(true);
        // GameEngine initially bounds the native window to the desktop size.
        // Permit this isolated review window to render a larger back buffer;
        // no OS display setting or normal game window policy is changed.
        if (auto* GameEngine=Cast<UGameEngine>(GEngine))
            if (auto Window=GameEngine->GameViewportWindow.Pin())
            {
                auto Limits=Window->GetSizeLimits();
                Limits.SetMaxWidth(FMath::Max(2048.f,float(Size.X+64)));
                Limits.SetMaxHeight(FMath::Max(1200.f,float(Size.Y+64)));
                Window->SetSizeLimits(Limits);
            }
        Controller->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"),Size.X,Size.Y),false);
        Controller->ApplyPresentationViewport(Size);
    }
    void SetupScreen(int32 Index)
    {
        Screen=Index;
        if (HandEnd.IsValid()) HandEnd->RemoveFromParent();
        if (MatchEnd.IsValid()) MatchEnd->RemoveFromParent();
        if (Reward.IsValid()) Reward->RemoveFromParent();
        if (QA.IsValid()) QA->CloseControlCenter();
        auto* HUD = Controller->GetPrototypeHUDWidget();
        HUD->SetSettingsVisible(false);
        if (Index==12)
        {
            Menu->ClosePanelForTest(); AccountUI->CloseUtilityForTest();
            Menu->ShowComputerLevelsForTest();
            return;
        }
        if (Index<3)
        {
            Menu->ClosePanelForTest(); AccountUI->CloseUtilityForTest();
            if(Index==1) AccountUI->ShowProfileForTest();
            if(Index==2) Menu->ShowSettingsForTest();
            return;
        }
        Controller->SetViewMode(Index==4 ? EDominoViewMode::ImmersiveSeated : EDominoViewMode::ClassicTable);
        Controller->GetViewRig()->CompleteCameraBlendForTest(); Controller->Tick(0);
        if(Index==5) HUD->SetSettingsVisible(true);
        if(Index==6)
        {
            FDominoBoard Board; Board.PlaceFirstTile(FDominoTile(6,6));
            const TArray<TArray<FDominoTile>> Hands={{},{FDominoTile(6,5),FDominoTile(1,3)},{FDominoTile(3,3)},{FDominoTile(5,4),FDominoTile(0,2)}};
            FDominoTieCarryState Carry; Carry.ApplyTieCandidate(12);
            const auto Outcome=FDominoHandOutcomeRules::Resolve(Board,Hands,0,Carry);
            FDominoPublicHandResult Result; Result.Serial=9002; Result.bAwaitingContinue=true;
            Result.ReviewDeadline=Controller->GetWorld()->GetTimeSeconds()+60;
            Result.Summary=FDominoHandEndSummaryBuilder::Build(Outcome,Hands,0,0);
            Result.Summary.Team0SetScore=64; Result.Summary.Team1SetScore=52; Result.Summary.MatchTarget=3;
            HandEnd=CreateWidget<UDominoHandEndWidget>(Controller.Get());
            HandEnd->AddToViewport(1500); HandEnd->Present(Result,0,Controller->GetWorld()->GetTimeSeconds(),nullptr);
        }
        if(Index>=7 && Index<=9)
        {
            Reward=CreateWidget<UDominonlineRewardWidget>(Controller.Get());
            Reward->PresentPreview(DominonlineRewardPreview::Build(Index==7?EDominonlineRewardPreviewKind::Victory:Index==8?EDominonlineRewardPreviewKind::Defeat:EDominonlineRewardPreviewKind::LevelUp));
            Reward->AddToViewport(1800);
        }
        if(Index==11)
        {
            MatchEnd=CreateWidget<UDominoMatchEndWidget>(Controller.Get());
            MatchEnd->AddToViewport(1600); MatchEnd->Present(true,true,3,1,104,62,true,3,4,Controller.Get());
        }
        if(Index==10)
        {
            // Visual construction in the standalone test world does not grant
            // PIE authorization: its environment status/actions remain BLOCKED.
            QA=CreateWidget<UDominonlineQAControlCenter>(Controller.Get());
            QA->InitializeForController(Controller.Get()); QA->AddToViewport(2000);
        }
    }
public:
    explicit FReview(FAutomationTestBase* InTest):Test(InTest){}
    bool Update() override
    {
        const double Now=FPlatformTime::Seconds();
        if(Now>Deadline){Test->AddError(TEXT("GAME002B rendered review timed out"));return true;}
        if(Now<Next)return false;
        if(Stage==0)
        {
            for(const auto& C:GEngine->GetWorldContexts()) if(C.World() && C.WorldType==EWorldType::Game)
                Controller=Cast<ADominoPlayerController>(C.World()->GetFirstPlayerController());
            if(!Controller.IsValid() || !Controller->GetPrototypeHUDWidget())return false;
            Account=Controller->GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
            for(TObjectIterator<UDominonlineAccountWidget> It;It;++It)if(!It->IsTemplate()&&It->GetGameInstance()==Controller->GetGameInstance())AccountUI=*It;
            for(TObjectIterator<UDominoMainMenuWidget> It;It;++It)if(!It->IsTemplate()&&It->IsInViewport()&&It->GetGameInstance()==Controller->GetGameInstance())Menu=*It;
            if(!Menu.IsValid()||!AccountUI.IsValid())return false;
            Account->InstallTestServices(Http,Store);
            DominoText::SetLanguage(TEXT("az"),FString());
            const FString Id=TEXT("11111111-1111-4111-8111-111111111111");
            Account->Login(TEXT("game002b@example.invalid"),TEXT("visual-fixture-password"));
            Http->Reply(EDominonlineAccountRequest::Login,FString::Printf(TEXT("{\"access_token\":\"visual.fixture.token\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),*Id));
            Http->Reply(EDominonlineAccountRequest::Profile,FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"qa_visual\",\"display_name\":\"Əli Şahin · QA\",\"level\":5,\"xp\":425,\"coins\":2000}]"),*Id));
            Http->Reply(EDominonlineAccountRequest::Role,TEXT("\"player\""));
            Http->Reply(EDominonlineAccountRequest::Progression,TEXT("[{\"level\":5,\"total_xp\":425,\"level_start_xp\":400,\"next_level\":6,\"next_level_xp\":500}]"));
            Test->TestTrue(TEXT("Rendered review uses mocked account only"),Account->IsReady());
            Profile=Account->GetProfile(); StoreWrites=Store->Writes; NetworkSends=Http->Sends;
            Test->TestTrue(TEXT("Real rendering uses Direct3D11"),GDynamicRHI&&FString(GDynamicRHI->GetName()).Contains(TEXT("D3D11")));
            Output=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("GAME002B")/(TEXT("Rendered_")+FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S"))));
            IFileManager::Get().MakeDirectory(*Output,true); Manifest=TEXT("# GAME002B rendered D3D11 review\n\nAll account data uses in-memory mocked services. No normal profile is loaded.\n\n");
            Stage=10;
        }
        if (Stage==10)
        {
            // Signing in starts both background social polls on the next tick.
            if (!Http->HasPending(EDominonlineAccountRequest::PresenceTouch)
                || !Http->HasPending(EDominonlineAccountRequest::RoomInviteList)) return false;
            Test->TestEqual(TEXT("Only the background social polls run before preview"), Http->Sends, NetworkSends + 2);
            NetworkSends=Http->Sends;
            Stage=1;
        }
        if(Stage==1 || Stage==4)
        {
            const bool bMenus=Stage==1;
            const int32 PerResolution=bMenus?4:9;
            const int32 MenuScreens[4]={0,1,2,12};
            if(Step>=PerResolution*UE_ARRAY_COUNT(Sizes)){Stage=bMenus?3:6;Step=0;return false;}
            Resize(Sizes[Step/PerResolution]);
            SetupScreen(bMenus?MenuScreens[Step%4]:3+Step%9);
            Stage=bMenus?2:5;Next=Now+3.2;return false;
        }
        if(Stage==2 || Stage==5)
        {
            if(!LastScreenshot.IsEmpty())Test->TestTrue(TEXT("Previous screenshot was saved"),IFileManager::Get().FileSize(*LastScreenshot)>128);
            int32 W=0,H=0;Controller->GetViewportSize(W,H);
            Test->TestEqual(TEXT("Actual rendered viewport width"),W,Expected.X);Test->TestEqual(TEXT("Actual rendered viewport height"),H,Expected.Y);
            if(Screen==2)CheckModal(Menu.Get(),TEXT("InfoPanel"),TEXT("MainMenuPanelScroll"),TEXT("MenuModalBack"));
            if(Screen==1)Test->TestEqual(TEXT("Reopened profile starts at the top"),AccountUI->GetUtilityScrollForTest()->GetScrollOffset(),0.f);
            if(Screen==5)CheckModal(Controller->GetPrototypeHUDWidget(),TEXT("InGameSettings"),TEXT("SettingsScroll"),TEXT("InGameSettingsFooter"));
            if(Screen==5)Test->TestEqual(TEXT("Reopened game settings starts at the top"),Cast<UScrollBox>(Controller->GetPrototypeHUDWidget()->GetWidgetFromName(TEXT("SettingsScroll")))->GetScrollOffset(),0.f);
            if(Screen==3 || Screen==4)
            {
                auto* HUD=Controller->GetPrototypeHUDWidget();
                const auto Panel=HUD->GetWidgetFromName(TEXT("CafeTurn"))->GetCachedGeometry().GetLayoutBoundingRect();
                const auto Hint=HUD->GetWidgetFromName(TEXT("BoardState"))->GetCachedGeometry().GetLayoutBoundingRect();
                Test->TestTrue(TEXT("Rendered turn information stays inside its panel"),Hint.Bottom<=Panel.Bottom+1.f);
            }
            if(Screen==6)
                if(auto* Action=Cast<UButton>(HandEnd->GetWidgetFromName(TEXT("HandEndContinue"))))
                {
                    const auto Bounds=Action->GetCachedGeometry().GetLayoutBoundingRect();
                    const auto Caption=Action->GetContent()->GetCachedGeometry().GetLayoutBoundingRect();
                    Test->TestTrue(TEXT("Rendered hand confirmation caption fits its button"),Caption.Bottom<=Bounds.Bottom+1.f && Caption.Top>=Bounds.Top-1.f && Caption.Right<=Bounds.Right+1.f && Caption.Left>=Bounds.Left-1.f);
                }
            LastScreenshot=Output/FString::Printf(TEXT("%dx%d_%02d_%s.png"),W,H,Screen,Names[Screen]);
            FScreenshotRequest::RequestScreenshot(LastScreenshot,true,false);
            Manifest+=FString::Printf(TEXT("- %dx%d: %s — `%s`\n"),W,H,Names[Screen],*LastScreenshot);
            ++Step; AfterScrollStage=Stage==2?1:4;
            // Main settings scrolls too, so the About / credits footer is captured.
            Stage=(Screen==1 || Screen==2 || Screen==5 || Screen==6)?12:AfterScrollStage;
            Next=Now+.7;return false;
        }
        if(Stage==12)
        {
            UScrollBox* Scroll=Screen==1?AccountUI->GetUtilityScrollForTest():Screen==2
                ?Cast<UScrollBox>(Menu->GetWidgetFromName(TEXT("MainMenuPanelScroll"))):Screen==6
                ?Cast<UScrollBox>(HandEnd->GetWidgetFromName(TEXT("HandEndScroll")))
                :Cast<UScrollBox>(Controller->GetPrototypeHUDWidget()->GetWidgetFromName(TEXT("SettingsScroll")));
            if(Screen==2)
                if(const auto* About=Cast<UTextBlock>(Menu->GetWidgetFromName(TEXT("AboutCredits"))))
                    Test->TestTrue(TEXT("Settings footer credits the CC BY cafe ambience"),About->GetText().ToString().Contains(TEXT("TheFieldRecordist")));
            if(Scroll)Scroll->ScrollToEnd(); Stage=13;Next=Now+1.;return false;
        }
        if(Stage==13)
        {
            Test->TestTrue(TEXT("Top-of-scroll screenshot was saved"),IFileManager::Get().FileSize(*LastScreenshot)>128);
            LastScreenshot=LastScreenshot.Replace(TEXT(".png"),TEXT("_Scrolled.png"));
            FScreenshotRequest::RequestScreenshot(LastScreenshot,true,false);
            Manifest+=TEXT("- Scrolled content / fixed navigation: `")+LastScreenshot+TEXT("`\n");
            Stage=AfterScrollStage;Next=Now+.7;return false;
        }
        if(Stage==3)
        {
            Menu->ClosePanelForTest();AccountUI->CloseUtilityForTest();
            Controller->StartVsComputerFromMainMenu();Stage=7;Next=Now+1;return false;
        }
        if(Stage==7)
        {
            auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
            // Wait for a running turn clock: right after the deal the deadline is still 0 and starts a moment later.
            if(!State||!State->bHandActive||Controller->IsGameplayPresentationBusy()
                ||State->ServerTimerEndTime<=State->GetServerWorldTimeSeconds()+1.f)return false;
            TimerDeadline=State->ServerTimerEndTime; TimerNow=State->GetServerWorldTimeSeconds();
            Controller->GetPrototypeHUDWidget()->SetSettingsVisible(true);
            FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::Escape,FModifierKeysState(),0,false,0,0));
            Test->TestFalse(TEXT("Escape dismisses the focused in-game menu"),Controller->GetPrototypeHUDWidget()->IsSettingsVisible());
            Controller->GetPrototypeHUDWidget()->SetSettingsVisible(true);
            Test->TestFalse(TEXT("Opening offline settings does not pause gameplay"),UGameplayStatics::IsGamePaused(Controller.Get()));
            Test->TestEqual(TEXT("Opening settings does not reset the authoritative deadline"),State->ServerTimerEndTime,TimerDeadline);
            Stage=8;Next=Now+.75;return false;
        }
        if(Stage==8)
        {
            auto* State=Controller->GetWorld()->GetGameState<ADominoGameState>();
            Test->TestTrue(TEXT("Real offline clock advances while the menu remains open"),State->GetServerWorldTimeSeconds()>TimerNow+.25f);
            Test->TestEqual(TEXT("Settings leave the live turn deadline intact"),State->ServerTimerEndTime,TimerDeadline);
            Controller->GetPrototypeHUDWidget()->SetSettingsVisible(false);
            UGameplayStatics::SetGamePaused(Controller->GetWorld(),true);Controller->EnablePausedPresentationForTest();
            // Presentation-only connected, unique-tile chain. The real rules
            // board builds its orientation; it never enters gameplay authority.
            FDominoBoard Board; Board.PlaceFirstTile(FDominoTile(6,6));
            const TArray<FDominoTile> Tiles={{6,5},{5,5},{5,4},{4,4},{4,3},{3,3},{3,2},{2,2},{2,1},{1,1},{1,0},{0,0},{0,6}};
            for(const auto& Tile:Tiles)Test->TestTrue(TEXT("Visual chain uses valid connected placements"),Board.PlaceTile(Tile,EDominoBoardSide::Right).IsSuccess());
            for(const auto& Tile:Board.GetPlayedTiles())ReviewBoard.Add({Tile.PhysicalTile.Left,Tile.PhysicalTile.Right,Tile.OrientedLeft,Tile.OrientedRight,Tile.PlacementSequence,Tile.PlacementSide});
            State->PublicPlayedTiles=ReviewBoard;State->PlayedTileCount=ReviewBoard.Num();State->LeftOpenPip=Board.GetLeftOpenPip();State->RightOpenPip=Board.GetRightOpenPip();
            State->GameplayPhase=EDominoGameplayPhase::TurnInProgress;
            Controller->Tick(0);
            const TArray<FDominoPublicBoardTile> EmptyBoard;
            int32 VisualizerCount=0;
            for(TActorIterator<ADominoBoardVisualizer> It(Controller->GetWorld());It;++It)
            {
                ++VisualizerCount;
                // A map-authored visualizer can coexist with the controller's
                // runtime visualizer. Render the fixture once, avoiding
                // coincident tile faces in this disposable screenshot world.
                It->SetPresentationHistory(*It==Controller->GetBoardVisualizer()?&ReviewBoard:&EmptyBoard,false);
                It->Tick(0);It->SetActorTickEnabled(false);
            }
            Test->AddInfo(FString::Printf(TEXT("Visualizers in review world: %d; fixture assigned only to controller visualizer"),VisualizerCount));
            Stage=4;return false;
        }
        if(Stage==6)
        {
            if(!bFullscreenReviewed)
            {
                UGameEngine::EnableGameWindowSettingsOverride(false);
                Controller->ConsoleCommand(TEXT("r.SetRes 1920x1080wf"),false);
                Stage=9;Next=Now+2.;return false;
            }
            Test->TestTrue(TEXT("Final screenshot was saved"),IFileManager::Get().FileSize(*LastScreenshot)>128);
            SetupScreen(3);
            Step=0;Stage=PrepareCoachFrame;return false;
        }
        if(Stage==PrepareCoachFrame || Stage==ReviewCoachFrame)
        {
            const EDominoCoachStep CoachSteps[] = {EDominoCoachStep::ChooseTile, EDominoCoachStep::PlaceTile, EDominoCoachStep::WellDone};
            const TCHAR* CoachNames[] = {TEXT("ChooseTile"), TEXT("PlaceTile"), TEXT("WellDone")};
            const FIntPoint CoachSizes[] = {{1280, 720}, {2000, 920}};
            const int32 SizeIndex = Step / 6;
            const int32 StepIndex = Step % 3;
            const bool bAzerbaijani = (Step % 6) >= 3;
            if (Stage == PrepareCoachFrame)
            {
                if (Step % 6 == 0) Resize(CoachSizes[SizeIndex]);
                if (StepIndex == 0)
                    Test->TestTrue(TEXT("Coach review sets its language"), DominoText::SetLanguage(bAzerbaijani ? TEXT("az") : TEXT("en"), FString()));
                SetupCoach(CoachSteps[StepIndex]);
                Stage=ReviewCoachFrame;Next=Now+(Step % 6 == 0 ? 3.2 : .7);return false;
            }

            int32 W=0,H=0;Controller->GetViewportSize(W,H);
            Test->TestEqual(TEXT("Coach review viewport width"),W,Expected.X);
            Test->TestEqual(TEXT("Coach review viewport height"),H,Expected.Y);
            CheckCoach(CoachSteps[StepIndex], CoachNames[StepIndex]);
            if (SizeIndex == 1 && bAzerbaijani)
            {
                LastScreenshot=Output/FString::Printf(TEXT("%dx%d_Coach_%s.png"),W,H,CoachNames[StepIndex]);
                FScreenshotRequest::RequestScreenshot(LastScreenshot,true,false);
                Manifest+=TEXT("- Azerbaijani coach: `")+LastScreenshot+TEXT("`\n");
                Stage=VerifyCoachScreenshot;Next=Now+.7;return false;
            }
            ++Step;Stage=PrepareCoachFrame;return false;
        }
        if(Stage==VerifyCoachScreenshot)
        {
            Test->TestTrue(TEXT("Coach screenshot was saved"),IFileManager::Get().FileSize(*LastScreenshot)>128);
            if (++Step < 12) {Stage=PrepareCoachFrame;return false;}
            FinishCoachReview();
            UGameEngine::EnableGameWindowSettingsOverride(false);
            const auto After=Account->GetProfile();
            Test->TestEqual(TEXT("UI review preserves XP"),After.XP,Profile.XP);Test->TestEqual(TEXT("UI review preserves coins"),After.Coins,Profile.Coins);
            Test->TestEqual(TEXT("UI review writes no additional session data"),Store->Writes,StoreWrites);
            Test->TestEqual(TEXT("UI preview sends no additional account requests"),Http->Sends,NetworkSends);
            FFileHelper::SaveStringToFile(Manifest,*(Output/TEXT("manifest.md")));
            Test->AddInfo(TEXT("Rendered artifacts: ")+Output);return true;
        }
        if(Stage==9)
        {
            int32 W=0,H=0;Controller->GetViewportSize(W,H);
            LastScreenshot=Output/FString::Printf(TEXT("%dx%d_QA_WindowedFullscreen.png"),W,H);
            FScreenshotRequest::RequestScreenshot(LastScreenshot,true,false);
            Manifest+=TEXT("- Native windowed fullscreen: `")+LastScreenshot+TEXT("`\n");
            bFullscreenReviewed=true;Stage=6;Next=Now+1.;return false;
        }
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame002BRenderedReview,"Dominonline.GAME002B.Rendered.Review",EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)
bool FGame002BRenderedReview::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("Game002BVisual"))||FParse::Param(FCommandLine::Get(),TEXT("NullRHI")))
    { AddError(TEXT("Launch the explicit -Game002BVisual -game -d3d11 fixture; NullRHI is unsupported."));return false; }
    ADD_LATENT_AUTOMATION_COMMAND(Game002BVisual::FReview(this));return true;
}
#endif
