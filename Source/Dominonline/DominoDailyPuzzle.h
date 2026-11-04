#pragma once

#include "CoreMinimal.h"
#include "DominoTile.h"

/**
 * Daily puzzle: a double lies on the table and the player must play out the whole hand,
 * one tile at a time, on either open end. Everyone else has passed. Some orders run
 * into a dead end, so the order matters. Same puzzle for everyone on a given date.
 */
struct FDominoPuzzleState
{
	int32 LeftEnd = 0;
	int32 RightEnd = 0;
	TArray<FDominoTile> Hand;
	int32 MovesMade = 0;
	bool IsSolved() const { return Hand.IsEmpty(); }
};

namespace DominoDailyPuzzle
{
	constexpr int32 HandSize = 7;
	/** Same number for everyone on that calendar date. */
	DOMINONLINE_API int32 SeedForDate(int32 Year, int32 Month, int32 Day);
	DOMINONLINE_API FDominoPuzzleState Generate(int32 Seed);
	DOMINONLINE_API bool CanPlay(const FDominoPuzzleState& State, int32 HandIndex, bool bLeftEnd);
	DOMINONLINE_API bool Play(FDominoPuzzleState& State, int32 HandIndex, bool bLeftEnd);
	DOMINONLINE_API bool IsSolvable(const FDominoPuzzleState& State);
	/** No tile fits either end, but tiles remain. */
	DOMINONLINE_API bool IsStuck(const FDominoPuzzleState& State);
	/** Some legal order of moves from here strands tiles with nothing to play. */
	DOMINONLINE_API bool CanReachDeadEnd(const FDominoPuzzleState& State);

	/** Records today's solve once; returns the streak of consecutive solved days. */
	DOMINONLINE_API int32 RecordSolved(const FString& DayKey, const FString& PreviousDayKey, const FString& Path);
	DOMINONLINE_API bool IsSolvedOn(const FString& DayKey, const FString& Path);
	DOMINONLINE_API int32 LoadStreak(const FString& DayKey, const FString& PreviousDayKey, const FString& Path);
}
