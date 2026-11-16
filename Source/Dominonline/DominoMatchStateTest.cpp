// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoMatchState.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoMatchStateTest,
	"Dominonline.DominoMatchState",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace
{
	/** Build a minimal successful FDominoSetResult for a normal (non-special) win. */
	FDominoSetResult MakeNormalSetResult(EDominoTeam Winner)
	{
		FDominoSetResult R;
		R.Failure = EDominoSetResultFailure::None;
		R.bIsSetComplete = true;
		R.WinningTeam = Winner;
		R.TeamAScore = (Winner == EDominoTeam::TeamA) ? 101 : 5;
		R.TeamBScore = (Winner == EDominoTeam::TeamB) ? 101 : 5;
		R.bIsSpecial101To0 = false;
		R.MatchWinsAwarded = 1;
		return R;
	}

	/** Build a minimal successful FDominoSetResult for a 101-to-0 special win. */
	FDominoSetResult MakeSpecialSetResult(EDominoTeam Winner)
	{
		FDominoSetResult R;
		R.Failure = EDominoSetResultFailure::None;
		R.bIsSetComplete = true;
		R.WinningTeam = Winner;
		R.TeamAScore = (Winner == EDominoTeam::TeamA) ? 101 : 0;
		R.TeamBScore = (Winner == EDominoTeam::TeamB) ? 101 : 0;
		R.bIsSpecial101To0 = true;
		R.MatchWinsAwarded = 2;
		return R;
	}
}

