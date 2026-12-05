#include "DominoFairPlay.h"

#include "DominoText.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool OnlyKeys(const TSharedPtr<FJsonObject>& Object, std::initializer_list<const TCHAR*> Keys)
	{
		if (!Object.IsValid()) return false;
		for (const auto& Pair : Object->Values)
		{
			bool bKnown = false;
			for (const TCHAR* Key : Keys) bKnown |= Pair.Key == Key;
			if (!bKnown) return false;
		}
		return Object->Values.Num() == static_cast<int32>(Keys.size());
	}

	bool ReadInt(const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, int64 Min, int64 Max, int64& Out)
	{
		double Number = 0.0;
		if (!Object->HasTypedField<EJson::Number>(Key) || !Object->TryGetNumberField(Key, Number)) return false;
		if (Number != FMath::FloorToDouble(Number) || Number < double(Min) || Number > double(Max)) return false;
		Out = static_cast<int64>(Number);
		return true;
	}
}

const TCHAR* DominoFairPlay::HeaderName()
{
	return TEXT("X-Domino-Fair-Play");
}

bool DominoFairPlay::ValidatePresenceMessage(const TSharedPtr<FJsonObject>& Message, const FString& ExpectedMatchId,
	TArray<FDominoSeatPresence>& OutSeats, FString& OutError)
{
	OutSeats.Reset();
	OutError.Reset();
	FString Type, MatchId;
	int64 Version = 0;
	const TArray<TSharedPtr<FJsonValue>>* Seats = nullptr;
	if (!OnlyKeys(Message, {TEXT("v"), TEXT("type"), TEXT("matchId"), TEXT("seats")}) ||
		!ReadInt(Message, TEXT("v"), 1, 1, Version) ||
		!Message->TryGetStringField(TEXT("type"), Type) || Type != TEXT("seat_presence") ||
		!Message->TryGetStringField(TEXT("matchId"), MatchId) || MatchId != ExpectedMatchId ||
		!Message->TryGetArrayField(TEXT("seats"), Seats) || Seats->Num() > 4)
	{
		OutError = TEXT("invalid_seat_presence");
		return false;
	}
	TSet<int32> Seen;
	for (const TSharedPtr<FJsonValue>& Value : *Seats)
	{
		const TSharedPtr<FJsonObject> Row = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
		FDominoSeatPresence Seat;
		int64 SeatNo = 0, AwaySeconds = 0;
		if (!OnlyKeys(Row, {TEXT("seat"), TEXT("away"), TEXT("awaySeconds"), TEXT("notResponding")}) ||
			!ReadInt(Row, TEXT("seat"), 0, 3, SeatNo) || Seen.Contains(int32(SeatNo)) ||
			!Row->HasTypedField<EJson::Boolean>(TEXT("away")) || !Row->TryGetBoolField(TEXT("away"), Seat.bAway) ||
			!ReadInt(Row, TEXT("awaySeconds"), 0, 86400, AwaySeconds) ||
			!Row->HasTypedField<EJson::Boolean>(TEXT("notResponding")) ||
			!Row->TryGetBoolField(TEXT("notResponding"), Seat.bNotResponding))
		{
			OutSeats.Reset();
			OutError = TEXT("invalid_seat_presence");
			return false;
		}
		Seat.Seat = int32(SeatNo);
		Seat.AwaySeconds = int32(AwaySeconds);
		Seen.Add(Seat.Seat);
		OutSeats.Add(Seat);
	}
	return true;
}

FString DominoFairPlay::SeatStatusText(const FDominoSeatPresence& Seat, const FString& PlayerName)
{
	// DominoText::Format translates the authored template before substituting the name.
	if (Seat.bAway) return DominoText::Format(TEXT("%s left the table"), *PlayerName);
	if (Seat.bNotResponding) return DominoText::Format(TEXT("%s is not responding"), *PlayerName);
	return FString();
}

FString DominoFairPlay::TableStatusText(const TArray<FDominoSeatPresence>& Seats, const TMap<int32, FString>& NamesBySeat)
{
	TArray<FString> Lines;
	for (const FDominoSeatPresence& Seat : Seats)
	{
		const FString* Name = NamesBySeat.Find(Seat.Seat);
		const FString Line = SeatStatusText(Seat, Name ? *Name : DominoText::String(TEXT("Player")));
		if (!Line.IsEmpty()) Lines.Add(Line);
	}
	if (Lines.IsEmpty()) return FString();
	return FString::Join(Lines, TEXT(". ")) + TEXT(". ") +
		DominoText::String(TEXT("The server plays their tiles; the game goes on and your result counts."));
}

bool DominoFairPlay::ParseBadges(const FString& Json, TArray<FDominoFairPlayBadge>& OutBadges)
{
	OutBadges.Reset();
	TArray<TSharedPtr<FJsonValue>> Rows;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Rows) || Rows.Num() > 8) return false;
	for (const TSharedPtr<FJsonValue>& Value : Rows)
	{
		const TSharedPtr<FJsonObject> Row = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
		FDominoFairPlayBadge Badge;
		if (!Row.IsValid() || !Row->TryGetStringField(TEXT("user_id"), Badge.UserId) ||
			!Row->TryGetStringField(TEXT("tier"), Badge.Tier) ||
			!(Badge.Tier == TEXT("good") || Badge.Tier == TEXT("normal") || Badge.Tier == TEXT("low") || Badge.Tier == TEXT("new")))
		{
			OutBadges.Reset();
			return false;
		}
		int64 Clean = 0;
		if (Row->HasTypedField<EJson::Number>(TEXT("clean_pct")))
		{
			if (!ReadInt(Row, TEXT("clean_pct"), 0, 100, Clean)) { OutBadges.Reset(); return false; }
			Badge.CleanPercent = int32(Clean);
		}
		OutBadges.Add(Badge);
	}
	return true;
}

FString DominoFairPlay::BadgeText(const FString& Tier)
{
	if (Tier == TEXT("good")) return DominoText::String(TEXT("Reliable player"));
	if (Tier == TEXT("low")) return DominoText::String(TEXT("Often leaves games"));
	return FString();
}

FString DominoFairPlay::ReliabilityLine(const FDominoFairPlayBadge& Badge)
{
	if (Badge.Tier == TEXT("new") || Badge.CleanPercent < 0)
		return DominoText::String(TEXT("Not enough online games yet"));
	return DominoText::Format(TEXT("Finishes %d%% of games"), Badge.CleanPercent);
}

FString DominoFairPlay::WithheldRewardText(const FString& Reason)
{
	if (Reason == TEXT("afk"))
		return DominoText::String(TEXT("No reward: the server played most of your turns."));
	if (Reason == TEXT("left"))
		return DominoText::String(TEXT("No reward: you left the table before the end."));
	if (Reason == TEXT("win_trading"))
		return DominoText::String(TEXT("No reward: these games look arranged. Play fair to earn again."));
	return FString();
}
