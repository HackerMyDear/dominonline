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
namespace DominonlineSocialProtocol
{
    DOMINONLINE_API bool ParseBringFriendRewards(const FString& Json, TMap<FString, FDominonlineBringFriendReward>& Out);
    DOMINONLINE_API bool ParseBringFriendClaim(const FString& Json, bool& bAlreadyClaimed);
    DOMINONLINE_API bool ParseFriendRivalries(const FString& Json, TMap<FString, FDominonlineFriendRivalry>& Out);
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
