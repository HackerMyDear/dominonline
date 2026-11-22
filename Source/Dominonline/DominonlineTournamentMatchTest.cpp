#include "Dom/JsonObject.h"
#include "DominonlineTournamentCompletionTestSupport.h"
#include "DominonlineTournamentMatchTypes.h"
#include "DominonlineTournamentServerBridge.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#if WITH_DEV_AUTOMATION_TESTS
namespace DominonlineTournamentMatchTestInternal
{
FString Id()
{
    return FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
}
FDominonlineTournamentGameContext Context(bool Team = false)
{
    FDominonlineTournamentGameContext C;
    C.IsTournamentMatch = true;
    C.TournamentId = Id();
    C.TournamentMatchId = Id();
    C.TeamMode = Team ? TEXT("team_2v2") : TEXT("solo_1v1");
    C.AuthoritativeSessionReference = Id();
    C.MatchInstanceId = Id();
    C.ServerResultReference = Id();
    C.RoundNumber = 1;
    C.MatchNumber = 1;
    if (Team)
    {
        C.TeamA = Id();
        C.TeamB = Id();
    }
    else
    {
        C.ParticipantA = Id();
        C.ParticipantB = Id();
    }
    return C;
}
FString Receipt(const FDominonlineTournamentGameContext &C, bool Duplicate = false, bool Conflict = false)
{
    auto O = MakeShared<FJsonObject>();
    O->SetBoolField(TEXT("accepted"), !Conflict);
    O->SetBoolField(TEXT("conflict"), Conflict);
    O->SetBoolField(TEXT("duplicate"), Duplicate);
    O->SetStringField(TEXT("match_id"), C.TournamentMatchId);
    O->SetStringField(TEXT("tournament_id"), C.TournamentId);
    O->SetStringField(TEXT("game_session_id"), C.AuthoritativeSessionReference);
    O->SetStringField(TEXT("server_result_reference"), C.ServerResultReference);
    O->SetStringField(TEXT("reason"), TEXT("normal"));
    O->SetStringField(TEXT("tournament_status"), TEXT("completed"));
    O->SetStringField(C.TeamMode == TEXT("solo_1v1") ? TEXT("winner_participant_id") : TEXT("winner_team_id"),
                      C.TeamMode == TEXT("solo_1v1") ? C.ParticipantA : C.TeamA);
    if (Conflict)
        O->SetStringField(TEXT("code"), TEXT("tournament_result_conflict"));
    return DominonlineTournamentProtocol::Write(O);
}
TSharedPtr<FJsonObject> Match()
{
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("id"), Id());
    O->SetStringField(TEXT("round_number"), TEXT("1"));
    O->SetStringField(TEXT("match_number"), TEXT("1"));
    O->SetStringField(TEXT("status"), TEXT("ready"));
    O->SetStringField(TEXT("participant_a_id"), Id());
    O->SetStringField(TEXT("participant_b_id"), Id());
    return O;
}
struct WorldFixture
{
    UWorld *World;
    ADominoGameMode *Mode;
    WorldFixture()
    {
        World = NewObject<UWorld>(GetTransientPackage());
        World->WorldType = EWorldType::GamePreview;
        auto &W = GEngine->CreateNewWorldContext(World->WorldType);
        W.SetCurrentWorld(World);
        World->InitializeNewWorld(UWorld::InitializationValues()
                                      .AllowAudioPlayback(false)
                                      .CreatePhysicsScene(false)
                                      .RequiresHitProxies(false)
                                      .CreateNavigation(false)
                                      .CreateAISystem(false)
                                      .ShouldSimulatePhysics(false));
        Mode = World->SpawnActor<ADominoGameMode>();
    }
    ~WorldFixture()
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentMatchParsing, "Dominonline.Tournament.Match.ContextParsingAndReceipts",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FTournamentMatchParsing::RunTest(const FString &)
{
    auto C = Context();
    TestTrue(TEXT("1v1 assigned context valid"), C.IsValid());
    auto Invalid = C;
    Invalid.AuthoritativeSessionReference.Empty();
    TestFalse(TEXT("Unassigned context not launchable"), Invalid.IsValid());
    Invalid = C;
    Invalid.IsTournamentMatch = false;
    TestFalse(TEXT("Normal context excluded"), Invalid.IsValid());
    FDominonlineTournamentResultReceipt R;
    TestTrue(TEXT("Accepted result exact identifiers"),
             DominonlineTournamentMatchProtocol::ParseResult(Receipt(C), C, R) && R.Accepted);
    TestTrue(TEXT("Receipt replay"),
             DominonlineTournamentMatchProtocol::ParseResult(Receipt(C, true), C, R) && R.Duplicate);
    TestTrue(TEXT("Conflict parsed as rejection"),
             DominonlineTournamentMatchProtocol::ParseResult(Receipt(C, false, true), C, R) && R.Conflict &&
                 !R.Accepted);
    TestFalse(TEXT("Wrong reference rejected"), DominonlineTournamentMatchProtocol::ParseResult(
                                                    Receipt(C).Replace(*C.ServerResultReference, *Id()), C, R));
    auto T = Context(true);
    TestTrue(TEXT("2v2 winner uses team type"), T.IsValid() &&
                                                    DominonlineTournamentMatchProtocol::ParseResult(Receipt(T), T, R) &&
                                                    R.WinnerParticipant.IsEmpty() && R.WinnerTeam == T.TeamA);
    auto O = Match();
    FDominonlineTournamentMatch M;
    TestTrue(TEXT("Match read parses"), DominonlineTournamentMatchProtocol::ParseMatch(O, M));
    O->SetStringField(TEXT("winner_participant_id"), Id());
    TestFalse(TEXT("Foreign winner rejected"), DominonlineTournamentMatchProtocol::ParseMatch(O, M));
    O = Match();
    O->SetStringField(TEXT("status"), TEXT("completed"));
    O->RemoveField(TEXT("participant_b_id"));
    O->SetStringField(TEXT("winner_participant_id"), O->GetStringField(TEXT("participant_a_id")));
    O->SetBoolField(TEXT("is_bye"), true);
    O->SetStringField(TEXT("completion_reason"), TEXT("bye"));
    TestTrue(TEXT("Bye parsed and displayed"),
             DominonlineTournamentMatchProtocol::ParseMatch(O, M) && M.bBye &&
                 DominonlineTournamentMatchProtocol::MatchState(M).Contains(TEXT("BYE")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentMatchStates,
                                 "Dominonline.Tournament.Match.RoundsNextOpponentChampionEliminated",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FTournamentMatchStates::RunTest(const FString &)
{
    FDominonlineTournamentDetails D;
    D.bRegistered = true;
    D.OwnRegistration.Id = Id();
    D.Tournament.Id = Id();
    D.Tournament.TeamMode = TEXT("solo_1v1");
    D.Tournament.BracketVersion = 2;
    FDominonlineTournamentMatch M;
    DominonlineTournamentMatchProtocol::ParseMatch(Match(), M);
    M.ParticipantA = D.OwnRegistration.Id;
    D.Matches.Add(M);
    M.Round = 2;
    M.Status = TEXT("pending");
    M.Id = Id();
    M.ParticipantA.Empty();
    D.Matches.Add(M);
    TestEqual(TEXT("Round grouping"), DominonlineTournamentMatchProtocol::Rounds(D).Num(), 2);
    TestTrue(TEXT("Own ready match selected"), DominonlineTournamentMatchProtocol::NextMatch(D) &&
                                                   DominonlineTournamentMatchProtocol::OwnState(D) == TEXT("ready"));
    D.ParticipantLabels.Add(D.Matches[0].ParticipantB, TEXT("Əhməd (@ehmed)"));
    TestTrue(
        TEXT("Opponent labels independent of page"),
        DominonlineTournamentMatchProtocol::SideLabel(D, D.Matches[0].ParticipantB, FString()).Contains(TEXT("Əhməd")));
    D.Matches[0].Status = TEXT("in_progress");
    TestEqual(TEXT("In progress"), DominonlineTournamentMatchProtocol::OwnState(D), FString(TEXT("in_progress")));
    D.Matches[0].Status = TEXT("completed");
    TestNull(TEXT("Completed match not next"), DominonlineTournamentMatchProtocol::NextMatch(D));
    D.OwnRegistration.Status = TEXT("eliminated");
    TestEqual(TEXT("Eliminated"), DominonlineTournamentMatchProtocol::OwnState(D), FString(TEXT("eliminated")));
    D.Tournament.ChampionParticipant = D.OwnRegistration.Id;
    TestEqual(TEXT("Champion"), DominonlineTournamentMatchProtocol::OwnState(D), FString(TEXT("champion")));
    D.Tournament.ChampionParticipant.Empty();
    D.OwnRegistration.Status = TEXT("active");
    TestEqual(TEXT("Waiting opponent"), DominonlineTournamentMatchProtocol::OwnState(D), FString(TEXT("waiting")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentMatchBoundary,
                                 "Dominonline.Tournament.Match.AuthorityBoundaryAndNormalNoOp",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FTournamentMatchBoundary::RunTest(const FString &)
{
    WorldFixture F;
    auto *B = F.Mode->GetTournamentServerBridge();
    auto C = Context();
    TestFalse(TEXT("Standalone client cannot bind production server context"), B->BindAssignedContext(C));
    TestTrue(TEXT("Existing normal gameplay completes"),
             FDominonlineTournamentCompletionTestAccessor::Complete(*F.Mode, EDominoTeam::TeamA).IsSuccess());
    TestEqual(TEXT("Normal match no tournament forwarding"), B->ForwardedForTest(), 0);
    TestFalse(TEXT("Normal match creates no result"), B->HasPendingResult());
    int32 Calls = 0;
    FString Body;
    TestTrue(
        TEXT("Explicit dev trusted transport"),
        B->InstallTrustedFixture(C, [&](const FString &E, const FString &Payload, FDominonlineHttpCompletion Done) {
            ++Calls;
            Body = Payload;
            TestEqual(TEXT("Only trusted result endpoint"), E, FString(TEXT("record_tournament_match_result")));
            Done({true, 200, Receipt(C)});
        }));
    TestTrue(TEXT("Existing authoritative completion succeeds"),
             FDominonlineTournamentCompletionTestAccessor::Complete(*F.Mode, EDominoTeam::TeamA).IsSuccess());
    TestEqual(TEXT("Forward once"), Calls, 1);
    auto O = DominonlineTournamentProtocol::Object(Body);
    TestTrue(TEXT("Winner consumed from existing GameMode"),
             O && O->GetStringField(TEXT("winner_participant_id")) == C.ParticipantA);
    FDominonlineTournamentCompletionTestAccessor::Complete(*F.Mode, EDominoTeam::TeamA);
    TestEqual(TEXT("Repeated event no second result"), Calls, 1);
    TestTrue(TEXT("Receipt accepted"), B->Receipt().Accepted && !B->HasPendingResult());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentMatchRetry, "Dominonline.Tournament.Match.DurableResultRetryAndConflict",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FTournamentMatchRetry::RunTest(const FString &)
{
    WorldFixture F;
    auto C = Context();
    auto *B = F.Mode->GetTournamentServerBridge();
    TArray<FString> Bodies;
    B->InstallTrustedFixture(C, [&](const FString &, const FString &Payload, FDominonlineHttpCompletion Done) {
        Bodies.Add(Payload);
        Done(Bodies.Num() == 1 ? FDominonlineHttpResult{false, 0, FString()}
                               : FDominonlineHttpResult{true, 200, Receipt(C, true)});
    });
    FDominonlineTournamentCompletionTestAccessor::Complete(*F.Mode, EDominoTeam::TeamA);
    TestTrue(TEXT("Offline leaves durable result"), B->HasPendingResult());
    const FString Path =
        FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TournamentServer"), C.MatchInstanceId + TEXT(".result.json"));
    TestTrue(TEXT("Result outbox survives connection loss"), IFileManager::Get().FileExists(*Path));
    B->RetryPendingResult();
    TestTrue(TEXT("Exact payload replay"), Bodies.Num() == 2 && Bodies[0] == Bodies[1]);
    TestTrue(TEXT("Idempotent receipt clears outbox"),
             B->Receipt().Duplicate && !B->HasPendingResult() && !IFileManager::Get().FileExists(*Path));
    WorldFixture G;
    auto Conflict = Context();
    auto *GB = G.Mode->GetTournamentServerBridge();
    GB->InstallTrustedFixture(Conflict, [&](const FString &, const FString &, FDominonlineHttpCompletion Done) {
        Done({true, 200, Receipt(Conflict, false, true)});
    });
    FDominonlineTournamentCompletionTestAccessor::Complete(*G.Mode, EDominoTeam::TeamA);
    TestTrue(TEXT("Conflict retained for operator no auto retry"), GB->HasConflict() && GB->HasPendingResult());
    const int32 Count = GB->ForwardedForTest();
    GB->RetryPendingResult();
    TestEqual(TEXT("No conflicting retry loop"), GB->ForwardedForTest(), Count);
    IFileManager::Get().Delete(*FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TournamentServer"),
                                                Conflict.MatchInstanceId + TEXT(".result.json")),
                               false, true, true);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentAssignmentRetry,
                                 "Dominonline.Tournament.Match.AssignmentAndFreshServerRecovery",
                                 EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FTournamentAssignmentRetry::RunTest(const FString &)
{
    WorldFixture F;
    auto C = Context();
    auto *B = F.Mode->GetTournamentServerBridge();
    TArray<FString> Assignments;
    FString Result;
    B->InstallFixtureTransport([&](const FString &Endpoint, const FString &Payload, FDominonlineHttpCompletion Done) {
        if (Endpoint == TEXT("assign_tournament_match"))
        {
            Assignments.Add(Payload);
            if (Assignments.Num() == 1)
            {
                Done({false, 0, FString()});
                return;
            }
            auto O = DominonlineTournamentProtocol::Object(Payload);
            O->SetStringField(TEXT("id"), C.TournamentMatchId);
            O->SetStringField(TEXT("tournament_id"), C.TournamentId);
            O->SetStringField(TEXT("status"), TEXT("in_progress"));
            O->SetStringField(TEXT("round_number"), TEXT("1"));
            O->SetStringField(TEXT("match_number"), TEXT("1"));
            O->SetStringField(TEXT("participant_a_id"), C.ParticipantA);
            O->SetStringField(TEXT("participant_b_id"), C.ParticipantB);
            Done({true, 200, DominonlineTournamentProtocol::Write(O.ToSharedRef())});
        }
        else
        {
            Result = Payload;
            Done({false, 0, FString()});
        }
    });
    TestTrue(TEXT("Assignment saved before first send"),
             B->AssignAndBind(C.TournamentId, C.TournamentMatchId, C.TeamMode));
    TestFalse(TEXT("Lost assignment response not launchable"), B->CanLaunchAssignedMatch());
    TestTrue(TEXT("Assignment retry supported"), B->AssignAndBind(C.TournamentId, C.TournamentMatchId, C.TeamMode));
    TestTrue(TEXT("Assignment uses same UUID payload"), Assignments.Num() == 2 && Assignments[0] == Assignments[1]);
    TestTrue(TEXT("Confirmed assignment launchable"), B->CanLaunchAssignedMatch());
    const auto Assigned = B->GameContext();
    FDominonlineTournamentCompletionTestAccessor::Complete(*F.Mode, EDominoTeam::TeamA);
    TestTrue(TEXT("Unacknowledged result survives server replacement"), B->HasPendingResult());
    WorldFixture G;
    FString Restored;
    auto *GB = G.Mode->GetTournamentServerBridge();
    TestTrue(TEXT("Fresh server restores exact outbox"),
             GB->InstallTrustedFixture(Assigned,
                                       [&](const FString &, const FString &Payload, FDominonlineHttpCompletion Done) {
                                           Restored = Payload;
                                           Done({true, 200, Receipt(Assigned, true)});
                                       }));
    TestTrue(TEXT("Recovered payload unchanged"), !Result.IsEmpty() && Result == Restored);
    TestTrue(TEXT("Fresh receipt idempotent and cleared"), GB->Receipt().Duplicate && !GB->HasPendingResult());
    WorldFixture H;
    auto Team = Context(true);
    FString TeamBody;
    auto *HB = H.Mode->GetTournamentServerBridge();
    HB->InstallTrustedFixture(Team, [&](const FString &, const FString &Payload, FDominonlineHttpCompletion Done) {
        TeamBody = Payload;
        Done({true, 200, Receipt(Team).Replace(*Team.TeamA, *Team.TeamB)});
    });
    FDominonlineTournamentCompletionTestAccessor::Complete(*H.Mode, EDominoTeam::TeamB);
    auto O = DominonlineTournamentProtocol::Object(TeamBody);
    TestTrue(TEXT("Existing TeamB winner forwarded with team UUID"),
             O && O->GetStringField(TEXT("winner_team_id")) == Team.TeamB && HB->Receipt().Accepted);
    return true;
}
} // namespace DominonlineTournamentMatchTestInternal
#endif
