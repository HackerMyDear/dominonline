#include "Misc/AutomationTest.h"
#include "DominoInitial13Scenarios.h"
#include "DominoDealer.h"
#include "DominoHandStartRules.h"
#include "DominonlineAccountSubsystem.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && !UE_BUILD_SHIPPING
namespace
{
	FDominoHandOutcome WinningOutcome(int32 Team, int32 FinalAward, int32 BaseAward = INDEX_NONE)
	{
		FDominoHandOutcome Outcome;
		Outcome.Type = EDominoHandOutcomeType::NormalWin;
		Outcome.WinningTeam = Team == 0 ? EDominoTeam::TeamA : EDominoTeam::TeamB;
		Outcome.BaseAward = BaseAward == INDEX_NONE ? FinalAward : BaseAward;
		Outcome.FinalAwardedPoints = FinalAward;
		return Outcome;
	}

	FDominoHandOutcome TiedOutcome(int32 Carry)
	{
		FDominoHandOutcome Outcome;
		Outcome.Type = EDominoHandOutcomeType::LockedTie;
		Outcome.FinalAwardedPoints = 0;
		Outcome.PendingTiePointsBeforeResolution = Carry;
		Outcome.PendingTiePointsAfterResolution = Carry;
		Outcome.TieCandidate = Carry;
		return Outcome;
	}

	class FInitial13TestStore final : public IDominonlineSessionStore
	{
	public:
		FString Value;
		int32 Saves = 0;
		bool Load(FString& Out) override { Out = Value; return !Value.IsEmpty(); }
		bool Save(const FString& In) override { Value = In; ++Saves; return true; }
		bool Clear() override { Value.Empty(); return true; }
	};

