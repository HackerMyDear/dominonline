#include "DominoTransportProtocol.h"
#include "DominoSeatCosmetics.h"
#include "DominoQuickReactionRules.h"
#include "DominonlineSocialTypes.h"

#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool IsLowerHex(const FString& Value, int32 Length)
	{
		if (Value.Len() != Length) return false;
		for (TCHAR C : Value)
		{
			if (!((C >= TEXT('0') && C <= TEXT('9')) || (C >= TEXT('a') && C <= TEXT('f')))) return false;
		}
		return true;
	}

	bool IsSafeCode(const FString& Value)
	{
		if (Value.IsEmpty() || Value.Len() > 80) return false;
		for (TCHAR C : Value)
		{
			if (!((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) ||
				(C >= TEXT('0') && C <= TEXT('9')) || C == TEXT('_') || C == TEXT('-'))) return false;
		}
		return true;
	}

	bool HasOnlyKeys(const TSharedPtr<FJsonObject>& Object, std::initializer_list<const TCHAR*> Allowed)
	{
		if (!Object.IsValid()) return false;
		for (const auto& Pair : Object->Values)
		{
			bool bFound = false;
			for (const TCHAR* Key : Allowed)
			{
				if (Pair.Key == Key) { bFound = true; break; }
			}
			if (!bFound) return false;
		}
		return true;
	}

	bool ReadInteger(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, int64& OutValue)
	{
		double Number = 0.0;
		if (!Object.IsValid() || !Object->TryGetNumberField(Key, Number) || !FMath::IsFinite(Number) ||
			FMath::FloorToDouble(Number) != Number || Number < 0.0 || Number > 9007199254740991.0) return false;
		OutValue = static_cast<int64>(Number);
		return true;
	}

	bool ReadNullableInteger(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, int64 MaxValue, int64& OutValue)
	{
		if (!Object.IsValid() || !Object->HasField(Key)) return false;
		if (Object->HasTypedField<EJson::Null>(Key)) { OutValue = INDEX_NONE; return true; }
		return ReadInteger(Object, Key, OutValue) && OutValue <= MaxValue;
	}

	bool ValidateNullableTime(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key)
	{
		int64 Value = INDEX_NONE;
		return ReadNullableInteger(Object, Key, 9007199254740991LL, Value);
	}

	bool ValidateNullableSeat(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key)
	{
		int64 Value = INDEX_NONE;
		return ReadNullableInteger(Object, Key, 3, Value);
	}

	bool ValidateNullableTeam(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key)
	{
		int64 Value = INDEX_NONE;
		return ReadNullableInteger(Object, Key, 1, Value);
	}

	bool ValidateIntArray(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, int32 Count, int64 MaxValue)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object.IsValid() || !Object->TryGetArrayField(Key, Values) || !Values || Values->Num() != Count) return false;
		for (const TSharedPtr<FJsonValue>& Value : *Values)
			if (!Value.IsValid() || Value->Type != EJson::Number || !FMath::IsFinite(Value->AsNumber()) ||
				FMath::FloorToDouble(Value->AsNumber()) != Value->AsNumber() || Value->AsNumber() < 0 || Value->AsNumber() > MaxValue) return false;
		return true;
	}

	bool TryGetObject(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, TSharedPtr<FJsonObject>& OutObject)
	{
		const TSharedPtr<FJsonObject>* Value = nullptr;
		if (!Object.IsValid() || !Object->TryGetObjectField(Key, Value) || !Value || !Value->IsValid()) return false;
		OutObject = *Value;
		return true;
	}

	bool ValidateTileArray(const TArray<TSharedPtr<FJsonValue>>* Values, int32 MinCount, int32 MaxCount)
	{
		if (!Values || Values->Num() < MinCount || Values->Num() > MaxCount) return false;
		TSet<int32> Seen;
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			if (!Value.IsValid() || Value->Type != EJson::Number) return false;
			const double Id = Value->AsNumber();
			if (!FMath::IsFinite(Id) || FMath::FloorToDouble(Id) != Id || Id < 0 || Id > 48 ||
				!DominoTransportProtocol::IsValidDominoId(static_cast<int64>(Id)) || Seen.Contains(static_cast<int32>(Id))) return false;
			Seen.Add(static_cast<int32>(Id));
		}
		return true;
	}

	bool ValidatePlacement(const TSharedPtr<FJsonObject>& Placement)
	{
		if (!HasOnlyKeys(Placement, {TEXT("id"), TEXT("left"), TEXT("right"), TEXT("side"), TEXT("sequence")})) return false;
		int64 Id = 0, Left = 0, Right = 0, Sequence = 0;
		FString Side;
		return ReadInteger(Placement, TEXT("id"), Id) && DominoTransportProtocol::IsValidDominoId(Id) &&
			ReadInteger(Placement, TEXT("left"), Left) && Left >= 0 && Left <= 6 &&
			ReadInteger(Placement, TEXT("right"), Right) && Right >= 0 && Right <= 6 &&
			FMath::Min(Left, Right) * 7 + FMath::Max(Left, Right) == Id &&
			ReadInteger(Placement, TEXT("sequence"), Sequence) && Sequence < 28 &&
			Placement->TryGetStringField(TEXT("side"), Side) && (Side == TEXT("left") || Side == TEXT("right"));
	}

	bool ValidateBoard(const TArray<TSharedPtr<FJsonValue>>* Board)
	{
		if (!Board || Board->Num() > 28) return false;
		TSet<int32> TileIds;
		TSet<int32> Sequences;
		int32 PreviousRight = INDEX_NONE;
		for (int32 Index = 0; Index < Board->Num(); ++Index)
		{
			const TSharedPtr<FJsonObject> Tile = (*Board)[Index].IsValid() ? (*Board)[Index]->AsObject() : nullptr;
			if (!Tile.IsValid() || !ValidatePlacement(Tile)) return false;
			const int32 Id = static_cast<int32>(Tile->GetNumberField(TEXT("id")));
			const int32 Left = static_cast<int32>(Tile->GetNumberField(TEXT("left")));
			const int32 Right = static_cast<int32>(Tile->GetNumberField(TEXT("right")));
			const int32 Sequence = static_cast<int32>(Tile->GetNumberField(TEXT("sequence")));
			if (TileIds.Contains(Id) || Sequences.Contains(Sequence) || (Index > 0 && PreviousRight != Left)) return false;
			TileIds.Add(Id);
			Sequences.Add(Sequence);
			PreviousRight = Right;
		}
		return true;
	}

	bool ValidatePlayers(const TSharedPtr<FJsonObject>& Public)
	{
		const TArray<TSharedPtr<FJsonValue>>* Players = nullptr;
		if (!Public.IsValid() || !Public->TryGetArrayField(TEXT("players"), Players) || !Players || Players->IsEmpty() || Players->Num() > 4) return false;
		bool AssignedSeats[4] = {false, false, false, false};
		for (const TSharedPtr<FJsonValue>& PlayerValue : *Players)
		{
			const TSharedPtr<FJsonObject> Player = PlayerValue.IsValid() ? PlayerValue->AsObject() : nullptr;
			if (!HasOnlyKeys(Player, {TEXT("seat"), TEXT("ready"), TEXT("displayName"), TEXT("tableProps")}) || !Player->HasField(TEXT("seat")) ||
				!Player->HasTypedField<EJson::Boolean>(TEXT("ready"))) return false;
			FDominoTablePropLoadout TableProps;
			if (!DominoTransportProtocol::ReadTableProps(Player, TableProps)) return false;
			if(Player->HasField(TEXT("displayName")))
			{
				FString Name;if(!Player->TryGetStringField(TEXT("displayName"),Name)||Name.IsEmpty()||Name.Len()>32)return false;
				for(TCHAR C:Name)if(C<32||C==127)return false;
			}
			if (Player->HasTypedField<EJson::Null>(TEXT("seat"))) continue;
			int64 Seat = INDEX_NONE;
			if (!ReadInteger(Player, TEXT("seat"), Seat) || Seat > 3 || AssignedSeats[Seat]) return false;
			AssignedSeats[Seat] = true;
		}
		return true;
	}

	bool ValidateEnds(const TSharedPtr<FJsonObject>& Public, const TArray<TSharedPtr<FJsonValue>>* Board)
	{
		if (!Public.IsValid() || !Public->HasField(TEXT("ends"))) return false;
		if (Public->HasTypedField<EJson::Null>(TEXT("ends"))) return Board && Board->IsEmpty();
		const TArray<TSharedPtr<FJsonValue>>* Ends = nullptr;
		if (!Public->TryGetArrayField(TEXT("ends"), Ends) || !Ends || Ends->Num() != 2 || !Board || Board->IsEmpty()) return false;
		for (const TSharedPtr<FJsonValue>& End : *Ends)
			if (!End.IsValid() || End->Type != EJson::Number || !FMath::IsFinite(End->AsNumber()) ||
				FMath::FloorToDouble(End->AsNumber()) != End->AsNumber() || End->AsNumber() < 0 || End->AsNumber() > 6) return false;
		const TSharedPtr<FJsonObject> First = (*Board)[0]->AsObject();
		const TSharedPtr<FJsonObject> Last = (*Board)[Board->Num() - 1]->AsObject();
		return (*Ends)[0]->AsNumber() == First->GetNumberField(TEXT("left")) &&
			(*Ends)[1]->AsNumber() == Last->GetNumberField(TEXT("right"));
	}

	bool ValidateNullableBoolArray(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, int32 Count)
	{
		if (!Object.IsValid() || !Object->HasField(Key)) return false;
		if (Object->HasTypedField<EJson::Null>(Key)) return true;
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object->TryGetArrayField(Key, Values) || !Values || Values->Num() != Count) return false;
		for (const TSharedPtr<FJsonValue>& Value : *Values)
			if (!Value.IsValid() || Value->Type != EJson::Boolean) return false;
		return true;
	}

	bool ValidateVoteArray(const TSharedPtr<FJsonObject>& Object)
	{
		if (!Object.IsValid() || !Object->HasField(TEXT("vote"))) return false;
		if (Object->HasTypedField<EJson::Null>(TEXT("vote"))) return true;
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object->TryGetArrayField(TEXT("vote"), Values) || !Values || Values->Num() != 4) return false;
		for (const TSharedPtr<FJsonValue>& Value : *Values)
			if (!Value.IsValid() || (Value->Type != EJson::Boolean && Value->Type != EJson::Null)) return false;
		return true;
	}

	bool ValidateLastRound(const TSharedPtr<FJsonObject>& Object)
	{
		if (!Object.IsValid() || !Object->HasField(TEXT("lastRound"))) return false;
		if (Object->HasTypedField<EJson::Null>(TEXT("lastRound"))) return true;
		TSharedPtr<FJsonObject> Round;
		if (!TryGetObject(Object, TEXT("lastRound"), Round) ||
			!HasOnlyKeys(Round, {TEXT("kind"), TEXT("winner"), TEXT("award"), TEXT("base"), TEXT("carry"), TEXT("actor"), TEXT("setScores"), TEXT("round"), TEXT("initial13"), TEXT("players"), TEXT("carryIn")})) return false;
		FString Kind;
		int64 Value = 0;
		if (!Round->TryGetStringField(TEXT("kind"), Kind) || !(Kind == TEXT("normal") || Kind == TEXT("locked") || Kind == TEXT("tie")) ||
			!ReadNullableInteger(Round, TEXT("winner"), 1, Value) ||
			!ReadInteger(Round, TEXT("award"), Value) || !ReadInteger(Round, TEXT("base"), Value) ||
			!ReadInteger(Round, TEXT("carry"), Value) || !ReadInteger(Round, TEXT("actor"), Value) || Value > 3 ||
			!ValidateIntArray(Round, TEXT("setScores"), 2, 9007199254740991LL) ||
			!ReadInteger(Round, TEXT("round"), Value)) return false;
		if(Round->HasField(TEXT("carryIn"))&&(!ReadInteger(Round,TEXT("carryIn"),Value)||Value>MAX_int32))return false;
		if(Round->HasField(TEXT("initial13")))
		{
			TSharedPtr<FJsonObject> G;
			if(!TryGetObject(Round,TEXT("initial13"),G)||!HasOnlyKeys(G,{TEXT("active"),TEXT("committed"),TEXT("phantomTeam"),TEXT("points"),TEXT("hands"),TEXT("officialAward"),TEXT("wasInitial"),TEXT("reason")}))return false;
			for(const TCHAR* Key:{TEXT("active"),TEXT("committed"),TEXT("wasInitial")})if(!G->HasTypedField<EJson::Boolean>(Key))return false;
			if(!ReadNullableInteger(G,TEXT("phantomTeam"),1,Value)||!ReadInteger(G,TEXT("points"),Value)||Value>MAX_int32||
				!ReadInteger(G,TEXT("hands"),Value)||Value>2||!ReadInteger(G,TEXT("officialAward"),Value)||Value>MAX_int32)return false;
			FString Reason;if(!G->TryGetStringField(TEXT("reason"),Reason)||Reason.Len()>64)return false;
		}
		if(Round->HasField(TEXT("players")))
		{
			const TArray<TSharedPtr<FJsonValue>>* Players=nullptr;
			if(!Round->TryGetArrayField(TEXT("players"),Players)||!Players||Players->Num()!=4)return false;
			bool Seats[4]={false,false,false,false};
			for(const auto& PlayerValue:*Players)
			{
				// A resolved round is a public score summary only. Raw tiles are never
				// public protocol data, including after a hand finishes.
				const auto Player=PlayerValue.IsValid()?PlayerValue->AsObject():nullptr;
				int64 Seat=INDEX_NONE,Points=0,Pips=0;
				if(!HasOnlyKeys(Player,{TEXT("seat"),TEXT("points"),TEXT("pips")})||
					!ReadInteger(Player,TEXT("seat"),Seat)||Seat>3||Seats[Seat]||
					!ReadInteger(Player,TEXT("points"),Points)||Points>84||
					!ReadInteger(Player,TEXT("pips"),Pips)||Pips>84||
					(Points!=Pips&&!(Pips==0&&Points==10)))return false;
				Seats[Seat]=true;
			}
		}
		return true;
	}

	bool ValidateNullablePipPair(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key)
	{
		if (!Object.IsValid() || !Object->HasField(Key)) return false;
		if (Object->HasTypedField<EJson::Null>(Key)) return true;
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object->TryGetArrayField(Key, Values) || !Values || Values->Num() != 2) return false;
		for (const TSharedPtr<FJsonValue>& Value : *Values)
			if (!Value.IsValid() || Value->Type != EJson::Number || !FMath::IsFinite(Value->AsNumber()) ||
				FMath::FloorToDouble(Value->AsNumber()) != Value->AsNumber() || Value->AsNumber() < 0 || Value->AsNumber() > 6) return false;
		return true;
	}

	bool ValidateRoomMode(const TSharedPtr<FJsonObject>& Object)
	{
		if (Object->HasField(TEXT("chaos")) && !Object->HasTypedField<EJson::Boolean>(TEXT("chaos"))) return false;
		if (Object->HasField(TEXT("chaosRule")) && !Object->HasTypedField<EJson::Null>(TEXT("chaosRule")))
		{
			FString Rule;
			if (!Object->TryGetStringField(TEXT("chaosRule"), Rule) ||
				(Rule != TEXT("double_stakes") && Rule != TEXT("blitz") && Rule != TEXT("big_bonus"))) return false;
		}
		FString Mode;
		if (Object->HasField(TEXT("mode")) &&
			(!Object->TryGetStringField(TEXT("mode"), Mode) || Mode != TEXT("friends_vs_bots"))) return false;
		if (!Object->HasField(TEXT("bot_seats"))) return true;
		const TArray<TSharedPtr<FJsonValue>>* Seats = nullptr;
		if (!Object->TryGetArrayField(TEXT("bot_seats"), Seats) || !Seats || Seats->Num() > 3) return false;
		TSet<int32> Seen;
		for (const auto& Seat : *Seats)
		{
			double Number = 0;
			if (!Seat || !Seat->TryGetNumber(Number) || Number < 0 || Number > 3 || Number != FMath::FloorToDouble(Number)
				|| Seen.Contains(int32(Number))) return false;
			Seen.Add(int32(Number));
		}
		return true;
	}

	bool ValidatePatch(const TSharedPtr<FJsonObject>& Patch, int64 EventVersion)
	{
		if (!Patch.IsValid() || Patch->Values.IsEmpty() || !HasOnlyKeys(Patch, {
			TEXT("version"), TEXT("status"), TEXT("ownerSeat"), TEXT("players"), TEXT("board"), TEXT("ends"),
			TEXT("handCounts"), TEXT("turn"), TEXT("deadline"), TEXT("requiredDouble"), TEXT("opening"),
			TEXT("setScores"), TEXT("matchWins"), TEXT("target"), TEXT("round"), TEXT("lastRound"),
			TEXT("continued"), TEXT("winner"), TEXT("completedAt"), TEXT("vote"), TEXT("voteDeadline"), TEXT("placement"),
			TEXT("mode"), TEXT("bot_seats"), TEXT("chaos"), TEXT("chaosRule")}) || !ValidateRoomMode(Patch)) return false;
		int64 Version = 0;
		if (!ReadInteger(Patch, TEXT("version"), Version) || Version != EventVersion) return false;
		if (Patch->HasField(TEXT("status")))
		{
			FString Status;
			if (!Patch->TryGetStringField(TEXT("status"), Status) ||
				!(Status == TEXT("waiting") || Status == TEXT("lobby_ready") || Status == TEXT("dealing") || Status == TEXT("playing") ||
					Status == TEXT("round_completed") || Status == TEXT("starting_next_round") || Status == TEXT("extension_vote") ||
					Status == TEXT("completed") || Status == TEXT("abandoned"))) return false;
		}
		if (Patch->HasField(TEXT("ownerSeat")) && !ValidateNullableSeat(Patch, TEXT("ownerSeat"))) return false;
		if (Patch->HasField(TEXT("players")))
		{
			TSharedPtr<FJsonObject> Wrapper = MakeShared<FJsonObject>();
			Wrapper->SetField(TEXT("players"), Patch->Values[TEXT("players")]);
			if (!ValidatePlayers(Wrapper)) return false;
		}
		if (Patch->HasField(TEXT("board")))
		{
			const TArray<TSharedPtr<FJsonValue>>* Board = nullptr;
			if (!Patch->TryGetArrayField(TEXT("board"), Board) || !ValidateBoard(Board) || Patch->HasField(TEXT("placement"))) return false;
		}
		if (Patch->HasField(TEXT("ends")) && !ValidateNullablePipPair(Patch, TEXT("ends"))) return false;
		if (Patch->HasField(TEXT("handCounts")))
		{
			TSharedPtr<FJsonObject> Wrapper = MakeShared<FJsonObject>();
			Wrapper->SetField(TEXT("handCounts"), Patch->Values[TEXT("handCounts")]);
			if (!ValidateIntArray(Wrapper, TEXT("handCounts"), 4, 7)) return false;
		}
		if (Patch->HasField(TEXT("turn")) && !ValidateNullableSeat(Patch, TEXT("turn"))) return false;
		if (Patch->HasField(TEXT("deadline")) && !ValidateNullableTime(Patch, TEXT("deadline"))) return false;
		if (Patch->HasField(TEXT("requiredDouble")))
		{
			int64 DoubleId = INDEX_NONE;
			// Protocol v1 sends the required DOUBLE PIP, not a canonical tile ID.
			if (!ReadNullableInteger(Patch, TEXT("requiredDouble"), 6, DoubleId)) return false;
		}
		if (Patch->HasField(TEXT("opening")) && !Patch->HasTypedField<EJson::Boolean>(TEXT("opening"))) return false;
		for (const TCHAR* Key : {TEXT("setScores"), TEXT("matchWins")})
		{
			if (!Patch->HasField(Key)) continue;
			TSharedPtr<FJsonObject> Wrapper = MakeShared<FJsonObject>();
			Wrapper->SetField(Key, Patch->Values[Key]);
			if (!ValidateIntArray(Wrapper, Key, 2, 9007199254740991LL)) return false;
		}
		if (Patch->HasField(TEXT("target")))
		{
			int64 Target = 0;
			if (!ReadInteger(Patch, TEXT("target"), Target) || Target < 3 || Target > MAX_int32) return false;
		}
		if (Patch->HasField(TEXT("round")))
		{
			int64 Round = 0;
			if (!ReadInteger(Patch, TEXT("round"), Round)) return false;
		}
		if (Patch->HasField(TEXT("lastRound")))
		{
			TSharedPtr<FJsonObject> Wrapper = MakeShared<FJsonObject>();
			Wrapper->SetField(TEXT("lastRound"), Patch->Values[TEXT("lastRound")]);
			if (!ValidateLastRound(Wrapper)) return false;
		}
		if (Patch->HasField(TEXT("continued")))
		{
			TSharedPtr<FJsonObject> Wrapper = MakeShared<FJsonObject>();
			Wrapper->SetField(TEXT("continued"), Patch->Values[TEXT("continued")]);
			if (!ValidateNullableBoolArray(Wrapper, TEXT("continued"), 4)) return false;
		}
		if (Patch->HasField(TEXT("winner")) && !ValidateNullableTeam(Patch, TEXT("winner"))) return false;
		for (const TCHAR* Key : {TEXT("completedAt"), TEXT("voteDeadline")})
			if (Patch->HasField(Key) && !ValidateNullableTime(Patch, Key)) return false;
		if (Patch->HasField(TEXT("vote")))
		{
			TSharedPtr<FJsonObject> Wrapper = MakeShared<FJsonObject>();
			Wrapper->SetField(TEXT("vote"), Patch->Values[TEXT("vote")]);
			if (!ValidateVoteArray(Wrapper)) return false;
		}
		if (Patch->HasField(TEXT("placement")))
		{
			TSharedPtr<FJsonObject> Placement;
			if (!TryGetObject(Patch, TEXT("placement"), Placement) || !ValidatePlacement(Placement)) return false;
		}
		return true;
	}

	bool ValidatePublicState(const TSharedPtr<FJsonObject>& Public);

	bool ValidatePrivatePayload(const TSharedPtr<FJsonObject>& Payload)
	{
		if (!HasOnlyKeys(Payload, {TEXT("public"), TEXT("seat"), TEXT("hand")})) return false;
		TSharedPtr<FJsonObject> Public;
		if (!TryGetObject(Payload, TEXT("public"), Public)) return false;
		int64 Seat = INDEX_NONE;
		if (Payload->HasTypedField<EJson::Null>(TEXT("seat")))
		{
			Seat = INDEX_NONE;
		}
		else if (!ReadInteger(Payload, TEXT("seat"), Seat) || Seat < 0 || Seat > 3)
		{
			return false;
		}
		const TArray<TSharedPtr<FJsonValue>>* Hand = nullptr;
		if (!Payload->TryGetArrayField(TEXT("hand"), Hand) || !ValidateTileArray(Hand, 0, 7)) return false;
		return (Seat != INDEX_NONE || Hand->IsEmpty()) && ValidatePublicState(Public);
	}

	bool ValidatePublicState(const TSharedPtr<FJsonObject>& Public)
	{
		static const TCHAR* Allowed[] = {
			TEXT("id"), TEXT("version"), TEXT("status"), TEXT("ownerSeat"), TEXT("players"), TEXT("board"),
			TEXT("ends"), TEXT("handCounts"), TEXT("turn"), TEXT("deadline"), TEXT("requiredDouble"),
			TEXT("opening"), TEXT("setScores"), TEXT("matchWins"), TEXT("target"), TEXT("round"),
			TEXT("lastRound"), TEXT("continued"), TEXT("winner"), TEXT("completedAt"), TEXT("vote"), TEXT("voteDeadline")};
		if (!Public.IsValid() || Public->HasField(TEXT("hand")) || Public->HasField(TEXT("hands"))) return false;
		for (const TCHAR* Key : Allowed) if (!Public->HasField(Key)) return false;
		if (!ValidateRoomMode(Public)) return false;
		for (const auto& Pair : Public->Values)
		{
			if (Pair.Key == TEXT("mode") || Pair.Key == TEXT("bot_seats") || Pair.Key == TEXT("chaos") || Pair.Key == TEXT("chaosRule")) continue;
			bool bAllowed = false;
			for (const TCHAR* Key : Allowed) if (Pair.Key == Key) { bAllowed = true; break; }
			if (!bAllowed) return false;
		}
		FString MatchId, Status;
		int64 Version = 0, Target = 0, Round = 0, OwnerSeat = INDEX_NONE, Turn = INDEX_NONE;
		int64 RequiredDouble = INDEX_NONE, Winner = INDEX_NONE;
		const TArray<TSharedPtr<FJsonValue>>* Counts = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* Board = nullptr;
		if (!Public->TryGetStringField(TEXT("id"), MatchId) || !DominoTransportProtocol::IsValidMatchId(MatchId) ||
			!ReadInteger(Public, TEXT("version"), Version) ||
			!Public->TryGetStringField(TEXT("status"), Status) ||
			!(Status == TEXT("waiting") || Status == TEXT("lobby_ready") || Status == TEXT("dealing") || Status == TEXT("playing") ||
				Status == TEXT("round_completed") || Status == TEXT("starting_next_round") ||
				Status == TEXT("extension_vote") || Status == TEXT("completed") || Status == TEXT("abandoned")) ||
			!ReadInteger(Public, TEXT("target"), Target) || Target < 3 || Target > MAX_int32 ||
			!ReadInteger(Public, TEXT("round"), Round) ||
			!ValidateNullableSeat(Public, TEXT("ownerSeat")) || !ReadNullableInteger(Public, TEXT("ownerSeat"), 3, OwnerSeat) ||
			!ValidateNullableSeat(Public, TEXT("turn")) || !ReadNullableInteger(Public, TEXT("turn"), 3, Turn) ||
			!ReadNullableInteger(Public, TEXT("requiredDouble"), 6, RequiredDouble) ||
			!ValidateNullableTeam(Public, TEXT("winner")) || !ReadNullableInteger(Public, TEXT("winner"), 1, Winner) ||
			!ValidateNullableTime(Public, TEXT("deadline")) || !ValidateNullableTime(Public, TEXT("completedAt")) ||
			!ValidateNullableTime(Public, TEXT("voteDeadline")) ||
			!Public->HasTypedField<EJson::Boolean>(TEXT("opening")) || !ValidatePlayers(Public) ||
			!Public->TryGetArrayField(TEXT("handCounts"), Counts) || !ValidateIntArray(Public, TEXT("handCounts"), 4, 7) ||
			!ValidateIntArray(Public, TEXT("setScores"), 2, 9007199254740991LL) ||
			!ValidateIntArray(Public, TEXT("matchWins"), 2, Target) ||
			!ValidateLastRound(Public) || !ValidateNullableBoolArray(Public, TEXT("continued"), 4) || !ValidateVoteArray(Public) ||
			!Public->TryGetArrayField(TEXT("board"), Board) || !ValidateBoard(Board) || !ValidateEnds(Public, Board)) return false;

		const TArray<TSharedPtr<FJsonValue>>* Players = nullptr;
		Public->TryGetArrayField(TEXT("players"), Players);
		bool AssignedSeats[4] = {false, false, false, false};
		for (const TSharedPtr<FJsonValue>& Value : *Players)
		{
			const TSharedPtr<FJsonObject> Player = Value->AsObject();
			if (Player->HasTypedField<EJson::Null>(TEXT("seat"))) continue;
			const int32 Seat = static_cast<int32>(Player->GetNumberField(TEXT("seat")));
			AssignedSeats[Seat] = true;
		}
		return (OwnerSeat == INDEX_NONE || AssignedSeats[OwnerSeat]) && (Turn == INDEX_NONE || AssignedSeats[Turn]);
	}

	bool ValidateEnvelopeKeys(const TSharedPtr<FJsonObject>& Message, const FString& Type)
	{
		if (Type == TEXT("snapshot") || Type == TEXT("private_snapshot"))
			return HasOnlyKeys(Message, {TEXT("v"), TEXT("type"), TEXT("matchId"), TEXT("stateVersion"), TEXT("serverTime"), TEXT("payload")});
		if (Type == TEXT("event"))
			return HasOnlyKeys(Message, {TEXT("v"), TEXT("type"), TEXT("matchId"), TEXT("stateVersion"), TEXT("moveId"), TEXT("serverTime"), TEXT("patch")});
		if (Type == TEXT("ack"))
			return HasOnlyKeys(Message, {TEXT("v"), TEXT("type"), TEXT("matchId"), TEXT("stateVersion"), TEXT("moveId"), TEXT("serverTime"), TEXT("duplicate")});
		return Type == TEXT("error") && HasOnlyKeys(Message, {TEXT("v"), TEXT("type"), TEXT("error"), TEXT("serverTime")});
	}

	bool ValidateActionObject(const TSharedPtr<FJsonObject>& Action, FString& OutError)
	{
		FString Type;
		if (!Action.IsValid() || !Action->TryGetStringField(TEXT("type"), Type)) { OutError = TEXT("invalid_action"); return false; }
		int64 Number = 0;
		if (Type == TEXT("join_match") || Type == TEXT("pass_turn") || Type == TEXT("start_next_round") || Type == TEXT("leave_match"))
		{
			if (!HasOnlyKeys(Action, {TEXT("type")})) { OutError = TEXT("invalid_action_fields"); return false; }
			return true;
		}
		if (Type == TEXT("select_seat"))
		{
			if (!HasOnlyKeys(Action, {TEXT("type"), TEXT("seat")}) || !ReadInteger(Action, TEXT("seat"), Number) || Number < 0 || Number > 3) { OutError = TEXT("invalid_seat"); return false; }
			return true;
		}
		if (Type == TEXT("set_ready"))
		{
			if (!HasOnlyKeys(Action, {TEXT("type"), TEXT("ready")}) || !Action->HasTypedField<EJson::Boolean>(TEXT("ready"))) { OutError = TEXT("invalid_ready"); return false; }
			return true;
		}
		if (Type == TEXT("start_match"))
		{
			if (!HasOnlyKeys(Action, {TEXT("type"), TEXT("target")})) { OutError = TEXT("invalid_action_fields"); return false; }
			if (!Action->HasField(TEXT("target"))) return true;
			return ReadInteger(Action, TEXT("target"), Number) && (Number == 3 || Number == 5 || Number == 6)
				? true : (OutError = TEXT("invalid_target"), false);
		}
		if (Type == TEXT("set_table_props"))
		{
			FDominoTablePropLoadout TableProps;
			if (HasOnlyKeys(Action, {TEXT("type"), TEXT("tableProps")}) && Action->HasField(TEXT("tableProps")) &&
				DominoTransportProtocol::ReadTableProps(Action, TableProps)) return true;
			OutError = TEXT("invalid_table_props");
			return false;
		}
		if (Type == TEXT("play_tile"))
		{
			FString Side;
			if (!HasOnlyKeys(Action, {TEXT("type"), TEXT("tileId"), TEXT("side")}) ||
				!ReadInteger(Action, TEXT("tileId"), Number) || !DominoTransportProtocol::IsValidDominoId(Number) ||
				!Action->TryGetStringField(TEXT("side"), Side) || !(Side == TEXT("left") || Side == TEXT("right")))
			{ OutError = TEXT("invalid_play_tile"); return false; }
			return true;
		}
		if (Type == TEXT("vote_extension"))
		{
			if (!HasOnlyKeys(Action, {TEXT("type"), TEXT("vote")}) || !Action->HasTypedField<EJson::Boolean>(TEXT("vote"))) { OutError = TEXT("invalid_vote"); return false; }
			return true;
		}
		OutError = TEXT("unknown_action");
		return false;
	}
}

