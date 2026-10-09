#pragma once
#include "CoreMinimal.h"
#include "DominonlineInventoryTypes.h"

struct FDominonlineGiftRecipient { FString UserId,Username,DisplayName; int32 Level=1; };
struct FDominonlineGiftIntent { FString OwnerId,RecipientId,Username,ItemKey,Reference,Message; };
struct FDominonlineGiftReceipt
{
 FString GiftId,RequestId,SenderId,RecipientId,Username,ItemKey,ItemId,InventoryId;
 int64 Cost=0,Balance=0; bool bDuplicate=false;
};
struct FDominonlineGiftHistoryRow
{
 FString GiftId,RequestId,SenderId,RecipientId,SenderUsername,SenderName,RecipientUsername,RecipientName,ItemKey,ItemName,Status,Message,CreatedAt;
 int64 Cost=0;bool bReceived=false,bRead=false;
};
namespace DominonlineGiftProtocol
{
 DOMINONLINE_API bool ValidUsername(const FString& Value);
 DOMINONLINE_API bool ValidMessage(const FString& Value);
 DOMINONLINE_API bool Giftable(const FDominonlineCosmeticItem& Item,int32 SenderLevel,int64 Balance);
 DOMINONLINE_API bool BalanceAfter(int64 Balance,int64 Cost,int64& After);
 DOMINONLINE_API FString Body(const FDominonlineGiftIntent& Intent);
 DOMINONLINE_API FString FieldBody(const TCHAR* Field,const FString& Value);
 DOMINONLINE_API bool ParseLookup(const FString& Json,const FString& Exact,TArray<FDominonlineGiftRecipient>& Out);
 DOMINONLINE_API bool ParseReceipt(const FString& Json,const FDominonlineGiftIntent& Intent,FDominonlineGiftReceipt& Out);
 DOMINONLINE_API bool ParseHistory(const FString& Json,const FString& Own,TArray<FDominonlineGiftHistoryRow>& Out,int64& Unread);
 DOMINONLINE_API FString SafeError(int32 Status,const FString& Json);
}
// Only a confirmed gift intent is persisted. No Auth tokens or passwords.
class IDominonlineGiftIntentStore
{
public:
 virtual ~IDominonlineGiftIntentStore()=default;
 virtual bool Load(const FString& Own,FDominonlineGiftIntent& Out,bool& Exists)=0;
 virtual bool Save(const FDominonlineGiftIntent& Intent)=0;
 virtual bool Clear(const FString& Own)=0;
};
namespace DominonlineGiftServices { DOMINONLINE_API TSharedRef<IDominonlineGiftIntentStore> IntentStore(); }
