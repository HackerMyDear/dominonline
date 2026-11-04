// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoTurnState.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoTurnStateTest,
	"Dominonline.DominoTurn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoTurnStateTest::RunTest(const FString& Parameters)
{
	// Every valid explicit starting player initializes correctly.
	for (int32 PlayerIndex = 0; PlayerIndex < FDominoTurnState::PlayerCount; ++PlayerIndex)
	{
		FDominoTurnState State;
		const FDominoTurnInitializationResult Result = State.Initialize(PlayerIndex);
		TestTrue(*FString::Printf(TEXT("Player %d initialization succeeds"), PlayerIndex),
			Result.IsSuccess());
		TestEqual(*FString::Printf(TEXT("Player %d becomes current"), PlayerIndex),
			State.GetCurrentPlayerIndex(), PlayerIndex);
	}

	for (const int32 InvalidIndex : {-1, FDominoTurnState::PlayerCount})
	{
		FDominoTurnState State;
		const FDominoTurnInitializationResult Result = State.Initialize(InvalidIndex);
		TestFalse(TEXT("Invalid starting player is rejected"), Result.IsSuccess());
		TestEqual(TEXT("Invalid start reports InvalidStartingPlayer"),
			Result.Failure, EDominoTurnInitializationFailure::InvalidStartingPlayer);
		TestFalse(TEXT("Invalid start leaves turn state uninitialized"), State.IsInitialized());
		TestEqual(TEXT("Invalid start leaves current player unset"),
			State.GetCurrentPlayerIndex(), INDEX_NONE);
	}

	// Four legal passes prove 0 -> 1 -> 2 -> 3 -> 0 and single-step advance.
	FDominoBoard CycleBoard;
	CycleBoard.PlaceFirstTile(FDominoTile(6, 6));
	const TArray<FDominoTile> BlockedHand = {FDominoTile(0, 1), FDominoTile(2, 3)};
	FDominoTurnState CycleState;
	CycleState.Initialize(0);
	for (int32 ExpectedPlayer = 0; ExpectedPlayer < FDominoTurnState::PlayerCount; ++ExpectedPlayer)
	{
		TestEqual(TEXT("Turn order reaches expected player"),
			CycleState.GetCurrentPlayerIndex(), ExpectedPlayer);
		const FDominoTurnActionResult PassResult =
			CycleState.TryPass(ExpectedPlayer, BlockedHand, CycleBoard);
		TestTrue(TEXT("Blocked player pass succeeds"), PassResult.IsSuccess());
		TestEqual(TEXT("Successful pass advances exactly once"),
			PassResult.PlayerAfterAction, (ExpectedPlayer + 1) % FDominoTurnState::PlayerCount);
	}
	TestEqual(TEXT("Four consecutive valid passes cycle back to player 0"),
		CycleState.GetCurrentPlayerIndex(), 0);

	// A caller-authorized first tile integrates without mandatory-double policy.
	FDominoTurnState FirstTileState;
	FirstTileState.Initialize(2);
	FDominoBoard FirstTileBoard;
	TArray<FDominoTile> FirstTileHand = {FDominoTile(1, 1), FDominoTile(0, 2)};
	const FDominoTurnActionResult FirstTileResult = FirstTileState.TryPlayFirstTile(
		2, 0, FDominoTile(1, 1), FirstTileHand, FirstTileBoard);
	TestTrue(TEXT("Caller-authorized first-tile action succeeds"), FirstTileResult.IsSuccess());
	TestEqual(TEXT("First-tile action removes exactly one tile"), FirstTileHand.Num(), 1);
	TestEqual(TEXT("First-tile action advances exactly once"),
		FirstTileState.GetCurrentPlayerIndex(), 3);

	// Non-current players cannot play and cannot mutate board, hand, or turn.
	FDominoTurnState WrongPlayerState;
	WrongPlayerState.Initialize(0);
	FDominoBoard WrongPlayerBoard;
	WrongPlayerBoard.PlaceFirstTile(FDominoTile(2, 5));
	TArray<FDominoTile> WrongPlayerHand = {FDominoTile(5, 3), FDominoTile(0, 1)};
	const FDominoTurnActionResult WrongPlayerResult = WrongPlayerState.TryPlayTile(
		1, 0, FDominoTile(5, 3), WrongPlayerHand, WrongPlayerBoard, EDominoBoardSide::Right);
	TestFalse(TEXT("Non-current player cannot act"), WrongPlayerResult.IsSuccess());
	TestEqual(TEXT("Non-current action reports NotCurrentPlayer"),
		WrongPlayerResult.Failure, EDominoTurnActionFailure::NotCurrentPlayer);
	TestEqual(TEXT("Non-current action preserves hand"), WrongPlayerHand.Num(), 2);
	TestEqual(TEXT("Non-current action preserves board"), WrongPlayerBoard.GetPlayedTileCount(), 1);
	TestEqual(TEXT("Non-current action preserves turn"), WrongPlayerState.GetCurrentPlayerIndex(), 0);

	// Legal play accepts reversed expected representation, removes the selected
	// physical tile exactly once, updates board, and advances exactly once.
	FDominoTurnState PlayState;
	PlayState.Initialize(0);
	FDominoBoard PlayBoard;
	PlayBoard.PlaceFirstTile(FDominoTile(2, 5));
	TArray<FDominoTile> PlayHand = {FDominoTile(5, 3), FDominoTile(0, 1)};
	const FDominoTurnActionResult PlayResult = PlayState.TryPlayTile(
		0, 0, FDominoTile(3, 5), PlayHand, PlayBoard, EDominoBoardSide::Right);
	TestTrue(TEXT("Legal owned tile play succeeds"), PlayResult.IsSuccess());
	TestEqual(TEXT("Successful play removes exactly one tile"), PlayHand.Num(), 1);
	TestEqual(TEXT("Successful play preserves the unplayed tile"), PlayHand[0], FDominoTile(0, 1));
	TestFalse(TEXT("Played physical tile is no longer in hand"), PlayHand.Contains(FDominoTile(3, 5)));
	TestEqual(TEXT("Successful play updates chosen board end"), PlayBoard.GetRightOpenPip(), 3);
	TestEqual(TEXT("Successful play increments board count once"), PlayBoard.GetPlayedTileCount(), 2);
	TestEqual(TEXT("Successful play advances exactly once"), PlayState.GetCurrentPlayerIndex(), 1);

	// Illegal placement is a strict no-op across all three mutable inputs.
	FDominoTurnState IllegalState;
	IllegalState.Initialize(0);
	FDominoBoard IllegalBoard;
	IllegalBoard.PlaceFirstTile(FDominoTile(2, 5));
	TArray<FDominoTile> IllegalHand = {FDominoTile(0, 1), FDominoTile(3, 4)};
	const int32 IllegalLeftBefore = IllegalBoard.GetLeftOpenPip();
	const int32 IllegalRightBefore = IllegalBoard.GetRightOpenPip();
	const int32 IllegalBoardCountBefore = IllegalBoard.GetPlayedTileCount();
	const TArray<FDominoTile> IllegalHandBefore = IllegalHand;
	const FDominoTurnActionResult IllegalResult = IllegalState.TryPlayTile(
		0, 0, FDominoTile(0, 1), IllegalHand, IllegalBoard, EDominoBoardSide::Left);
	TestFalse(TEXT("Illegal board placement is rejected"), IllegalResult.IsSuccess());
	TestEqual(TEXT("Illegal placement reports IllegalBoardPlacement"),
		IllegalResult.Failure, EDominoTurnActionFailure::IllegalBoardPlacement);
	TestEqual(TEXT("Illegal placement preserves board left end"),
		IllegalBoard.GetLeftOpenPip(), IllegalLeftBefore);
	TestEqual(TEXT("Illegal placement preserves board right end"),
		IllegalBoard.GetRightOpenPip(), IllegalRightBefore);
	TestEqual(TEXT("Illegal placement preserves board tile count"),
		IllegalBoard.GetPlayedTileCount(), IllegalBoardCountBefore);
	TestTrue(TEXT("Illegal placement preserves complete hand"), IllegalHand == IllegalHandBefore);
	TestEqual(TEXT("Illegal placement preserves turn"), IllegalState.GetCurrentPlayerIndex(), 0);

	// Invalid index and an unowned expected tile both fail before mutation.
	const FDominoTurnActionResult InvalidIndexResult = IllegalState.TryPlayTile(
		0, 5, FDominoTile(2, 5), IllegalHand, IllegalBoard, EDominoBoardSide::Right);
	TestEqual(TEXT("Invalid tile index fails explicitly"),
		InvalidIndexResult.Failure, EDominoTurnActionFailure::InvalidTileIndex);
	const FDominoTurnActionResult UnownedResult = IllegalState.TryPlayTile(
		0, 0, FDominoTile(5, 6), IllegalHand, IllegalBoard, EDominoBoardSide::Right);
	TestEqual(TEXT("Tile not owned at selected index fails explicitly"),
		UnownedResult.Failure, EDominoTurnActionFailure::TileNotOwnedAtIndex);
	TestTrue(TEXT("Invalid/unowned attempts preserve hand"), IllegalHand == IllegalHandBefore);
	TestEqual(TEXT("Invalid/unowned attempts preserve board"),
		IllegalBoard.GetPlayedTileCount(), IllegalBoardCountBefore);
	TestEqual(TEXT("Invalid/unowned attempts preserve turn"), IllegalState.GetCurrentPlayerIndex(), 0);

	// Pass is forbidden when any legal tile exists and is a no-op when rejected.
	FDominoTurnState PassState;
	PassState.Initialize(0);
	FDominoBoard PassBoard;
	PassBoard.PlaceFirstTile(FDominoTile(2, 5));
	const TArray<FDominoTile> PlayableHand = {FDominoTile(0, 1), FDominoTile(5, 6)};
	const FDominoTurnActionResult RejectedPass = PassState.TryPass(0, PlayableHand, PassBoard);
	TestFalse(TEXT("Pass is rejected when a legal move exists"), RejectedPass.IsSuccess());
	TestEqual(TEXT("Rejected pass reports LegalMoveAvailable"),
		RejectedPass.Failure, EDominoTurnActionFailure::LegalMoveAvailable);
	TestEqual(TEXT("Rejected pass does not advance turn"), PassState.GetCurrentPlayerIndex(), 0);
	TestEqual(TEXT("Rejected pass does not mutate board"), PassBoard.GetPlayedTileCount(), 1);

	const TArray<FDominoTile> NoMoveHand = {FDominoTile(0, 1), FDominoTile(3, 4)};
	TestTrue(TEXT("Read-only pass query allows a blocked hand"),
		PassState.CanCurrentPlayerPass(NoMoveHand, PassBoard));
	const int32 ReadOnlyTurnBefore = PassState.GetCurrentPlayerIndex();
	const int32 ReadOnlyBoardCountBefore = PassBoard.GetPlayedTileCount();
	const int32 ReadOnlyHandCountBefore = NoMoveHand.Num();
	TestFalse(TEXT("Read-only pass query rejects a playable hand"),
		PassState.CanCurrentPlayerPass(PlayableHand, PassBoard));
	TestEqual(TEXT("Read-only checks preserve turn"),
		PassState.GetCurrentPlayerIndex(), ReadOnlyTurnBefore);
	TestEqual(TEXT("Read-only checks preserve board"),
		PassBoard.GetPlayedTileCount(), ReadOnlyBoardCountBefore);
	TestEqual(TEXT("Read-only checks preserve hand"), NoMoveHand.Num(), ReadOnlyHandCountBefore);

	const FDominoTurnActionResult SuccessfulPass = PassState.TryPass(0, NoMoveHand, PassBoard);
	TestTrue(TEXT("Pass succeeds when no legal move exists"), SuccessfulPass.IsSuccess());
	TestEqual(TEXT("Successful pass advances exactly once"), PassState.GetCurrentPlayerIndex(), 1);
	TestEqual(TEXT("Successful pass does not mutate board"), PassBoard.GetPlayedTileCount(), 1);

	return true;
}
#endif