bool FDominoMatchStateTest::RunTest(const FString& Parameters)
{
	// -------------------------------------------------------------------------
	// Default target = 6
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		TestEqual(TEXT("Default target is 6"), State.GetTargetMatchWins(), 6);
		TestEqual(TEXT("Default Team A wins is 0"), State.GetTeamAMatchWins(), 0);
		TestEqual(TEXT("Default Team B wins is 0"), State.GetTeamBMatchWins(), 0);
		TestFalse(TEXT("Default match is not complete"), State.IsMatchComplete());
		TestFalse(TEXT("Default has no winning team"), State.GetWinningTeam().IsSet());
	}

	// -------------------------------------------------------------------------
	// Reset to target 3
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		const FDominoMatchResetResult R = State.Reset(3);
		TestTrue(TEXT("Reset to target 3 succeeds"), R.IsSuccess());
		TestEqual(TEXT("Target is 3 after Reset(3)"), State.GetTargetMatchWins(), 3);
		TestEqual(TEXT("Team A wins are 0 after Reset(3)"), State.GetTeamAMatchWins(), 0);
		TestEqual(TEXT("Team B wins are 0 after Reset(3)"), State.GetTeamBMatchWins(), 0);
		TestFalse(TEXT("Match not complete after Reset(3)"), State.IsMatchComplete());
		TestFalse(TEXT("No winner after Reset(3)"), State.GetWinningTeam().IsSet());
	}

	// -------------------------------------------------------------------------
	// Reset to target 5
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		const FDominoMatchResetResult R = State.Reset(5);
		TestTrue(TEXT("Reset to target 5 succeeds"), R.IsSuccess());
		TestEqual(TEXT("Target is 5 after Reset(5)"), State.GetTargetMatchWins(), 5);
	}

	// -------------------------------------------------------------------------
	// Reset to target 6
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		const FDominoMatchResetResult R = State.Reset(6);
		TestTrue(TEXT("Reset to target 6 succeeds"), R.IsSuccess());
		TestEqual(TEXT("Target is 6 after Reset(6)"), State.GetTargetMatchWins(), 6);
	}

	// -------------------------------------------------------------------------
	// Quick one-set match (computer "Match: 1 set" option)
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		const FDominoMatchResetResult R = State.Reset(1);
		TestTrue(TEXT("Reset to the quick one-set target succeeds"), R.IsSuccess());
		TestEqual(TEXT("Target is 1 after Reset(1)"), State.GetTargetMatchWins(), 1);
		TestFalse(TEXT("A tied 0:0 start offers no extension vote"), State.IsMatchComplete());
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamB));
		TestTrue(TEXT("One won set ends the quick match"), State.IsMatchComplete());
		TestFalse(TEXT("A finished quick match cannot be extended"), State.CanExtendTargetByOne());
	}

	// -------------------------------------------------------------------------
	// Invalid target rejected
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		State.Reset(6); // known-good state

		const FDominoMatchResetResult Bad0 = State.Reset(0);
		TestFalse(TEXT("Target 0 is rejected"), Bad0.IsSuccess());
		TestEqual(TEXT("Target 0 reports InvalidTarget"),
			Bad0.Failure, EDominoMatchResetFailure::InvalidTarget);
		TestEqual(TEXT("Target unchanged after invalid Reset(0)"),
			State.GetTargetMatchWins(), 6);

		const FDominoMatchResetResult Bad4 = State.Reset(4);
		TestFalse(TEXT("Target 4 is rejected"), Bad4.IsSuccess());
		TestEqual(TEXT("Target 4 reports InvalidTarget"),
			Bad4.Failure, EDominoMatchResetFailure::InvalidTarget);

		const FDominoMatchResetResult Bad7 = State.Reset(7);
		TestFalse(TEXT("Target 7 is rejected"), Bad7.IsSuccess());

		// State must be unchanged after all invalid resets
		TestEqual(TEXT("State unchanged after invalid resets — target"),
			State.GetTargetMatchWins(), 6);
		TestEqual(TEXT("State unchanged after invalid resets — Team A"),
			State.GetTeamAMatchWins(), 0);
	}

	// -------------------------------------------------------------------------
	// Normal Team A set adds +1
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		const FDominoMatchApplicationResult R =
			State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		TestTrue(TEXT("Normal Team A set applied successfully"), R.IsSuccess());
		TestTrue(TEXT("Normal Team A set reports wins applied"), R.bWinsApplied);
		TestEqual(TEXT("Normal Team A set adds 1 to Team A"), State.GetTeamAMatchWins(), 1);
		TestEqual(TEXT("Normal Team A set leaves Team B unchanged"), State.GetTeamBMatchWins(), 0);
	}

	// -------------------------------------------------------------------------
	// Normal Team B set adds +1
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamB));
		TestEqual(TEXT("Normal Team B set adds 1 to Team B"), State.GetTeamBMatchWins(), 1);
		TestEqual(TEXT("Normal Team B set leaves Team A unchanged"), State.GetTeamAMatchWins(), 0);
	}

	// -------------------------------------------------------------------------
	// 101-to-0 Team A adds +2
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		const FDominoMatchApplicationResult R =
			State.ApplySetResult(MakeSpecialSetResult(EDominoTeam::TeamA));
		TestTrue(TEXT("Special Team A set applied successfully"), R.IsSuccess());
		TestEqual(TEXT("Special Team A set adds 2 to Team A"), State.GetTeamAMatchWins(), 2);
		TestEqual(TEXT("Special Team A set leaves Team B unchanged"), State.GetTeamBMatchWins(), 0);
	}

	// -------------------------------------------------------------------------
	// 101-to-0 Team B adds +2
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		State.ApplySetResult(MakeSpecialSetResult(EDominoTeam::TeamB));
		TestEqual(TEXT("Special Team B set adds 2 to Team B"), State.GetTeamBMatchWins(), 2);
		TestEqual(TEXT("Special Team B set leaves Team A unchanged"), State.GetTeamAMatchWins(), 0);
	}

	// -------------------------------------------------------------------------
	// Clamp: target 3, current 2 + special 2 => clamps to 3 and completes
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		State.Reset(3);
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		TestEqual(TEXT("Clamp fixture: Team A at 2 before special"), State.GetTeamAMatchWins(), 2);

		const FDominoMatchApplicationResult R =
			State.ApplySetResult(MakeSpecialSetResult(EDominoTeam::TeamA));
		TestTrue(TEXT("Clamp: special on target-3 applies"), R.IsSuccess());
		TestEqual(TEXT("Clamp: Team A clamped to 3, not 4"), State.GetTeamAMatchWins(), 3);
		TestTrue(TEXT("Clamp: match is complete"), State.IsMatchComplete());
		TestTrue(TEXT("Clamp: winner is set"), State.GetWinningTeam().IsSet());
		TestEqual(TEXT("Clamp: winner is Team A"),
			State.GetWinningTeam().GetValue(), EDominoTeam::TeamA);
		TestEqual(TEXT("Clamp: losing Team B unchanged"), State.GetTeamBMatchWins(), 0);
	}

	// -------------------------------------------------------------------------
	// Target 5: 4 + normal 1 => 5 and completes
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		State.Reset(5);
		for (int32 i = 0; i < 4; ++i)
		{
			State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamB));
		}
		TestEqual(TEXT("Target-5 fixture: Team B at 4"), State.GetTeamBMatchWins(), 4);
		TestFalse(TEXT("Target-5 fixture: not complete yet"), State.IsMatchComplete());

		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamB));
		TestEqual(TEXT("Target-5: Team B reaches 5"), State.GetTeamBMatchWins(), 5);
		TestTrue(TEXT("Target-5: match complete"), State.IsMatchComplete());
		TestEqual(TEXT("Target-5: winner is Team B"),
			State.GetWinningTeam().GetValue(), EDominoTeam::TeamB);
	}

	// -------------------------------------------------------------------------
	// Target 6: 5 + special 2 => clamps to 6 and completes
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		// default target is 6
		for (int32 i = 0; i < 5; ++i)
		{
			State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		}
		TestEqual(TEXT("Target-6 fixture: Team A at 5"), State.GetTeamAMatchWins(), 5);

		State.ApplySetResult(MakeSpecialSetResult(EDominoTeam::TeamA));
		TestEqual(TEXT("Target-6: Team A clamped to 6, not 7"), State.GetTeamAMatchWins(), 6);
		TestTrue(TEXT("Target-6: match complete"), State.IsMatchComplete());
		TestEqual(TEXT("Target-6: winner is Team A"),
			State.GetWinningTeam().GetValue(), EDominoTeam::TeamA);
	}

	// -------------------------------------------------------------------------
	// Correct winner recorded, losing team unchanged
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		State.Reset(3);
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamB));
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA)); // Team A reaches 3
		TestTrue(TEXT("Winner recorded: match complete"), State.IsMatchComplete());
		TestEqual(TEXT("Winner recorded: winner is Team A"),
			State.GetWinningTeam().GetValue(), EDominoTeam::TeamA);
		TestEqual(TEXT("Losing team: Team B stays at 1"), State.GetTeamBMatchWins(), 1);
	}

	// -------------------------------------------------------------------------
	// Application after match completion rejected / no mutation
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		State.Reset(3);
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA)); // complete
		TestTrue(TEXT("Post-completion fixture: match complete"), State.IsMatchComplete());

		const int32 AWinsBefore = State.GetTeamAMatchWins();
		const int32 BWinsBefore = State.GetTeamBMatchWins();
		const FDominoMatchApplicationResult R =
			State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamB));

		TestFalse(TEXT("Post-completion: application rejected"), R.IsSuccess());
		TestEqual(TEXT("Post-completion: reports MatchAlreadyComplete"),
			R.Failure, EDominoMatchStateFailure::MatchAlreadyComplete);
		TestEqual(TEXT("Post-completion: Team A wins unchanged"),
			State.GetTeamAMatchWins(), AWinsBefore);
		TestEqual(TEXT("Post-completion: Team B wins unchanged"),
			State.GetTeamBMatchWins(), BWinsBefore);
	}

	// -------------------------------------------------------------------------
	// Malformed set result rejected / no mutation
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;

		// Failed set result
		FDominoSetResult FailedResult;
		FailedResult.Failure = EDominoSetResultFailure::SetIncomplete;
		FailedResult.WinningTeam = EDominoTeam::TeamA;
		FailedResult.MatchWinsAwarded = 1;
		const FDominoMatchApplicationResult R1 = State.ApplySetResult(FailedResult);
		TestFalse(TEXT("Malformed: failed set result rejected"), R1.IsSuccess());
		TestEqual(TEXT("Malformed: failed result reports SetResultNotSuccessful"),
			R1.Failure, EDominoMatchStateFailure::SetResultNotSuccessful);
		TestEqual(TEXT("Malformed: Team A not mutated"), State.GetTeamAMatchWins(), 0);

		// Missing winning team
		FDominoSetResult NoWinner = MakeNormalSetResult(EDominoTeam::TeamA);
		NoWinner.WinningTeam.Reset();
		const FDominoMatchApplicationResult R2 = State.ApplySetResult(NoWinner);
		TestFalse(TEXT("Malformed: missing winner rejected"), R2.IsSuccess());
		TestEqual(TEXT("Malformed: missing winner reports MissingWinningTeam"),
			R2.Failure, EDominoMatchStateFailure::MissingWinningTeam);

		// Invalid MatchWinsAwarded
		FDominoSetResult BadWins = MakeNormalSetResult(EDominoTeam::TeamA);
		BadWins.MatchWinsAwarded = 0;
		const FDominoMatchApplicationResult R3 = State.ApplySetResult(BadWins);
		TestFalse(TEXT("Malformed: MatchWinsAwarded=0 rejected"), R3.IsSuccess());
		TestEqual(TEXT("Malformed: MatchWinsAwarded=0 reports InvalidMatchWinsAwarded"),
			R3.Failure, EDominoMatchStateFailure::InvalidMatchWinsAwarded);

		FDominoSetResult BadWins3 = MakeNormalSetResult(EDominoTeam::TeamA);
		BadWins3.MatchWinsAwarded = 3;
		const FDominoMatchApplicationResult R4 = State.ApplySetResult(BadWins3);
		TestFalse(TEXT("Malformed: MatchWinsAwarded=3 rejected"), R4.IsSuccess());
		TestEqual(TEXT("Malformed: MatchWinsAwarded=3 reports InvalidMatchWinsAwarded"),
			R4.Failure, EDominoMatchStateFailure::InvalidMatchWinsAwarded);

		// State must be fully unchanged
		TestEqual(TEXT("Malformed: Team A wins still 0"), State.GetTeamAMatchWins(), 0);
		TestEqual(TEXT("Malformed: Team B wins still 0"), State.GetTeamBMatchWins(), 0);
		TestFalse(TEXT("Malformed: match not complete"), State.IsMatchComplete());
	}

	// -------------------------------------------------------------------------
	// Input FDominoSetResult not mutated
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		const FDominoSetResult Original = MakeNormalSetResult(EDominoTeam::TeamA);
		const EDominoSetResultFailure FailureBefore = Original.Failure;
		const bool bIsSetCompleteBefore = Original.bIsSetComplete;
		const TOptional<EDominoTeam> WinnerBefore = Original.WinningTeam;
		const int32 TeamAScoreBefore = Original.TeamAScore;
		const int32 TeamBScoreBefore = Original.TeamBScore;
		const bool bIsSpecialBefore = Original.bIsSpecial101To0;
		const int32 MatchWinsAwardedBefore = Original.MatchWinsAwarded;

		State.ApplySetResult(Original);

		TestEqual(TEXT("Immutability: Failure not mutated"),
			Original.Failure, FailureBefore);
		TestEqual(TEXT("Immutability: bIsSetComplete not mutated"),
			Original.bIsSetComplete, bIsSetCompleteBefore);
		TestTrue(TEXT("Immutability: WinningTeam presence not mutated"),
			Original.WinningTeam.IsSet() == WinnerBefore.IsSet());
		TestEqual(TEXT("Immutability: WinningTeam value not mutated"),
			Original.WinningTeam.GetValue(), WinnerBefore.GetValue());
		TestEqual(TEXT("Immutability: TeamAScore not mutated"),
			Original.TeamAScore, TeamAScoreBefore);
		TestEqual(TEXT("Immutability: TeamBScore not mutated"),
			Original.TeamBScore, TeamBScoreBefore);
		TestEqual(TEXT("Immutability: bIsSpecial101To0 not mutated"),
			Original.bIsSpecial101To0, bIsSpecialBefore);
		TestEqual(TEXT("Immutability: MatchWinsAwarded not mutated"),
			Original.MatchWinsAwarded, MatchWinsAwardedBefore);
	}

	// -------------------------------------------------------------------------
	// Reset clears match state
	// -------------------------------------------------------------------------
	{
		FDominoMatchState State;
		State.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		State.ApplySetResult(MakeSpecialSetResult(EDominoTeam::TeamB));
		// Verify something non-zero exists
		TestTrue(TEXT("Reset fixture: some wins present"),
			State.GetTeamAMatchWins() > 0 || State.GetTeamBMatchWins() > 0);

		const FDominoMatchResetResult R = State.Reset(5);
		TestTrue(TEXT("Reset clears: Reset(5) succeeds"), R.IsSuccess());
		TestEqual(TEXT("Reset clears: Team A wins = 0"), State.GetTeamAMatchWins(), 0);
		TestEqual(TEXT("Reset clears: Team B wins = 0"), State.GetTeamBMatchWins(), 0);
		TestEqual(TEXT("Reset clears: target = 5"), State.GetTargetMatchWins(), 5);
		TestFalse(TEXT("Reset clears: match not complete"), State.IsMatchComplete());
		TestFalse(TEXT("Reset clears: no winning team"), State.GetWinningTeam().IsSet());
	}

	return true;
}
#endif
