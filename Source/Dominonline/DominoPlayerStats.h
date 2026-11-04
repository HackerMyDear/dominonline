#pragma once

#include "CoreMinimal.h"

struct FDominoHandEndSummary;

enum class EDominoStatsMode : uint8 { Computer, Online };

/** This device's play record, kept in the given config file. Guests and accounts share one record per device. */
struct FDominoPlayerStats
{
	static constexpr int32 LevelCount = 7;
	int32 MatchesPlayed = 0;
	int32 MatchesWon = 0;
	int32 OnlinePlayed = 0;
	int32 OnlineWon = 0;
	int32 CurrentStreak = 0;
	int32 BestStreak = 0;
	int32 HandsPlayed = 0;
	int32 HandsWon = 0;
	/** Hands this player ended by playing their last tile. */
	int32 DominoCloses = 0;
	/** Blocked ("balıq") hands won by this player's team. */
	int32 BlockedWins = 0;
	/** Sets won while the opponents stayed at zero. */
	int32 DryWins = 0;
	int32 BestHandPoints = 0;
	int32 BlitzWins = 0;
	int32 LevelWins[LevelCount] = {};

	int32 WinPercent() const { return MatchesPlayed > 0 ? FMath::RoundToInt(100.f * MatchesWon / MatchesPlayed) : 0; }
};

/** What one finished hand meant for the local player, for stats and achievements. */
struct FDominoHandFacts
{
	bool bValid = false;
	bool bWon = false;
	bool bClosedByMe = false;
	bool bBlockedWin = false;
	bool bDrySetWin = false;
	int32 Points = 0;
	bool bMatchComplete = false;
	bool bMatchWon = false;
};

namespace DominoPlayerStats
{
	DOMINONLINE_API FDominoHandFacts ReadHand(const FDominoHandEndSummary& Summary, int32 LocalSeat);
	DOMINONLINE_API void RecordHand(FDominoPlayerStats& Stats, const FDominoHandFacts& Facts);
	/** ComputerLevel is 1-7 for the computer ladder, 0 otherwise. */
	DOMINONLINE_API void RecordMatch(FDominoPlayerStats& Stats, bool bWon, EDominoStatsMode Mode, int32 ComputerLevel, bool bBlitz);
	DOMINONLINE_API FDominoPlayerStats Load(const FString& Path);
	DOMINONLINE_API void Save(const FDominoPlayerStats& Stats, const FString& Path);
}
