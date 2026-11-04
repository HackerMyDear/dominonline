// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoAutoPassRules.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoAutoPassTest,
	"Dominonline.DominoAutoPass",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace DominoAutoPassTestPrivate
{
	// Build a board that already has one tile (5|5).
	FDominoBoard MakeBoard(int32 OpenPip)
	{
		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(OpenPip, OpenPip));
		return Board;
	}

	// Build 4 hands with size 1.
	TArray<TArray<FDominoTile>> MakeHands(bool bPlayer0HasLegalMove)
	{
		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(FDominoTurnState::PlayerCount);

		// Board pip is 5.
		const FDominoTile PlayableTile(5, 3);
		const FDominoTile UnplayableTile(2, 4);

		if (bPlayer0HasLegalMove)
		{
			Hands[0].Add(PlayableTile);
		}
		else
		{
			Hands[0].Add(UnplayableTile);
		}

		Hands[1].Add(UnplayableTile);
		Hands[2].Add(UnplayableTile);
		Hands[3].Add(UnplayableTile);

		return Hands;
	}
}

bool FDominoAutoPassTest::RunTest(const FString& Parameters)
{
	using namespace DominoAutoPassTestPrivate;

	const FDominoBoard Board = MakeBoard(5);

	// -------------------------------------------------------------------------
	// no legal move + timeout expired => auto-pass succeeds
	// successful auto-pass advances turn exactly once
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeHands(false); // Player 0 has no legal move
		FDominoTurnState TurnState;
		TurnState.Initialize(0);

		const FDominoAutoPassResult R = FDominoAutoPassRules::Execute(TurnState, Board, Hands, 0, true);

		TestTrue(TEXT("Valid AutoPass: Success"), R.IsSuccess());
		TestTrue(TEXT("Valid AutoPass: Timeout eligible"), R.bTimeoutEligible);
		TestTrue(TEXT("Valid AutoPass: Auto-pass executed"), R.bAutoPassExecuted);
		TestEqual(TEXT("Valid AutoPass: Player before was 0"), R.PlayerBeforePass, 0);
		TestEqual(TEXT("Valid AutoPass: Player after is 1"), R.PlayerAfterPass, 1);
		TestEqual(TEXT("Valid AutoPass: State reflects next player"), TurnState.GetCurrentPlayerIndex(), 1);
	}

	// -------------------------------------------------------------------------
	// wrap 3 -> 0
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeHands(false);
		FDominoTurnState TurnState;
		TurnState.Initialize(3);

		const FDominoAutoPassResult R = FDominoAutoPassRules::Execute(TurnState, Board, Hands, 3, true);

		TestTrue(TEXT("Wrap AutoPass: Success"), R.IsSuccess());
		TestEqual(TEXT("Wrap AutoPass: Player before was 3"), R.PlayerBeforePass, 3);
		TestEqual(TEXT("Wrap AutoPass: Player after is 0"), R.PlayerAfterPass, 0);
		TestEqual(TEXT("Wrap AutoPass: State reflects wrapped player"), TurnState.GetCurrentPlayerIndex(), 0);
	}

	// -------------------------------------------------------------------------
	// legal move exists => auto-pass rejected
	// failed auto-pass does not advance turn
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeHands(true); // Player 0 has legal move
		FDominoTurnState TurnState;
		TurnState.Initialize(0);

		const FDominoAutoPassResult R = FDominoAutoPassRules::Execute(TurnState, Board, Hands, 0, true);

		TestFalse(TEXT("LegalMoveExists: Fails"), R.IsSuccess());
		TestEqual(TEXT("LegalMoveExists: Reason"), R.Failure, EDominoAutoPassFailure::LegalMoveExists);
		TestFalse(TEXT("LegalMoveExists: Not eligible"), R.bTimeoutEligible);
		TestFalse(TEXT("LegalMoveExists: Not executed"), R.bAutoPassExecuted);
		TestEqual(TEXT("LegalMoveExists: Turn unchanged"), TurnState.GetCurrentPlayerIndex(), 0);
	}

	// -------------------------------------------------------------------------
	// timeout not expired => rejected
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeHands(false);
		FDominoTurnState TurnState;
		TurnState.Initialize(0);

		// Pass bPassTimeoutExpired = false
		const FDominoAutoPassResult R = FDominoAutoPassRules::Execute(TurnState, Board, Hands, 0, false);

		TestFalse(TEXT("TimeoutNotExpired: Fails"), R.IsSuccess());
		TestEqual(TEXT("TimeoutNotExpired: Reason"), R.Failure, EDominoAutoPassFailure::TimeoutNotExpired);
		TestTrue(TEXT("TimeoutNotExpired: Is eligible"), R.bTimeoutEligible);
		TestFalse(TEXT("TimeoutNotExpired: Not executed"), R.bAutoPassExecuted);
		TestEqual(TEXT("TimeoutNotExpired: Turn unchanged"), TurnState.GetCurrentPlayerIndex(), 0);
	}

	// -------------------------------------------------------------------------
	// non-current player => rejected
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeHands(false);
		FDominoTurnState TurnState;
		TurnState.Initialize(1); // It is Player 1's turn

		// Player 0 tries to auto-pass
		const FDominoAutoPassResult R = FDominoAutoPassRules::Execute(TurnState, Board, Hands, 0, true);

		TestFalse(TEXT("NonCurrentPlayer: Fails"), R.IsSuccess());
		TestEqual(TEXT("NonCurrentPlayer: Reason"), R.Failure, EDominoAutoPassFailure::NotCurrentPlayer);
		TestEqual(TEXT("NonCurrentPlayer: Turn unchanged"), TurnState.GetCurrentPlayerIndex(), 1);
	}

	// -------------------------------------------------------------------------
	// invalid tile rejected
	// -------------------------------------------------------------------------
	{
		auto Hands = MakeHands(false);
		FDominoTile InvalidTile;
		InvalidTile.Left = -1;
		InvalidTile.Right = -1;
		Hands[0][0] = InvalidTile;

		FDominoTurnState TurnState;
		TurnState.Initialize(0);

		const FDominoAutoPassResult R = FDominoAutoPassRules::Execute(TurnState, Board, Hands, 0, true);

		TestFalse(TEXT("InvalidTile: Fails"), R.IsSuccess());
		TestEqual(TEXT("InvalidTile: Reason"), R.Failure, EDominoAutoPassFailure::InvalidTileInHand);
	}

	// -------------------------------------------------------------------------
	// board unchanged / hands unchanged
	// -------------------------------------------------------------------------
	{
		FDominoBoard TestBoard = MakeBoard(5);
		auto Hands = MakeHands(false);
		FDominoTurnState TurnState;
		TurnState.Initialize(0);

		const int32 CountBefore = TestBoard.GetPlayedTileCount();
		const TArray<FDominoTile> HandBefore = Hands[0];

		// Execute successfully
		FDominoAutoPassRules::Execute(TurnState, TestBoard, Hands, 0, true);

		TestEqual(TEXT("Mutation: Board count unchanged"), TestBoard.GetPlayedTileCount(), CountBefore);
		TestTrue(TEXT("Mutation: Hand unchanged"), Hands[0] == HandBefore);
	}

	return true;
}
#endif
