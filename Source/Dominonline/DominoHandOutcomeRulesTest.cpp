// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoHandOutcomeRules.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoHandOutcomeRulesTest,
	"Dominonline.DominoHandOutcome",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace
{
	TArray<TArray<FDominoTile>> MakeFourHands_Outcome()
	{
		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(FDominoLockRules::PlayerCount);
		return Hands;
	}

	FDominoBoard MakeSixEndedBoard_Outcome()
	{
		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(6, 6));
		return Board;
	}

	TArray<TArray<FDominoTile>> MakeNormalWinHands()
	{
		TArray<TArray<FDominoTile>> Hands = MakeFourHands_Outcome();
		Hands[0] = {};
		Hands[1] = {FDominoTile(5, 5)}; // Losing Team B: 10
		Hands[2] = {FDominoTile(3, 3)};
		Hands[3] = {FDominoTile(5, 5), FDominoTile(4, 4)}; // Losing Team B: 18
		return Hands;
	}

	TArray<TArray<FDominoTile>> MakeTeamALockedWinHands()
	{
		TArray<TArray<FDominoTile>> Hands = MakeFourHands_Outcome();
		Hands[0] = {FDominoTile(4, 5)}; // Team A: 9
		Hands[1] = {FDominoTile(5, 5)}; // Team B: 10 + 1
		Hands[2] = {FDominoTile(0, 0), FDominoTile(0, 0)}; // Scores zero
		Hands[3] = {FDominoTile(0, 1)};
		return Hands;
	}

	TArray<TArray<FDominoTile>> MakeTeamBLockedWinHands()
	{
		TArray<TArray<FDominoTile>> Hands = MakeFourHands_Outcome();
		Hands[0] = {FDominoTile(5, 5)}; // Team A: 10 + 1
		Hands[1] = {FDominoTile(4, 5)}; // Team B: 9
		Hands[2] = {FDominoTile(0, 1)};
		Hands[3] = {FDominoTile(0, 0), FDominoTile(0, 0)}; // Scores zero
		return Hands;
	}

	TArray<TArray<FDominoTile>> MakeTieHands24()
	{
		TArray<TArray<FDominoTile>> Hands = MakeFourHands_Outcome();
		Hands[0] = {FDominoTile(5, 5)}; // Team A: 10 + 2
		Hands[1] = {FDominoTile(4, 4)}; // Team B: 8 + 4
		Hands[2] = {FDominoTile(0, 2)};
		Hands[3] = {FDominoTile(1, 3)};
		return Hands;
	}

	TArray<TArray<FDominoTile>> MakeTieHands30()
	{
		TArray<TArray<FDominoTile>> Hands = MakeFourHands_Outcome();
		Hands[0] = {FDominoTile(5, 5)}; // Team A: 10 + 5
		Hands[1] = {FDominoTile(4, 4)}; // Team B: 8 + 7
		Hands[2] = {FDominoTile(2, 3)};
		Hands[3] = {FDominoTile(3, 4)};
		return Hands;
	}
}

