// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoStartRule.h"

/** Why resolving the hand start failed. */
enum class EDominoHandStartFailure : uint8
{
	None = 0,
	InvalidPreviousWinner,
	StartRuleResolutionFailed,
	MalformedHands,
};

/** Explicit result determining who starts the next hand and with what rules. */
struct DOMINONLINE_API FDominoHandStartResult
{
	EDominoHandStartFailure Failure = EDominoHandStartFailure::None;
	EDominoStartResolutionFailure StartRuleFailure = EDominoStartResolutionFailure::None;

	int32 StartingPlayerIndex = INDEX_NONE;
	bool bIsFirstHandOfSet = false;
	bool bMandatoryStartingDouble = false;
	TOptional<FDominoTile> RequiredStartingDouble;
	TOptional<int32> PreviousHandWinner;

	bool IsSuccess() const
	{
		return Failure == EDominoHandStartFailure::None;
	}
};

/**
 * Pure-domain state tracking the start context across hands in a match.
 *
 * It manages the mandatory starting-double cycle for the first hand of each set
 * and tracks the previous hand winner for subsequent hands in the same set.
 */
struct DOMINONLINE_API FDominoHandStartState
{
	FDominoHandStartState() = default;

	/** Call when starting a completely new 101 set, advancing the double cycle. */
	void PrepareNewSet();

	/** Call when starting the next hand within the SAME 101 set. */
	void PrepareNextHand(int32 WinnerIndex);

	/** Call when a redeal occurs. Preserves the exact start state. */
	void PrepareRedeal();

	bool IsFirstHandOfSet() const { return bIsFirstHandOfSet; }
	TOptional<int32> GetPreviousHandWinner() const { return PreviousHandWinner; }
	FDominoStartRule GetStartRule() const { return SetStartRule; }

private:
	FDominoStartRule SetStartRule;
	bool bIsFirstHandOfSet = true;
	TOptional<int32> PreviousHandWinner;
};

/**
 * Pure-domain stateless resolver to determine who starts the hand.
 */
struct DOMINONLINE_API FDominoHandStartRules
{
	static FDominoHandStartResult ResolveStart(
		const FDominoHandStartState& State,
		const TArray<TArray<FDominoTile>>& Hands);
};