void DominoTransportProtocol::WriteTableProps(const TSharedRef<FJsonObject>& Parent, const FDominoTablePropLoadout& Loadout)
{
	const auto Props = MakeShared<FJsonObject>();
	Props->SetStringField(TEXT("drink"), Loadout.Drink);
	Props->SetStringField(TEXT("snack"), Loadout.Snack);
	Props->SetStringField(TEXT("hookah"), Loadout.Hookah);
	Parent->SetObjectField(TEXT("tableProps"), Props);
}

bool DominoTransportProtocol::ReadTableProps(const TSharedPtr<FJsonObject>& Parent, FDominoTablePropLoadout& OutLoadout)
{
	OutLoadout = {};
	if (!Parent) return false;
	if (!Parent->HasField(TEXT("tableProps"))) return true;
	TSharedPtr<FJsonObject> Props;
	if (!TryGetObject(Parent, TEXT("tableProps"), Props) ||
		!HasOnlyKeys(Props, {TEXT("drink"), TEXT("snack"), TEXT("hookah")})) return false;
	for (const TCHAR* Key : {TEXT("drink"), TEXT("snack"), TEXT("hookah")})
		if (!Props->HasTypedField<EJson::String>(Key)) return false;
	OutLoadout = SanitizeDominoTableProps({
		Props->GetStringField(TEXT("drink")),
		Props->GetStringField(TEXT("snack")),
		Props->GetStringField(TEXT("hookah"))});
	return true;
}

