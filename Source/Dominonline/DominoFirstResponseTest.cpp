// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoFirstResponseRules.h"

#include "DominoSet.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoFirstResponseTest,
	"Dominonline.DominoFirstResponse",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace DominoFirstResponseTestPrivate
{
	// Build a board that has already had its opening tile placed.
	// Returns a board with (OpenPip|OpenPip) placed so any tile matching OpenPip can play.
	FDominoBoard MakeOpenedBoard(int32 OpenPip)
	{
		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(OpenPip, OpenPip));
		return Board;
	}

	// Build 4 hands from the standard set, each with TilesPerPlayer tiles.
	// We use a simple sequential layout (not a real deal) so tests are fully deterministic.
	TArray<TArray<FDominoTile>> MakeEmptyHands()
	{
		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(FDominoFirstResponseRules::PlayerCount);
		return Hands;
	}

	// Return an FDominoHandStartState that is a FIRST hand of a new set.
	FDominoHandStartState MakeFirstHandState()
	{
		FDominoHandStartState State; // Default ctor: first hand, 1|1 required.
		return State;
	}

	// Return an FDominoHandStartState that is a SUBSEQUENT hand (same set).
	FDominoHandStartState MakeSubsequentHandState(int32 PreviousWinner)
	{
		FDominoHandStartState State;
		State.PrepareNextHand(PreviousWinner);
		return State;
	}
}

