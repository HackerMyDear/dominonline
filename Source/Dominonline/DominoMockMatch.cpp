#include "DominoMockMatch.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	TSharedPtr<FJsonValue> NumberValue(int32 Number)
	{
		return MakeShared<FJsonValueNumber>(static_cast<double>(Number));
	}

	TArray<TSharedPtr<FJsonValue>> NumberArray(const TArray<int32>& Values)
	{
		TArray<TSharedPtr<FJsonValue>> Result;
		for (int32 Value : Values) Result.Add(NumberValue(Value));
		return Result;
	}

	TArray<TSharedPtr<FJsonValue>> BoolArray(const TArray<bool>& Values)
	{
		TArray<TSharedPtr<FJsonValue>> Result;
		for (bool Value : Values) Result.Add(MakeShared<FJsonValueBoolean>(Value));
		return Result;
	}

	TArray<TSharedPtr<FJsonValue>> ResolvedScoreSummaries()
	{
		const int32 Pips[4] = {0, 1, 2, 3};
		TArray<TSharedPtr<FJsonValue>> Result;
		for (int32 Seat = 0; Seat < 4; ++Seat)
		{
			TSharedRef<FJsonObject> Player = MakeShared<FJsonObject>();
			Player->SetNumberField(TEXT("seat"), Seat);
			Player->SetNumberField(TEXT("points"), Pips[Seat]);
			Player->SetNumberField(TEXT("pips"), Pips[Seat]);
			Result.Add(MakeShared<FJsonValueObject>(Player));
		}
		return Result;
	}

	void SetNull(TSharedRef<FJsonObject> Object, const TCHAR* Key)
	{
		Object->SetField(Key, MakeShared<FJsonValueNull>());
	}

	FString SerializeObject(const TSharedRef<FJsonObject>& Object)
	{
		FString Json;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
		FJsonSerializer::Serialize(Object, Writer);
		return Json;
	}
}

bool FDominoMockMatch::Reset()
{
	Version = 1;
	CurrentTurn = 0;
	Round = 1;
	Step = 0;
	TeamAScore = 0;
	TeamBScore = 0;
	bOpening = true;
	Status = TEXT("playing");
	HandCounts = {7, 7, 7, 7};
	Board.Reset();
	LastRound.Reset();
	PrivateHand = NumberArray({0, 9, 17, 25, 33, 41, 48});
	return true;
}

int32 FDominoMockMatch::GetTeamForSeat(int32 Seat) const
{
	return Seat >= 0 && Seat < 4 ? Seat % 2 : INDEX_NONE;
}

int64 FDominoMockMatch::ServerTimeMillis()
{
	return FDateTime::UtcNow().ToUnixTimestamp() * 1000;
}

TSharedRef<FJsonObject> FDominoMockMatch::MakePublicState() const
{
	TSharedRef<FJsonObject> Public = MakeShared<FJsonObject>();
	Public->SetStringField(TEXT("id"), MatchId);
	Public->SetNumberField(TEXT("version"), static_cast<double>(Version));
	Public->SetStringField(TEXT("status"), Status);
	Public->SetNumberField(TEXT("ownerSeat"), 0);

	TArray<TSharedPtr<FJsonValue>> Players;
	for (int32 Seat = 0; Seat < 4; ++Seat)
	{
		TSharedRef<FJsonObject> Player = MakeShared<FJsonObject>();
		Player->SetNumberField(TEXT("seat"), Seat);
		Player->SetBoolField(TEXT("ready"), true);
		Players.Add(MakeShared<FJsonValueObject>(Player));
	}
	Public->SetArrayField(TEXT("players"), Players);
	Public->SetArrayField(TEXT("board"), Board);
	if (Board.IsEmpty()) SetNull(Public, TEXT("ends"));
	else Public->SetArrayField(TEXT("ends"), NumberArray({0, 0}));
	Public->SetArrayField(TEXT("handCounts"), NumberArray(HandCounts));
	if (CurrentTurn == INDEX_NONE) SetNull(Public, TEXT("turn"));
	else Public->SetNumberField(TEXT("turn"), CurrentTurn);
	Public->SetNumberField(TEXT("deadline"), static_cast<double>(ServerTimeMillis() + 30000));
	if (bOpening)
	{
		Public->SetNumberField(TEXT("requiredDouble"), Round == 1 ? 0 : 6);
	}
	else
	{
		SetNull(Public, TEXT("requiredDouble"));
	}
	Public->SetBoolField(TEXT("opening"), bOpening);
	Public->SetArrayField(TEXT("setScores"), NumberArray({TeamAScore, TeamBScore}));
	Public->SetArrayField(TEXT("matchWins"), NumberArray({0, 0}));
	Public->SetNumberField(TEXT("target"), 6);
	Public->SetNumberField(TEXT("round"), Round);
	if (LastRound.IsValid()) Public->SetObjectField(TEXT("lastRound"), LastRound);
	else SetNull(Public, TEXT("lastRound"));
	if (Status == TEXT("round_completed")) Public->SetArrayField(TEXT("continued"), BoolArray({false, false, false, false}));
	else SetNull(Public, TEXT("continued"));
	SetNull(Public, TEXT("winner"));
	SetNull(Public, TEXT("completedAt"));
	SetNull(Public, TEXT("vote"));
	SetNull(Public, TEXT("voteDeadline"));
	return Public;
}