bool FDominoHandOutcomeRulesTest::RunTest(const FString& Parameters)
{
	const FDominoBoard SixBoard = MakeSixEndedBoard_Outcome();

	FDominoTieCarryState NoCarry;
	const FDominoHandOutcome NormalNoCarry = FDominoHandOutcomeRules::Resolve(
		SixBoard, MakeNormalWinHands(), 0, NoCarry);
	TestTrue(TEXT("Normal win without carry resolves successfully"), NormalNoCarry.IsSuccess());
	TestEqual(TEXT("Normal win has NormalWin type"),
		NormalNoCarry.Type, EDominoHandOutcomeType::NormalWin);
	TestTrue(TEXT("Normal win exposes a winner"), NormalNoCarry.WinningTeam.IsSet());
	TestEqual(TEXT("Normal player 0 win belongs to Team A"),
		NormalNoCarry.WinningTeam.GetValue(), EDominoTeam::TeamA);
	TestEqual(TEXT("Normal base award is losing Team B residual 28"),
		NormalNoCarry.BaseAward, 28);
	TestEqual(TEXT("Normal final award without carry remains 28"),
		NormalNoCarry.FinalAwardedPoints, 28);
	TestEqual(TEXT("Normal resolution records zero carry before"),
		NormalNoCarry.PendingTiePointsBeforeResolution, 0);
	TestEqual(TEXT("Normal resolution records zero carry after"),
		NormalNoCarry.PendingTiePointsAfterResolution, 0);

	FDominoTieCarryState NormalCarryState;
	NormalCarryState.ApplyTieCandidate(24);
	const FDominoHandOutcome NormalWithCarry = FDominoHandOutcomeRules::Resolve(
		SixBoard, MakeNormalWinHands(), 0, NormalCarryState);
	TestEqual(TEXT("Normal resolution records pending 24 before settlement"),
		NormalWithCarry.PendingTiePointsBeforeResolution, 24);
	TestEqual(TEXT("Normal base 28 plus carry 24 awards 52"),
		NormalWithCarry.FinalAwardedPoints, 52);
	TestEqual(TEXT("Normal winner settlement clears carry"),
		NormalWithCarry.PendingTiePointsAfterResolution, 0);
	TestEqual(TEXT("Normal winner settlement mutates carry state to zero"),
		NormalCarryState.GetPendingTiePoints(), 0);

	TArray<TArray<FDominoTile>> PriorityHands = MakeNormalWinHands();
	const FDominoLockResult PriorityLockResult =
		FDominoLockRules::EvaluateLock(SixBoard, PriorityHands);
	TestTrue(TEXT("Priority fixture would be considered locked"),
		PriorityLockResult.bIsLocked);
	FDominoTieCarryState PriorityCarry;
	const FDominoHandOutcome PriorityResult = FDominoHandOutcomeRules::Resolve(
		SixBoard, PriorityHands, 0, PriorityCarry);
	TestEqual(TEXT("Final-tile normal win takes priority over lock"),
		PriorityResult.Type, EDominoHandOutcomeType::NormalWin);

	FDominoTieCarryState TeamACarry;
	const FDominoHandOutcome TeamAWin = FDominoHandOutcomeRules::Resolve(
		SixBoard, MakeTeamALockedWinHands(), 0, TeamACarry);
	TestEqual(TEXT("Unequal locked result has LockedWin type"),
		TeamAWin.Type, EDominoHandOutcomeType::LockedWin);
	TestTrue(TEXT("Locked Team A result exposes a winner"), TeamAWin.WinningTeam.IsSet());
	TestEqual(TEXT("Lower residual Team A wins lock"),
		TeamAWin.WinningTeam.GetValue(), EDominoTeam::TeamA);
	TestEqual(TEXT("Locked Team A base equals Team B residual 11"),
		TeamAWin.BaseAward, 11);
	TestEqual(TEXT("Locked Team A final award without carry is 11"),
		TeamAWin.FinalAwardedPoints, 11);

	FDominoTieCarryState TeamBCarry;
	const FDominoHandOutcome TeamBWin = FDominoHandOutcomeRules::Resolve(
		SixBoard, MakeTeamBLockedWinHands(), 0, TeamBCarry);
	TestTrue(TEXT("Locked Team B result exposes a winner"), TeamBWin.WinningTeam.IsSet());
	TestEqual(TEXT("Lower residual Team B wins lock"),
		TeamBWin.WinningTeam.GetValue(), EDominoTeam::TeamB);
	TestEqual(TEXT("Locked Team B base equals Team A residual 11"),
		TeamBWin.BaseAward, 11);
	TestEqual(TEXT("Locked Team B final award without carry is 11"),
		TeamBWin.FinalAwardedPoints, 11);

	FDominoTieCarryState LockedWinCarry;
	LockedWinCarry.ApplyTieCandidate(24);
	const FDominoHandOutcome LockedWinWithCarry = FDominoHandOutcomeRules::Resolve(
		SixBoard, MakeTeamALockedWinHands(), 0, LockedWinCarry);
	TestEqual(TEXT("Locked win records pending 24 before settlement"),
		LockedWinWithCarry.PendingTiePointsBeforeResolution, 24);
	TestEqual(TEXT("Locked base 11 plus carry 24 awards 35"),
		LockedWinWithCarry.FinalAwardedPoints, 35);
	TestEqual(TEXT("Locked winner settlement clears pending carry"),
		LockedWinCarry.GetPendingTiePoints(), 0);

	FDominoTieCarryState FirstTieCarry;
	const FDominoHandOutcome FirstTie = FDominoHandOutcomeRules::Resolve(
		SixBoard, MakeTieHands24(), 0, FirstTieCarry);
	TestEqual(TEXT("Equal locked residuals have LockedTie type"),
		FirstTie.Type, EDominoHandOutcomeType::LockedTie);
	TestFalse(TEXT("Locked tie does not invent a winning team"),
		FirstTie.WinningTeam.IsSet());
	TestEqual(TEXT("Locked tie has no base award"), FirstTie.BaseAward, 0);
	TestEqual(TEXT("Locked tie awards no points immediately"),
		FirstTie.FinalAwardedPoints, 0);
	TestEqual(TEXT("12/12 locked tie exposes candidate 24"),
		FirstTie.TieCandidate, 24);
	TestEqual(TEXT("First tie stores candidate 24 as pending"),
		FirstTie.PendingTiePointsAfterResolution, 24);

	FDominoTieCarryState LargerTieCarry;
	LargerTieCarry.ApplyTieCandidate(24);
	const FDominoHandOutcome LargerTie = FDominoHandOutcomeRules::Resolve(
		SixBoard, MakeTieHands30(), 0, LargerTieCarry);
	TestEqual(TEXT("Larger tie exposes candidate 30"), LargerTie.TieCandidate, 30);
	TestEqual(TEXT("Larger tie replaces pending 24 with 30"),
		LargerTie.PendingTiePointsAfterResolution, 30);

	FDominoTieCarryState SmallerTieCarry;
	SmallerTieCarry.ApplyTieCandidate(30);
	const FDominoHandOutcome SmallerTie = FDominoHandOutcomeRules::Resolve(
		SixBoard, MakeTieHands24(), 0, SmallerTieCarry);
	TestEqual(TEXT("Smaller tie still exposes current candidate 24"),
		SmallerTie.TieCandidate, 24);
	TestEqual(TEXT("Smaller tie cannot reduce pending 30"),
		SmallerTie.PendingTiePointsAfterResolution, 30);

	FDominoBoard OpenBoard;
	OpenBoard.PlaceFirstTile(FDominoTile(2, 5));
	TArray<TArray<FDominoTile>> OpenHands = MakeFourHands_Outcome();
	OpenHands[0] = {FDominoTile(0, 1)};
	OpenHands[1] = {FDominoTile(3, 4)};
	OpenHands[2] = {FDominoTile(5, 6)};
	OpenHands[3] = {FDominoTile(0, 0)};
	FDominoTieCarryState OpenCarry;
	OpenCarry.ApplyTieCandidate(24);
	const FDominoHandOutcome OpenResult = FDominoHandOutcomeRules::Resolve(
		OpenBoard, OpenHands, 0, OpenCarry);
	TestTrue(TEXT("Open valid hand resolves successfully"), OpenResult.IsSuccess());
	TestEqual(TEXT("Open board has NotFinished type"),
		OpenResult.Type, EDominoHandOutcomeType::NotFinished);
	TestEqual(TEXT("Not-finished hand leaves pending carry unchanged"),
		OpenCarry.GetPendingTiePoints(), 24);
	TestEqual(TEXT("Not-finished result snapshots unchanged carry"),
		OpenResult.PendingTiePointsAfterResolution, 24);

	FDominoTieCarryState InvalidNormalCarry;
	InvalidNormalCarry.ApplyTieCandidate(24);
	const FDominoHandOutcome InvalidNormal = FDominoHandOutcomeRules::Resolve(
		SixBoard, OpenHands, FDominoLockRules::PlayerCount, InvalidNormalCarry);
	TestFalse(TEXT("Invalid normal-hand input fails explicitly"), InvalidNormal.IsSuccess());
	TestEqual(TEXT("Invalid normal-hand input identifies normal stage"),
		InvalidNormal.Failure, EDominoHandOutcomeFailure::NormalHandEvaluationFailed);
	TestEqual(TEXT("Invalid normal-hand input preserves lower-level reason"),
		InvalidNormal.NormalHandFailure, EDominoNormalHandFailure::InvalidFinishingPlayer);
	TestEqual(TEXT("Invalid normal-hand input leaves pending carry unchanged"),
		InvalidNormalCarry.GetPendingTiePoints(), 24);

	FDominoBoard EmptyBoard;
	FDominoTieCarryState InvalidLockCarry;
	InvalidLockCarry.ApplyTieCandidate(24);
	const FDominoHandOutcome InvalidLock = FDominoHandOutcomeRules::Resolve(
		EmptyBoard, OpenHands, 0, InvalidLockCarry);
	TestFalse(TEXT("Invalid lock input fails explicitly"), InvalidLock.IsSuccess());
	TestEqual(TEXT("Invalid lock input identifies lock stage"),
		InvalidLock.Failure, EDominoHandOutcomeFailure::LockEvaluationFailed);
	TestEqual(TEXT("Invalid lock input preserves lower-level reason"),
		InvalidLock.LockFailure, EDominoLockEvaluationFailure::BoardEmpty);
	TestEqual(TEXT("Invalid lock input leaves pending carry unchanged"),
		InvalidLockCarry.GetPendingTiePoints(), 24);

	TArray<TArray<FDominoTile>> ImmutableHands = MakeTieHands24();
	const TArray<TArray<FDominoTile>> HandsBefore = ImmutableHands;
	FDominoBoard ImmutableBoard = MakeSixEndedBoard_Outcome();
	const int32 BoardCountBefore = ImmutableBoard.GetPlayedTileCount();
	const int32 BoardLeftBefore = ImmutableBoard.GetLeftOpenPip();
	const int32 BoardRightBefore = ImmutableBoard.GetRightOpenPip();
	FDominoTieCarryState ImmutableCarry;
	const FDominoHandOutcome ImmutableResult = FDominoHandOutcomeRules::Resolve(
		ImmutableBoard, ImmutableHands, 0, ImmutableCarry);
	TestTrue(TEXT("Immutability fixture resolves successfully"), ImmutableResult.IsSuccess());
	TestTrue(TEXT("Resolver does not mutate hands"), ImmutableHands == HandsBefore);
	TestEqual(TEXT("Resolver does not mutate board tile count"),
		ImmutableBoard.GetPlayedTileCount(), BoardCountBefore);
	TestEqual(TEXT("Resolver does not mutate board left end"),
		ImmutableBoard.GetLeftOpenPip(), BoardLeftBefore);
	TestEqual(TEXT("Resolver does not mutate board right end"),
		ImmutableBoard.GetRightOpenPip(), BoardRightBefore);

	return true;
}
#endif
