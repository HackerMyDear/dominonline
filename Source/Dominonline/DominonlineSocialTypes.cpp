#include "DominonlineSocialTypes.h"
#include "DominoTransportProtocol.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

bool DominonlineSocialProtocol::ParseBringFriendRewards(const FString& Json, TMap<FString, FDominonlineBringFriendReward>& Out)
{
    TArray<TSharedPtr<FJsonValue>> Rows;
    if (Json.Len() > 262144 || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Rows) || Rows.Num() > 1000) return false;
    TMap<FString, FDominonlineBringFriendReward> Parsed;
    for (const auto& Row : Rows)
    {
        if (!Row || Row->Type != EJson::Object) return false;
        const auto O = Row->AsObject(); FString Id; FDominonlineBringFriendReward R; double Matches = 0, Needed = 0;
        if (!O->TryGetStringField(TEXT("friend_id"), Id) || !ValidId(Id)
            || !O->HasTypedField<EJson::Number>(TEXT("shared_matches")) || !O->TryGetNumberField(TEXT("shared_matches"), Matches)
            || !FMath::IsFinite(Matches) || Matches < 0 || Matches > MAX_int32 || FMath::FloorToDouble(Matches) != Matches
            || !O->HasTypedField<EJson::Number>(TEXT("needed")) || !O->TryGetNumberField(TEXT("needed"), Needed) || Needed != 3
            || !O->TryGetBoolField(TEXT("claimable"), R.bClaimable) || !O->TryGetBoolField(TEXT("claimed"), R.bClaimed)
            || (R.bClaimable && (Matches < Needed || R.bClaimed)) || O->HasField(TEXT("error"))) return false;
        Id.ToLowerInline();
        if (Parsed.Contains(Id)) return false;
        R.SharedMatches = int32(Matches); R.Needed = int32(Needed); Parsed.Add(Id, R);
    }
    Out = MoveTemp(Parsed); return true;
}

bool DominonlineSocialProtocol::ParseBringFriendClaim(const FString& Json, bool& bAlreadyClaimed)
{
    const auto O = Object(Json); bool Already = false, Claimed = false; double Coins = 0, Balance = 0;
    if (!O || O->HasField(TEXT("error"))) return false;
    // TryGetBoolField also converts JSON strings and numbers; receipts require booleans.
    if (O->HasTypedField<EJson::Boolean>(TEXT("already_claimed"))
        && O->TryGetBoolField(TEXT("already_claimed"), Already) && Already && !O->HasField(TEXT("claimed")))
    { bAlreadyClaimed = true; return true; }
    if (O->HasField(TEXT("already_claimed")) || !O->HasTypedField<EJson::Boolean>(TEXT("claimed"))
        || !O->TryGetBoolField(TEXT("claimed"), Claimed) || !Claimed
        || !O->HasTypedField<EJson::Number>(TEXT("coins")) || !O->TryGetNumberField(TEXT("coins"), Coins) || Coins != 100
        || !O->HasTypedField<EJson::Number>(TEXT("coin_balance")) || !O->TryGetNumberField(TEXT("coin_balance"), Balance)
        || !FMath::IsFinite(Balance) || Balance < 100 || Balance > 9223372036854775807.0 || FMath::FloorToDouble(Balance) != Balance) return false;
    bAlreadyClaimed = false; return true;
}