FString FDominoMockMatch::MakeSnapshotOfType(const FString& Type) const
{
	TSharedRef<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetObjectField(TEXT("public"), MakePublicState());
	Payload->SetNumberField(TEXT("seat"), 0);
	Payload->SetArrayField(TEXT("hand"), PrivateHand);

	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("v"), 1);
	Root->SetStringField(TEXT("type"), Type);
	Root->SetStringField(TEXT("matchId"), MatchId);
	Root->SetNumberField(TEXT("stateVersion"), static_cast<double>(Version));
	Root->SetNumberField(TEXT("serverTime"), static_cast<double>(ServerTimeMillis()));
	Root->SetObjectField(TEXT("payload"), Payload);
	return SerializeObject(Root);
}

FString FDominoMockMatch::BuildSnapshot() const
{
	return MakeSnapshotOfType(TEXT("snapshot"));
}

FString FDominoMockMatch::MakeEvent(const FString& MoveId, const TSharedRef<FJsonObject>& Patch)
{
	++Version;
	Patch->SetNumberField(TEXT("version"), static_cast<double>(Version));
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("v"), 1);
	Root->SetStringField(TEXT("type"), TEXT("event"));
	Root->SetStringField(TEXT("matchId"), MatchId);
	Root->SetNumberField(TEXT("stateVersion"), static_cast<double>(Version));
	Root->SetStringField(TEXT("moveId"), MoveId);
	Root->SetNumberField(TEXT("serverTime"), static_cast<double>(ServerTimeMillis()));
	Root->SetObjectField(TEXT("patch"), Patch);
	return SerializeObject(Root);
}

bool FDominoMockMatch::AdvanceLegalMove(FString& OutFrame)
{
	OutFrame.Reset();
	if (Step != 0 || Status != TEXT("playing") || CurrentTurn != 0) return false;
	++Step;
	CurrentTurn = 1;
	bOpening = false;
	HandCounts[0] = 6;
	PrivateHand.RemoveAt(0);
	TSharedRef<FJsonObject> Placement = MakeShared<FJsonObject>();
	Placement->SetNumberField(TEXT("id"), 0);
	Placement->SetNumberField(TEXT("left"), 0);
	Placement->SetNumberField(TEXT("right"), 0);
	Placement->SetStringField(TEXT("side"), TEXT("right"));
	Placement->SetNumberField(TEXT("sequence"), 0);
	Board.Add(MakeShared<FJsonValueObject>(Placement));

	TSharedRef<FJsonObject> Patch = MakeShared<FJsonObject>();
	Patch->SetObjectField(TEXT("placement"), Placement);
	Patch->SetArrayField(TEXT("ends"), NumberArray({0, 0}));
	Patch->SetArrayField(TEXT("handCounts"), NumberArray(HandCounts));
	Patch->SetNumberField(TEXT("turn"), CurrentTurn);
	Patch->SetNumberField(TEXT("deadline"), static_cast<double>(ServerTimeMillis() + 30000));
	Patch->SetBoolField(TEXT("opening"), false);
	SetNull(Patch, TEXT("requiredDouble"));
	OutFrame = MakeEvent(TEXT("mock_move_0001"), Patch);
	return true;
}

