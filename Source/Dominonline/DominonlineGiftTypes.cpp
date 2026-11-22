#include "DominonlineGiftTypes.h"
#include "DominonlineRewardTypes.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
namespace DominonlineGiftInternal
{
 bool Object(const FString& Json,TSharedPtr<FJsonObject>& Out)
 {return Json.Len()<=262144&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Out,FJsonSerializer::EFlags::StoreNumbersAsStrings)&&Out.IsValid();}
 FString Write(const TSharedRef<FJsonObject>& Obj){FString Json;FJsonSerializer::Serialize(Obj,TJsonWriterFactory<>::Create(&Json));return Json;}
 bool Text(const TSharedPtr<FJsonObject>& O,const TCHAR* Field,FString& Out,int32 Max,bool Optional=false)
 {if(!O->TryGetStringField(Field,Out)){Out.Empty();return Optional&&(!O->HasField(Field)||O->HasTypedField<EJson::Null>(Field));}if(Out.Len()>Max||(!Optional&&Out.IsEmpty()))return false;for(TCHAR C:Out)if(C<32||C==127)return false;return true;}
 bool Id(const TSharedPtr<FJsonObject>& O,const TCHAR* Field,FString& Out){return Text(O,Field,Out,36)&&DominonlineRewardProtocol::ValidId(Out);}
 bool Number(const TSharedPtr<FJsonObject>& O,const TCHAR* Field,int64& Out)
 {FString V;if(!O->TryGetStringField(Field,V)||V.IsEmpty()||V.Len()>19)return false;Out=0;for(TCHAR C:V){if(C<'0'||C>'9'||Out>(MAX_int64-(C-'0'))/10)return false;Out=Out*10+C-'0';}return true;}
 bool ValidIntent(const FDominonlineGiftIntent& I)
 {return DominonlineRewardProtocol::ValidId(I.OwnerId)&&DominonlineRewardProtocol::ValidId(I.RecipientId)&&I.OwnerId!=I.RecipientId&&DominonlineRewardProtocol::ValidId(I.Reference)&&DominonlineGiftProtocol::ValidUsername(I.Username)&&DominonlineInventoryProtocol::ValidKey(I.ItemKey)&&DominonlineGiftProtocol::ValidMessage(I.Message);}
 class FIntentStore final:public IDominonlineGiftIntentStore
 {
  FString Path(const FString& Own) const{return FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Accounts"),TEXT("Gift-")+Own.ToLower()+TEXT(".json"));}
 public:
  bool Load(const FString& Own,FDominonlineGiftIntent& Out,bool& Exists) override
  {
   Out={};Exists=false;if(!DominonlineRewardProtocol::ValidId(Own))return false;const FString P=Path(Own);Exists=IFileManager::Get().FileExists(*P);if(!Exists)return true;
   if(IFileManager::Get().FileSize(*P)>4096)return false;FString Json;TSharedPtr<FJsonObject> O;
   if(!FFileHelper::LoadFileToString(Json,*P)||!Object(Json,O)||!Id(O,TEXT("owner"),Out.OwnerId)||!Id(O,TEXT("recipient"),Out.RecipientId)
    ||!Id(O,TEXT("reference"),Out.Reference)||!Text(O,TEXT("username"),Out.Username,20)||!Text(O,TEXT("item"),Out.ItemKey,64)||!Text(O,TEXT("message"),Out.Message,80,true))return false;
   return Out.OwnerId.Equals(Own,ESearchCase::IgnoreCase)&&ValidIntent(Out);
  }
  bool Save(const FDominonlineGiftIntent& I) override
  {
   if(!ValidIntent(I))return false;auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("owner"),I.OwnerId);O->SetStringField(TEXT("recipient"),I.RecipientId);O->SetStringField(TEXT("reference"),I.Reference);
   O->SetStringField(TEXT("username"),I.Username);O->SetStringField(TEXT("item"),I.ItemKey);O->SetStringField(TEXT("message"),I.Message);
   const FString P=Path(I.OwnerId),Temp=P+TEXT(".tmp");IFileManager::Get().MakeDirectory(*FPaths::GetPath(P),true);
   if(!FFileHelper::SaveStringToFile(Write(O),*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))return false;
   return IFileManager::Get().Move(*P,*Temp,true,true,false,true);
  }
  bool Clear(const FString& Own) override{return DominonlineRewardProtocol::ValidId(Own)&&IFileManager::Get().Delete(*Path(Own),false,true,true);}
 };
}