bool DominoTransportProtocol::IsValidMatchId(const FString& MatchId)
{
	return IsLowerHex(MatchId, 32);
}

bool DominoTransportProtocol::IsValidDominoId(int64 TileId)
{
	return TileId >= 0 && TileId < 49 && TileId / 7 <= TileId % 7 && TileId % 7 <= 6;
}

bool DominoTransportProtocol::IsValidMoveId(const FString& MoveId)
{
	if (MoveId.Len() < 8 || MoveId.Len() > 80) return false;
	for (TCHAR C : MoveId)
	{
		if (!((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) ||
			(C >= TEXT('0') && C <= TEXT('9')) || C == TEXT('_') || C == TEXT('-'))) return false;
	}
	return true;
}

int32 DominoTransportProtocol::TeamForSeat(int32 Seat)
{
	return Seat >= 0 && Seat < 4 ? Seat % 2 : INDEX_NONE;
}

bool DominoTransportProtocol::IsNextEventVersion(int64 CurrentVersion, int64 IncomingVersion)
{
	return CurrentVersion >= 0 && IncomingVersion == CurrentVersion + 1;
}

bool DominoTransportProtocol::BuildActionEnvelope(
	const FString& MatchId,
	int64 ExpectedVersion,
	const FString& MoveId,
	const TSharedRef<FJsonObject>& Action,
	FString& OutJson,
	FString& OutError)
{
	OutJson.Reset();
	OutError.Reset();
	if (!IsValidMatchId(MatchId)) { OutError = TEXT("invalid_match_id"); return false; }
	if (ExpectedVersion < 0) { OutError = TEXT("invalid_expected_version"); return false; }
	if (!IsValidMoveId(MoveId)) { OutError = TEXT("invalid_move_id"); return false; }
	if (!ValidateActionObject(Action, OutError)) return false;

	TSharedRef<FJsonObject> Envelope = MakeShared<FJsonObject>();
	Envelope->SetNumberField(TEXT("v"), 1);
	Envelope->SetStringField(TEXT("type"), TEXT("action"));
	Envelope->SetStringField(TEXT("moveId"), MoveId);
	Envelope->SetNumberField(TEXT("expectedVersion"), static_cast<double>(ExpectedVersion));
	Envelope->SetObjectField(TEXT("action"), Action);
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
	if (!FJsonSerializer::Serialize(Envelope, Writer)) { OutError = TEXT("serialization_failed"); OutJson.Reset(); return false; }
	return true;
}

