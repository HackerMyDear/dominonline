#include "DominonlineSocialTypes.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

bool DominonlineSocialProtocol::ValidId(const FString& Value)
{
    FGuid Id;
    return Value.Len() == 36 && FGuid::ParseExact(Value, EGuidFormats::DigitsWithHyphens, Id) && Id.IsValid();
}

int32 DominonlineSocialProtocol::GiftCost(const FString& Key)
{
    return Key == TEXT("drink_classic_tea") ? 20 : Key == TEXT("drink_lemon_tea") ? 30 : Key == TEXT("drink_turkish_coffee") ? 40 : 0;
}
bool DominonlineSocialProtocol::ParseGiftReceipt(const FString& Json, const FDominonlineTableGiftIntent& Intent, FString& Id)
{
    const auto O = Object(Json); FString Match, From, To, Item, Request, Receipt; double Cost = 0; bool Duplicate = false;
    if (!O || O->HasField(TEXT("error")) || !O->TryGetStringField(TEXT("id"), Receipt) || !ValidId(Receipt) ||
        !O->TryGetStringField(TEXT("match_id"), Match) || !Match.Equals(Intent.Match, ESearchCase::IgnoreCase) ||
        !O->TryGetStringField(TEXT("from_user"), From) || !From.Equals(Intent.Owner, ESearchCase::IgnoreCase) ||
        !O->TryGetStringField(TEXT("to_user"), To) || !To.Equals(Intent.Recipient, ESearchCase::IgnoreCase) ||
        !O->TryGetStringField(TEXT("item_key"), Item) || Item != Intent.Item || !GiftCost(Item) ||
        !O->TryGetStringField(TEXT("idempotency_key"), Request) || !Request.Equals(Intent.Request, ESearchCase::IgnoreCase) ||
        !O->HasTypedField<EJson::Number>(TEXT("coin_cost")) || !O->TryGetNumberField(TEXT("coin_cost"), Cost) ||
        Cost != GiftCost(Intent.Item) || !O->TryGetBoolField(TEXT("duplicate"), Duplicate)) return false;
    Id = Receipt; return true;
}
bool DominonlineSocialProtocol::ValidName(const FString& Value)
{
    if (Value.TrimStartAndEnd().IsEmpty() || Value.Len() > 64) return false;
    for (TCHAR C : Value) if (C < 32 || C == 127) return false;
    return true;
}
TSharedPtr<FJsonObject> DominonlineSocialProtocol::Object(const FString& Json)
{
    TSharedPtr<FJsonObject> Result;
    if (Json.Len() > 262144 || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Result)) return nullptr;
    return Result;
}
FString DominonlineSocialProtocol::Write(const TSharedRef<FJsonObject>& Value)
{
    FString Result; FJsonSerializer::Serialize(Value, TJsonWriterFactory<>::Create(&Result)); return Result;
}
bool DominonlineSocialProtocol::ParseFriends(const FString& Json, TArray<FDominonlineSocialFriend>& Out)
{
    const auto Root = Object(Json); const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
    if (!Root || Root->HasField(TEXT("error")) || !Root->TryGetArrayField(TEXT("friends"), Rows) || Rows->Num() > 1000) return false;
    TArray<FDominonlineSocialFriend> Parsed; TSet<FString> Seen;
    for (const auto& Row : *Rows)
    {
        if (!Row || Row->Type != EJson::Object) return false;
        const auto O = Row->AsObject(); FDominonlineSocialFriend Friend; double Level = 0;
        if (!O->TryGetStringField(TEXT("id"), Friend.Id) || !ValidId(Friend.Id) || Seen.Contains(Friend.Id) ||
            !O->TryGetStringField(TEXT("friend_id"), Friend.FriendId) || !ValidId(Friend.FriendId) ||
            !O->TryGetStringField(TEXT("display_name"), Friend.DisplayName) || !ValidName(Friend.DisplayName) ||
            !O->HasTypedField<EJson::Number>(TEXT("level")) || !O->TryGetNumberField(TEXT("level"), Level) ||
            Level < 1 || Level > 100000 || FMath::FloorToDouble(Level) != Level ||
            !O->TryGetBoolField(TEXT("online"), Friend.bOnline) ||
            !O->TryGetStringField(TEXT("status"), Friend.Status) || !O->TryGetStringField(TEXT("direction"), Friend.Direction)) return false;
        if (Friend.Status == TEXT("accepted") ? Friend.Direction != TEXT("accepted") :
            (Friend.Status != TEXT("pending") || (Friend.Direction != TEXT("incoming") && Friend.Direction != TEXT("outgoing")))) return false;
        Friend.Level = int32(Level); Seen.Add(Friend.Id); Parsed.Add(MoveTemp(Friend));
    }
    Out = MoveTemp(Parsed); return true;
}
bool DominonlineSocialProtocol::ParseInvites(const FString& Json, TArray<FDominonlineSocialInvite>& Out)
{
    const auto Root = Object(Json); const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
    if (!Root || Root->HasField(TEXT("error")) || !Root->TryGetArrayField(TEXT("invites"), Rows) || Rows->Num() > 100) return false;
    TArray<FDominonlineSocialInvite> Parsed; TSet<FString> Seen;
    for (const auto& Row : *Rows)
    {
        if (!Row || Row->Type != EJson::Object) return false;
        const auto O = Row->AsObject(); FDominonlineSocialInvite Invite; FString Time;
        if (!O->TryGetStringField(TEXT("id"), Invite.Id) || !ValidId(Invite.Id) || Seen.Contains(Invite.Id) ||
            !O->TryGetStringField(TEXT("from_user"), Invite.FromUser) || !ValidId(Invite.FromUser) ||
            !O->TryGetStringField(TEXT("from_display_name"), Invite.FromDisplayName) || !ValidName(Invite.FromDisplayName) ||
            !O->TryGetStringField(TEXT("room_code"), Invite.RoomCode) || Invite.RoomCode.Len() != 6 ||
            !O->TryGetStringField(TEXT("expires_at"), Time) || !FDateTime::ParseIso8601(*Time, Invite.Expires)) return false;
        for (TCHAR C : Invite.RoomCode) if (!FString(TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789")).Contains(FString::Chr(C))) return false;
        if (Invite.Expires > FDateTime::UtcNow()) Parsed.Add(MoveTemp(Invite));
        Seen.Add(O->GetStringField(TEXT("id")));
    }
    Out = MoveTemp(Parsed); return true;
}