bool FDominoFirstResponseTest::RunTest(const FString& Parameters)
{
	using namespace DominoFirstResponseTestPrivate;

	// -------------------------------------------------------------------------
	// Helper tiles
	// -------------------------------------------------------------------------
	// Board opened with 5|5 → open pip = 5.
	// Tile that CAN play on pip 5:  (5,3)
	// Tile that CANNOT play on 5:   (2,4)
	const FDominoTile PlayableTile(5, 3);
	const FDominoTile UnplayableTile(2, 4);

	// -------------------------------------------------------------------------
	// Test 1: Next player has a legal move → no redeal
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeOpenedBoard(5);
		auto Hands = MakeEmptyHands();
		// Opening player = 0. Next player = 1. Teammate of 1 = 3.
		Hands[1].Add(PlayableTile);
		Hands[3].Add(UnplayableTile);

		const FDominoHandStartState State = MakeFirstHandState();
		const FDominoFirstResponseResult R = FDominoFirstResponseRules::Evaluate(Board, Hands, 0, State);

		TestTrue(TEXT("LegalNext: evaluation succeeds"), R.IsSuccess());
		TestEqual(TEXT("LegalNext: next player is 1"), R.NextPlayerIndex, 1);
		TestEqual(TEXT("LegalNext: teammate is 3"), R.TeammatePlayerIndex, 3);
		TestTrue(TEXT("LegalNext: next player has legal move"), R.bNextPlayerHasLegalMove);
		TestFalse(TEXT("LegalNext: no special redeal"), R.bSpecialRedealRequired);
		TestFalse(TEXT("LegalNext: exception not applied"), R.bMandatoryStartExceptionApplied);
	}

	// -------------------------------------------------------------------------
	// Test 2: Next player blocked, teammate has a legal move → no redeal
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeOpenedBoard(5);
		auto Hands = MakeEmptyHands();
		// Opening player = 0. Next = 1, Teammate of 1 = 3.
		Hands[1].Add(UnplayableTile);
		Hands[3].Add(PlayableTile);

		const FDominoHandStartState State = MakeSubsequentHandState(0);
		const FDominoFirstResponseResult R = FDominoFirstResponseRules::Evaluate(Board, Hands, 0, State);

		TestTrue(TEXT("TeammateOK: evaluation succeeds"), R.IsSuccess());
		TestFalse(TEXT("TeammateOK: next player has no legal move"), R.bNextPlayerHasLegalMove);
		TestTrue(TEXT("TeammateOK: teammate has legal move"), R.bTeammateHasLegalMove);
		TestFalse(TEXT("TeammateOK: no special redeal"), R.bSpecialRedealRequired);
		TestFalse(TEXT("TeammateOK: exception not applied"), R.bMandatoryStartExceptionApplied);
	}

	// -------------------------------------------------------------------------
	// Test 3: Next player blocked, teammate blocked, subsequent hand → redeal required
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeOpenedBoard(5);
		auto Hands = MakeEmptyHands();
		// Opening player = 2. Next = 3, Teammate of 3 = 1.
		Hands[3].Add(UnplayableTile);
		Hands[1].Add(UnplayableTile);

		const FDominoHandStartState State = MakeSubsequentHandState(2);
		const FDominoFirstResponseResult R = FDominoFirstResponseRules::Evaluate(Board, Hands, 2, State);

		TestTrue(TEXT("BothBlocked: evaluation succeeds"), R.IsSuccess());
		TestEqual(TEXT("BothBlocked: next player is 3"), R.NextPlayerIndex, 3);
		TestEqual(TEXT("BothBlocked: teammate is 1"), R.TeammatePlayerIndex, 1);
		TestFalse(TEXT("BothBlocked: next has no legal move"), R.bNextPlayerHasLegalMove);
		TestFalse(TEXT("BothBlocked: teammate has no legal move"), R.bTeammateHasLegalMove);
		TestTrue(TEXT("BothBlocked: special redeal required"), R.bSpecialRedealRequired);
		TestFalse(TEXT("BothBlocked: exception not applied"), R.bMandatoryStartExceptionApplied);
	}

	// -------------------------------------------------------------------------
	// Test 4: Team A teammate mapping 0↔2
	// -------------------------------------------------------------------------
	{
		TestEqual(TEXT("Teammate(0) == 2"), FDominoFirstResponseRules::GetTeammate(0), 2);
		TestEqual(TEXT("Teammate(2) == 0"), FDominoFirstResponseRules::GetTeammate(2), 0);
	}

	// -------------------------------------------------------------------------
	// Test 5: Team B teammate mapping 1↔3
	// -------------------------------------------------------------------------
	{
		TestEqual(TEXT("Teammate(1) == 3"), FDominoFirstResponseRules::GetTeammate(1), 3);
		TestEqual(TEXT("Teammate(3) == 1"), FDominoFirstResponseRules::GetTeammate(3), 1);
	}

	// -------------------------------------------------------------------------
	// Test 6: Wrap-around turn order 3→0
	// -------------------------------------------------------------------------
	{
		TestEqual(TEXT("NextPlayer(3) == 0"), FDominoFirstResponseRules::GetNextPlayer(3), 0);
		TestEqual(TEXT("NextPlayer(0) == 1"), FDominoFirstResponseRules::GetNextPlayer(0), 1);
		TestEqual(TEXT("NextPlayer(1) == 2"), FDominoFirstResponseRules::GetNextPlayer(1), 2);
		TestEqual(TEXT("NextPlayer(2) == 3"), FDominoFirstResponseRules::GetNextPlayer(2), 3);

		// Opening player = 3. Next = 0, Teammate of 0 = 2.
		FDominoBoard Board = MakeOpenedBoard(5);
		auto Hands = MakeEmptyHands();
		Hands[0].Add(PlayableTile);
		const FDominoHandStartState State = MakeSubsequentHandState(3);
		const FDominoFirstResponseResult R = FDominoFirstResponseRules::Evaluate(Board, Hands, 3, State);
		TestTrue(TEXT("WrapAround: evaluation succeeds"), R.IsSuccess());
		TestEqual(TEXT("WrapAround: next player is 0"), R.NextPlayerIndex, 0);
		TestEqual(TEXT("WrapAround: teammate is 2"), R.TeammatePlayerIndex, 2);
		TestTrue(TEXT("WrapAround: next player has legal move"), R.bNextPlayerHasLegalMove);
		TestFalse(TEXT("WrapAround: no redeal"), R.bSpecialRedealRequired);
	}

	// -------------------------------------------------------------------------
	// Test 7: Mandatory starting-double first hand suppresses redeal (both blocked)
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeOpenedBoard(5);
		auto Hands = MakeEmptyHands();
		// Both next player (1) and teammate (3) are blocked.
		Hands[1].Add(UnplayableTile);
		Hands[3].Add(UnplayableTile);

		const FDominoHandStartState State = MakeFirstHandState(); // first hand of set
		const FDominoFirstResponseResult R = FDominoFirstResponseRules::Evaluate(Board, Hands, 0, State);

		TestTrue(TEXT("MandatoryExcept: evaluation succeeds"), R.IsSuccess());
		TestFalse(TEXT("MandatoryExcept: next has no legal move"), R.bNextPlayerHasLegalMove);
		TestFalse(TEXT("MandatoryExcept: teammate has no legal move"), R.bTeammateHasLegalMove);
		TestTrue(TEXT("MandatoryExcept: exception applied"), R.bMandatoryStartExceptionApplied);
		TestFalse(TEXT("MandatoryExcept: no special redeal"), R.bSpecialRedealRequired);
	}

	// -------------------------------------------------------------------------
	// Test 8: Subsequent hand does NOT receive mandatory-double exception
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeOpenedBoard(5);
		auto Hands = MakeEmptyHands();
		Hands[1].Add(UnplayableTile);
		Hands[3].Add(UnplayableTile);

		const FDominoHandStartState State = MakeSubsequentHandState(0);
		const FDominoFirstResponseResult R = FDominoFirstResponseRules::Evaluate(Board, Hands, 0, State);

		TestTrue(TEXT("SubsequentNoExcept: evaluation succeeds"), R.IsSuccess());
		TestFalse(TEXT("SubsequentNoExcept: exception not applied"), R.bMandatoryStartExceptionApplied);
		TestTrue(TEXT("SubsequentNoExcept: special redeal required"), R.bSpecialRedealRequired);
	}

	// -------------------------------------------------------------------------
	// Test 9: Board empty → rejected
	// -------------------------------------------------------------------------
	{
		FDominoBoard EmptyBoard;
		auto Hands = MakeEmptyHands();
		const FDominoHandStartState State = MakeFirstHandState();
		const FDominoFirstResponseResult R = FDominoFirstResponseRules::Evaluate(EmptyBoard, Hands, 0, State);
		TestFalse(TEXT("EmptyBoard: evaluation fails"), R.IsSuccess());
		TestEqual(TEXT("EmptyBoard: correct failure reason"), R.Failure, EDominoFirstResponseFailure::BoardEmpty);
	}

	// -------------------------------------------------------------------------
	// Test 10: Malformed hand count → rejected
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeOpenedBoard(5);
		TArray<TArray<FDominoTile>> BadHands;
		BadHands.SetNum(3); // wrong count
		const FDominoHandStartState State = MakeFirstHandState();
		const FDominoFirstResponseResult R = FDominoFirstResponseRules::Evaluate(Board, BadHands, 0, State);
		TestFalse(TEXT("BadHandCount: evaluation fails"), R.IsSuccess());
		TestEqual(TEXT("BadHandCount: correct failure reason"), R.Failure, EDominoFirstResponseFailure::InvalidHandCount);
	}

	// -------------------------------------------------------------------------
	// Test 11: Invalid tile in hand → rejected
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeOpenedBoard(5);
		auto Hands = MakeEmptyHands();
		// Construct an invalid tile without triggering the ensureMsgf in the
		// FDominoTile(int,int) constructor — use TryCreate which skips assertion.
		FDominoTile InvalidTile;
		InvalidTile.Left  = -1;
		InvalidTile.Right = -1;
		Hands[1].Add(InvalidTile);
		const FDominoHandStartState State = MakeFirstHandState();
		const FDominoFirstResponseResult R = FDominoFirstResponseRules::Evaluate(Board, Hands, 0, State);
		TestFalse(TEXT("InvalidTile: evaluation fails"), R.IsSuccess());
		TestEqual(TEXT("InvalidTile: correct failure reason"), R.Failure, EDominoFirstResponseFailure::InvalidTileInHand);
	}

	// -------------------------------------------------------------------------
	// Test 12: Evaluation does not mutate board, hands, or start state
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeOpenedBoard(5);
		auto Hands = MakeEmptyHands();
		Hands[1].Add(PlayableTile);
		Hands[3].Add(UnplayableTile);

		const int32 BoardCountBefore = Board.GetPlayedTileCount();
		const int32 LeftPipBefore    = Board.GetLeftOpenPip();
		const int32 RightPipBefore   = Board.GetRightOpenPip();
		const TArray<FDominoTile> Hand1Before = Hands[1];
		const TArray<FDominoTile> Hand3Before = Hands[3];

		FDominoHandStartState State = MakeFirstHandState();
		const FDominoTile RequiredBefore = State.GetStartRule().GetRequiredTile();
		const bool bFirstHandBefore = State.IsFirstHandOfSet();

		FDominoFirstResponseRules::Evaluate(Board, Hands, 0, State);

		TestEqual(TEXT("Mutation: board tile count unchanged"), Board.GetPlayedTileCount(), BoardCountBefore);
		TestEqual(TEXT("Mutation: board left pip unchanged"),  Board.GetLeftOpenPip(),      LeftPipBefore);
		TestEqual(TEXT("Mutation: board right pip unchanged"), Board.GetRightOpenPip(),     RightPipBefore);
		TestTrue(TEXT("Mutation: hand 1 unchanged"), Hands[1] == Hand1Before);
		TestTrue(TEXT("Mutation: hand 3 unchanged"), Hands[3] == Hand3Before);
		TestEqual(TEXT("Mutation: required tile unchanged"),   State.GetStartRule().GetRequiredTile(), RequiredBefore);
		TestEqual(TEXT("Mutation: first-hand flag unchanged"), State.IsFirstHandOfSet(), bFirstHandBefore);
	}

	// -------------------------------------------------------------------------
	// Test 13: Invalid opening player index → rejected
	// -------------------------------------------------------------------------
	{
		FDominoBoard Board = MakeOpenedBoard(5);
		auto Hands = MakeEmptyHands();
		const FDominoHandStartState State = MakeFirstHandState();
		const FDominoFirstResponseResult R = FDominoFirstResponseRules::Evaluate(Board, Hands, 7, State);
		TestFalse(TEXT("InvalidOpener: evaluation fails"), R.IsSuccess());
		TestEqual(TEXT("InvalidOpener: correct failure reason"), R.Failure, EDominoFirstResponseFailure::InvalidOpeningPlayer);
	}

	return true;
}
#endif
