#pragma once

#include "CoreMinimal.h"
#include "DominoBoard.h"
#include "DominoOfflineBotRules.h"
#include "DominoTile.h"

/**
 * Ustanın stolu (the master's table): the player sits in the master's seat of a
 * finished hand and, at every real decision, picks a move before the master's move
 * and a short reason are revealed. Pure logic only: no widgets, no network.
 *
 * Where the master games come from: every hand is dealt from a fixed seed and played
 * out by four (or two) copies of the "Legend" brain (computer level 7). The master's
 * own choices are scored with exactly the level-7 weights, so in Klassik 2x2 the
 * master always plays what the Legend computer would play. Beşlər adds the score for
 * multiples of five on top. Curation keeps only hands with enough instructive choices,
 * preferring hands the master's side wins.
 */
enum class EDominoUstaMode : uint8
{
	KlassikPairs, // Klassik Blok, 2x2 partners, no market
	Besler,       // Beşlər 1v1, multiples of five score, market draws
};

enum class EDominoUstaReason : uint8
{
	Domino,       // last tile: the hand is over
	FivesPoints,  // Beşlər: the ends add up to a multiple of five
	PassMemory,   // keeps an end an opponent already passed on
	PartnerPass,  // closes a number the partner passed on
	PartnerEnds,  // partner nearly out: two different numbers open
	CountedEnds,  // counted tiles: the opponents can hardly follow
	Double,       // play the double while it still fits
	HeavyPips,    // heavy tile first
	KeepOptions,  // more playable tiles stay in hand
};

enum class EDominoUstaVerdict : uint8
{
	Exact,   // the master's very move
	Equal,   // a different move that is just as good
	Close,   // a little weaker
	Miss,    // clearly weaker
};

/** Each weighted part of one option's score; Total is their sum. */
struct DOMINONLINE_API FDominoUstaScore
{
	int32 Pips = 0;
	int32 Flex = 0;
	int32 Partner = 0;
	int32 Double = 0;
	int32 Risk = 0;        // negative
	int32 PassMemory = 0;  // ends an opponent passed on (positive)
	int32 PartnerPass = 0; // ends the partner passed on (negative)
	int32 Fives = 0;
	int32 Total = 0;
	/** Raw facts behind the parts, used by the explanation. */
	int32 PlayableLeft = 0;
	int32 FivesPoints = 0;
	bool bDomino = false;
};

struct DOMINONLINE_API FDominoUstaOption
{
	int32 HandIndex = INDEX_NONE;
	EDominoBoardSide Side = EDominoBoardSide::Left;
	FDominoTile Tile;
	int32 LeftAfter = INDEX_NONE;
	int32 RightAfter = INDEX_NONE;
	FDominoUstaScore Score;
};

/** One public table event shown above a decision ("Kənan: [6|3] right", "Elvin: pass"). */
struct DOMINONLINE_API FDominoUstaEvent
{
	int32 Seat = INDEX_NONE;
	bool bPass = false;
	bool bOpening = false;
	int32 Drawn = 0;
	FDominoTile Tile;
	EDominoBoardSide Side = EDominoBoardSide::Left;
	int32 Points = 0;
};

/** A position where the master's seat had at least two moves that are not equally good. */
struct DOMINONLINE_API FDominoUstaDecision
{
	FDominoBoard Board;
	TArray<FDominoTile> Hand;
	FDominoOfflineBotContext Context;
	int32 MarketCount = 0;
	int32 ScoreUs = 0;
	int32 ScoreThem = 0;
	TArray<FDominoUstaEvent> Recent;
	TArray<FDominoUstaOption> Options;
	int32 MasterOption = INDEX_NONE;
	/** Master score minus the next best option: how instructive the decision is. */
	int32 Gap = 0;
};

struct DOMINONLINE_API FDominoUstaLesson
{
	int32 Id = INDEX_NONE;
	EDominoUstaMode Mode = EDominoUstaMode::KlassikPairs;
	int32 Seed = 0;
	FString Master;
	TArray<FDominoUstaDecision> Decisions;
	bool bMasterWon = false;
	int32 MaxPoints() const { return Decisions.Num() * 3; }
};

struct DOMINONLINE_API FDominoUstaJudgement
{
	EDominoUstaVerdict Verdict = EDominoUstaVerdict::Miss;
	int32 Points = 0;
};

namespace DominoUsta
{
	constexpr int32 LessonCount = 12;
	constexpr int32 MaxDecisions = 8;
	constexpr int32 PointsExact = 3;
	constexpr int32 PointsClose = 1;
	/** A move at most this many score units below the master's counts as close. */
	constexpr int32 CloseMargin = 8;

