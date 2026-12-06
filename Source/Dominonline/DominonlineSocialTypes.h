#pragma once
#include "CoreMinimal.h"
#include "HAL/PlatformTime.h"
class FJsonObject;

struct FDominonlineBringFriendReward
{
    int32 SharedMatches = 0, Needed = 3;
    bool bClaimable = false, bClaimed = false;
};

struct FDominonlineFriendRivalry
{
    int32 MyWins = 0, TheirWins = 0, TogetherGames = 0, TogetherWins = 0;
};

/** One headline of the weekly friend newspaper (get_friend_newspaper). */
struct FDominonlineNewsItem
{
    FString Kind, AId, AName, BId, BName;
    int32 N = 0, M = 0;
};

/** "Bizim stol": a named permanent table of up to four friends (list_friend_tables). */
struct FDominonlineFriendTableMember
{
    FString UserId, Name;
    bool bOwner = false, bMe = false;
    int32 Wins = 0, Games = 0;
};
struct FDominonlineFriendTable
{
    FString Id, Name;
    bool bOwner = false;
    int32 Matches = 0;
    int64 LastPlayedMs = 0;
    TArray<FDominonlineFriendTableMember> Members;
};

struct FDominonlineSocialFriend
{
    FString Id, FriendId, DisplayName, Status, Direction;
    int32 Level = 1;
    bool bOnline = false;
    /** 8-digit player ID (0 when the server did not send one). */
    int64 PlayerNumber = 0;
};
struct FDominonlineBlockedPlayer
{
    FString UserId, DisplayName;
    /** 8-digit player ID (0 when the server did not send one). */
    int64 PlayerNumber = 0;
};
struct FDominonlineSocialInvite
{
    FString Id, FromUser, FromDisplayName, RoomCode;
    /** Friends-vs-bots invites carry the Cloudflare match id instead of a room code. */
    FString MatchId;
    bool bFriendsVsBots = false;
    FDateTime Expires;
    /** Monotonic expiry deadline (FPlatformTime::Seconds() + remaining seconds).
     *  Zero when unset (legacy fixtures that only populate Expires). */
    double ExpiresAtMonotonic = 0.0;
    bool IsExpired(double NowMonotonic = FPlatformTime::Seconds()) const
    {
        return ExpiresAtMonotonic > 0.0 ? (NowMonotonic >= ExpiresAtMonotonic) : (Expires <= FDateTime::UtcNow());
    }
};
struct FDominonlineTableGiftIntent
{
    FString Owner, Match, Recipient, Item, Request;
};
/** Headline + body (OutBody) for one newspaper item, from the reader's point of view (MyId). */
DOMINONLINE_API FString DominoFriendNewspaperHeadline(const FDominonlineNewsItem& Item, const FString& MyId, bool bAzerbaijani, FString& OutBody);
namespace DominonlineSocialProtocol
{
    DOMINONLINE_API bool ParseBringFriendRewards(const FString& Json, TMap<FString, FDominonlineBringFriendReward>& Out);
    DOMINONLINE_API bool ParseBringFriendClaim(const FString& Json, bool& bAlreadyClaimed);
    DOMINONLINE_API bool ParseFriendRivalries(const FString& Json, TMap<FString, FDominonlineFriendRivalry>& Out);
    DOMINONLINE_API bool ParseFriendNewspaper(const FString& Json, TArray<FDominonlineNewsItem>& Out);
    DOMINONLINE_API bool ParseFriendTables(const FString& Json, TArray<FDominonlineFriendTable>& Out);
    /** Same rules as the server: 3-24 letters/digits/space/.'-, at least one letter. Returns the cleaned name or empty. */
    DOMINONLINE_API FString CleanTableName(const FString& Name);
    DOMINONLINE_API bool ParseFriends(const FString& Json, TArray<FDominonlineSocialFriend>& Out);
    DOMINONLINE_API bool ParseBlocked(const FString& Json, TArray<FDominonlineBlockedPlayer>& Out);
    DOMINONLINE_API bool ParseInvites(const FString& Json, TArray<FDominonlineSocialInvite>& Out,
        double NowMonotonic = -1.0, const FDateTime* ReferenceUtc = nullptr);
    DOMINONLINE_API FString Write(const TSharedRef<FJsonObject>& Object);
    DOMINONLINE_API TSharedPtr<FJsonObject> Object(const FString& Json);
    DOMINONLINE_API bool ValidId(const FString& Value);
    DOMINONLINE_API bool ValidName(const FString& Value);
    DOMINONLINE_API bool ValidReportReason(const FString& Reason);
    DOMINONLINE_API int32 GiftCost(const FString& Item);
    DOMINONLINE_API bool ParseGiftReceipt(const FString& Json, const FDominonlineTableGiftIntent& Intent, FString& ReceiptId);
}