bool FDominoMockMatch::AdvancePass(FString& OutFrame)
{
	OutFrame.Reset();
	if (Step != 1 || Status != TEXT("playing") || CurrentTurn != 1) return false;
	++Step;
	CurrentTurn = 2;
	TSharedRef<FJsonObject> Patch = MakeShared<FJsonObject>();
	Patch->SetNumberField(TEXT("turn"), CurrentTurn);
	Patch->SetNumberField(TEXT("deadline"), static_cast<double>(ServerTimeMillis() + 30000));
	// Protocol v1 has no public pass marker. A pass is represented by this turn/timer patch.
	OutFrame = MakeEvent(TEXT("mock_pass_0002"), Patch);
	return true;
}

bool FDominoMockMatch::CompleteRound(FString& OutFrame)
{
	OutFrame.Reset();
	if (Step != 2 || Status != TEXT("playing") || CurrentTurn != 2) return false;
	++Step;
	Status = TEXT("round_completed");
	CurrentTurn = INDEX_NONE;
	TeamAScore = 1;
	LastRound = MakeShared<FJsonObject>();
	LastRound->SetStringField(TEXT("kind"), TEXT("normal"));
	LastRound->SetNumberField(TEXT("winner"), 0);
	LastRound->SetNumberField(TEXT("award"), 1);
	LastRound->SetNumberField(TEXT("base"), 1);
	LastRound->SetNumberField(TEXT("carry"), 0);
	LastRound->SetNumberField(TEXT("actor"), 0);
	LastRound->SetArrayField(TEXT("setScores"), NumberArray({TeamAScore, TeamBScore}));
	LastRound->SetNumberField(TEXT("round"), Round);
	// The fixture models the secure public contract: score summaries only, never raw hands.
	LastRound->SetArrayField(TEXT("players"), ResolvedScoreSummaries());
	TSharedRef<FJsonObject> Patch = MakeShared<FJsonObject>();
	Patch->SetStringField(TEXT("status"), Status);
	SetNull(Patch, TEXT("turn"));
	Patch->SetNumberField(TEXT("deadline"), static_cast<double>(ServerTimeMillis() + 30000));
	Patch->SetArrayField(TEXT("setScores"), NumberArray({TeamAScore, TeamBScore}));
	Patch->SetObjectField(TEXT("lastRound"), LastRound.ToSharedRef());
	Patch->SetArrayField(TEXT("continued"), BoolArray({false, false, false, false}));
	OutFrame = MakeEvent(TEXT("mock_round_0003"), Patch);
	return true;
}

bool FDominoMockMatch::StartNextRound(FString& OutEvent, FString& OutPrivateSnapshot)
{
	OutEvent.Reset();
	OutPrivateSnapshot.Reset();
	if (Step != 3 || Status != TEXT("round_completed")) return false;
	++Step;
	Status = TEXT("playing");
	++Round;
	CurrentTurn = 0;
	bOpening = true;
	HandCounts = {7, 7, 7, 7};
	Board.Reset();
	LastRound.Reset();
	PrivateHand = NumberArray({1, 10, 18, 26, 34, 41, 48});
	TSharedRef<FJsonObject> Patch = MakeShared<FJsonObject>();
	Patch->SetStringField(TEXT("status"), Status);
	Patch->SetNumberField(TEXT("turn"), CurrentTurn);
	Patch->SetNumberField(TEXT("deadline"), static_cast<double>(ServerTimeMillis() + 30000));
	Patch->SetNumberField(TEXT("round"), Round);
	Patch->SetArrayField(TEXT("board"), Board);
	SetNull(Patch, TEXT("ends"));
	Patch->SetArrayField(TEXT("handCounts"), NumberArray(HandCounts));
	Patch->SetArrayField(TEXT("setScores"), NumberArray({TeamAScore, TeamBScore}));
	SetNull(Patch, TEXT("lastRound"));
	SetNull(Patch, TEXT("continued"));
	Patch->SetBoolField(TEXT("opening"), true);
	// The dealt hand contains [6|6] (canonical tile id 48), which is the
	// required opening double for this deterministic next-round fixture.
	Patch->SetNumberField(TEXT("requiredDouble"), 6);
	OutEvent = MakeEvent(TEXT("mock_next_0004"), Patch);
	OutPrivateSnapshot = MakeSnapshotOfType(TEXT("private_snapshot"));
	return true;
}
