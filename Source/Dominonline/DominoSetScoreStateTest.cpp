// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoSetScoreState.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoSetScoreStateTest,
	"Dominonline.DominoSetScore",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace
{
	FDominoHandOutcome MakeWinningOutcome(
		EDominoHandOutcomeType Type,
		EDominoTeam Team,
		int32 AwardedPoints)
	{
		FDominoHandOutcome Outcome;
		Outcome.Type = Type;
		Outcome.WinningTeam = Team;
		Outcome.FinalAwardedPoints = AwardedPoints;
		return Outcome;
	}
}

bool FDominoSetScoreStateTest::RunTest(const FString& Parameters)
{
	FDominoSetScoreState InitialState;
	TestEqual(TEXT("Initial Team A score is zero"), InitialState.GetTeamAScore(), 0);
	TestEqual(TEXT("Initial Team B score is zero"), InitialState.GetTeamBScore(), 0);
	TestFalse(TEXT("Initial set is incomplete"), InitialState.IsSetComplete());
	TestFalse(TEXT("Initial set has no winning team"),
		InitialState.GetWinningTeam().IsSet());

	const FDominoSetScoreApplicationResult TeamANormal = InitialState.ApplyHandOutcome(
		MakeWinningOutcome(EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamA, 28));
	TestTrue(TEXT("Normal Team A win applies successfully"), TeamANormal.IsSuccess());
	TestTrue(TEXT("Successful normal win reports score applied"), TeamANormal.bScoreApplied);
	TestEqual(TEXT("Normal Team A win adds only to Team A"),
		InitialState.GetTeamAScore(), 28);
	TestEqual(TEXT("Normal Team A win leaves Team B unchanged"),
		InitialState.GetTeamBScore(), 0);

	FDominoSetScoreState TeamBNormalState;
	const FDominoSetScoreApplicationResult TeamBNormal = TeamBNormalState.ApplyHandOutcome(
		MakeWinningOutcome(EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamB, 17));
	TestTrue(TEXT("Normal Team B win applies successfully"), TeamBNormal.IsSuccess());
	TestEqual(TEXT("Normal Team B win leaves Team A unchanged"),
		TeamBNormalState.GetTeamAScore(), 0);
	TestEqual(TEXT("Normal Team B win adds only to Team B"),
		TeamBNormalState.GetTeamBScore(), 17);

	FDominoSetScoreState LockedWinState;
	const FDominoSetScoreApplicationResult LockedWin = LockedWinState.ApplyHandOutcome(
		MakeWinningOutcome(EDominoHandOutcomeType::LockedWin, EDominoTeam::TeamB, 35));
	TestTrue(TEXT("Locked win applies successfully"), LockedWin.IsSuccess());
	TestEqual(TEXT("Locked win awards only its winning team"),
		LockedWinState.GetTeamBScore(), 35);
	TestEqual(TEXT("Locked win does not award the losing team"),
		LockedWinState.GetTeamAScore(), 0);

	FDominoSetScoreState NoOpState;
	const FDominoHandOutcome NotFinished;
	const FDominoSetScoreApplicationResult NotFinishedResult =
		NoOpState.ApplyHandOutcome(NotFinished);
	TestTrue(TEXT("Well-formed NotFinished outcome is accepted"),
		NotFinishedResult.IsSuccess());
	TestFalse(TEXT("NotFinished reports no score applied"),
		NotFinishedResult.bScoreApplied);
	TestEqual(TEXT("NotFinished leaves Team A unchanged"), NoOpState.GetTeamAScore(), 0);
	TestEqual(TEXT("NotFinished leaves Team B unchanged"), NoOpState.GetTeamBScore(), 0);

	FDominoHandOutcome LockedTie;
	LockedTie.Type = EDominoHandOutcomeType::LockedTie;
	LockedTie.TieCandidate = 24;
	LockedTie.PendingTiePointsAfterResolution = 24;
	const FDominoSetScoreApplicationResult LockedTieResult =
		NoOpState.ApplyHandOutcome(LockedTie);
	TestTrue(TEXT("Well-formed LockedTie outcome is accepted"),
		LockedTieResult.IsSuccess());
	TestFalse(TEXT("LockedTie reports no score applied"),
		LockedTieResult.bScoreApplied);
	TestEqual(TEXT("LockedTie leaves Team A unchanged"), NoOpState.GetTeamAScore(), 0);
	TestEqual(TEXT("LockedTie leaves Team B unchanged"), NoOpState.GetTeamBScore(), 0);

	FDominoSetScoreState OverTargetState;
	OverTargetState.ApplyHandOutcome(MakeWinningOutcome(
		EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamA, 96));
	const FDominoSetScoreApplicationResult OverTarget = OverTargetState.ApplyHandOutcome(
		MakeWinningOutcome(EDominoHandOutcomeType::LockedWin, EDominoTeam::TeamA, 18));
	TestEqual(TEXT("96 plus 18 produces 114"), OverTargetState.GetTeamAScore(), 114);
	TestTrue(TEXT("Score above 101 completes set"), OverTargetState.IsSetComplete());
	TestTrue(TEXT("Completed set records a winner"),
		OverTargetState.GetWinningTeam().IsSet());
	TestEqual(TEXT("Team reaching 114 is recorded as winner"),
		OverTargetState.GetWinningTeam().GetValue(), EDominoTeam::TeamA);
	TestTrue(TEXT("Completion result snapshots completed state"), OverTarget.bSetComplete);

	FDominoSetScoreState ExactTargetState;
	ExactTargetState.ApplyHandOutcome(MakeWinningOutcome(
		EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamB, 100));
	ExactTargetState.ApplyHandOutcome(MakeWinningOutcome(
		EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamB, 1));
	TestEqual(TEXT("100 plus 1 produces exactly 101"),
		ExactTargetState.GetTeamBScore(), 101);
	TestTrue(TEXT("Exact 101 completes set"), ExactTargetState.IsSetComplete());
	TestEqual(TEXT("Team reaching exact 101 is recorded as winner"),
		ExactTargetState.GetWinningTeam().GetValue(), EDominoTeam::TeamB);

	FDominoSetScoreState BelowTargetState;
	BelowTargetState.ApplyHandOutcome(MakeWinningOutcome(
		EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamA, 80));
	BelowTargetState.ApplyHandOutcome(MakeWinningOutcome(
		EDominoHandOutcomeType::LockedWin, EDominoTeam::TeamA, 20));
	TestEqual(TEXT("80 plus 20 produces 100"), BelowTargetState.GetTeamAScore(), 100);
	TestFalse(TEXT("Score 100 does not complete set"), BelowTargetState.IsSetComplete());
	TestFalse(TEXT("Incomplete set still has no winner"),
		BelowTargetState.GetWinningTeam().IsSet());

	const int32 CompleteAScoreBefore = OverTargetState.GetTeamAScore();
	const int32 CompleteBScoreBefore = OverTargetState.GetTeamBScore();
	const FDominoSetScoreApplicationResult AfterComplete =
		OverTargetState.ApplyHandOutcome(MakeWinningOutcome(
			EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamB, 50));
	TestFalse(TEXT("Scoring after completion is rejected"), AfterComplete.IsSuccess());
	TestEqual(TEXT("Post-completion rejection reports SetAlreadyComplete"),
		AfterComplete.Failure, EDominoSetScoreFailure::SetAlreadyComplete);
	TestEqual(TEXT("Post-completion rejection preserves Team A score"),
		OverTargetState.GetTeamAScore(), CompleteAScoreBefore);
	TestEqual(TEXT("Post-completion rejection preserves Team B score"),
		OverTargetState.GetTeamBScore(), CompleteBScoreBefore);
	TestEqual(TEXT("Post-completion rejection preserves original winner"),
		OverTargetState.GetWinningTeam().GetValue(), EDominoTeam::TeamA);

	OverTargetState.Reset();
	TestEqual(TEXT("Reset clears Team A score"), OverTargetState.GetTeamAScore(), 0);
	TestEqual(TEXT("Reset clears Team B score"), OverTargetState.GetTeamBScore(), 0);
	TestFalse(TEXT("Reset clears completion state"), OverTargetState.IsSetComplete());
	TestFalse(TEXT("Reset clears winning team"),
		OverTargetState.GetWinningTeam().IsSet());

	FDominoSetScoreState NegativeState;
	const FDominoSetScoreApplicationResult NegativeResult = NegativeState.ApplyHandOutcome(
		MakeWinningOutcome(EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamA, -1));
	TestFalse(TEXT("Negative award is rejected"), NegativeResult.IsSuccess());
	TestEqual(TEXT("Negative award reports NegativeAward"),
		NegativeResult.Failure, EDominoSetScoreFailure::NegativeAward);
	TestEqual(TEXT("Negative award does not mutate Team A"), NegativeState.GetTeamAScore(), 0);
	TestEqual(TEXT("Negative award does not mutate Team B"), NegativeState.GetTeamBScore(), 0);

	FDominoSetScoreState OverflowState;
	OverflowState.ApplyHandOutcome(MakeWinningOutcome(
		EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamA, 80));
	OverflowState.ApplyHandOutcome(MakeWinningOutcome(
		EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamA, 20));
	const int32 OverflowAScoreBefore = OverflowState.GetTeamAScore();
	const FDominoSetScoreApplicationResult OverflowResult = OverflowState.ApplyHandOutcome(
		MakeWinningOutcome(EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamA,
			TNumericLimits<int32>::Max()));
	TestFalse(TEXT("Overflowing award is rejected"), OverflowResult.IsSuccess());
	TestEqual(TEXT("Overflowing award reports IntegerOverflow"),
		OverflowResult.Failure, EDominoSetScoreFailure::IntegerOverflow);
	TestEqual(TEXT("Overflow rejection preserves Team A score"),
		OverflowState.GetTeamAScore(), OverflowAScoreBefore);
	TestFalse(TEXT("Overflow rejection does not complete set"),
		OverflowState.IsSetComplete());

	FDominoSetScoreState MalformedState;
	FDominoHandOutcome MissingWinner;
	MissingWinner.Type = EDominoHandOutcomeType::NormalWin;
	MissingWinner.FinalAwardedPoints = 10;
	const FDominoSetScoreApplicationResult MissingWinnerResult =
		MalformedState.ApplyHandOutcome(MissingWinner);
	TestFalse(TEXT("Winning outcome without winner is rejected"),
		MissingWinnerResult.IsSuccess());
	TestEqual(TEXT("Missing winner reports MissingWinningTeam"),
		MissingWinnerResult.Failure, EDominoSetScoreFailure::MissingWinningTeam);

	FDominoHandOutcome UnexpectedWinner;
	UnexpectedWinner.Type = EDominoHandOutcomeType::LockedTie;
	UnexpectedWinner.WinningTeam = EDominoTeam::TeamA;
	const FDominoSetScoreApplicationResult UnexpectedWinnerResult =
		MalformedState.ApplyHandOutcome(UnexpectedWinner);
	TestFalse(TEXT("Non-scoring outcome with winner is rejected"),
		UnexpectedWinnerResult.IsSuccess());
	TestEqual(TEXT("Unexpected winner reports UnexpectedWinningTeam"),
		UnexpectedWinnerResult.Failure, EDominoSetScoreFailure::UnexpectedWinningTeam);

	FDominoHandOutcome FailedOutcome = MakeWinningOutcome(
		EDominoHandOutcomeType::NormalWin, EDominoTeam::TeamA, 10);
	FailedOutcome.Failure = EDominoHandOutcomeFailure::LockEvaluationFailed;
	const FDominoSetScoreApplicationResult FailedOutcomeResult =
		MalformedState.ApplyHandOutcome(FailedOutcome);
	TestFalse(TEXT("Failed hand outcome is rejected"), FailedOutcomeResult.IsSuccess());
	TestEqual(TEXT("Failed hand outcome reports InvalidHandOutcome"),
		FailedOutcomeResult.Failure, EDominoSetScoreFailure::InvalidHandOutcome);
	TestEqual(TEXT("Malformed outcomes do not mutate Team A"),
		MalformedState.GetTeamAScore(), 0);
	TestEqual(TEXT("Malformed outcomes do not mutate Team B"),
		MalformedState.GetTeamBScore(), 0);

	FDominoHandOutcome ImmutableInput = MakeWinningOutcome(
		EDominoHandOutcomeType::LockedWin, EDominoTeam::TeamB, 23);
	ImmutableInput.BaseAward = 11;
	ImmutableInput.PendingTiePointsBeforeResolution = 12;
	ImmutableInput.PendingTiePointsAfterResolution = 0;
	const FDominoHandOutcome InputBefore = ImmutableInput;
	FDominoSetScoreState ImmutableInputState;
	ImmutableInputState.ApplyHandOutcome(ImmutableInput);
	TestEqual(TEXT("Application does not mutate input type"),
		ImmutableInput.Type, InputBefore.Type);
	TestEqual(TEXT("Application does not mutate input winner"),
		ImmutableInput.WinningTeam.GetValue(), InputBefore.WinningTeam.GetValue());
	TestEqual(TEXT("Application does not mutate input base award"),
		ImmutableInput.BaseAward, InputBefore.BaseAward);
	TestEqual(TEXT("Application does not mutate input final award"),
		ImmutableInput.FinalAwardedPoints, InputBefore.FinalAwardedPoints);
	TestEqual(TEXT("Application does not mutate input carry before"),
		ImmutableInput.PendingTiePointsBeforeResolution,
		InputBefore.PendingTiePointsBeforeResolution);
	TestEqual(TEXT("Application does not mutate input carry after"),
		ImmutableInput.PendingTiePointsAfterResolution,
		InputBefore.PendingTiePointsAfterResolution);

	return true;
}
#endif
