// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoBoard.h"

/** Why turn-state initialization failed. */
enum class EDominoTurnInitializationFailure : uint8
{
	None = 0,
	InvalidStartingPlayer,
};

/** Explicit initialization result for FDominoTurnState. */
struct DOMINONLINE_API FDominoTurnInitializationResult
{
	EDominoTurnInitializationFailure Failure = EDominoTurnInitializationFailure::None;

	bool IsSuccess() const
	{
		return Failure == EDominoTurnInitializationFailure::None;
	}
};

/** Why a play or pass action failed. */
enum class EDominoTurnActionFailure : uint8
{
	None = 0,
	NotInitialized,
	InvalidPlayerIndex,
	NotCurrentPlayer,
	InvalidTileIndex,
	TileNotOwnedAtIndex,
	InvalidTile,
	BoardEmpty,
	BoardAlreadyStarted,
	IllegalBoardPlacement,
	LegalMoveAvailable,
};

/** Explicit result of a turn action. */
struct DOMINONLINE_API FDominoTurnActionResult
{
	EDominoTurnActionFailure Failure = EDominoTurnActionFailure::None;
	int32 PlayerBeforeAction = INDEX_NONE;
	int32 PlayerAfterAction = INDEX_NONE;

	bool IsSuccess() const
	{
		return Failure == EDominoTurnActionFailure::None;
	}
};

/**
 * Pure-domain four-player turn/pass primitive.
 *
 * The state owns only initialization and the current player index. Board and
 * hands remain caller-owned. No timing, scoring, networking, bot, timeout,
 * locked-game, or mandatory-starting-double policy is implemented here.
 */
struct DOMINONLINE_API FDominoTurnState
{
	static constexpr int32 PlayerCount = 4;

	/** Set the explicit starting player. Invalid indices leave state unchanged. */
	FDominoTurnInitializationResult Initialize(int32 StartingPlayerIndex);

	bool IsInitialized() const;

	/** INDEX_NONE until successfully initialized. */
	int32 GetCurrentPlayerIndex() const;

	/** Read-only pass query for the current player's supplied hand. */
	bool CanCurrentPlayerPass(
		const TArray<FDominoTile>& CurrentPlayerHand,
		const FDominoBoard& Board) const;

	/**
	 * Play an owned tile on an explicit side of a non-empty board.
	 *
	 * ExpectedTile is checked against Hand[HandTileIndex] using FDominoTile's
	 * orientation-independent physical identity. This rejects stale indices and
	 * tiles the player does not own before the board or hand can be mutated.
	 */
	FDominoTurnActionResult TryPlayTile(
		int32 ActingPlayerIndex,
		int32 HandTileIndex,
		const FDominoTile& ExpectedTile,
		TArray<FDominoTile>& CurrentPlayerHand,
		FDominoBoard& Board,
		EDominoBoardSide Side);

	/**
	 * Place a caller-authorized first tile, remove it from the hand, and advance.
	 * This helper intentionally does not decide or validate the mandatory double;
	 * the caller must apply FDominoStartRule policy before invoking it.
	 */
	FDominoTurnActionResult TryPlayFirstTile(
		int32 ActingPlayerIndex,
		int32 HandTileIndex,
		const FDominoTile& ExpectedTile,
		TArray<FDominoTile>& CurrentPlayerHand,
		FDominoBoard& Board);

	/** Pass only when the supplied current-player hand has no legal board move. */
	FDominoTurnActionResult TryPass(
		int32 ActingPlayerIndex,
		const TArray<FDominoTile>& CurrentPlayerHand,
		const FDominoBoard& Board);

private:
	bool bInitialized = false;
	int32 CurrentPlayerIndex = INDEX_NONE;

	static bool IsValidPlayerIndex(int32 PlayerIndex);
	EDominoTurnActionFailure ValidateActingPlayer(int32 ActingPlayerIndex) const;
	EDominoTurnActionFailure ValidateOwnedTile(
		int32 HandTileIndex,
		const FDominoTile& ExpectedTile,
		const TArray<FDominoTile>& CurrentPlayerHand) const;
	FDominoTurnActionResult MakeFailure(EDominoTurnActionFailure Failure) const;
	FDominoTurnActionResult CompleteSuccessfulAction(int32 ActingPlayerIndex);
	void AdvanceToNextPlayer();
};
