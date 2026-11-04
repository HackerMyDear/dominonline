#pragma once
#include "CoreMinimal.h"
class FJsonObject;

struct FDominonlineSocialFriend
{
    FString Id, FriendId, DisplayName, Status, Direction;
    int32 Level = 1;
    bool bOnline = false;
};
struct FDominonlineSocialInvite
{
    FString Id, FromUser, FromDisplayName, RoomCode;
    FDateTime Expires;
};
struct FDominonlineTableGiftIntent
{
    FString Owner, Match, Recipient, Item, Request;
};
namespace DominonlineSocialProtocol
{
    DOMINONLINE_API bool ParseFriends(const FString& Json, TArray<FDominonlineSocialFriend>& Out);
    DOMINONLINE_API bool ParseInvites(const FString& Json, TArray<FDominonlineSocialInvite>& Out);
    DOMINONLINE_API FString Write(const TSharedRef<FJsonObject>& Object);
    DOMINONLINE_API TSharedPtr<FJsonObject> Object(const FString& Json);
    DOMINONLINE_API bool ValidId(const FString& Value);
    DOMINONLINE_API bool ValidName(const FString& Value);
    DOMINONLINE_API int32 GiftCost(const FString& Item);
    DOMINONLINE_API bool ParseGiftReceipt(const FString& Json, const FDominonlineTableGiftIntent& Intent, FString& ReceiptId);
}
