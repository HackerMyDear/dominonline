#include "DominoDailyPuzzle.h"
#include "Math/RandomStream.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* PuzzleSection = TEXT("Dominonline.Puzzle");

	bool Fits(const FDominoTile& Tile, int32 End) { return Tile.Left == End || Tile.Right == End; }
	int32 OtherPip(const FDominoTile& Tile, int32 End) { return Tile.Left == End ? Tile.Right : Tile.Left; }

	/** One attempt: walk outward from a double, taking a random fitting tile on a random end each step. */
	bool TryBuild(FRandomStream& Random, FDominoPuzzleState& Out)
	{
		const int32 Double = Random.RandRange(0, 6);
		Out = FDominoPuzzleState();
		Out.LeftEnd = Out.RightEnd = Double;
		TArray<FDominoTile> Used = {FDominoTile(Double, Double)};
		int32 Left = Double, Right = Double;
		for (int32 Step = 0; Step < DominoDailyPuzzle::HandSize; ++Step)
		{
			const bool bLeftFirst = Random.RandRange(0, 1) == 0;
			bool bPlaced = false;
			for (int32 Try = 0; Try < 2 && !bPlaced; ++Try)
			{
				const bool bLeft = Try == 0 ? bLeftFirst : !bLeftFirst;
				int32& End = bLeft ? Left : Right;
				TArray<FDominoTile> Candidates;
				for (int32 A = 0; A <= 6; ++A)
					for (int32 B = A; B <= 6; ++B)
					{
						const FDominoTile Tile(A, B);
						if (Fits(Tile, End) && !Used.Contains(Tile)) Candidates.Add(Tile);
					}
				if (Candidates.IsEmpty()) continue;
				const FDominoTile Chosen = Candidates[Random.RandRange(0, Candidates.Num() - 1)];
				Used.Add(Chosen);
				Out.Hand.Add(Chosen);
				End = OtherPip(Chosen, End);
				bPlaced = true;
			}
			if (!bPlaced) return false;
		}
		// Shuffle so the hand order does not reveal the solution.
		for (int32 Index = Out.Hand.Num() - 1; Index > 0; --Index) Out.Hand.Swap(Index, Random.RandRange(0, Index));
		return true;
	}
}

int32 DominoDailyPuzzle::SeedForDate(int32 Year, int32 Month, int32 Day)
{
	return Year * 10000 + Month * 100 + Day;
}

FDominoPuzzleState DominoDailyPuzzle::Generate(int32 Seed)
{
	FRandomStream Random(Seed);
	FDominoPuzzleState Best;
	for (int32 Attempt = 0; Attempt < 64; ++Attempt)
	{
		FDominoPuzzleState Candidate;
		if (!TryBuild(Random, Candidate)) continue;
		Best = Candidate;
		// A good puzzle can be lost: some order of play strands tiles.
		if (CanReachDeadEnd(Candidate)) return Candidate;
	}
	return Best;
}

bool DominoDailyPuzzle::CanPlay(const FDominoPuzzleState& State, int32 HandIndex, bool bLeftEnd)
{
	return State.Hand.IsValidIndex(HandIndex) && Fits(State.Hand[HandIndex], bLeftEnd ? State.LeftEnd : State.RightEnd);
}

bool DominoDailyPuzzle::Play(FDominoPuzzleState& State, int32 HandIndex, bool bLeftEnd)
{
	if (!CanPlay(State, HandIndex, bLeftEnd)) return false;
	int32& End = bLeftEnd ? State.LeftEnd : State.RightEnd;
	End = OtherPip(State.Hand[HandIndex], End);
	State.Hand.RemoveAt(HandIndex);
	++State.MovesMade;
	return true;
}

bool DominoDailyPuzzle::IsSolvable(const FDominoPuzzleState& State)
{
	if (State.IsSolved()) return true;
	for (int32 Index = 0; Index < State.Hand.Num(); ++Index)
		for (const bool bLeft : {true, false})
		{
			FDominoPuzzleState Next = State;
			if (Play(Next, Index, bLeft) && IsSolvable(Next)) return true;
		}
	return false;
}

bool DominoDailyPuzzle::IsStuck(const FDominoPuzzleState& State)
{
	if (State.IsSolved()) return false;
	for (int32 Index = 0; Index < State.Hand.Num(); ++Index)
		if (CanPlay(State, Index, true) || CanPlay(State, Index, false)) return false;
	return true;
}

bool DominoDailyPuzzle::CanReachDeadEnd(const FDominoPuzzleState& State)
{
	if (State.IsSolved()) return false;
	if (IsStuck(State)) return true;
	for (int32 Index = 0; Index < State.Hand.Num(); ++Index)
		for (const bool bLeft : {true, false})
		{
			FDominoPuzzleState Next = State;
			if (Play(Next, Index, bLeft) && CanReachDeadEnd(Next)) return true;
		}
	return false;
}

int32 DominoDailyPuzzle::RecordSolved(const FString& DayKey, const FString& PreviousDayKey, const FString& Path)
{
	if (!GConfig || Path.IsEmpty() || DayKey.IsEmpty()) return 0;
	if (IsSolvedOn(DayKey, Path)) return LoadStreak(DayKey, PreviousDayKey, Path);
	const int32 Streak = LoadStreak(PreviousDayKey, FString(), Path) + 1;
	GConfig->SetString(PuzzleSection, TEXT("LastSolvedDay"), *DayKey, Path);
	GConfig->SetInt(PuzzleSection, TEXT("Streak"), Streak, Path);
	GConfig->Flush(false, Path);
	return Streak;
}

bool DominoDailyPuzzle::IsSolvedOn(const FString& DayKey, const FString& Path)
{
	FString Last;
	return GConfig && !Path.IsEmpty() && GConfig->GetString(PuzzleSection, TEXT("LastSolvedDay"), Last, Path) && Last == DayKey;
}

int32 DominoDailyPuzzle::LoadStreak(const FString& DayKey, const FString& PreviousDayKey, const FString& Path)
{
	// A streak is alive while the last solve was on DayKey (or, when given, the day before it).
	FString Last;
	int32 Streak = 0;
	if (!GConfig || Path.IsEmpty() || !GConfig->GetString(PuzzleSection, TEXT("LastSolvedDay"), Last, Path)) return 0;
	if (Last != DayKey && (PreviousDayKey.IsEmpty() || Last != PreviousDayKey)) return 0;
	GConfig->GetInt(PuzzleSection, TEXT("Streak"), Streak, Path);
	return FMath::Max(0, Streak);
}