	/** Level-7 weights plus the Beşlər points; the same numbers the Legend computer uses. */
	DOMINONLINE_API FDominoOfflineBotProfile MasterProfile();
	/** Points written in Beşlər for this board: the open ends (doubles count twice) when they make a multiple of 5. */
	DOMINONLINE_API int32 FivesPoints(const FDominoBoard& Board);
	/** Every distinct legal move for the acting seat, scored. Equal ends are offered once, on the left. */
	DOMINONLINE_API TArray<FDominoUstaOption> ScoreOptions(const FDominoBoard& Board, const TArray<FDominoTile>& Hand,
		const FDominoOfflineBotContext& Context, EDominoUstaMode Mode);
	/** Index of the best option (first one on ties), or INDEX_NONE. */
	DOMINONLINE_API int32 BestOption(const TArray<FDominoUstaOption>& Options);
	/** Option matching a played tile and side, or INDEX_NONE. A side on equal ends maps to the single offered option. */
	DOMINONLINE_API int32 FindOption(const FDominoUstaDecision& Decision, int32 HandIndex, EDominoBoardSide Side);

	/** Plays one seeded hand with Legend brains in every seat and records the master's (seat 0) decisions. */
	DOMINONLINE_API FDominoUstaLesson PlayHand(EDominoUstaMode Mode, int32 Seed);
	/** Curated lesson: tries seeds from the catalogue entry until the hand is instructive. Deterministic. */
	DOMINONLINE_API FDominoUstaLesson BuildLesson(int32 LessonId);
	DOMINONLINE_API EDominoUstaMode LessonMode(int32 LessonId);
	/** English catalogue key of the lesson's table name. */
	DOMINONLINE_API const TCHAR* LessonTitle(int32 LessonId);
	/** The master who sat at this table (owner-chosen Legend names). */
	DOMINONLINE_API FString LessonMaster(int32 LessonId);
	/** Display name for a seat at a lesson: 0 you, 2 partner, 1/3 opponents (Beşlər: 1 opponent). */
	DOMINONLINE_API FString SeatName(EDominoUstaMode Mode, int32 Seat);

	DOMINONLINE_API FDominoUstaJudgement Judge(const FDominoUstaDecision& Decision, int32 ChosenOption);
	/** Why the master's move beats Compare (or, when Compare is the master's own move, the next best move). */
	DOMINONLINE_API EDominoUstaReason Reason(const FDominoUstaDecision& Decision, int32 CompareOption);
	/** Translated one-to-two sentence explanation of the master's move. */
	DOMINONLINE_API FString Explain(const FDominoUstaDecision& Decision, int32 CompareOption);
	/** English template behind each reason (for translation tests). */
	DOMINONLINE_API const TCHAR* ReasonTemplate(EDominoUstaReason Reason);
	DOMINONLINE_API FString VerdictText(const FDominoUstaJudgement& Judgement);
	DOMINONLINE_API FString MoveText(const FDominoUstaOption& Option, bool bMaster);
	DOMINONLINE_API FString EventText(EDominoUstaMode Mode, const FDominoUstaEvent& Event);

	/** 0..3 stars for a lesson score. */
	DOMINONLINE_API int32 Stars(int32 Points, int32 MaxPoints);
	DOMINONLINE_API FString StarText(int32 Stars);

	/** Local progress (cosmetic only): best points per lesson and stamps for three-star tables. */
	DOMINONLINE_API int32 LoadBest(int32 LessonId, const FString& Path);
	/** Stores the score if it beats the best; returns true when this run earned a new stamp. */
	DOMINONLINE_API bool RecordLesson(int32 LessonId, int32 Points, int32 MaxPoints, const FString& Path);
	DOMINONLINE_API bool HasStamp(int32 LessonId, const FString& Path);
	DOMINONLINE_API int32 StampCount(const FString& Path);
	DOMINONLINE_API int32 TotalStars(const FString& Path);
	/** Rank earned by stamps: Apprentice, Journeyman, Master, Grand master (English keys). */
	DOMINONLINE_API const TCHAR* RankTitle(int32 Stamps);

	/** Ustanın sualı: one decision a day, the same for everyone on that date. */
	DOMINONLINE_API FDominoUstaLesson DailyQuestion(int32 Year, int32 Month, int32 Day);
	/** Records today's answer once; returns the streak of consecutive answered days. */
	DOMINONLINE_API int32 RecordDaily(const FString& DayKey, const FString& PreviousDayKey, int32 Points, const FString& Path);
	/** Points scored on that day, or INDEX_NONE when not answered. */
	DOMINONLINE_API int32 DailyPoints(const FString& DayKey, const FString& Path);
	DOMINONLINE_API int32 LoadDailyStreak(const FString& DayKey, const FString& PreviousDayKey, const FString& Path);

	DOMINONLINE_API FString ShareLessonText(int32 LessonId, int32 Points, int32 MaxPoints);
	DOMINONLINE_API FString ShareDailyText(const FString& DayKey, int32 Points, int32 Streak);
}
