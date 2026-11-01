#pragma once

#include "CoreMinimal.h"

/** Deterministic backend-v1 message fixture; it does not execute Domino rules. */
class DOMINONLINE_API FDominoMockMatch
{
public:
	bool Reset();
	FString BuildSnapshot() const;
	bool AdvanceLegalMove(FString& OutFrame);
	bool AdvancePass(FString& OutFrame);
	bool CompleteRound(FString& OutFrame);
	bool StartNextRound(FString& OutEvent, FString& OutPrivateSnapshot);
	int32 GetCurrentTurn() const { return CurrentTurn; }
	int32 GetRound() const { return Round; }
	int64 GetVersion() const { return Version; }
	int32 GetTeamForSeat(int32 Seat) const;

private:
	FString MatchId = TEXT("0123456789abcdef0123456789abcdef");
	FString Status = TEXT("playing");
	int64 Version = 1;
	int32 CurrentTurn = 0;
	int32 Round = 1;
	int32 Step = 0;
	int32 TeamAScore = 0;
	int32 TeamBScore = 0;
	bool bOpening = true;
	TArray<int32> HandCounts;
	TArray<TSharedPtr<FJsonValue>> Board;
	TSharedPtr<FJsonObject> LastRound;
	TArray<TSharedPtr<FJsonValue>> PrivateHand;

	TSharedRef<FJsonObject> MakePublicState() const;
	FString MakeSnapshotOfType(const FString& Type) const;
	FString MakeEvent(const FString& MoveId, const TSharedRef<FJsonObject>& Patch);
	static int64 ServerTimeMillis();
};
