#if WITH_DEV_AUTOMATION_TESTS
#include "DominoHandEndSummary.h"
#include "DominoHandEndWidget.h"
#include "DominoGameMode.h"
#include "DominoPlayerController.h"
#include "DominoShufflePresentation.h"
#include "Misc/AutomationTest.h"
#include "DominoText.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"
#include "Slate/WidgetRenderer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "TimerManager.h"

struct FDominoHandEndTestAccessor
{
    static void Attach(ADominoGameMode& M, ADominoGameState& S)
    { M.TestGameStateOverride = &S; M.bHandEndPanelTestOverride = true; }
    static void Seat(ADominoGameMode& M, APlayerController& P, int32 Seat) { M.ControllerSeats.Add(&P, Seat); }
    static void RemoveSeat(ADominoGameMode& M, APlayerController& P) { M.ControllerSeats.Remove(&P); M.MaybeFinishHandReview(); }
    static void Configure(ADominoGameMode& M, const TArray<TArray<FDominoTile>>& Hands, int32 ActingSeat)
    {
        M.Board = FDominoBoard{}; M.Board.PlaceFirstTile(FDominoTile(6, 6)); M.ServerHands = Hands;
        M.TurnState = FDominoTurnState{}; M.TurnState.Initialize(ActingSeat);
        M.HandStartState.PrepareNextHand(ActingSeat);
        M.ActiveHandStart = FDominoHandStartResult{};
        M.ActiveHandStart.StartingPlayerIndex = ActingSeat;
        M.GameplayPhase = EDominoGameplayPhase::TurnInProgress; M.RefreshPublicGameState();
    }
    static void Award(ADominoGameMode& M, int32 Points)
    { FDominoHandOutcome O; O.Type = EDominoHandOutcomeType::NormalWin; O.WinningTeam = EDominoTeam::TeamA; O.FinalAwardedPoints = Points; M.SetScoreState.ApplyHandOutcome(O); }
    static void MatchWins(ADominoGameMode& M)
    { FDominoSetResult R; R.bIsSetComplete = true; R.WinningTeam = EDominoTeam::TeamA; R.MatchWinsAwarded = 2; R.TeamAScore = 101; R.TeamBScore = 0; M.MatchState.ApplySetResult(R); }
};

