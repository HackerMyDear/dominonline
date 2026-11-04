#include "DominoDailyTasks.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* DailyTasksSection = TEXT("Dominonline.DailyTasks");

	// Keys match public.daily_task_definitions.
	struct FDailyTaskSpec { const TCHAR* Key; const TCHAR* Description; int32 FDominoPlayerStats::* Counter; };
	const FDailyTaskSpec DailyTaskSpecs[] = {
		{TEXT("play_matches"), TEXT("Play %d matches"), &FDominoPlayerStats::MatchesPlayed},
		{TEXT("win_match"), TEXT("Win %d match"), &FDominoPlayerStats::MatchesWon},
		{TEXT("win_hands"), TEXT("Win %d hands"), &FDominoPlayerStats::HandsWon},
		{TEXT("close_hands"), TEXT("End %d hands with your last tile"), &FDominoPlayerStats::DominoCloses},
		{TEXT("fish"), TEXT("Win %d blocked hand"), &FDominoPlayerStats::BlockedWins},
		{TEXT("play_online"), TEXT("Play %d online match"), &FDominoPlayerStats::OnlinePlayed},
	};

	const FDailyTaskSpec* FindDailyTask(const FString& Key)
	{
		for (const FDailyTaskSpec& Task : DailyTaskSpecs) if (Key == Task.Key) return &Task;
		return nullptr;
	}
}

int32 DominoDailyTasks::Counter(const FString& Key, const FDominoPlayerStats& Stats)
{
	const FDailyTaskSpec* Task = FindDailyTask(Key);
	return Task ? Stats.*Task->Counter : INDEX_NONE;
}

const TCHAR* DominoDailyTasks::Description(const FString& Key)
{
	const FDailyTaskSpec* Task = FindDailyTask(Key);
	return Task ? Task->Description : TEXT("");
}

void DominoDailyTasks::RememberBaseline(const FString& Day, const TArray<FString>& Keys, const FDominoPlayerStats& Stats, const FString& Path)
{
	if (!GConfig || Path.IsEmpty() || Day.IsEmpty()) return;
	FString StoredDay;
	GConfig->GetString(DailyTasksSection, TEXT("Day"), StoredDay, Path);
	if (StoredDay != Day)
	{
		GConfig->EmptySection(DailyTasksSection, Path);
		GConfig->SetString(DailyTasksSection, TEXT("Day"), *Day, Path);
	}
	for (const FString& Key : Keys)
	{
		const int32 Value = Counter(Key, Stats);
		int32 Existing = 0;
		if (Value == INDEX_NONE || GConfig->GetInt(DailyTasksSection, *Key, Existing, Path)) continue;
		GConfig->SetInt(DailyTasksSection, *Key, Value, Path);
	}
	GConfig->Flush(false, Path);
}

int32 DominoDailyTasks::Progress(const FString& Day, const FString& Key, const FDominoPlayerStats& Stats, const FString& Path)
{
	if (!GConfig || Path.IsEmpty()) return 0;
	FString StoredDay;
	int32 Baseline = 0;
	const int32 Value = Counter(Key, Stats);
	if (Value == INDEX_NONE || !GConfig->GetString(DailyTasksSection, TEXT("Day"), StoredDay, Path) || StoredDay != Day
		|| !GConfig->GetInt(DailyTasksSection, *Key, Baseline, Path)) return 0;
	return FMath::Max(0, Value - Baseline);
}
