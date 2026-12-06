#include "DominoMatchViewModel.h"

#include "DominoBoard.h"
#include "DominoTransportProtocol.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool ReadInt64(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, int64& OutValue)
	{
		double Number = 0.0;
		if (!Object.IsValid() || !Object->TryGetNumberField(Key, Number) || !FMath::IsFinite(Number) ||
			FMath::FloorToDouble(Number) != Number || Number < 0 || Number > 9007199254740991.0) return false;
		OutValue = static_cast<int64>(Number);
		return true;
	}

	bool ReadInt(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, int32& OutValue)
	{
		double Number = 0.0;
		if (!Object.IsValid() || !Object->TryGetNumberField(Key, Number) || !FMath::IsFinite(Number) ||
			FMath::FloorToDouble(Number) != Number || Number < 0 || Number > MAX_int32) return false;
		OutValue = static_cast<int32>(Number);
		return true;
	}

	int32 ReadNullableInt(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key)
	{
		if (!Object.IsValid() || Object->HasTypedField<EJson::Null>(Key)) return INDEX_NONE;
		int32 Value = INDEX_NONE;
		return ReadInt(Object, Key, Value) ? Value : INDEX_NONE;
	}

	bool ReadIntArray(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, TArray<int32>& OutValues)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object.IsValid() || !Object->TryGetArrayField(Key, Values) || !Values) return false;
		OutValues.Reset(Values->Num());
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			if (!Value.IsValid() || Value->Type != EJson::Number || !FMath::IsFinite(Value->AsNumber()) ||
				FMath::FloorToDouble(Value->AsNumber()) != Value->AsNumber() || Value->AsNumber() < 0 || Value->AsNumber() > MAX_int32) return false;
			OutValues.Add(static_cast<int32>(Value->AsNumber()));
		}
		return true;
	}

	bool ReadBoolArray(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, TArray<bool>& OutValues)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object.IsValid() || !Object->TryGetArrayField(Key, Values) || !Values) return false;
		OutValues.Reset(Values->Num());
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			if (!Value.IsValid() || Value->Type != EJson::Boolean) return false;
			OutValues.Add(Value->AsBool());
		}
		return true;
	}

	TSharedPtr<FJsonObject> JsonObjectField(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key)
	{
		const TSharedPtr<FJsonObject>* Value = nullptr;
		return Object.IsValid() && Object->TryGetObjectField(Key, Value) && Value ? *Value : nullptr;
	}

	bool ReadSafeResolvedHands(const TSharedPtr<FJsonObject>& LastRound, TArray<FDominoRemoteResolvedHand>& OutHands)
	{
		OutHands.Reset();
		if (!LastRound.IsValid() || !LastRound->HasField(TEXT("players"))) return LastRound.IsValid();
		const TArray<TSharedPtr<FJsonValue>>* Players = nullptr;
		if (!LastRound->TryGetArrayField(TEXT("players"), Players) || !Players || Players->Num() != 4) return false;
		bool Seats[4] = {false, false, false, false};
		for (const TSharedPtr<FJsonValue>& PlayerValue : *Players)
		{
			const TSharedPtr<FJsonObject> Player = PlayerValue.IsValid() ? PlayerValue->AsObject() : nullptr;
			if (!Player.IsValid() || Player->Values.Num() != 3 ||
				!Player->HasField(TEXT("seat")) || !Player->HasField(TEXT("points")) || !Player->HasField(TEXT("pips")) ||
				Player->HasField(TEXT("hand"))) return false;
			FDominoRemoteResolvedHand Entry;
			if (!ReadInt(Player, TEXT("seat"), Entry.Seat) || Entry.Seat > 3 || Seats[Entry.Seat] ||
				!ReadInt(Player, TEXT("points"), Entry.Points) || Entry.Points > 84 ||
				!ReadInt(Player, TEXT("pips"), Entry.Pips) || Entry.Pips > 84 ||
				(Entry.Points != Entry.Pips && !(Entry.Pips == 0 && Entry.Points == 10))) return false;
			Seats[Entry.Seat] = true;
			OutHands.Add(Entry);
		}
		return true;
	}

	bool BuildBoard(const TArray<FDominoRemoteBoardTile>& Tiles, FDominoBoard& OutBoard)
	{
		OutBoard = FDominoBoard{};
		// Wire board order is spatial. Reconstruct its actual placement history;
		// canonicalizing the spatial first tile can reverse its open endpoint.
		TArray<FDominoRemoteBoardTile> Chronological=Tiles;
		Chronological.Sort([](const FDominoRemoteBoardTile& A,const FDominoRemoteBoardTile& B){return A.Sequence<B.Sequence;});
		for (int32 Index = 0; Index < Chronological.Num(); ++Index)
		{
			const FDominoRemoteBoardTile& Entry = Chronological[Index];
			if (Entry.Id < 0 || Entry.Side < 0 || Entry.Side > 1 || Entry.Sequence!=Index) return false;
			const FDominoTile Tile(Entry.Id / 7, Entry.Id % 7);
			const FDominoBoardPlacementResult Result = Index == 0
				? OutBoard.PlaceFirstTile(Tile)
				: OutBoard.PlaceTile(Tile,Entry.Side==0?EDominoBoardSide::Left:EDominoBoardSide::Right);
			if (!Result.IsSuccess() || Result.OrientedLeft!=Entry.Left || Result.OrientedRight!=Entry.Right) return false;
		}
		const auto& Rebuilt=OutBoard.GetPlayedTiles();
		for(int32 Index=0;Index<Tiles.Num();++Index)
			if(Rebuilt[Index].PhysicalTile!=FDominoTile(Tiles[Index].Id/7,Tiles[Index].Id%7) ||
				Rebuilt[Index].OrientedLeft!=Tiles[Index].Left || Rebuilt[Index].OrientedRight!=Tiles[Index].Right)return false;
		return true;
	}

	bool ReadActionType(const TSharedPtr<FJsonObject>& Action, FString& OutType)
	{
		return Action.IsValid() && Action->TryGetStringField(TEXT("type"), OutType);
	}
}