bool DominonlineGiftProtocol::ValidUsername(const FString& V)
{if(V.Len()<3||V.Len()>20)return false;for(TCHAR C:V)if(!((C>='a'&&C<='z')||(C>='A'&&C<='Z')||(C>='0'&&C<='9')||C=='_'))return false;return true;}
bool DominonlineGiftProtocol::ValidMessage(const FString& V){if(V.Len()>80)return false;for(TCHAR C:V)if(C<32||C==127||C=='<'||C=='>')return false;return true;}
bool DominonlineGiftProtocol::Giftable(const FDominonlineCosmeticItem& I,int32 Level,int64 Balance)
{return I.bGiftable&&I.bCoinPurchasable&&I.bHasCoinPrice&&I.CoinPrice>=0&&!I.bAdminGrantOnly&&(!I.bTournamentExclusive||I.bTournamentCoinPurchase)&&Level>=I.RequiredLevel&&Balance>=I.CoinPrice;}
bool DominonlineGiftProtocol::BalanceAfter(int64 Balance,int64 Cost,int64& After){After=0;if(Balance<0||Cost<0||Cost>Balance)return false;After=Balance-Cost;return true;}
FString DominonlineGiftProtocol::FieldBody(const TCHAR* Field,const FString& Value){auto O=MakeShared<FJsonObject>();O->SetStringField(Field,Value);return DominonlineGiftInternal::Write(O);}
FString DominonlineGiftProtocol::Body(const FDominonlineGiftIntent& I)
{auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("recipient_username"),I.Username);O->SetStringField(TEXT("cosmetic_key"),I.ItemKey);O->SetStringField(TEXT("gift_reference"),I.Reference);O->SetStringField(TEXT("gift_message"),I.Message);return DominonlineGiftInternal::Write(O);}
bool DominonlineGiftProtocol::ParseLookup(const FString& Json,const FString& Exact,TArray<FDominonlineGiftRecipient>& Out)
{
 Out.Empty();TArray<TSharedPtr<FJsonValue>> Rows;if(!ValidUsername(Exact)||Json.Len()>4096||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Rows,FJsonSerializer::EFlags::StoreNumbersAsStrings)||Rows.Num()>1)return false;
 for(const auto& V:Rows){const TSharedPtr<FJsonObject>* P=nullptr;if(!V->TryGetObject(P)||!P||!P->IsValid())return false;FDominonlineGiftRecipient R;int64 Level=0;
  if(!DominonlineGiftInternal::Id(*P,TEXT("user_id"),R.UserId)||!DominonlineGiftInternal::Text(*P,TEXT("username"),R.Username,20)||!R.Username.Equals(Exact,ESearchCase::IgnoreCase)||!DominonlineGiftInternal::Text(*P,TEXT("display_name"),R.DisplayName,32)||!DominonlineGiftInternal::Number(*P,TEXT("level"),Level)||Level<1||Level>MAX_int32)return false;
  R.Level=static_cast<int32>(Level);Out.Add(R);
 }return true;
}
bool DominonlineGiftProtocol::ParseReceipt(const FString& Json,const FDominonlineGiftIntent& I,FDominonlineGiftReceipt& Out)
{
 Out={};TSharedPtr<FJsonObject> O;FDominonlineGiftReceipt R;FString Status;
 if(!DominonlineGiftInternal::Object(Json,O)||!DominonlineGiftInternal::Id(O,TEXT("gift_id"),R.GiftId)||!DominonlineGiftInternal::Id(O,TEXT("request_id"),R.RequestId)||!R.RequestId.Equals(I.Reference,ESearchCase::IgnoreCase)
  ||!DominonlineGiftInternal::Id(O,TEXT("sender_user_id"),R.SenderId)||!R.SenderId.Equals(I.OwnerId,ESearchCase::IgnoreCase)||!DominonlineGiftInternal::Id(O,TEXT("recipient_user_id"),R.RecipientId)||!R.RecipientId.Equals(I.RecipientId,ESearchCase::IgnoreCase)
  ||!DominonlineGiftInternal::Text(O,TEXT("recipient_username"),R.Username,20)||!R.Username.Equals(I.Username,ESearchCase::IgnoreCase)||!DominonlineGiftInternal::Text(O,TEXT("item_key"),R.ItemKey,64)||R.ItemKey!=I.ItemKey
  ||!DominonlineGiftInternal::Id(O,TEXT("item_id"),R.ItemId)||!DominonlineGiftInternal::Id(O,TEXT("inventory_id"),R.InventoryId)||!DominonlineGiftInternal::Number(O,TEXT("coin_cost"),R.Cost)||!DominonlineGiftInternal::Number(O,TEXT("coin_balance"),R.Balance)
  ||!DominonlineGiftInternal::Text(O,TEXT("status"),Status,16)||Status!=TEXT("completed")||!O->TryGetBoolField(TEXT("duplicate"),R.bDuplicate))return false;
 Out=MoveTemp(R);return true;
}
bool DominonlineGiftProtocol::ParseHistory(const FString& Json,const FString& Own,TArray<FDominonlineGiftHistoryRow>& Out,int64& Unread)
{
 Out.Empty();Unread=0;TSharedPtr<FJsonObject> O;FString User;const TArray<TSharedPtr<FJsonValue>>* Rows;
 if(!DominonlineGiftInternal::Object(Json,O)||!DominonlineGiftInternal::Id(O,TEXT("user_id"),User)||!User.Equals(Own,ESearchCase::IgnoreCase)||!DominonlineGiftInternal::Number(O,TEXT("unread_count"),Unread)||!O->TryGetArrayField(TEXT("gifts"),Rows)||Rows->Num()>50)return false;
 TArray<FDominonlineGiftHistoryRow> Parsed;TSet<FString> Ids;
 for(const auto& V:*Rows){const TSharedPtr<FJsonObject>* P=nullptr;if(!V->TryGetObject(P)||!P||!P->IsValid())return false;FDominonlineGiftHistoryRow R;FDateTime Time;
  if(!DominonlineGiftInternal::Id(*P,TEXT("gift_id"),R.GiftId)||Ids.Contains(R.GiftId)||!DominonlineGiftInternal::Id(*P,TEXT("request_id"),R.RequestId)||!DominonlineGiftInternal::Id(*P,TEXT("sender_user_id"),R.SenderId)||!DominonlineGiftInternal::Id(*P,TEXT("recipient_user_id"),R.RecipientId)
   ||(!R.SenderId.Equals(Own,ESearchCase::IgnoreCase)&&!R.RecipientId.Equals(Own,ESearchCase::IgnoreCase))||!DominonlineGiftInternal::Text(*P,TEXT("sender_username"),R.SenderUsername,20)||!ValidUsername(R.SenderUsername)||!DominonlineGiftInternal::Text(*P,TEXT("sender_display_name"),R.SenderName,32)
   ||!DominonlineGiftInternal::Text(*P,TEXT("recipient_username"),R.RecipientUsername,20)||!ValidUsername(R.RecipientUsername)||!DominonlineGiftInternal::Text(*P,TEXT("recipient_display_name"),R.RecipientName,32)||!DominonlineGiftInternal::Text(*P,TEXT("item_key"),R.ItemKey,64)||!DominonlineInventoryProtocol::ValidKey(R.ItemKey)
   ||!DominonlineGiftInternal::Text(*P,TEXT("item_name"),R.ItemName,100)||!DominonlineGiftInternal::Text(*P,TEXT("status"),R.Status,16)||!TArray<FString>{TEXT("pending"),TEXT("completed"),TEXT("rejected"),TEXT("refunded")}.Contains(R.Status)
   ||!DominonlineGiftInternal::Text(*P,TEXT("message"),R.Message,80,true)||!ValidMessage(R.Message)||!DominonlineGiftInternal::Text(*P,TEXT("created_at"),R.CreatedAt,64)||!FDateTime::ParseIso8601(*R.CreatedAt,Time)||!DominonlineGiftInternal::Number(*P,TEXT("coin_cost"),R.Cost)
   ||!(*P)->TryGetBoolField(TEXT("is_received"),R.bReceived)||!(*P)->TryGetBoolField(TEXT("is_read"),R.bRead)||R.bReceived!=R.RecipientId.Equals(Own,ESearchCase::IgnoreCase))return false;
  Ids.Add(R.GiftId);Parsed.Add(MoveTemp(R));
 }Out=MoveTemp(Parsed);return true;
}
FString DominonlineGiftProtocol::SafeError(int32 Status,const FString& Json)
{
 TSharedPtr<FJsonObject> O;FString Code;if(DominonlineGiftInternal::Object(Json,O)&&!O->TryGetStringField(TEXT("message"),Code))O->TryGetStringField(TEXT("error"),Code);
 if(Code==TEXT("gift_self_denied"))return TEXT("Özünüzə hədiyyə göndərə bilməzsiniz.");
 if(Code==TEXT("gift_insufficient_coins"))return TEXT("Coin balansınız kifayət etmir.");
 if(Code==TEXT("gift_already_owned"))return TEXT("Bu əşya artıq alıcıya məxsusdur.");
 if(Code==TEXT("gift_level_required"))return TEXT("Göndərmək üçün səviyyəniz kifayət etmir.");
 if(Code==TEXT("gift_sender_too_new"))return TEXT("Hədiyyə göndərmək üçün ən azı 5 online matç tamamlamalısınız.");
 if(Code==TEXT("gift_not_giftable")||Code==TEXT("gift_item_unavailable"))return TEXT("Bu əşya hədiyyə edilə bilməz.");
 if(Code==TEXT("gift_rate_limited"))return TEXT("Bir dəqiqə gözləyib yenidən cəhd edin.");
 if(Code==TEXT("gift_invalid_message"))return TEXT("Mesaj 80 simvoladək sadə mətn olmalıdır.");
 if(Code==TEXT("gift_recipient_not_found"))return TEXT("Bu istifadəçi adı tapılmadı.");
 if(Code==TEXT("gift_reference_conflict"))return TEXT("Əvvəlki sorğunun nəticəsini yoxlayın.");
 return Status==0||Status>=500?TEXT("Bağlantı yoxlanmadı. Eyni hədiyyə üçün yenidən cəhd edin."):TEXT("Hədiyyə sorğusu qəbul edilmədi. Sessiyanı və seçimi yoxlayın.");
}
TSharedRef<IDominonlineGiftIntentStore> DominonlineGiftServices::IntentStore(){return MakeShared<DominonlineGiftInternal::FIntentStore>();}
