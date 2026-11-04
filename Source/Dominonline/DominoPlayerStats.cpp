#include "DominoPlayerStats.h"
#include "DominoHandEndSummary.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* StatsSection = TEXT("Dominonline.Stats");

	struct FStatField { const TCHAR* Key; int32 FDominoPlayerStats::* Member; };
	const FStatField StatFields[] = {
		{TEXT("MatchesPlayed"), &FDominoPlayerStats::MatchesPlayed}, {TEXT("MatchesWon"), &FDominoPlayerStats::MatchesWon},
		{TEXT("OnlinePlayed"), &FDominoPlayerStats::OnlinePlayed}, {TEXT("OnlineWon"), &FDominoPlayerStats::OnlineWon},
		{TEXT("CurrentStreak"), &FDominoPlayerStats::CurrentStreak}, {TEXT("BestStreak"), &FDominoPlayerStats::BestStreak},
		{TEXT("HandsPlayed"), &FDominoPlayerStats::HandsPlayed}, {TEXT("HandsWon"), &FDominoPlayerStats::HandsWon},
		{TEXT("DominoCloses"), &FDominoPlayerStats::DominoCloses}, {TEXT("BlockedWins"), &FDominoPlayerStats::BlockedWins},
		{TEXT("DryWins"), &FDominoPlayerStats::DryWins}, {TEXT("BestHandPoints"), &FDominoPlayerStats::BestHandPoints},
		{TEXT("BlitzWins"), &FDominoPlayerStats::BlitzWins},
	};
}

FDominoHandFacts DominoPlayerStats::ReadHand(const FDominoHandEndSummary& Summary, int32 LocalSeat)
{
	FDominoHandFacts Facts;
	if (!Summary.bValid || LocalSeat < 0 || LocalSeat > 3) return Facts;
	const int32 Team = LocalSeat % 2;
	Facts.bValid = true;
	Facts.bWon = Summary.WinningTeam == Team;
	Facts.bClosedByMe = Summary.Reason == EDominoHandEndReason::NormalFinish && Summary.ResolvingSeat == LocalSeat;
	Facts.bBlockedWin = Facts.bWon && Summary.Reason == EDominoHandEndReason::BlockedWin;
	Facts.Points = Facts.bWon ? Summary.AwardedPoints : 0;
	const int32 TheirSetScore = Team == 0 ? Summary.Team1SetScore : Summary.Team0SetScore;
	Facts.bDrySetWin = Facts.bWon && Summary.bSetComplete && TheirSetScore == 0;
	Facts.bMatchComplete = Summary.bMatchComplete;
	const int32 OurWins = Team == 0 ? Summary.Team0MatchWins : Summary.Team1MatchWins;
	const int32 TheirWins = Team == 0 ? Summary.Team1MatchWins : Summary.Team0MatchWins;
	Facts.bMatchWon = Summary.bMatchComplete && OurWins > TheirWins;
	return Facts;
}

void DominoPlayerStats::RecordHand(FDominoPlayerStats& Stats, const FDominoHandFacts& Facts)
{
	if (!Facts.bValid) return;
	++Stats.HandsPlayed;
	Stats.HandsWon += Facts.bWon;
	Stats.DominoCloses += Facts.bClosedByMe;
	Stats.BlockedWins += Facts.bBlockedWin;
	Stats.DryWins += Facts.bDrySetWin;
	Stats.BestHandPoints = FMath::Max(Stats.BestHandPoints, Facts.Points);
}

void DominoPlayerStats::RecordMatch(FDominoPlayerStats& Stats, bool bWon, EDominoStatsMode Mode, int32 ComputerLevel, bool bBlitz)
{
	++Stats.MatchesPlayed;
	Stats.MatchesWon += bWon;
	if (Mode == EDominoStatsMode::Online) { ++Stats.OnlinePlayed; Stats.OnlineWon += bWon; }
	Stats.CurrentStreak = bWon ? Stats.CurrentStreak + 1 : 0;
	Stats.BestStreak = FMath::Max(Stats.BestStreak, Stats.CurrentStreak);
	if (bWon && ComputerLevel >= 1 && ComputerLevel <= FDominoPlayerStats::LevelCount) ++Stats.LevelWins[ComputerLevel - 1];
	Stats.BlitzWins += bWon && bBlitz;
}

FDominoPlayerStats DominoPlayerStats::Load(const FString& Path)
{
	FDominoPlayerStats Stats;
	if (!GConfig || Path.IsEmpty()) return Stats;
	for (const FStatField& Field : StatFields)
	{
		int32 Value = 0;
		GConfig->GetInt(StatsSection, Field.Key, Value, Path);
		Stats.*Field.Member = FMath::Max(0, Value);
	}
	for (int32 Level = 1; Level <= FDominoPlayerStats::LevelCount; ++Level)
	{
		int32 Value = 0;
		GConfig->GetInt(StatsSection, *FString::Printf(TEXT("Level%dWins"), Level), Value, Path);
		Stats.LevelWins[Level - 1] = FMath::Max(0, Value);
	}
	return Stats;
}

void DominoPlayerStats::Save(const FDominoPlayerStats& Stats, const FString& Path)
{
	if (!GConfig || Path.IsEmpty()) return;
	for (const FStatField& Field : StatFields) GConfig->SetInt(StatsSection, Field.Key, Stats.*Field.Member, Path);
	for (int32 Level = 1; Level <= FDominoPlayerStats::LevelCount; ++Level)
		GConfig->SetInt(StatsSection, *FString::Printf(TEXT("Level%dWins"), Level), Stats.LevelWins[Level - 1], Path);
	GConfig->Flush(false, Path);
}
