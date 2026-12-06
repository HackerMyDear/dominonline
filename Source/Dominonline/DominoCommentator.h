#pragma once

#include "CoreMinimal.h"

struct FDominoPresentationState;

/** Match moments the text commentator talks about. Us/Them is relative to the local player's team. */
enum class EDominoCommentEvent : uint8
{
	None,
	MatchStart,
	DoubleUs, DoubleThem,
	PassUs, PassThem,
	LastTileUs, LastTileThem,
	Fish,           // blocked board ("balıq")
	Tie,            // equal points, hand carried over
	HandWonUs, HandWonThem,
	BigHandUs, BigHandThem,
	Comeback,       // our team took the lead back
	MatchWonUs, MatchWonThem,
	Count
};

/**
 * Pure observer: diffs successive presentation states and names the most interesting new moment.
 * It owns no UI and no randomness, so tests can feed it states directly.
 */
struct DOMINONLINE_API FDominoCommentator
{
	EDominoCommentEvent Observe(const FDominoPresentationState& State, int32 LocalTeam);
	void Reset() { *this = FDominoCommentator(); }

	/** Hand and match results always show; table chatter is rate-limited by the caller. */
	static bool IsMajor(EDominoCommentEvent Event);
	/** One line for the event in the current language; Seed rotates through the pool. */
	static FString LineFor(EDominoCommentEvent Event, uint32 Seed);
	static int32 LineCount(EDominoCommentEvent Event);

	/** Player preference, stored in GameUserSettings. On by default. */
	static bool IsEnabled();
	static void SetEnabled(bool bEnabled);

private:
	bool bSeen = false;
	bool bComplete = false;
	int32 Tiles = 0;
	int32 Pass = 0;
	int32 Turn = INDEX_NONE;
	int32 Result = 0;
	int32 ScoreA = 0;
	int32 ScoreB = 0;
	TArray<int32> Counts;
};
