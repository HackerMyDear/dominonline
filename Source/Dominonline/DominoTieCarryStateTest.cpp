// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoTieCarryState.h"

#include "DominoLockRules.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoTieCarryStateTest,
	"Dominonline.DominoTieCarry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace
{
	TArray<TArray<FDominoTile>> MakeFourHands_Tie()
	{
		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(FDominoLockRules::PlayerCount);
		return Hands;
	}

	FDominoBoard MakeSixEndedBoard_Tie()
	{
		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(6, 6));
		return Board;
	}
}

bool FDominoTieCarryStateTest::RunTest(const FString& Parameters)
{
	FDominoTieCarryState State;
	TestEqual(TEXT("Initial pending tie points are zero"), State.GetPendingTiePoints(), 0);
	TestFalse(TEXT("Initial carry is inactive"), State.IsCarryActive());

	const FDominoTieCandidateResult FirstCandidate = State.ApplyTieCandidate(24);
	TestTrue(TEXT("First candidate succeeds"), FirstCandidate.IsSuccess());
	TestEqual(TEXT("First candidate becomes pending"), State.GetPendingTiePoints(), 24);
	TestTrue(TEXT("Positive pending points make carry active"), State.IsCarryActive());

	const FDominoTieCandidateResult LargerCandidate = State.ApplyTieCandidate(30);
	TestTrue(TEXT("Larger candidate succeeds"), LargerCandidate.IsSuccess());
	TestEqual(TEXT("Larger candidate replaces pending value"), State.GetPendingTiePoints(), 30);

	const FDominoTieCandidateResult SmallerCandidate = State.ApplyTieCandidate(20);
	TestTrue(TEXT("Smaller candidate succeeds"), SmallerCandidate.IsSuccess());
	TestEqual(TEXT("Smaller candidate does not reduce pending value"),
		State.GetPendingTiePoints(), 30);

	const FDominoTieCandidateResult EqualCandidate = State.ApplyTieCandidate(30);
	TestTrue(TEXT("Equal candidate succeeds"), EqualCandidate.IsSuccess());
	TestEqual(TEXT("Equal candidate leaves pending value unchanged"),
		State.GetPendingTiePoints(), 30);

	State.Reset();
	State.ApplyTieCandidate(24);
	const FDominoWinnerSettlementResult Settlement = State.SettleWinnerAward(28);
	TestTrue(TEXT("Winner settlement succeeds"), Settlement.IsSuccess());
	TestEqual(TEXT("Base 28 plus pending 24 awards 52"), Settlement.AwardedPoints, 52);
	TestEqual(TEXT("Successful settlement clears pending points"),
		State.GetPendingTiePoints(), 0);
	TestFalse(TEXT("Successful settlement makes carry inactive"), State.IsCarryActive());

	const FDominoWinnerSettlementResult NoCarrySettlement = State.SettleWinnerAward(28);
	TestTrue(TEXT("Settlement without carry succeeds"), NoCarrySettlement.IsSuccess());
	TestEqual(TEXT("Settlement without carry returns unchanged base award"),
		NoCarrySettlement.AwardedPoints, 28);

	State.ApplyTieCandidate(24);
	const FDominoTieCandidateResult ZeroCandidate = State.ApplyTieCandidate(0);
	TestTrue(TEXT("Zero candidate is valid"), ZeroCandidate.IsSuccess());
	TestEqual(TEXT("Zero candidate does not erase positive pending points"),
		State.GetPendingTiePoints(), 24);
	State.Reset();
	const FDominoTieCandidateResult InitialZeroCandidate = State.ApplyTieCandidate(0);
	TestTrue(TEXT("Zero candidate on empty state succeeds"), InitialZeroCandidate.IsSuccess());
	TestEqual(TEXT("Zero candidate keeps empty state at zero"), State.GetPendingTiePoints(), 0);
	TestFalse(TEXT("Zero candidate does not activate carry"), State.IsCarryActive());

	State.ApplyTieCandidate(24);
	const FDominoTieCandidateResult NegativeCandidate = State.ApplyTieCandidate(-1);
	TestFalse(TEXT("Negative candidate is rejected"), NegativeCandidate.IsSuccess());
	TestEqual(TEXT("Negative candidate reports NegativePoints"),
		NegativeCandidate.Failure, EDominoTieCarryFailure::NegativePoints);
	TestEqual(TEXT("Rejected candidate does not mutate pending points"),
		State.GetPendingTiePoints(), 24);

	const FDominoWinnerSettlementResult NegativeSettlement = State.SettleWinnerAward(-1);
	TestFalse(TEXT("Negative base award is rejected"), NegativeSettlement.IsSuccess());
	TestEqual(TEXT("Negative base award reports NegativePoints"),
		NegativeSettlement.Failure, EDominoTieCarryFailure::NegativePoints);
	TestEqual(TEXT("Rejected settlement does not clear pending points"),
		State.GetPendingTiePoints(), 24);

	State.Reset();
	State.ApplyTieCandidate(1);
	const FDominoWinnerSettlementResult OverflowSettlement =
		State.SettleWinnerAward(TNumericLimits<int32>::Max());
	TestFalse(TEXT("Overflowing settlement is rejected"), OverflowSettlement.IsSuccess());
	TestEqual(TEXT("Overflowing settlement reports IntegerOverflow"),
		OverflowSettlement.Failure, EDominoTieCarryFailure::IntegerOverflow);
	TestEqual(TEXT("Overflow rejection preserves pending points"),
		State.GetPendingTiePoints(), 1);

	State.Reset();
	TArray<TArray<FDominoTile>> TieHands = MakeFourHands_Tie();
	TieHands[0] = {FDominoTile(5, 5)}; // Team A = 10 + 2
	TieHands[2] = {FDominoTile(0, 2)};
	TieHands[1] = {FDominoTile(4, 4)}; // Team B = 8 + 4
	TieHands[3] = {FDominoTile(1, 3)};
	const FDominoLockResult TieResult =
		FDominoLockRules::EvaluateLock(MakeSixEndedBoard_Tie(), TieHands);
	TestTrue(TEXT("Synthetic tied lock evaluates successfully"), TieResult.IsSuccess());
	TestEqual(TEXT("Synthetic lock produces tie outcome"),
		TieResult.Outcome, EDominoLockOutcome::Tie);
	const FDominoTieCandidateResult LockTieApply =
		State.ApplyTieCandidate(TieResult.TiePoolCandidate);
	TestTrue(TEXT("Lock tie candidate applies successfully"), LockTieApply.IsSuccess());
	TestEqual(TEXT("Lock tie candidate becomes pending"), State.GetPendingTiePoints(), 24);

	TArray<TArray<FDominoTile>> WinnerHands = MakeFourHands_Tie();
	WinnerHands[0] = {FDominoTile(4, 5)}; // Team A = 9
	WinnerHands[1] = {FDominoTile(5, 5)}; // Team B = 10 + 1
	WinnerHands[3] = {FDominoTile(0, 1)};
	const FDominoLockResult WinnerResult =
		FDominoLockRules::EvaluateLock(MakeSixEndedBoard_Tie(), WinnerHands);
	TestTrue(TEXT("Synthetic non-tied lock evaluates successfully"), WinnerResult.IsSuccess());
	TestEqual(TEXT("Synthetic non-tied lock has Team A winner"),
		WinnerResult.Outcome, EDominoLockOutcome::TeamAWins);
	const FDominoWinnerSettlementResult LockSettlement =
		State.SettleWinnerAward(WinnerResult.AwardedPoints);
	TestTrue(TEXT("Non-tied lock award settles successfully"), LockSettlement.IsSuccess());
	TestEqual(TEXT("Non-tied lock award includes pending tie points"),
		LockSettlement.AwardedPoints, 35);
	TestEqual(TEXT("Integrated settlement clears pending points"),
		State.GetPendingTiePoints(), 0);

	State.ApplyTieCandidate(18);
	State.Reset();
	TestEqual(TEXT("Explicit reset clears pending points"), State.GetPendingTiePoints(), 0);
	TestFalse(TEXT("Explicit reset deactivates carry"), State.IsCarryActive());

	return true;
}
#endif
