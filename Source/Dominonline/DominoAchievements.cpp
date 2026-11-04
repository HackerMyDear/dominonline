#include "DominoAchievements.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* AchievementsSection = TEXT("Dominonline.Achievements");

	// Keys are stable: the server's achievement catalogue and claim receipts use them.
	const FDominoAchievement AchievementCatalogue[] = {
		{TEXT("first_win"), TEXT("First win"), TEXT("Win a match"), 1, [](const FDominoPlayerStats& S) { return S.MatchesWon; }, 50},
		{TEXT("domino_close"), TEXT("Empty hand"), TEXT("End a hand by playing your last tile"), 1, [](const FDominoPlayerStats& S) { return S.DominoCloses; }, 50},
		{TEXT("fish"), TEXT("Fish"), TEXT("Win a blocked hand"), 1, [](const FDominoPlayerStats& S) { return S.BlockedWins; }, 75},
		{TEXT("big_hand"), TEXT("Big hand"), TEXT("Score 50 points in one hand"), 50, [](const FDominoPlayerStats& S) { return S.BestHandPoints; }, 100},
		{TEXT("dry_win"), TEXT("Dry win"), TEXT("Win a set while the opponents stay at zero"), 1, [](const FDominoPlayerStats& S) { return S.DryWins; }, 150},
		{TEXT("streak_3"), TEXT("On a roll"), TEXT("Win 3 matches in a row"), 3, [](const FDominoPlayerStats& S) { return S.BestStreak; }, 100},
		{TEXT("streak_10"), TEXT("Unbeatable"), TEXT("Win 10 matches in a row"), 10, [](const FDominoPlayerStats& S) { return S.BestStreak; }, 400},
		{TEXT("regular_25"), TEXT("Regular"), TEXT("Play 25 matches"), 25, [](const FDominoPlayerStats& S) { return S.MatchesPlayed; }, 150},
		{TEXT("online_10"), TEXT("Club member"), TEXT("Play 10 online matches"), 10, [](const FDominoPlayerStats& S) { return S.OnlinePlayed; }, 150},
		{TEXT("closer_50"), TEXT("Steady hand"), TEXT("End 50 hands with your last tile"), 50, [](const FDominoPlayerStats& S) { return S.DominoCloses; }, 300},
		{TEXT("blitz_win"), TEXT("Quick hands"), TEXT("Win a blitz match"), 1, [](const FDominoPlayerStats& S) { return S.BlitzWins; }, 75},
		{TEXT("legend"), TEXT("Legend"), TEXT("Beat the computer at level 7"), 1, [](const FDominoPlayerStats& S) { return S.LevelWins[FDominoPlayerStats::LevelCount - 1]; }, 500},
	};

	bool ReadAchievementFlag(const FString& Key, const FString& Path)
	{
		bool bValue = false;
		if (GConfig && !Path.IsEmpty()) GConfig->GetBool(AchievementsSection, *Key, bValue, Path);
		return bValue;
	}

	void WriteAchievementFlag(const FString& Key, const FString& Path)
	{
		if (!GConfig || Path.IsEmpty()) return;
		GConfig->SetBool(AchievementsSection, *Key, true, Path);
		GConfig->Flush(false, Path);
	}
}

int32 DominoAchievements::Count()
{
	return UE_ARRAY_COUNT(AchievementCatalogue);
}

const FDominoAchievement& DominoAchievements::Get(int32 Index)
{
	return AchievementCatalogue[FMath::Clamp(Index, 0, Count() - 1)];
}

int32 DominoAchievements::FindByKey(const FString& Key)
{
	for (int32 Index = 0; Index < Count(); ++Index)
		if (Key == AchievementCatalogue[Index].Key) return Index;
	return INDEX_NONE;
}

int32 DominoAchievements::ProgressOf(int32 Index, const FDominoPlayerStats& Stats)
{
	const FDominoAchievement& Badge = Get(Index);
	return FMath::Clamp(Badge.Progress(Stats), 0, Badge.Target);
}

bool DominoAchievements::IsUnlocked(int32 Index, const FString& Path)
{
	return ReadAchievementFlag(Get(Index).Key, Path);
}

TArray<int32> DominoAchievements::UnlockReached(const FDominoPlayerStats& Stats, const FString& Path)
{
	TArray<int32> Newly;
	for (int32 Index = 0; Index < Count(); ++Index)
	{
		if (ProgressOf(Index, Stats) < Get(Index).Target || IsUnlocked(Index, Path)) continue;
		WriteAchievementFlag(Get(Index).Key, Path);
		Newly.Add(Index);
	}
	return Newly;
}
