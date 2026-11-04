// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoSetResultRules.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoSetResultRulesTest,
	"Dominonline.DominoSetResult",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace
{
	FDominoHandOutcome MakeWinningOutcome(EDominoTeam Team, int32 AwardedPoints)
	{
		FDominoHandOutcome Outcome;
		Outcome.Type = EDominoHandOutcomeType::NormalWin;
		Outcome.WinningTeam = Team;
		Outcome.FinalAwardedPoints = AwardedPoints;
		return Outcome;
	}

	FDominoSetScoreState MakeCompletedState(
		EDominoTeam Winner,
		int32 WinningScore,
		int32 LosingScore)
	{
		FDominoSetScoreState State;
		const EDominoTeam Loser = Winner == EDominoTeam::TeamA
			? EDominoTeam::TeamB
			: EDominoTeam::TeamA;
		if (LosingScore > 0)
		{
			State.ApplyHandOutcome(MakeWinningOutcome(Loser, LosingScore));
		}
		State.ApplyHandOutcome(MakeWinningOutcome(Winner, WinningScore));
		return State;
	}
}

bool FDominoSetResultRulesTest::RunTest(const FString& Parameters)
{
	const FDominoSetResult ExactSpecial = FDominoSetResultRules::Resolve(
		MakeCompletedState(EDominoTeam::TeamA, 101, 0));
	TestTrue(TEXT("101 to 0 classification succeeds"), ExactSpecial.IsSuccess());
	TestTrue(TEXT("101 to 0 is special"), ExactSpecial.bIsSpecial101To0);
	TestEqual(TEXT("101 to 0 awards two match wins"), ExactSpecial.MatchWinsAwarded, 2);
	TestEqual(TEXT("101 to 0 preserves Team A winner"),
		ExactSpecial.WinningTeam.GetValue(), EDominoTeam::TeamA);
	TestEqual(TEXT("101 to 0 preserves Team A final score"), ExactSpecial.TeamAScore, 101);
	TestEqual(TEXT("101 to 0 preserves Team B final score"), ExactSpecial.TeamBScore, 0);

	const FDominoSetResult OverTargetSpecial = FDominoSetResultRules::Resolve(
		MakeCompletedState(EDominoTeam::TeamA, 115, 0));
	TestTrue(TEXT("115 to 0 is special"), OverTargetSpecial.bIsSpecial101To0);
	TestEqual(TEXT("115 to 0 awards two match wins"),
		OverTargetSpecial.MatchWinsAwarded, 2);

	const FDominoSetResult LargerSpecial = FDominoSetResultRules::Resolve(
		MakeCompletedState(EDominoTeam::TeamA, 128, 0));
	TestTrue(TEXT("128 to 0 is special"), LargerSpecial.bIsSpecial101To0);
	TestEqual(TEXT("128 to 0 awards two match wins"),
		LargerSpecial.MatchWinsAwarded, 2);
	TestTrue(TEXT("Exact 101 is not required for special classification"),
		OverTargetSpecial.bIsSpecial101To0 && LargerSpecial.bIsSpecial101To0);

	const FDominoSetResult OnePointLoser = FDominoSetResultRules::Resolve(
		MakeCompletedState(EDominoTeam::TeamA, 101, 1));
	TestTrue(TEXT("101 to 1 classification succeeds"), OnePointLoser.IsSuccess());
	TestFalse(TEXT("101 to 1 is not special"), OnePointLoser.bIsSpecial101To0);
	TestEqual(TEXT("101 to 1 awards one match win"), OnePointLoser.MatchWinsAwarded, 1);

	const FDominoSetResult NormalWin = FDominoSetResultRules::Resolve(
		MakeCompletedState(EDominoTeam::TeamA, 114, 18));
	TestTrue(TEXT("114 to 18 classification succeeds"), NormalWin.IsSuccess());
	TestFalse(TEXT("114 to 18 is not special"), NormalWin.bIsSpecial101To0);
	TestEqual(TEXT("114 to 18 awards one match win"), NormalWin.MatchWinsAwarded, 1);
	TestEqual(TEXT("Normal completed set preserves its winner"),
		NormalWin.WinningTeam.GetValue(), EDominoTeam::TeamA);

	const FDominoSetResult TeamBSpecial = FDominoSetResultRules::Resolve(
		MakeCompletedState(EDominoTeam::TeamB, 115, 0));
	TestTrue(TEXT("Team B can win 101 to 0"), TeamBSpecial.IsSuccess());
	TestTrue(TEXT("Team B 101 to 0 is special"), TeamBSpecial.bIsSpecial101To0);
	TestEqual(TEXT("Team B 101 to 0 awards two match wins"),
		TeamBSpecial.MatchWinsAwarded, 2);
	TestEqual(TEXT("Team B winner is preserved"),
		TeamBSpecial.WinningTeam.GetValue(), EDominoTeam::TeamB);
	TestEqual(TEXT("Team B special final Team A score is zero"),
		TeamBSpecial.TeamAScore, 0);
	TestEqual(TEXT("Team B special final Team B score is 115"),
		TeamBSpecial.TeamBScore, 115);

	FDominoSetScoreState IncompleteState;
	IncompleteState.ApplyHandOutcome(MakeWinningOutcome(EDominoTeam::TeamA, 100));
	const FDominoSetResult IncompleteResult = FDominoSetResultRules::Resolve(IncompleteState);
	TestFalse(TEXT("Incomplete set is not resolved"), IncompleteResult.IsSuccess());
	TestEqual(TEXT("Incomplete set reports SetIncomplete"),
		IncompleteResult.Failure, EDominoSetResultFailure::SetIncomplete);
	TestFalse(TEXT("Incomplete result reports incomplete source state"),
		IncompleteResult.bIsSetComplete);

	const FDominoSetResult BelowTargetResult = FDominoSetResultRules::Resolve(
		100, 0, true, EDominoTeam::TeamA);
	TestFalse(TEXT("Completed winner below 101 is rejected"), BelowTargetResult.IsSuccess());
	TestEqual(TEXT("Winner below 101 reports WinningTeamBelowTarget"),
		BelowTargetResult.Failure, EDominoSetResultFailure::WinningTeamBelowTarget);

	const FDominoSetResult MissingWinnerResult = FDominoSetResultRules::Resolve(
		101, 0, true, TOptional<EDominoTeam>());
	TestFalse(TEXT("Completed set with no winner is rejected"), MissingWinnerResult.IsSuccess());
	TestEqual(TEXT("Missing winner reports MissingWinningTeam"),
		MissingWinnerResult.Failure, EDominoSetResultFailure::MissingWinningTeam);

	const FDominoSetResult InconsistentWinnerResult = FDominoSetResultRules::Resolve(
		101, 10, true, EDominoTeam::TeamB);
	TestFalse(TEXT("Winner inconsistent with scores is rejected"),
		InconsistentWinnerResult.IsSuccess());
	TestEqual(TEXT("Inconsistent winner reports below-target winner"),
		InconsistentWinnerResult.Failure, EDominoSetResultFailure::WinningTeamBelowTarget);

	const FDominoSetResult BothAtTargetResult = FDominoSetResultRules::Resolve(
		101, 101, true, EDominoTeam::TeamA);
	TestFalse(TEXT("Both teams at target is rejected"), BothAtTargetResult.IsSuccess());
	TestEqual(TEXT("Both teams at target reports explicit failure"),
		BothAtTargetResult.Failure, EDominoSetResultFailure::BothTeamsReachedTarget);

	const FDominoSetResult NegativeScoreResult = FDominoSetResultRules::Resolve(
		-1, 0, true, EDominoTeam::TeamA);
	TestFalse(TEXT("Negative score is rejected"), NegativeScoreResult.IsSuccess());
	TestEqual(TEXT("Negative score reports NegativeScore"),
		NegativeScoreResult.Failure, EDominoSetResultFailure::NegativeScore);

	const FDominoSetResult InvalidTeamResult = FDominoSetResultRules::Resolve(
		101, 0, true, static_cast<EDominoTeam>(255));
	TestFalse(TEXT("Invalid winning team is rejected"), InvalidTeamResult.IsSuccess());
	TestEqual(TEXT("Invalid winning team reports InvalidWinningTeam"),
		InvalidTeamResult.Failure, EDominoSetResultFailure::InvalidWinningTeam);

	FDominoSetScoreState ImmutableState = MakeCompletedState(EDominoTeam::TeamA, 114, 18);
	const int32 TeamABefore = ImmutableState.GetTeamAScore();
	const int32 TeamBBefore = ImmutableState.GetTeamBScore();
	const bool bCompleteBefore = ImmutableState.IsSetComplete();
	const TOptional<EDominoTeam> WinnerBefore = ImmutableState.GetWinningTeam();
	const FDominoSetResult ImmutableResult = FDominoSetResultRules::Resolve(ImmutableState);
	TestTrue(TEXT("Immutability fixture classifies successfully"), ImmutableResult.IsSuccess());
	TestEqual(TEXT("Resolver does not mutate Team A score"),
		ImmutableState.GetTeamAScore(), TeamABefore);
	TestEqual(TEXT("Resolver does not mutate Team B score"),
		ImmutableState.GetTeamBScore(), TeamBBefore);
	TestEqual(TEXT("Resolver does not mutate completion state"),
		ImmutableState.IsSetComplete(), bCompleteBefore);
	TestTrue(TEXT("Resolver preserves winning team presence"),
		ImmutableState.GetWinningTeam().IsSet() == WinnerBefore.IsSet());
	TestEqual(TEXT("Resolver does not mutate winning team"),
		ImmutableState.GetWinningTeam().GetValue(), WinnerBefore.GetValue());

	return true;
}
#endif