void FDominoMatchViewModel::SetActionLifecycle(EDominoRemoteActionLifecycle NewState)
{
	if (ActionLifecycle == NewState) return;
	ActionLifecycle = NewState;
	OnActionLifecycleChanged.Broadcast(ActionLifecycle);
}

bool FDominoMatchViewModel::CanReplaceAction() const
{
	if (ActionLifecycle == EDominoRemoteActionLifecycle::Selected ||
		ActionLifecycle == EDominoRemoteActionLifecycle::PendingServer ||
		ActionLifecycle == EDominoRemoteActionLifecycle::Recovering) return false;
	if (ActionLifecycle == EDominoRemoteActionLifecycle::Accepted && AcknowledgedVersion > View.StateVersion) return false;
	return true;
}

EDominoMatchViewApplyResult FDominoMatchViewModel::ApplySnapshot(
	const TSharedPtr<FJsonObject>& Message,
	const FString& ExpectedMatchId,
	FString& OutError)
{
	return ApplySnapshotInternal(Message, ExpectedMatchId, OutError, false);
}

EDominoMatchViewApplyResult FDominoMatchViewModel::ApplySnapshotInternal(
	const TSharedPtr<FJsonObject>& Message,
	const FString& ExpectedMatchId,
	FString& OutError,
	bool bAllowPrivateHandMismatch)
{
	OutError.Reset();
	if (!Message.IsValid()) { OutError = TEXT("invalid_snapshot"); return EDominoMatchViewApplyResult::Rejected; }
	FString Type, MatchId;
	if (!Message->TryGetStringField(TEXT("type"), Type) || (Type != TEXT("snapshot") && Type != TEXT("private_snapshot")) ||
		!Message->TryGetStringField(TEXT("matchId"), MatchId) || MatchId != ExpectedMatchId)
	{ OutError = TEXT("invalid_snapshot_identity"); return EDominoMatchViewApplyResult::Rejected; }
	int64 IncomingVersion = INDEX_NONE;
	if (!ReadInt64(Message, TEXT("stateVersion"), IncomingVersion)) { OutError = TEXT("invalid_snapshot_version"); return EDominoMatchViewApplyResult::Rejected; }
	if (View.bValid && IncomingVersion < View.StateVersion) return EDominoMatchViewApplyResult::IgnoredStaleOrDuplicate;

	const TSharedPtr<FJsonObject> Payload = JsonObjectField(Message, TEXT("payload"));
	const TSharedPtr<FJsonObject> Public = JsonObjectField(Payload, TEXT("public"));
	if (!Payload.IsValid() || !Public.IsValid()) { OutError = TEXT("invalid_snapshot_payload"); return EDominoMatchViewApplyResult::Rejected; }
	int32 LocalSeat = INDEX_NONE;
	if (!Payload->HasField(TEXT("seat")) || (!Payload->HasTypedField<EJson::Null>(TEXT("seat")) &&
		(!ReadInt(Payload, TEXT("seat"), LocalSeat) || LocalSeat > 3)))
	{ OutError = TEXT("invalid_private_seat"); return EDominoMatchViewApplyResult::Rejected; }
	if (Payload->HasTypedField<EJson::Null>(TEXT("seat"))) LocalSeat = INDEX_NONE;
	TArray<int32> PrivateHand;
	if (!ReadIntArray(Payload, TEXT("hand"), PrivateHand) || PrivateHand.Num() > 7)
	{ OutError = TEXT("invalid_private_hand"); return EDominoMatchViewApplyResult::Rejected; }
	if (LocalSeat == INDEX_NONE && !PrivateHand.IsEmpty())
	{ OutError = TEXT("unseated_private_hand"); return EDominoMatchViewApplyResult::Rejected; }

	FDominoRemoteMatchView Next;
	FString Mode;
	Next.bFriendsVsBots = Public->TryGetStringField(TEXT("mode"), Mode) && Mode == TEXT("friends_vs_bots");
	Public->TryGetBoolField(TEXT("chaos"), Next.bChaos);
	if (Next.bChaos) Public->TryGetStringField(TEXT("chaosRule"), Next.ChaosRule);
	Next.MatchId = MatchId;
	Next.ReceivedSeconds=FPlatformTime::Seconds();
	Next.StateVersion = IncomingVersion;
	if (!ReadInt64(Message, TEXT("serverTime"), Next.ServerTime) ||
		!Public->TryGetStringField(TEXT("status"), Next.Status) ||
		!ReadInt64(Public, TEXT("version"), Next.StateVersion) || Next.StateVersion != IncomingVersion)
	{ OutError = TEXT("invalid_snapshot_state"); return EDominoMatchViewApplyResult::Rejected; }
	Next.StateVersion = IncomingVersion;
	ReadInt(Public, TEXT("round"), Next.Round);
	Next.OwnerSeat = ReadNullableInt(Public, TEXT("ownerSeat"));
	Next.Turn = ReadNullableInt(Public, TEXT("turn"));
	Next.Deadline = INDEX_NONE;
	if (!Public->HasTypedField<EJson::Null>(TEXT("deadline")) && !ReadInt64(Public, TEXT("deadline"), Next.Deadline))
	{ OutError = TEXT("invalid_snapshot_deadline"); return EDominoMatchViewApplyResult::Rejected; }
	Next.LocalSeat = LocalSeat;
	Next.bLocalOwner=Next.OwnerSeat!=INDEX_NONE&&Next.OwnerSeat==Next.LocalSeat;
	Next.bOpening = Public->GetBoolField(TEXT("opening"));
	const int32 RequiredDoublePip=ReadNullableInt(Public,TEXT("requiredDouble"));
	if(RequiredDoublePip!=INDEX_NONE && (RequiredDoublePip<0 || RequiredDoublePip>6))
	{OutError=TEXT("invalid_required_double");return EDominoMatchViewApplyResult::Rejected;}
	Next.RequiredDoubleTileId=RequiredDoublePip==INDEX_NONE?INDEX_NONE:RequiredDoublePip*8;
	Next.Target = 0;
	Next.Winner = ReadNullableInt(Public, TEXT("winner"));
	Next.CompletedAt = INDEX_NONE;
	if (!Public->HasTypedField<EJson::Null>(TEXT("completedAt")) && !ReadInt64(Public, TEXT("completedAt"), Next.CompletedAt))
	{ OutError = TEXT("invalid_snapshot_completion_time"); return EDominoMatchViewApplyResult::Rejected; }
	Next.VoteDeadline = INDEX_NONE;
	if (!Public->HasTypedField<EJson::Null>(TEXT("voteDeadline")) && !ReadInt64(Public, TEXT("voteDeadline"), Next.VoteDeadline))
	{ OutError = TEXT("invalid_snapshot_vote_deadline"); return EDominoMatchViewApplyResult::Rejected; }
	ReadInt(Public, TEXT("target"), Next.Target);
	if (!Public->HasTypedField<EJson::Null>(TEXT("continued")) && !ReadBoolArray(Public, TEXT("continued"), Next.Continued))
	{ OutError = TEXT("invalid_snapshot_continued"); return EDominoMatchViewApplyResult::Rejected; }
	Next.PrivateHand = MoveTemp(PrivateHand);
	Next.bValid = true;

	TArray<int32> HandCounts;
	if (!ReadIntArray(Public, TEXT("handCounts"), HandCounts) || HandCounts.Num() != 4 ||
		!ReadIntArray(Public, TEXT("setScores"), Next.SetScores) || Next.SetScores.Num() != 2 ||
		!ReadIntArray(Public, TEXT("matchWins"), Next.MatchWins) || Next.MatchWins.Num() != 2)
	{ OutError = TEXT("invalid_snapshot_arrays"); return EDominoMatchViewApplyResult::Rejected; }
	for (int32 Seat = 0; Seat < 4; ++Seat)
	{
		FDominoRemoteSeatView SeatView;
		SeatView.HandCount = HandCounts[Seat];
		SeatView.Team = DominoTransportProtocol::TeamForSeat(Seat);
		Next.Seats.Add(MoveTemp(SeatView));
	}
	const TArray<TSharedPtr<FJsonValue>>* BotSeatValues = nullptr;
	if (!Public->TryGetArrayField(TEXT("bot_seats"), BotSeatValues))
	{
		Public->TryGetArrayField(TEXT("botSeats"), BotSeatValues);
	}
	if (BotSeatValues)
	{
		for (const TSharedPtr<FJsonValue>& BotVal : *BotSeatValues)
		{
			double SeatNum = -1.0;
			if (BotVal.IsValid() && BotVal->TryGetNumber(SeatNum))
			{
				const int32 BotSeat = FMath::RoundToInt(SeatNum);
				if (Next.Seats.IsValidIndex(BotSeat))
				{
					Next.BotSeats.AddUnique(BotSeat);
					Next.Seats[BotSeat].bIsBot = true;
					Next.Seats[BotSeat].DisplayName = TEXT("Bot");
				}
			}
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* Players = nullptr;
	if (!Public->TryGetArrayField(TEXT("players"), Players) || !Players) { OutError = TEXT("invalid_snapshot_players"); return EDominoMatchViewApplyResult::Rejected; }
	for (const TSharedPtr<FJsonValue>& Value : *Players)
	{
		const TSharedPtr<FJsonObject> Player = Value.IsValid() ? Value->AsObject() : nullptr;
		if (!Player.IsValid()) { OutError = TEXT("invalid_snapshot_player"); return EDominoMatchViewApplyResult::Rejected; }
		if (Player->HasTypedField<EJson::Null>(TEXT("seat"))) continue;
		int32 Seat = INDEX_NONE;
		if (!ReadInt(Player, TEXT("seat"), Seat) || !Next.Seats.IsValidIndex(Seat)) { OutError = TEXT("invalid_snapshot_seat"); return EDominoMatchViewApplyResult::Rejected; }
		Next.Seats[Seat].bAssigned = true;
		Next.Seats[Seat].bReady = Player->GetBoolField(TEXT("ready"));
		bool bPlayerBot = false;
		if ((Player->TryGetBoolField(TEXT("isBot"), bPlayerBot) || Player->TryGetBoolField(TEXT("bot"), bPlayerBot)) && bPlayerBot)
		{
			Next.Seats[Seat].bIsBot = true;
			Next.BotSeats.AddUnique(Seat);
		}
		if (!DominoTransportProtocol::ReadTableProps(Player, Next.Seats[Seat].TableProps))
		{ OutError = TEXT("invalid_snapshot_table_props"); return EDominoMatchViewApplyResult::Rejected; }
		if (Next.Seats[Seat].bIsBot)
		{
			Next.Seats[Seat].DisplayName = TEXT("Bot");
		}
		else if(!Player->TryGetStringField(TEXT("displayName"),Next.Seats[Seat].DisplayName))
		{
			Next.Seats[Seat].DisplayName=FString::Printf(TEXT("Oyunçu %d"),Seat+1);
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* BoardValues = nullptr;
	if (!Public->TryGetArrayField(TEXT("board"), BoardValues) || !BoardValues) { OutError = TEXT("invalid_snapshot_board"); return EDominoMatchViewApplyResult::Rejected; }
	for (const TSharedPtr<FJsonValue>& Value : *BoardValues)
	{
		const TSharedPtr<FJsonObject> Tile = Value.IsValid() ? Value->AsObject() : nullptr;
		if (!Tile.IsValid()) { OutError = TEXT("invalid_snapshot_board_tile"); return EDominoMatchViewApplyResult::Rejected; }
		FDominoRemoteBoardTile Entry;
		if (!ReadInt(Tile, TEXT("id"), Entry.Id) || !ReadInt(Tile, TEXT("left"), Entry.Left) || !ReadInt(Tile, TEXT("right"), Entry.Right) ||
			!ReadInt(Tile, TEXT("sequence"), Entry.Sequence))
		{ OutError = TEXT("invalid_snapshot_board_tile"); return EDominoMatchViewApplyResult::Rejected; }
		FString Side;
		if (!Tile->TryGetStringField(TEXT("side"), Side) || !(Side == TEXT("left") || Side == TEXT("right")))
		{ OutError = TEXT("invalid_snapshot_board_tile"); return EDominoMatchViewApplyResult::Rejected; }
		Entry.Side = Side == TEXT("left") ? 0 : 1;
		Next.Board.Add(Entry);
	}
	const bool bHandCountMatches = Next.LocalSeat == INDEX_NONE || Next.Seats[Next.LocalSeat].HandCount == Next.PrivateHand.Num();
	if (!bHandCountMatches && !bAllowPrivateHandMismatch)
	{ OutError = TEXT("private_hand_count_mismatch"); return EDominoMatchViewApplyResult::Rejected; }
	// A new deal requires its private frame even when the previous hand also had seven tiles.
	Next.bPrivateHandSynchronized = bHandCountMatches && !bAllowPrivateHandMismatch;

	TSharedPtr<FJsonObject> NextPublic = MakeShared<FJsonObject>();
	NextPublic->Values = Public->Values;
	const TSharedPtr<FJsonObject> LastRound = JsonObjectField(Public, TEXT("lastRound"));
	if (LastRound.IsValid())
	{
		LastRound->TryGetStringField(TEXT("kind"), Next.LastRoundKind);
		Next.LastRoundWinner = ReadNullableInt(LastRound, TEXT("winner"));
		ReadInt(LastRound, TEXT("award"), Next.LastRoundAward);
		ReadInt(LastRound,TEXT("round"),Next.LastRoundNumber);
		ReadInt(LastRound, TEXT("base"), Next.LastRoundBase);
		ReadInt(LastRound, TEXT("carry"), Next.LastRoundCarry);
		ReadInt(LastRound,TEXT("carryIn"),Next.LastRoundCarryIn);
		Next.LastRoundActor = ReadNullableInt(LastRound, TEXT("actor"));
		const auto Gate=JsonObjectField(LastRound,TEXT("initial13"));
		if(Gate)
		{
			Next.bInitial13Available=true;Next.bInitial13Active=Gate->GetBoolField(TEXT("active"));Next.bInitial13WasActive=Gate->GetBoolField(TEXT("wasInitial"));
			Next.bInitial13Committed=Gate->GetBoolField(TEXT("committed"));Next.PhantomTeam=ReadNullableInt(Gate,TEXT("phantomTeam"));
			ReadInt(Gate,TEXT("points"),Next.PhantomPoints);ReadInt(Gate,TEXT("hands"),Next.PhantomHands);ReadInt(Gate,TEXT("officialAward"),Next.OfficialAward);
		}
		if (!ReadSafeResolvedHands(LastRound, Next.ResolvedHands))
		{ OutError = TEXT("unsafe_last_round_players"); return EDominoMatchViewApplyResult::Rejected; }
	}
	View = MoveTemp(Next);
	CurrentPublicState = MoveTemp(NextPublic);
	if (ActionLifecycle == EDominoRemoteActionLifecycle::Recovering && !PendingAction.IsValid())
		SetActionLifecycle(EDominoRemoteActionLifecycle::Idle);
	OnViewChanged.Broadcast(View);
	return EDominoMatchViewApplyResult::Applied;
}

EDominoMatchViewApplyResult FDominoMatchViewModel::ApplyEvent(const TSharedPtr<FJsonObject>& Message, FString& OutError)
{
	OutError.Reset();
	if (!Message.IsValid() || !View.bValid || !CurrentPublicState.IsValid()) return EDominoMatchViewApplyResult::NeedsSnapshot;
	int64 Version = INDEX_NONE;
	if (!ReadInt64(Message, TEXT("stateVersion"), Version)) { OutError = TEXT("invalid_event_version"); return EDominoMatchViewApplyResult::Rejected; }
	if (Version <= View.StateVersion) return EDominoMatchViewApplyResult::IgnoredStaleOrDuplicate;
	if (Version != View.StateVersion + 1) return EDominoMatchViewApplyResult::NeedsSnapshot;
	const TSharedPtr<FJsonObject> Patch = JsonObjectField(Message, TEXT("patch"));
	if (!Patch.IsValid()) { OutError = TEXT("invalid_event_patch"); return EDominoMatchViewApplyResult::Rejected; }
	int64 PatchVersion = INDEX_NONE;
	if (!ReadInt64(Patch, TEXT("version"), PatchVersion) || PatchVersion != Version)
	{ OutError = TEXT("event_revision_mismatch"); return EDominoMatchViewApplyResult::Rejected; }

	TSharedPtr<FJsonObject> NextPublic = MakeShared<FJsonObject>();
	NextPublic->Values = CurrentPublicState->Values;
	for (const auto& Pair : Patch->Values)
		if (Pair.Key != TEXT("placement")) NextPublic->SetField(Pair.Key, Pair.Value);
	NextPublic->SetNumberField(TEXT("version"), Version);
	if (Patch->HasField(TEXT("placement")) && !Patch->HasTypedField<EJson::Null>(TEXT("placement")))
	{
		const TSharedPtr<FJsonObject> Placement = JsonObjectField(Patch, TEXT("placement"));
		const TArray<TSharedPtr<FJsonValue>>* ExistingBoard = nullptr;
		if (!Placement.IsValid() || !NextPublic->TryGetArrayField(TEXT("board"), ExistingBoard) || !ExistingBoard)
		{ OutError = TEXT("invalid_event_placement"); return EDominoMatchViewApplyResult::Rejected; }
		TArray<TSharedPtr<FJsonValue>> Board = *ExistingBoard;
		TSharedRef<FJsonValueObject> PlacementValue = MakeShared<FJsonValueObject>(Placement.ToSharedRef());
		FString Side;
		if (!Placement->TryGetStringField(TEXT("side"), Side)) { OutError = TEXT("invalid_event_placement"); return EDominoMatchViewApplyResult::Rejected; }
		if (Side == TEXT("left")) Board.Insert(PlacementValue, 0);
		else if (Side == TEXT("right")) Board.Add(PlacementValue);
		else { OutError = TEXT("invalid_event_placement"); return EDominoMatchViewApplyResult::Rejected; }
		NextPublic->SetArrayField(TEXT("board"), MoveTemp(Board));
	}

	FString MoveId;
	Message->TryGetStringField(TEXT("moveId"), MoveId);
	TArray<int32> UpdatedHand = View.PrivateHand;
	if (MoveId == PendingMoveId && !PendingMoveId.IsEmpty() && PendingAction.IsValid())
	{
		FString ActionType;
		int32 PlayedId = INDEX_NONE;
		if (ReadActionType(PendingAction, ActionType) && ActionType == TEXT("play_tile") && ReadInt(PendingAction, TEXT("tileId"), PlayedId))
			UpdatedHand.Remove(PlayedId);
	}
	else if (MoveId.IsEmpty() && View.LocalSeat != INDEX_NONE && View.Turn == View.LocalSeat && Patch->HasField(TEXT("placement")))
	{
		const TSharedPtr<FJsonObject> Placement = JsonObjectField(Patch, TEXT("placement"));
		int32 PlayedId = INDEX_NONE;
		if (Placement.IsValid() && ReadInt(Placement, TEXT("id"), PlayedId)) UpdatedHand.Remove(PlayedId);
	}

	int32 IncomingRound = View.Round;
	if (NextPublic->HasField(TEXT("round"))) ReadInt(NextPublic, TEXT("round"), IncomingRound);
	FString IncomingStatus = View.Status;
	NextPublic->TryGetStringField(TEXT("status"), IncomingStatus);
	const TArray<TSharedPtr<FJsonValue>>* IncomingBoard = nullptr;
	// A first-response redeal can reset the board without advancing the round.
	// Equal hand counts still require the new authenticated private deal.
	const bool bNewDeal = IncomingStatus == TEXT("playing") &&
		NextPublic->TryGetArrayField(TEXT("board"), IncomingBoard) && IncomingBoard && IncomingBoard->IsEmpty() &&
		(IncomingRound > View.Round || !View.Board.IsEmpty() || View.Status == TEXT("round_completed"));
	const TArray<TSharedPtr<FJsonValue>>* IncomingHandCounts = nullptr;
	if (!NextPublic->TryGetArrayField(TEXT("handCounts"), IncomingHandCounts) || !IncomingHandCounts || IncomingHandCounts->Num() != 4)
	{ OutError = TEXT("invalid_event_hand_counts"); return EDominoMatchViewApplyResult::Rejected; }
	if (View.LocalSeat != INDEX_NONE && (*IncomingHandCounts)[View.LocalSeat]->AsNumber() != UpdatedHand.Num() && !bNewDeal)
		return EDominoMatchViewApplyResult::NeedsSnapshot;

	TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetObjectField(TEXT("public"), NextPublic.ToSharedRef());
	if (View.LocalSeat == INDEX_NONE) Payload->SetField(TEXT("seat"), MakeShared<FJsonValueNull>());
	else Payload->SetNumberField(TEXT("seat"), View.LocalSeat);
	TArray<TSharedPtr<FJsonValue>> Hand;
	for (int32 TileId : UpdatedHand) Hand.Add(MakeShared<FJsonValueNumber>(TileId));
	Payload->SetArrayField(TEXT("hand"), Hand);

	TSharedRef<FJsonObject> Snapshot = MakeShared<FJsonObject>();
	Snapshot->SetNumberField(TEXT("v"), 1);
	Snapshot->SetStringField(TEXT("type"), TEXT("snapshot"));
	Snapshot->SetStringField(TEXT("matchId"), View.MatchId);
	Snapshot->SetNumberField(TEXT("stateVersion"), static_cast<double>(Version));
	int64 EventTime = 0;
	if (!ReadInt64(Message, TEXT("serverTime"), EventTime)) { OutError = TEXT("invalid_event_time"); return EDominoMatchViewApplyResult::Rejected; }
	Snapshot->SetNumberField(TEXT("serverTime"), static_cast<double>(EventTime));
	Snapshot->SetObjectField(TEXT("payload"), Payload);

	FString SerializedSnapshot;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&SerializedSnapshot);
	if (!FJsonSerializer::Serialize(Snapshot, Writer)) { OutError = TEXT("serialization_failed"); return EDominoMatchViewApplyResult::Rejected; }
	TSharedPtr<FJsonObject> ValidatedSnapshot;
	FString SnapshotType, ValidationError;
	if (!DominoTransportProtocol::ValidateInboundMessage(SerializedSnapshot, View.MatchId, ValidatedSnapshot, SnapshotType, ValidationError))
	{ OutError = TEXT("invalid_patched_state"); return EDominoMatchViewApplyResult::Rejected; }

	// New rounds send the public event before the per-seat private deal snapshot.
	const EDominoMatchViewApplyResult ApplyResult = ApplySnapshotInternal(Snapshot, View.MatchId, OutError, bNewDeal);
	if (ApplyResult != EDominoMatchViewApplyResult::Applied) return ApplyResult;
	bool bConfirmedPendingAction = false;
	if (View.LocalSeat != INDEX_NONE && View.Seats[View.LocalSeat].HandCount != View.PrivateHand.Num() && bNewDeal)
	{
		View.bPrivateHandSynchronized = false;
		OnViewChanged.Broadcast(View);
	}
	if (ActionLifecycle == EDominoRemoteActionLifecycle::PendingServer || ActionLifecycle == EDominoRemoteActionLifecycle::Recovering)
	{
		if (MoveId == PendingMoveId && !PendingMoveId.IsEmpty())
		{
			if (PendingAction.IsValid())
			{
				FString ActionType;
				int32 PlayedId = INDEX_NONE;
				if (ReadActionType(PendingAction, ActionType) && ActionType == TEXT("play_tile") && ReadInt(PendingAction, TEXT("tileId"), PlayedId))
				{
					View.PrivateHand.Remove(PlayedId);
					if (View.LocalSeat != INDEX_NONE) View.bPrivateHandSynchronized = View.PrivateHand.Num() == View.Seats[View.LocalSeat].HandCount;
				}
			}
			AcknowledgedVersion = Version;
			SetActionLifecycle(EDominoRemoteActionLifecycle::Accepted);
			bConfirmedPendingAction = true;
		}
		else if (Version > PendingExpectedVersion)
		{
			PendingAction.Reset();
			PendingMoveId.Reset();
			PendingExpectedVersion = INDEX_NONE;
			AcknowledgedVersion = INDEX_NONE;
			SetActionLifecycle(EDominoRemoteActionLifecycle::Rejected);
		}
	}
	if (bConfirmedPendingAction)
	{
		PendingAction.Reset();
		SelectedAction.Reset();
		PendingMoveId.Reset();
		PendingExpectedVersion = INDEX_NONE;
		AcknowledgedVersion = INDEX_NONE;
	}
	if (View.LocalSeat != INDEX_NONE && View.Seats[View.LocalSeat].HandCount != View.PrivateHand.Num())
	{
		View.bPrivateHandSynchronized = false;
		OnViewChanged.Broadcast(View);
		return bNewDeal ? EDominoMatchViewApplyResult::Applied : EDominoMatchViewApplyResult::NeedsSnapshot;
	}
	return EDominoMatchViewApplyResult::Applied;
}

bool FDominoMatchViewModel::CanStartAction(const TSharedPtr<FJsonObject>& Action, FString& OutError) const
{
	OutError.Reset();
	if (!View.bValid || !View.bPrivateHandSynchronized) { OutError = TEXT("match_state_not_ready"); return false; }
	if (!CanReplaceAction()) { OutError = TEXT("action_already_pending"); return false; }
	FString Type;
	if (!ReadActionType(Action, Type)) { OutError = TEXT("invalid_action"); return false; }
	if (Type == TEXT("play_tile") || Type == TEXT("pass_turn"))
	{
		if (View.Status != TEXT("playing") || View.LocalSeat == INDEX_NONE || View.Turn != View.LocalSeat)
		{ OutError = TEXT("not_your_turn"); return false; }
		FDominoBoard Board;
		if (!BuildBoard(View.Board, Board)) { OutError = TEXT("invalid_local_board"); return false; }
		if (Type == TEXT("play_tile"))
		{
			int32 TileId = INDEX_NONE;
			FString Side;
			if (!ReadInt(Action, TEXT("tileId"), TileId) || !DominoTransportProtocol::IsValidDominoId(TileId) ||
				!Action->TryGetStringField(TEXT("side"), Side) || !(Side == TEXT("left") || Side == TEXT("right")) || !View.PrivateHand.Contains(TileId))
			{ OutError = TEXT("tile_not_owned"); return false; }
			if (Board.IsEmpty())
			{
				if (View.RequiredDoubleTileId != INDEX_NONE && TileId != View.RequiredDoubleTileId) { OutError = TEXT("required_double"); return false; }
			}
			else if (!Board.CanPlace(FDominoTile(TileId / 7, TileId % 7), Side == TEXT("left") ? EDominoBoardSide::Left : EDominoBoardSide::Right))
			{ OutError = TEXT("illegal_placement"); return false; }
		}
		else
		{
			if (Board.IsEmpty()) { OutError = TEXT("legal_move_exists"); return false; }
			TArray<FDominoTile> Hand;
			for (int32 Id : View.PrivateHand) Hand.Add(FDominoTile(Id / 7, Id % 7));
			if (Board.HasAnyLegalMove(Hand)) { OutError = TEXT("legal_move_exists"); return false; }
		}
	}
	else if (Type == TEXT("start_next_round") && (View.Status != TEXT("round_completed") || View.LocalSeat == INDEX_NONE))
	{ OutError = TEXT("invalid_phase"); return false; }
	else if (Type == TEXT("vote_extension") && (View.Status != TEXT("extension_vote") || View.LocalSeat == INDEX_NONE))
	{ OutError = TEXT("invalid_phase"); return false; }
	return true;
}

bool FDominoMatchViewModel::SelectPlayTile(int32 TileId, const FString& Side, FString& OutError)
{
	OutError.Reset();
	TSharedRef<FJsonObject> Action = MakeShared<FJsonObject>();
	Action->SetStringField(TEXT("type"), TEXT("play_tile"));
	Action->SetNumberField(TEXT("tileId"), TileId);
	Action->SetStringField(TEXT("side"), Side);
	if (!CanStartAction(Action, OutError)) return false;
	SelectedAction = Action;
	PendingAction = Action;
	PendingMoveId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	PendingExpectedVersion = View.StateVersion;
	SetActionLifecycle(EDominoRemoteActionLifecycle::Selected);
	return true;
}

bool FDominoMatchViewModel::BuildSelectedActionEnvelope(FString& OutJson, FString& OutError) const
{
	return ActionLifecycle == EDominoRemoteActionLifecycle::Selected && SelectedAction.IsValid() &&
		DominoTransportProtocol::BuildActionEnvelope(View.MatchId, PendingExpectedVersion, PendingMoveId, SelectedAction.ToSharedRef(), OutJson, OutError);
}

void FDominoMatchViewModel::CancelSelectedAction()
{
	if (ActionLifecycle != EDominoRemoteActionLifecycle::Selected) return;
	SelectedAction.Reset();
	PendingAction.Reset();
	PendingMoveId.Reset();
	PendingExpectedVersion = INDEX_NONE;
	SetActionLifecycle(EDominoRemoteActionLifecycle::Idle);
}

bool FDominoMatchViewModel::BeginAction(const TSharedPtr<FJsonObject>& Action, const FString& MoveId, int64 ExpectedVersion, FString& OutError)
{
	if (!CanStartAction(Action, OutError)) return false;
	if (ExpectedVersion != View.StateVersion || !DominoTransportProtocol::IsValidMoveId(MoveId))
	{ OutError = TEXT("stale_action_version"); return false; }
	PendingAction = Action;
	SelectedAction.Reset();
	PendingMoveId = MoveId;
	PendingExpectedVersion = ExpectedVersion;
	AcknowledgedVersion = INDEX_NONE;
	SetActionLifecycle(EDominoRemoteActionLifecycle::PendingServer);
	return true;
}

void FDominoMatchViewModel::MarkActionSubmitted()
{
	if (ActionLifecycle == EDominoRemoteActionLifecycle::Selected)
	{
		PendingAction = SelectedAction;
		SelectedAction.Reset();
		SetActionLifecycle(EDominoRemoteActionLifecycle::PendingServer);
	}
	else if (ActionLifecycle == EDominoRemoteActionLifecycle::Recovering && PendingAction.IsValid())
	{
		SetActionLifecycle(EDominoRemoteActionLifecycle::PendingServer);
	}
}

void FDominoMatchViewModel::HandleAcknowledgement(const TSharedPtr<FJsonObject>& Message)
{
	if (!Message.IsValid() || ActionLifecycle == EDominoRemoteActionLifecycle::Rejected) return;
	FString MoveId;
	int64 Version = INDEX_NONE;
	if (!Message->TryGetStringField(TEXT("moveId"), MoveId) || MoveId != PendingMoveId || !ReadInt64(Message, TEXT("stateVersion"), Version)) return;
	AcknowledgedVersion = Version;
	SetActionLifecycle(EDominoRemoteActionLifecycle::Accepted);
}

void FDominoMatchViewModel::HandleServerError(const FString& ErrorCode)
{
	if (ErrorCode == TEXT("stale_version"))
	{
		PendingAction.Reset();
		SelectedAction.Reset();
		PendingMoveId.Reset();
		PendingExpectedVersion = INDEX_NONE;
		AcknowledgedVersion = INDEX_NONE;
		SetActionLifecycle(EDominoRemoteActionLifecycle::Recovering);
		return;
	}
	if (ActionLifecycle == EDominoRemoteActionLifecycle::PendingServer || ActionLifecycle == EDominoRemoteActionLifecycle::Recovering)
	{
		PendingAction.Reset();
		SelectedAction.Reset();
		PendingMoveId.Reset();
		PendingExpectedVersion = INDEX_NONE;
		AcknowledgedVersion = INDEX_NONE;
		SetActionLifecycle(EDominoRemoteActionLifecycle::Rejected);
	}
}

void FDominoMatchViewModel::BeginRecovery()
{
	if (ActionLifecycle == EDominoRemoteActionLifecycle::Selected)
	{
		CancelSelectedAction();
		return;
	}
	if (ActionLifecycle == EDominoRemoteActionLifecycle::PendingServer || ActionLifecycle == EDominoRemoteActionLifecycle::Accepted)
		SetActionLifecycle(EDominoRemoteActionLifecycle::Recovering);
}

bool FDominoMatchViewModel::BuildRecoveryRetryEnvelope(FString& OutJson, FString& OutError) const
{
	OutJson.Reset();
	OutError.Reset();
	if (ActionLifecycle != EDominoRemoteActionLifecycle::Recovering || !PendingAction.IsValid() || PendingMoveId.IsEmpty() || PendingExpectedVersion < 0)
	{ OutError = TEXT("no_recoverable_action"); return false; }
	return DominoTransportProtocol::BuildActionEnvelope(View.MatchId, PendingExpectedVersion, PendingMoveId, PendingAction.ToSharedRef(), OutJson, OutError);
}

void FDominoMatchViewModel::Clear()
{
	View = FDominoRemoteMatchView{};
	CurrentPublicState.Reset();
	SelectedAction.Reset();
	PendingAction.Reset();
	PendingMoveId.Reset();
	PendingExpectedVersion = INDEX_NONE;
	AcknowledgedVersion = INDEX_NONE;
	SetActionLifecycle(EDominoRemoteActionLifecycle::Idle);
	OnViewChanged.Broadcast(View);
}