FString DominoTransportProtocol::BuildGetSnapshotMessage()
{
	return TEXT("{\"v\":1,\"type\":\"get_snapshot\"}");
}

bool DominoTransportProtocol::ValidateInboundMessage(
	const FString& JsonOrPong,
	const FString& ExpectedMatchId,
	TSharedPtr<FJsonObject>& OutMessage,
	FString& OutType,
	FString& OutError)
{
	OutMessage.Reset();
	OutType.Reset();
	OutError.Reset();
	if (JsonOrPong == TEXT("pong")) { OutType = TEXT("pong"); return true; }
	if (JsonOrPong.Len() > 65536) { OutError = TEXT("message_too_large"); return false; }
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonOrPong);
	if (!FJsonSerializer::Deserialize(Reader, OutMessage) || !OutMessage.IsValid()) { OutError = TEXT("malformed_message"); return false; }
	int64 Version = 0;
	if (!ReadInteger(OutMessage, TEXT("v"), Version) || Version != 1 || !OutMessage->TryGetStringField(TEXT("type"), OutType))
	{ OutError = TEXT("unsupported_protocol"); return false; }
	if (OutType == TEXT("social_state"))
	{
		FString Match; bool Enabled = false; const TArray<TSharedPtr<FJsonValue>>* Seats = nullptr;
		if (!HasOnlyKeys(OutMessage, {TEXT("v"), TEXT("type"), TEXT("matchId"), TEXT("seats"), TEXT("giftsEnabled")}) ||
			!OutMessage->TryGetStringField(TEXT("matchId"), Match) || Match != ExpectedMatchId ||
			!OutMessage->TryGetBoolField(TEXT("giftsEnabled"), Enabled) ||
			!OutMessage->TryGetArrayField(TEXT("seats"), Seats) || Seats->Num() > 4) { OutError = TEXT("invalid_social_state"); return false; }
		TSet<int32> SeenSeats; TSet<FString> SeenUsers;
		for (const auto& Value : *Seats)
		{
			const auto Row = Value && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
			FString User, Gift; int64 Seat = 0;
			if (!HasOnlyKeys(Row, {TEXT("seat"), TEXT("userId"), TEXT("giftedDrinkKey")}) ||
				!ReadInteger(Row, TEXT("seat"), Seat) || Seat > 3 || SeenSeats.Contains(int32(Seat)) ||
				!Row->TryGetStringField(TEXT("userId"), User) || !DominonlineSocialProtocol::ValidId(User) || SeenUsers.Contains(User) ||
				!Row->TryGetStringField(TEXT("giftedDrinkKey"), Gift) || (!Gift.IsEmpty() && !DominonlineSocialProtocol::GiftCost(Gift)))
			{ OutError = TEXT("invalid_social_state"); return false; }
			SeenSeats.Add(int32(Seat)); SeenUsers.Add(User);
		}
		return true;
	}
	if (OutType == TEXT("social"))
	{
		FString Match, SocialType; int64 Seat = 0, Id = 0;
		TSharedPtr<FJsonObject> Social;
		if (!HasOnlyKeys(OutMessage, {TEXT("v"), TEXT("type"), TEXT("matchId"), TEXT("seat"), TEXT("social")}) ||
			!OutMessage->TryGetStringField(TEXT("matchId"), Match) || Match != ExpectedMatchId ||
			!ReadInteger(OutMessage, TEXT("seat"), Seat) || Seat > 3 ||
			!TryGetObject(OutMessage, TEXT("social"), Social) || !Social->TryGetStringField(TEXT("type"), SocialType))
		{ OutError = TEXT("invalid_social"); return false; }
		// Unreal reads numeric strings as numbers; social ids must be JSON numbers.
		if (SocialType == TEXT("reaction") && HasOnlyKeys(Social, {TEXT("type"), TEXT("reactionId")}) &&
			Social->HasTypedField<EJson::Number>(TEXT("reactionId")) && ReadInteger(Social, TEXT("reactionId"), Id) && Id < 8) return true;
		FString RoomId;
		if (SocialType == TEXT("rematch_offer"))
		{
			if (!HasOnlyKeys(Social, {TEXT("type"), TEXT("roomId")}) || !Social->TryGetStringField(TEXT("roomId"), RoomId) ||
				!IsValidMatchId(RoomId) || RoomId == ExpectedMatchId)
			{ OutError = TEXT("invalid_social"); return false; }
			return true;
		}
		FString Item, Receipt; int64 ToSeat = 0;
		if (SocialType != TEXT("table_gift") || !HasOnlyKeys(Social, {TEXT("type"), TEXT("eventId"), TEXT("toSeat"), TEXT("itemKey")}) ||
			!Social->HasTypedField<EJson::Number>(TEXT("toSeat")) || !ReadInteger(Social, TEXT("toSeat"), ToSeat) || ToSeat > 3 || ToSeat == Seat ||
			!Social->TryGetStringField(TEXT("eventId"), Receipt) || !DominonlineSocialProtocol::ValidId(Receipt) ||
			!Social->TryGetStringField(TEXT("itemKey"), Item) || !DominonlineSocialProtocol::GiftCost(Item))
		{ OutError = TEXT("invalid_social"); return false; }
		return true;
	}
	if (!ValidateEnvelopeKeys(OutMessage, OutType)) { OutError = TEXT("unexpected_message_fields"); return false; }

	if (OutType == TEXT("error"))
	{
		FString Code;
		int64 ServerTime = 0;
		if (!OutMessage->TryGetStringField(TEXT("error"), Code) || !IsSafeCode(Code) ||
			!ReadInteger(OutMessage, TEXT("serverTime"), ServerTime) || ServerTime < 0)
		{ OutError = TEXT("invalid_error"); return false; }
		return true;
	}
	if (OutType != TEXT("snapshot") && OutType != TEXT("private_snapshot") && OutType != TEXT("event") && OutType != TEXT("ack"))
	{ OutError = TEXT("unknown_message_type"); return false; }

	FString MatchId;
	int64 StateVersion = 0, ServerTime = 0;
	if (!OutMessage->TryGetStringField(TEXT("matchId"), MatchId) || MatchId != ExpectedMatchId ||
		!ReadInteger(OutMessage, TEXT("stateVersion"), StateVersion) || StateVersion < 0 ||
		!ReadInteger(OutMessage, TEXT("serverTime"), ServerTime) || ServerTime < 0)
	{ OutError = TEXT("invalid_match_version"); return false; }

	if (OutType == TEXT("snapshot") || OutType == TEXT("private_snapshot"))
	{
		TSharedPtr<FJsonObject> Payload;
		if (!TryGetObject(OutMessage, TEXT("payload"), Payload) || !ValidatePrivatePayload(Payload))
		{ OutError = TEXT("invalid_private_snapshot"); return false; }
		FString PayloadMatchId;
		int64 PayloadVersion = 0;
		TSharedPtr<FJsonObject> Public;
		if (!TryGetObject(Payload, TEXT("public"), Public) || !Public->TryGetStringField(TEXT("id"), PayloadMatchId) ||
			PayloadMatchId != ExpectedMatchId || !ReadInteger(Public, TEXT("version"), PayloadVersion) || PayloadVersion != StateVersion)
		{ OutError = TEXT("snapshot_version_mismatch"); return false; }
		return true;
	}
	if (OutType == TEXT("ack"))
	{
		FString MoveId;
		if (!OutMessage->TryGetStringField(TEXT("moveId"), MoveId) || !IsValidMoveId(MoveId) ||
			!OutMessage->HasTypedField<EJson::Boolean>(TEXT("duplicate"))) { OutError = TEXT("invalid_ack"); return false; }
		return true;
	}

	if (StateVersion == 0) { OutError = TEXT("invalid_event_version"); return false; }
	if (!OutMessage->HasField(TEXT("moveId"))) { OutError = TEXT("invalid_event"); return false; }
	if (!OutMessage->HasTypedField<EJson::Null>(TEXT("moveId")))
	{
		FString MoveId;
		if (!OutMessage->TryGetStringField(TEXT("moveId"), MoveId) || !IsValidMoveId(MoveId)) { OutError = TEXT("invalid_move_id"); return false; }
	}
	TSharedPtr<FJsonObject> Patch;
	if (!TryGetObject(OutMessage, TEXT("patch"), Patch) || Patch->Values.IsEmpty()) { OutError = TEXT("invalid_event_patch"); return false; }
	static const TCHAR* PatchKeys[] = {
		TEXT("version"), TEXT("status"), TEXT("ownerSeat"), TEXT("players"), TEXT("board"), TEXT("ends"), TEXT("handCounts"),
		TEXT("turn"), TEXT("deadline"), TEXT("requiredDouble"), TEXT("opening"), TEXT("setScores"), TEXT("matchWins"),
		TEXT("target"), TEXT("round"), TEXT("lastRound"), TEXT("continued"), TEXT("winner"), TEXT("completedAt"),
		TEXT("vote"), TEXT("voteDeadline"), TEXT("placement"), TEXT("mode"), TEXT("bot_seats"),
		TEXT("chaos"), TEXT("chaosRule")};
	// Keep in sync with ValidatePatch: the server sends mode/bot_seats to room-mode clients
	// when friends-vs-bots or Quick Play seats bots, and chaos/chaosRule to room-modes-2 clients.
	for (const auto& Pair : Patch->Values)
	{
		bool bAllowed = false;
		for (const TCHAR* Key : PatchKeys) if (Pair.Key == Key) { bAllowed = true; break; }
		if (!bAllowed) { OutError = TEXT("unknown_patch_field"); return false; }
	}
	if (!ValidatePatch(Patch, StateVersion)) { OutError = TEXT("invalid_event_patch"); return false; }
	return true;
}