namespace DominoHandEndTests
{
    UWorld* World()
    {
        UWorld* W = NewObject<UWorld>(); W->WorldType = EWorldType::GamePreview;
        GEngine->CreateNewWorldContext(W->WorldType).SetCurrentWorld(W);
        W->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
            .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
        W->GetTimerManager().Tick(.001f);
        return W;
    }
    void Advance(UWorld* W, float Seconds)
    {
        // Real engine frames advance the timer manager once and clamp large frame deltas.
        while (Seconds > UE_KINDA_SMALL_NUMBER)
        {
            const float Step = FMath::Min(Seconds, .1f);
            ++GFrameCounter; W->Tick(LEVELTICK_All, Step); Seconds -= Step;
        }
    }
    void Destroy(UWorld* W) { W->CleanupWorld(); GEngine->DestroyWorldContext(W); W->ReleasePhysicsScene(); }
    TArray<TArray<FDominoTile>> NormalHands()
    { return {{}, {FDominoTile(6, 5)}, {FDominoTile(3, 3)}, {FDominoTile(5, 4)}}; }
    FDominoHandEndSummary Resolve(const TArray<TArray<FDominoTile>>& H, int32 Carry = 0)
    {
        FDominoBoard B; B.PlaceFirstTile(FDominoTile(6, 6));
        FDominoTieCarryState T; T.ApplyTieCandidate(Carry);
        const auto O = FDominoHandOutcomeRules::Resolve(B, H, 0, T);
        return FDominoHandEndSummaryBuilder::Build(O, H, 0, 0);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoHandEndSummaryTest, "Dominonline.HandEnd.Unit.Summary",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoHandEndSummaryTest::RunTest(const FString&)
{
    using namespace DominoHandEndTests;
    auto S = Resolve(NormalHands());
    TestTrue(TEXT("Normal summary is valid"), S.bValid);
    TestEqual(TEXT("Normal reason"), S.Reason, EDominoHandEndReason::NormalFinish);
    TestEqual(TEXT("Winner / loser"), S.WinningTeam, 0); TestEqual(TEXT("Losing team"), S.LosingTeam, 1);
    TestEqual(TEXT("All four remaining hands are reported"), S.Players.Num(), 4);
    TestEqual(TEXT("Finished player's empty hand preserved"), S.Players[0].RemainingTiles.Num(), 0);
    TestEqual(TEXT("Seat 1 exact tile preserved"), S.Players[1].RemainingTiles, NormalHands()[1]);
    TestEqual(TEXT("Seat 1 points"), S.Players[1].HandPoints, 11);
    TestEqual(TEXT("Seat 2 pips"), S.Players[2].RemainingPips, 6);
    TestEqual(TEXT("Team 0 includes seats 0/2"), S.Team0Subtotal, 6);
    TestEqual(TEXT("Team 1 includes seats 1/3"), S.Team1Subtotal, 20);
    TestEqual(TEXT("Normal award is losing team's full total"), S.AwardedPoints, 20);
    TestEqual(TEXT("Next starter reported"), S.NextStartingSeat, 0); TestEqual(TEXT("Starter team"), S.NextStartingTeam, 0);
    auto CarryWin = Resolve(NormalHands(), 12);
    TestEqual(TEXT("Carry-in reported"), CarryWin.CarryIn, 12); TestEqual(TEXT("New award before carry"), CarryWin.BaseAward, 20);
    TestEqual(TEXT("Final award includes carry"), CarryWin.AwardedPoints, 32); TestEqual(TEXT("Winning carry consumed"), CarryWin.CarryOut, 0);
    S = Resolve({{FDominoTile(1, 1)}, {FDominoTile(2, 2)}, {FDominoTile(3, 4)}, {FDominoTile(2, 5)}});
    TestEqual(TEXT("Blocked 9 / 11 reason"), S.Reason, EDominoHandEndReason::BlockedWin);
    TestEqual(TEXT("Blocked team 0 total"), S.Team0Subtotal, 9); TestEqual(TEXT("Blocked team 1 total"), S.Team1Subtotal, 11);
    TestEqual(TEXT("Lower total wins; no invented 9/11 adjustment"), S.WinningTeam, 0); TestEqual(TEXT("Full losing 11 awarded"), S.AwardedPoints, 11);
    const TArray<TArray<FDominoTile>> Equal = {{FDominoTile(1, 1)}, {FDominoTile(2, 2)}, {FDominoTile(2, 2)}, {FDominoTile(1, 1)}};
    S = Resolve(Equal);
    TestEqual(TEXT("Equal blocked reason"), S.Reason, EDominoHandEndReason::EqualityCarry);
    TestEqual(TEXT("Equality has no fake winner"), S.WinningTeam, INDEX_NONE); TestEqual(TEXT("No fake loser"), S.LosingTeam, INDEX_NONE);
    TestEqual(TEXT("Equal hand awards zero"), S.AwardedPoints, 0); TestEqual(TEXT("Combined candidate"), S.CarryCandidate, 12);
    TestEqual(TEXT("Equality carry-out"), S.CarryOut, 12);
    S = Resolve(Equal, 30);
    TestEqual(TEXT("Repeated equality retains previous carry"), S.CarryIn, 30);
    TestEqual(TEXT("Existing max rule, not addition"), S.CarryOut, 30);
    TestTrue(TEXT("Authoritative max rule explanation"), S.ScoringExplanation.Contains(TEXT("larger")));
    S = Resolve({{}, {FDominoTile(0, 0)}, {FDominoTile(1, 2)}, {FDominoTile(4, 5)}});
    TestEqual(TEXT("Lone blank has 0 physical pips"), S.Players[1].RemainingPips, 0);
    TestEqual(TEXT("Lone blank worth 10 by official rule"), S.Players[1].HandPoints, 10);
    TestEqual(TEXT("Lone blank included in team subtotal"), S.Team1Subtotal, 19); TestEqual(TEXT("Special award"), S.AwardedPoints, 19);
    TestTrue(TEXT("Special rule note explicitly explains 0/0"), S.SpecialRuleNotes.Contains(TEXT("lone [0|0]")));
    S = Resolve({{}, {FDominoTile(0, 0), FDominoTile(1, 2)}, {FDominoTile(3, 3)}, {FDominoTile(4, 5)}});
    TestEqual(TEXT("Blank in mixed hand adds no special 10"), S.Players[1].HandPoints, 3);
    TestFalse(TEXT("Mixed blank has no false special flag"), S.Players[1].bLoneDoubleBlank);
    auto Unfinished = FDominoHandEndSummaryBuilder::Build(FDominoHandOutcome{}, NormalHands(), 0, 0);
    TestFalse(TEXT("Unfinished hand cannot expose tiles"), Unfinished.bValid); TestEqual(TEXT("Unfinished projection empty"), Unfinished.Players.Num(), 0);
    auto Bad = NormalHands(); FDominoTile Invalid; Invalid.Left = 9; Invalid.Right = 1; Bad[1].Add(Invalid);
    TestFalse(TEXT("Invalid hand cannot publish summary"), Resolve(Bad).bValid);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoHandEndFlowTest, "Dominonline.HandEnd.Unit.Flow",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoHandEndFlowTest::RunTest(const FString&)
{
    using namespace DominoHandEndTests;
    UWorld* W = World(); auto* M = W->SpawnActor<ADominoGameMode>(); auto* G = W->SpawnActor<ADominoGameState>();
    auto* P0 = W->SpawnActor<ADominoPlayerController>(); auto* P1 = W->SpawnActor<ADominoPlayerController>(); auto* Stranger = W->SpawnActor<ADominoPlayerController>();
    FDominoHandEndTestAccessor::Attach(*M, *G); FDominoHandEndTestAccessor::Seat(*M, *P0, 0); FDominoHandEndTestAccessor::Seat(*M, *P1, 1);
    M->StartDominoMatch(3, FRandomStream(900));
    auto H = NormalHands(); H[0] = {FDominoTile(6, 4)};
    FDominoHandEndTestAccessor::Configure(*M, H, 0);
    TestTrue(TEXT("Real final tile resolves through existing rules"), M->TryPlayTile(0, 0, EDominoBoardSide::Left).IsSuccess());
    TestTrue(TEXT("Server holds review before next deal"), G->LastHandResult.bAwaitingContinue);
    TestEqual(TEXT("Server phase held"), M->GetGameplayPhase(), EDominoGameplayPhase::ResolvingHand);
    TestEqual(TEXT("Score already applied exactly once"), M->GetAuthoritativeSetScore().GetTeamAScore(), 20);
    TestEqual(TEXT("End snapshot score"), G->LastHandResult.Summary.Team0SetScore, 20);
    TestEqual(TEXT("Reported starter matches server resolver"), G->LastHandResult.Summary.NextStartingSeat, 0);
    TestEqual(TEXT("Final board retained during review"), G->PlayedTileCount, 2);
    TestFalse(TEXT("Gameplay moves blocked during review"), M->TryPass(0).IsSuccess());
    TestFalse(TEXT("Unseated continue denied"), M->TryContinueHandForController(Stranger, G->LastHandResult.Serial).IsSuccess());
    TestFalse(TEXT("Stale serial denied"), M->TryContinueHandForController(P0, G->LastHandResult.Serial - 1).IsSuccess());
    TestTrue(TEXT("First human acknowledges"), M->TryContinueHandForController(P0, G->LastHandResult.Serial).IsSuccess());
    TestTrue(TEXT("Other human can read until ready"), G->LastHandResult.bAwaitingContinue);
    TestFalse(TEXT("Duplicate continue does not change state"), M->TryContinueHandForController(P0, G->LastHandResult.Serial).bStateChanged);
    TestTrue(TEXT("Second human acknowledges"), M->TryContinueHandForController(P1, G->LastHandResult.Serial).IsSuccess());
    Advance(W, 2.f);
    TestFalse(TEXT("Review releases after all humans/minimum hold"), G->LastHandResult.bAwaitingContinue);
    Advance(W, 4.2f);
    TestEqual(TEXT("Exactly one next hand dealt"), M->GetTotalServerTileCount(), 28);
    TestEqual(TEXT("Next hand starts at advertised seat"), M->GetCurrentPlayerIndex(), 0);
    TestEqual(TEXT("Summary survives new deal without exposing fresh tiles"), G->LastHandResult.Summary.Players[1].RemainingTiles, NormalHands()[1]);
    TestEqual(TEXT("Continue never applies score again"), M->GetAuthoritativeSetScore().GetTeamAScore(), 20);
    TestFalse(TEXT("Previous continue invalid after new deal"), M->TryContinueHandForController(P0, G->LastHandResult.Serial).IsSuccess());
    // One connected human represents VS COMPUTER; the three bot seats do not hold review.
    FDominoHandEndTestAccessor::RemoveSeat(*M, *P1);
    FDominoHandEndTestAccessor::Configure(*M, H, 0); M->TryPlayTile(0, 0, EDominoBoardSide::Left);
    TestTrue(TEXT("VS COMPUTER has the same review projection"), G->LastHandResult.bAwaitingContinue);
    M->TryContinueHandForController(P0, G->LastHandResult.Serial); Advance(W, 2.f);
    TestFalse(TEXT("Bots need no continue RPC"), G->LastHandResult.bAwaitingContinue); Advance(W, 4.2f);
    FDominoHandEndTestAccessor::Configure(*M, H, 0); M->TryPlayTile(0, 0, EDominoBoardSide::Left);
    Advance(W, 31.f);
    TestFalse(TEXT("Idle player cannot stall server beyond 30 seconds"), G->LastHandResult.bAwaitingContinue); Advance(W, 4.2f);
    // Final set/match review retains the scored hand before completion notification.
    M->StartDominoMatch(3, FRandomStream(901)); FDominoHandEndTestAccessor::Award(*M, 98); FDominoHandEndTestAccessor::MatchWins(*M);
    H = {{FDominoTile(6, 4)}, {FDominoTile(0, 1)}, {FDominoTile(2, 3)}, {FDominoTile(1, 1)}};
    int32 Notifications = 0; M->OnAuthoritativeMatchCompleted.AddLambda([&](ADominoGameMode*, const FDominoMatchState&) { ++Notifications; });
    FDominoHandEndTestAccessor::Configure(*M, H, 0); M->TryPlayTile(0, 0, EDominoBoardSide::Left);
    TestTrue(TEXT("Final match hand has review"), G->LastHandResult.bAwaitingContinue);
    TestTrue(TEXT("Match completion snapshot"), G->LastHandResult.Summary.bMatchComplete);
    TestTrue(TEXT("101-to-0 note comes from set resolver"), G->LastHandResult.Summary.SpecialRuleNotes.Contains(TEXT("two match wins")));
    TestEqual(TEXT("No invented next hand on match completion"), G->LastHandResult.Summary.NextStartingSeat, INDEX_NONE);
    TestEqual(TEXT("Completion dispatch waits for review"), Notifications, 0);
    M->TryContinueHandForController(P0, G->LastHandResult.Serial); Advance(W, 2.f);
    TestEqual(TEXT("Existing completion delegate dispatched once"), Notifications, 1);
    Destroy(W); return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoHandEndUITest, "Dominonline.HandEnd.Unit.UI",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoHandEndUITest::RunTest(const FString&)
{
    const FString PreviousLanguage=DominoText::GetLanguage();
    ON_SCOPE_EXIT {DominoText::SetLanguage(PreviousLanguage,FString());};
    DominoText::SetLanguage(TEXT("en"),FString());
    using namespace DominoHandEndTests;
    UWorld* W = World(); auto* UI = CreateWidget<UDominoHandEndWidget>(W);
    FDominoPublicHandResult R; R.Serial = 1; R.Summary = Resolve(NormalHands(), 12); R.bAwaitingContinue = true; R.ReviewDeadline = 30;
    UI->Present(R, 0, 0, nullptr); UI->TakeWidget();
    TestTrue(TEXT("Local winning header"), UI->GetHeaderText().Contains(TEXT("Your Team Won")));
    TestTrue(TEXT("Panel shown during review"), UI->IsReviewVisible()); TestEqual(TEXT("All player sections"), UI->GetRenderedPlayerCount(), 4);
    TestEqual(TEXT("Only remaining tiles rendered"), UI->GetRenderedTileCount(), 3);
    TestTrue(TEXT("UI uses official explanation"), UI->GetExplanationText() == R.Summary.ScoringExplanation);
    DominoText::SetLanguage(TEXT("az"),FString());UI->Present(R,0,0,nullptr);
    TestTrue(TEXT("Azerbaijani result explanation preserves score"),UI->GetExplanationText().Contains(TEXT("xal"))&&UI->GetExplanationText().Contains(FString::FromInt(R.Summary.AwardedPoints)));
    DominoText::SetLanguage(TEXT("en"),FString());
    UI->Present(R, 1, 0, nullptr); TestTrue(TEXT("Remote losing perspective"), UI->GetHeaderText().Contains(TEXT("Opponents Won")));
    R.bAwaitingContinue = false; UI->Present(R, 1, 2, nullptr); TestFalse(TEXT("Panel disappears before shuffle/deal"), UI->IsReviewVisible());
    R.Summary = {}; R.bAwaitingContinue = true; UI->Present(R, 1, 2, nullptr); TestFalse(TEXT("No unresolved/private hand disclosure"), UI->IsReviewVisible());
    auto* Function = ADominoPlayerController::StaticClass()->FindFunctionByName(TEXT("ServerContinueHand"));
    TestTrue(TEXT("Continue is reliable server RPC"), Function && Function->HasAllFunctionFlags(FUNC_Net | FUNC_NetServer | FUNC_NetReliable));
    auto* Shuffle = W->SpawnActor<ADominoShufflePresentation>();
    auto* State = W->SpawnActor<ADominoGameState>();
    State->GameplayPhase = EDominoGameplayPhase::ResolvingHand;
    State->PublicSeatBotControlled.Init(true, 4);
    State->LastHandResult.Serial = 1; State->LastHandResult.WinningTeam = 0;
    State->LastHandResult.bAwaitingContinue = true;
    Shuffle->Observe(*State); Shuffle->Tick(20.f);
    TestEqual(TEXT("Shuffle cannot advance while hand is reviewed"), Shuffle->GetStage(), EDominoShuffleStage::ResultHold);
    State->LastHandResult.bAwaitingContinue = false;
    State->LastHandResult.PresentationStartTime = W->GetTimeSeconds();
    Shuffle->Observe(*State); Shuffle->Tick(2.f);
    TestEqual(TEXT("Existing shuffle resumes after authoritative release"), Shuffle->GetStage(), EDominoShuffleStage::Mixing);
    Destroy(W); return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoHandEndVisualTest, "Dominonline.HandEnd.Visual.Panel",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoHandEndVisualTest::RunTest(const FString&)
{
    using namespace DominoHandEndTests;
    if (FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
    {
        AddError(TEXT("HandEnd.Visual.Panel requires a rendered RHI. Run it separately with -RenderOffscreen -d3d11; null-RHI is not a visual test environment."));
        return false;
    }
    UWorld* W = World();
    // Keep Phase 9 captures separate from the existing user validation screenshots.
    const FString Directory = FPaths::ProjectSavedDir() / TEXT("Phase9/HandEndValidation/Screens");
    IFileManager::Get().MakeDirectory(*Directory, true);
    struct FCase { FString Name; TArray<TArray<FDominoTile>> Hands; int32 Carry; int32 Seat; };
    const TArray<FCase> Cases = {
        {TEXT("Normal"), NormalHands(), 12, 0},
        {TEXT("Waiting"), NormalHands(), 12, 0},
        {TEXT("Blocked"), {{FDominoTile(1,1)}, {FDominoTile(2,2)}, {FDominoTile(3,4)}, {FDominoTile(2,5)}}, 0, 1},
        {TEXT("Equality"), {{FDominoTile(1,1)}, {FDominoTile(2,2)}, {FDominoTile(2,2)}, {FDominoTile(1,1)}}, 30, 0},
        {TEXT("Special"), {{}, {FDominoTile(0,0)}, {FDominoTile(1,2)}, {FDominoTile(4,5)}}, 12, 0},
        {TEXT("FinalMatch"), NormalHands(), 0, 0},
        {TEXT("FullHands"), {{}, {FDominoTile(0,0), FDominoTile(0,1), FDominoTile(0,2), FDominoTile(0,3), FDominoTile(0,4), FDominoTile(0,5), FDominoTile(0,6)},
            {FDominoTile(1,1), FDominoTile(1,2), FDominoTile(1,3), FDominoTile(1,4), FDominoTile(1,5), FDominoTile(1,6), FDominoTile(2,2)},
            {FDominoTile(2,3), FDominoTile(2,4), FDominoTile(2,5), FDominoTile(2,6), FDominoTile(3,3), FDominoTile(3,4), FDominoTile(3,5)}}, 0, 0}
    };
    // Match viewport Slate gamma, with a linear target to avoid an additional GPU conversion.
    FWidgetRenderer Renderer(true);
    int32 Serial = 0;
    for (const auto& C : Cases)
    {
        auto* UI = CreateWidget<UDominoHandEndWidget>(W);
        FDominoPublicHandResult R; R.Serial = ++Serial; R.Summary = Resolve(C.Hands, C.Carry);
        R.Summary.Team0SetScore = R.Summary.AwardedPoints; R.Summary.MatchTarget = 3;
        if (C.Name == TEXT("FinalMatch"))
        {
            R.Summary.Team0SetScore = 101; R.Summary.Team0MatchWins = 4;
            R.Summary.bSetComplete = true; R.Summary.bMatchComplete = true;
            R.Summary.NextStartingSeat = INDEX_NONE; R.Summary.NextStartingTeam = INDEX_NONE;
            R.Summary.SpecialRuleNotes = TEXT("101-to-0 set: two match wins awarded by the existing set rule.");
            R.Summary.NextStarterText = TEXT("Match complete - no next hand");
        }
        R.bAwaitingContinue = true; R.ReviewDeadline = 30;
        if (C.Name == TEXT("Waiting")) R.ContinuedSeats.Add(C.Seat);
        UI->Present(R, C.Seat, 0, nullptr);
        const auto Widget = UI->TakeWidget();
        for (const FVector2D Size : {FVector2D(1280,720), FVector2D(854,480)})
        {
            auto* Target = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, false);
            Renderer.DrawWidget(Target, Widget, Size, 0.f);
            FlushRenderingCommands();
            Renderer.DrawWidget(Target, Widget, Size, 0.f);
            FlushRenderingCommands();
            const FString Path = Directory / FString::Printf(TEXT("%s-%d.png"), *C.Name, int32(Size.X));
            TUniquePtr<FArchive> File(IFileManager::Get().CreateFileWriter(*Path));
            TestTrue(*Path, File && FImageUtils::ExportRenderTarget2DAsPNG(Target, *File));
        }
    }
    FlushRenderingCommands(); Destroy(W); return true;
}
#endif