	class FInitial13TestHttp final : public IDominonlineAccountTransport
	{
		struct FPending { EDominonlineAccountRequest Kind; FDominonlineHttpCompletion Complete; };
		TArray<FPending> Queue;
	public:
		int32 Sends = 0;
		TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString&, const FString&, const FString&, FDominonlineHttpCompletion Complete) override
		{
			Queue.Add({Kind, MoveTemp(Complete)}); ++Sends; return nullptr;
		}
		void Reply(const FString& Json)
		{
			if (Queue.IsEmpty()) return;
			auto Pending = MoveTemp(Queue[0]); Queue.RemoveAt(0); Pending.Complete({true, 200, Json});
		}
	};

	bool SameProfile(const FDominonlinePlayerProfile& A, const FDominonlinePlayerProfile& B)
	{
		return A.UserId == B.UserId && A.Username == B.Username && A.DisplayName == B.DisplayName &&
			A.Level == B.Level && A.XP == B.XP && A.Coins == B.Coins;
	}

	bool SameProgression(const FDominonlineLevelProgression& A, const FDominonlineLevelProgression& B)
	{
		return A.Level == B.Level && A.TotalXP == B.TotalXP && A.LevelStartXP == B.LevelStartXP &&
			A.bHasNextLevel == B.bHasNextLevel && A.NextLevel == B.NextLevel && A.NextLevelXP == B.NextLevelXP &&
			FMath::IsNearlyEqual(A.ProgressToNextLevel, B.ProgressToNextLevel);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInitial13ScenarioMatrixTest,
	"Dominonline.Initial13Point.Scenarios.Matrix",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FInitial13ScenarioMatrixTest::RunTest(const FString&)
{
	for (int32 Index = 0; Index < DominoInitial13Scenarios::Count; ++Index)
	{
		FDominoInitial13PointRule Model;
		FDominoSetScoreState Scores;
		const auto Result = DominoInitial13Scenarios::Run(Index, Model, Scores);
		TestTrue(*FString::Printf(TEXT("Scenario %d has expected final state: %s"), Index + 1, *Result.Actual), Result.IsPass());
		TestTrue(*FString::Printf(TEXT("Scenario %d has a trace for every resolved hand"), Index + 1), !Result.Trace.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInitial13TieCarryThresholdTest,
	"Dominonline.Initial13Point.Rules.TieCarryThresholdAndNonScoringTie",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FInitial13TieCarryThresholdTest::RunTest(const FString&)
{
	FDominoInitial13PointRule Model; Model.ResetForNewMatch();
	FDominoSetScoreState Scores;
	TestTrue(TEXT("12 starts a one-hand phantom sequence"), Model.ApplyCompletedHand(WinningOutcome(0, 12), 1, Scores).IsSuccess());
	TestEqual(TEXT("Initial phantom is 12"), Model.GetPhantomPoints(), 12);
	const auto Tie = Model.ApplyCompletedHand(TiedOutcome(8), 2, Scores);
	TestTrue(TEXT("Zero-award locked tie is accepted"), Tie.IsSuccess());
	TestEqual(TEXT("Locked tie does not add official score"), Scores.GetTeamAScore(), 0);
	TestEqual(TEXT("Locked tie preserves phantom balance"), Model.GetPhantomPoints(), 12);
	TestEqual(TEXT("Locked tie does not advance positive-hand count"), Model.GetConsecutiveHands(), 1);
	TestEqual(TEXT("Locked tie leaves last scoring team intact"), Model.GetPhantomTeam(), 0);
	TestTrue(TEXT("10 extends the sequence after a tie"), Model.ApplyCompletedHand(WinningOutcome(0, 10), 3, Scores).IsSuccess());
	TestEqual(TEXT("12 + tie + 10 remains phantom 22"), Model.GetPhantomPoints(), 22);
	TestEqual(TEXT("Two scoring hands are counted around tie"), Model.GetConsecutiveHands(), 2);
	const auto WithCarry = Model.ApplyCompletedHand(WinningOutcome(0, 13, 5), 4, Scores);
	TestTrue(TEXT("Base 5 plus carry settles to final 13 and qualifies"), WithCarry.IsSuccess());
	TestEqual(TEXT("Official award includes accumulated phantom and final carried award"), Scores.GetTeamAScore(), 35);
	TestEqual(TEXT("Result reports full 35 official points"), WithCarry.OfficialAward, 35);
	TestFalse(TEXT("First official score permanently ends phase"), Model.IsActive());
	TestEqual(TEXT("Committed balance is cleared"), Model.GetPhantomPoints(), 0);
	TestEqual(TEXT("Committed sequence counter is cleared"), Model.GetConsecutiveHands(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInitial13TransactionalSafetyTest,
	"Dominonline.Initial13Point.Rules.InvalidDuplicateOverflowAndLifetime",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FInitial13TransactionalSafetyTest::RunTest(const FString&)
{
	FDominoInitial13PointRule Model; Model.ResetForNewMatch();
	FDominoSetScoreState Scores;
	TestTrue(TEXT("First hand commits phantom state"), Model.ApplyCompletedHand(WinningOutcome(0, 12), 1, Scores).IsSuccess());
	const int32 BeforePoints = Model.GetPhantomPoints();
	const int32 BeforeCount = Model.GetConsecutiveHands();
	const int32 BeforeId = static_cast<int32>(Model.GetLastProcessedHandId());
	TestFalse(TEXT("Duplicate completed hand is rejected"), Model.ApplyCompletedHand(WinningOutcome(0, 13), 1, Scores).IsSuccess());
	TestFalse(TEXT("Stale completed hand is rejected"), Model.ApplyCompletedHand(WinningOutcome(0, 13), 0, Scores).IsSuccess());
	TestEqual(TEXT("Duplicate/stale rejection preserves phantom"), Model.GetPhantomPoints(), BeforePoints);
	TestEqual(TEXT("Duplicate/stale rejection preserves count"), Model.GetConsecutiveHands(), BeforeCount);
	TestEqual(TEXT("Duplicate/stale rejection preserves last hand id"), static_cast<int32>(Model.GetLastProcessedHandId()), BeforeId);
	FDominoHandOutcome Incomplete;
	TestFalse(TEXT("NotFinished hand is rejected"), Model.ApplyCompletedHand(Incomplete, 2, Scores).IsSuccess());
	TestEqual(TEXT("Incomplete hand does not consume phantom"), Model.GetPhantomPoints(), BeforePoints);
	auto InvalidTeam = WinningOutcome(0, 5);
	InvalidTeam.WinningTeam = static_cast<EDominoTeam>(9);
	TestFalse(TEXT("Positive award with an invalid team is rejected"), Model.ApplyCompletedHand(InvalidTeam, 2, Scores).IsSuccess());
	TestEqual(TEXT("Invalid winner does not consume sequence"), Model.GetConsecutiveHands(), BeforeCount);
	TestFalse(TEXT("Zero-point winning hand is rejected"), Model.ApplyCompletedHand(WinningOutcome(0, 0), 2, Scores).IsSuccess());
	TestEqual(TEXT("Invalid zero-point win does not consume hand id"), static_cast<int32>(Model.GetLastProcessedHandId()), BeforeId);
	TestFalse(TEXT("Negative hand id is rejected"), Model.ApplyCompletedHand(WinningOutcome(0, 5), -1, Scores).IsSuccess());
	TestTrue(TEXT("A valid high outcome may be applied after rejected attempts"), Model.ApplyCompletedHand(WinningOutcome(0, MAX_int32), 2, Scores).Failure == EDominoInitial13Failure::IntegerOverflow);
	TestEqual(TEXT("Overflow does not touch official score"), Scores.GetTeamAScore(), 0);
	TestEqual(TEXT("Overflow does not touch phantom"), Model.GetPhantomPoints(), BeforePoints);
	TestEqual(TEXT("Overflow does not consume hand id"), static_cast<int32>(Model.GetLastProcessedHandId()), BeforeId);

	Scores.Reset();
	TestTrue(TEXT("Synthetic restored score initializes"), Scores.ApplyHandOutcome(WinningOutcome(0, 1)).IsSuccess());
	Model.ResetForNewMatch(1, 0);
	TestFalse(TEXT("Match initialized with an official score skips initial phase"), Model.IsActive());
	TestTrue(TEXT("Ordinary score is accepted after phase was skipped"), Model.ApplyCompletedHand(WinningOutcome(1, 7), 1, Scores).IsSuccess());
	TestEqual(TEXT("Skipped phase follows ordinary 101 scoring"), Scores.GetTeamBScore(), 7);
	Model.ResetForNewMatch();
	TestTrue(TEXT("Explicit new match starts one fresh initial phase"), Model.IsActive());
	TestTrue(TEXT("Fresh match immediate 13 qualifies"), Model.ApplyCompletedHand(WinningOutcome(1, 13), 1, Scores).IsSuccess());
	Scores.Reset();
	TestFalse(TEXT("Later physical set 0:0 cannot reactivate completed match phase"), Model.IsActive());
	TestTrue(TEXT("Later physical set awards normally"), Model.ApplyCompletedHand(WinningOutcome(0, 8), 2, Scores).IsSuccess());
	TestEqual(TEXT("Later set score remains ordinary 8"), Scores.GetTeamAScore(), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInitial13ThresholdScopeAndPhantomVictoryTest,
	"Dominonline.Initial13Point.Rules.SingleHandThresholdExpirationAndNoPhantomVictory",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FInitial13ThresholdScopeAndPhantomVictoryTest::RunTest(const FString&)
{
	FDominoInitial13PointRule Model; Model.ResetForNewMatch();
	FDominoSetScoreState Scores;
	TestTrue(TEXT("A earns 12 phantom"), Model.ApplyCompletedHand(WinningOutcome(0, 12), 1, Scores).IsSuccess());
	TestTrue(TEXT("A earns another 10 phantom"), Model.ApplyCompletedHand(WinningOutcome(0, 10), 2, Scores).IsSuccess());
	TestEqual(TEXT("Cumulative phantom above 13 remains uncommitted"), Model.GetPhantomPoints(), 22);
	TestEqual(TEXT("Cumulative phantom does not change official score"), Scores.GetTeamAScore(), 0);
	TestTrue(TEXT("Cumulative phantom does not finish the 101 set"), !Scores.IsSetComplete());
	TestTrue(TEXT("Phase stays active while only cumulative amount exceeds 13"), Model.IsActive());
	TestTrue(TEXT("Third positive sub-13 hand expires the entire sequence"), Model.ApplyCompletedHand(WinningOutcome(0, 9), 3, Scores).IsSuccess());
	TestEqual(TEXT("Expired phantom sequence resets to zero"), Model.GetPhantomPoints(), 0);
	TestEqual(TEXT("Expired phantom counter resets to zero"), Model.GetConsecutiveHands(), 0);
	TestEqual(TEXT("Expired phantom sequence never changes official score"), Scores.GetTeamAScore(), 0);
	TestTrue(TEXT("Expiration leaves the special phase active"), Model.IsActive());
	TestTrue(TEXT("Single hand above 13 commits immediately"), Model.ApplyCompletedHand(WinningOutcome(1, 15), 4, Scores).IsSuccess());
	TestEqual(TEXT("Above-threshold hand is the entire official award after expiration"), Scores.GetTeamBScore(), 15);
	TestFalse(TEXT("Above-threshold official award ends the special phase"), Model.IsActive());
	TestTrue(TEXT("A new match resets state before direct threshold test"), (Model.ResetForNewMatch(), Model.IsActive()));
	Scores.Reset();
	TestTrue(TEXT("Single exact 13-point hand commits immediately"), Model.ApplyCompletedHand(WinningOutcome(0, 13), 1, Scores).IsSuccess());
	TestEqual(TEXT("Exact threshold is official immediately"), Scores.GetTeamAScore(), 13);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInitial13OpeningOwnershipTest,
	"Dominonline.Initial13Point.Opening.DoubleOwnershipAndNormalRestoration",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FInitial13OpeningOwnershipTest::RunTest(const FString&)
{
	FDominoInitial13PointRule Model; Model.ResetForNewMatch();
	FDominoHandStartState Normal; Normal.PrepareNextHand(2);
	TSet<int32> Owners;
	for (int32 Seed = 1; Seed <= 64; ++Seed)
	{
		FRandomStream Random(Seed);
		const auto Deal = FDominoDealer::DealStandardSet(Random);
		const auto Start = Model.ResolveStart(Normal, Deal.Hands);
		TestTrue(*FString::Printf(TEXT("Seed %d produces a legal deal/start"), Seed), Deal.IsSuccess() && Start.IsSuccess());
		TestTrue(*FString::Printf(TEXT("Seed %d uses mandatory 1-1"), Seed), Start.bMandatoryStartingDouble && Start.RequiredStartingDouble.IsSet() && Start.RequiredStartingDouble.GetValue() == FDominoTile(1, 1));
		TestTrue(*FString::Printf(TEXT("Seed %d awards the actual tile owner opening"), Seed), Deal.Hands.IsValidIndex(Start.StartingPlayerIndex) && Deal.Hands[Start.StartingPlayerIndex].Contains(FDominoTile(1, 1)));
		Owners.Add(Start.StartingPlayerIndex);
	}
	TestEqual(TEXT("Every seat is observed holding 1-1 across seeds"), Owners.Num(), 4);
	FDominoSetScoreState Scores;
	TestTrue(TEXT("First official 13 commits and ends override"), Model.ApplyCompletedHand(WinningOutcome(0, 13), 1, Scores).IsSuccess());
	FRandomStream Random90(90);
	auto Fresh = FDominoDealer::DealStandardSet(Random90);
	const auto PreviousWinnerStart = Model.ResolveStart(Normal, Fresh.Hands);
	TestTrue(TEXT("Normal previous winner start is restored"), PreviousWinnerStart.IsSuccess() && !PreviousWinnerStart.bMandatoryStartingDouble && PreviousWinnerStart.StartingPlayerIndex == 2 && !PreviousWinnerStart.RequiredStartingDouble.IsSet());
	Normal.PrepareNewSet();
	FRandomStream Random91(91); Fresh = FDominoDealer::DealStandardSet(Random91);
	const auto NextSetStart = Model.ResolveStart(Normal, Fresh.Hands);
	TestTrue(TEXT("Normal set double cycle resumes at 2-2"), NextSetStart.IsSuccess() && NextSetStart.bMandatoryStartingDouble && NextSetStart.RequiredStartingDouble.IsSet() && NextSetStart.RequiredStartingDouble.GetValue() == FDominoTile(2, 2));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInitial13ProfileNoMutationTest,
	"Dominonline.Initial13Point.Profile.NoPersistentProfileMutation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FInitial13ProfileNoMutationTest::RunTest(const FString&)
{
	TStrongObjectPtr<UGameInstance> Owner(NewObject<UGameInstance>());
	TStrongObjectPtr<UDominonlineAccountSubsystem> Account(NewObject<UDominonlineAccountSubsystem>(Owner.Get()));
	auto Http = MakeShared<FInitial13TestHttp>();
	auto Store = MakeShared<FInitial13TestStore>();
	Account->InstallTestServices(Http, Store);
	Account->Login(TEXT("initial13@example.invalid"), TEXT("test-only-password"));
	Http->Reply(TEXT("{\"access_token\":\"fixture.access\",\"refresh_token\":\"fixture.refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"22222222-2222-4222-8222-222222222222\"}}"));
	Http->Reply(TEXT("[{\"id\":\"22222222-2222-4222-8222-222222222222\",\"username\":\"initial13_fixture\",\"display_name\":\"QA\",\"level\":4,\"xp\":325,\"coins\":900}]"));
	Http->Reply(TEXT("\"player\""));
	Http->Reply(TEXT("[{\"level\":4,\"total_xp\":325,\"level_start_xp\":300,\"next_level\":5,\"next_level_xp\":400}]"));
	TestTrue(TEXT("Isolated fake account reaches Ready"), Account->IsReady());
	const auto Profile = Account->GetProfile();
	const auto Progression = Account->GetProgression();
	const int32 Saves = Store->Saves, Sends = Http->Sends;
	FDominoInitial13PointRule Model;
	FDominoSetScoreState Scores;
	for (int32 Pass = 0; Pass < 32; ++Pass)
	{
		Model.ResetForNewMatch(); Scores.Reset();
		for (int32 Index = 0; Index < DominoInitial13Scenarios::Count; ++Index)
			DominoInitial13Scenarios::Run(Index, Model, Scores);
	}
	TestTrue(TEXT("Every sanitized initial-13 scenario leaves fake account profile untouched"), SameProfile(Profile, Account->GetProfile()));
	TestTrue(TEXT("Every sanitized initial-13 scenario leaves XP progression untouched"), SameProgression(Progression, Account->GetProgression()));
	TestEqual(TEXT("Scenario simulation writes no session SaveGame"), Store->Saves, Saves);
	TestEqual(TEXT("Scenario simulation sends no backend reward/profile request"), Http->Sends, Sends);
	return true;
}
#endif