FString DominoTransportProtocol::ReadStructuredErrorCode(const FString& Json)
{
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	TSharedPtr<FJsonObject> Root;
	FString Code;
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid() ||
		!Root->TryGetStringField(TEXT("type"), Code) || Code != TEXT("error") ||
		!Root->TryGetStringField(TEXT("error"), Code) || !IsSafeCode(Code)) return FString();
	return Code;
}

FString DominoTransportProtocol::BuildSocialReactionMessage(uint8 Id)
{
	return DominoQuickReaction::IsValidId(Id)
		? FString::Printf(TEXT("{\"v\":1,\"type\":\"social\",\"social\":{\"type\":\"reaction\",\"reactionId\":%u}}"), Id)
		: FString();
}

FString DominoTransportProtocol::BuildSocialRematchMessage(const FString& RoomId)
{
	if (!IsValidMatchId(RoomId)) return FString();
	return FString::Printf(TEXT("{\"v\":1,\"type\":\"social\",\"social\":{\"type\":\"rematch_offer\",\"roomId\":\"%s\"}}"), *RoomId);
}

FString DominoTransportProtocol::BuildSocialGiftMessage(int32 Seat, const FString& Item, const FString& Receipt)
{
	if (Seat < 0 || Seat > 3 || !DominonlineSocialProtocol::GiftCost(Item) || !DominonlineSocialProtocol::ValidId(Receipt)) return FString();
	return FString::Printf(TEXT("{\"v\":1,\"type\":\"social\",\"social\":{\"type\":\"table_gift\",\"eventId\":\"%s\",\"toSeat\":%d,\"itemKey\":\"%s\"}}"), *Receipt, Seat, *Item);
}