bool DominonlineSocialProtocol::ParseFriendRivalries(const FString& Json, TMap<FString, FDominonlineFriendRivalry>& Out)
{
    TArray<TSharedPtr<FJsonValue>> Rows;
    if (Json.Len() > 262144 || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Rows) || Rows.Num() > 1000) return false;
    TMap<FString, FDominonlineFriendRivalry> Parsed;
    for (const auto& Row : Rows)
    {
        if (!Row || Row->Type != EJson::Object) return false;
        const auto O = Row->AsObject(); FString Id; FDominonlineFriendRivalry R;
        if (!O->TryGetStringField(TEXT("friend_id"), Id) || !ValidId(Id)) return false;
        Id.ToLowerInline();
        if (Parsed.Contains(Id)) return false;
        auto Count = [&O](const TCHAR* Field, int32& OutCount)
        {
            double Value = 0;
            if (!O->HasTypedField<EJson::Number>(Field) || !O->TryGetNumberField(Field, Value) || !FMath::IsFinite(Value)
                || Value < 0 || Value > MAX_int32 || FMath::FloorToDouble(Value) != Value) return false;
            OutCount = int32(Value); return true;
        };
        if (!Count(TEXT("my_wins"), R.MyWins) || !Count(TEXT("their_wins"), R.TheirWins)
            || !Count(TEXT("together_games"), R.TogetherGames) || !Count(TEXT("together_wins"), R.TogetherWins)
            || R.TogetherWins > R.TogetherGames) return false;
        Parsed.Add(Id, R);
    }
    Out = MoveTemp(Parsed); return true;
}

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
        // The first classic tea of the day is free ("Çay məndən"); every other cost is exact.
        (Cost != GiftCost(Intent.Item) && !(Cost == 0 && Intent.Item == TEXT("drink_classic_tea"))) || !O->TryGetBoolField(TEXT("duplicate"), Duplicate)) return false;
    Id = Receipt; return true;
}
bool DominonlineSocialProtocol::ValidName(const FString& Value)
{
    if (Value.TrimStartAndEnd().IsEmpty() || Value.Len() > 64) return false;
    for (TCHAR C : Value) if (C < 32 || C == 127) return false;
    return true;
}
bool DominonlineSocialProtocol::ValidReportReason(const FString& Reason)
{
    return Reason == TEXT("abuse") || Reason == TEXT("cheating") || Reason == TEXT("name")
        || Reason == TEXT("spam") || Reason == TEXT("other");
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
        double Number = 0; // Optional display field (20261129130000_player_number.sql).
        if (O->HasTypedField<EJson::Number>(TEXT("player_number")) && O->TryGetNumberField(TEXT("player_number"), Number)
            && Number >= 10000000. && Number <= 99999999. && FMath::FloorToDouble(Number) == Number)
            Friend.PlayerNumber = int64(Number);
        Friend.Level = int32(Level); Seen.Add(Friend.Id); Parsed.Add(MoveTemp(Friend));
    }
    Out = MoveTemp(Parsed); return true;
}
bool DominonlineSocialProtocol::ParseBlocked(const FString& Json, TArray<FDominonlineBlockedPlayer>& Out)
{
    const auto Root = Object(Json); const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
    if (!Root || Root->HasField(TEXT("error")) || !Root->TryGetArrayField(TEXT("blocked"), Rows) || Rows->Num() > 500) return false;
    TArray<FDominonlineBlockedPlayer> Parsed; TSet<FString> Seen;
    for (const auto& Row : *Rows)
    {
        if (!Row || Row->Type != EJson::Object) return false;
        const auto O = Row->AsObject(); FDominonlineBlockedPlayer Entry;
        if (!O->TryGetStringField(TEXT("user_id"), Entry.UserId) || !ValidId(Entry.UserId) || Seen.Contains(Entry.UserId) ||
            !O->TryGetStringField(TEXT("display_name"), Entry.DisplayName) || !ValidName(Entry.DisplayName)) return false;
        double Number = 0;
        if (O->HasTypedField<EJson::Number>(TEXT("player_number")) && O->TryGetNumberField(TEXT("player_number"), Number)
            && Number >= 10000000. && Number <= 99999999. && FMath::FloorToDouble(Number) == Number)
            Entry.PlayerNumber = int64(Number);
        Seen.Add(Entry.UserId); Parsed.Add(MoveTemp(Entry));
    }
    Out = MoveTemp(Parsed); return true;
}
bool DominonlineSocialProtocol::ParseInvites(const FString& Json, TArray<FDominonlineSocialInvite>& Out,
    double NowMonotonic, const FDateTime* ReferenceUtc)
{
    const auto Root = Object(Json); const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
    if (!Root || Root->HasField(TEXT("error")) || !Root->TryGetArrayField(TEXT("invites"), Rows) || Rows->Num() > 100) return false;
    FDateTime ServerNow;
    bool bHasServerNow = false;
    FString ServerNowStr;
    if (Root->TryGetStringField(TEXT("server_now"), ServerNowStr))
    {
        if (!FDateTime::ParseIso8601(*ServerNowStr, ServerNow)) return false;
        bHasServerNow = true;
    }
    else if (ReferenceUtc)
    {
        ServerNow = *ReferenceUtc;
        bHasServerNow = true;
    }
    const double BaseMonotonic = NowMonotonic >= 0.0 ? NowMonotonic : FPlatformTime::Seconds();
    TArray<FDominonlineSocialInvite> Parsed; TSet<FString> Seen;
    for (const auto& Row : *Rows)
    {
        if (!Row || Row->Type != EJson::Object) return false;
        const auto O = Row->AsObject(); FDominonlineSocialInvite Invite; FString Time;
        if (!O->TryGetStringField(TEXT("id"), Invite.Id) || !ValidId(Invite.Id) || Seen.Contains(Invite.Id) ||
            !O->TryGetStringField(TEXT("from_user"), Invite.FromUser) || !ValidId(Invite.FromUser) ||
            !O->TryGetStringField(TEXT("from_display_name"), Invite.FromDisplayName) || !ValidName(Invite.FromDisplayName) ||
            !O->TryGetStringField(TEXT("expires_at"), Time) || !FDateTime::ParseIso8601(*Time, Invite.Expires)) return false;
        FString Kind;
        O->TryGetStringField(TEXT("kind"), Kind);
        if (Kind == TEXT("friends_vs_bots"))
        {
            // Code-free friends-vs-bots invite (20261129120000_fvb_friend_invites.sql). The match id is
            // not listed; accept_room_invite returns it after the server checks the invite.
            if (O->TryGetStringField(TEXT("match_id"), Invite.MatchId) && !DominoTransportProtocol::IsValidMatchId(Invite.MatchId)) return false;
            Invite.bFriendsVsBots = true;
        }
        else if (!Kind.IsEmpty() && Kind != TEXT("room"))
        {
            // A future invite kind must not hide the invites this client understands.
            Seen.Add(Invite.Id);
            continue;
        }
        else
        {
            if (!O->TryGetStringField(TEXT("room_code"), Invite.RoomCode) || Invite.RoomCode.Len() != 6) return false;
            for (TCHAR C : Invite.RoomCode) if (!FString(TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789")).Contains(FString::Chr(C))) return false;
        }
        // Compute remaining lifetime relative to the server (expires_in_seconds or server_now)
        // and anchor it on the monotonic clock so phone wall-clock skew never drops invites.
        double RemainingSeconds = 0.0;
        if (O->HasTypedField<EJson::Number>(TEXT("expires_in_seconds")))
        {
            if (!O->TryGetNumberField(TEXT("expires_in_seconds"), RemainingSeconds) || !FMath::IsFinite(RemainingSeconds)) return false;
        }
        else if (bHasServerNow)
        {
            RemainingSeconds = (Invite.Expires - ServerNow).GetTotalSeconds();
        }
        else
        {
            RemainingSeconds = (Invite.Expires - FDateTime::UtcNow()).GetTotalSeconds();
        }
        if (RemainingSeconds > 0.0)
        {
            Invite.ExpiresAtMonotonic = BaseMonotonic + RemainingSeconds;
            Parsed.Add(MoveTemp(Invite));
        }
        Seen.Add(O->GetStringField(TEXT("id")));
    }
    Out = MoveTemp(Parsed); return true;
}
