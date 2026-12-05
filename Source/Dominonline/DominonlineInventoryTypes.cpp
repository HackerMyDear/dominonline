#include "DominonlineInventoryTypes.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineRewardTypes.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
namespace
{
 bool InventoryObject(const FString& Json,TSharedPtr<FJsonObject>& Out)
 {return Json.Len()<=1048576 && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Out,FJsonSerializer::EFlags::StoreNumbersAsStrings) && Out.IsValid();}
 bool InventoryNumber(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Field,int64& Out)
 {
  FString InventoryText;if(!Obj->TryGetStringField(Field,InventoryText) || InventoryText.IsEmpty() || InventoryText.Len()>19)return false;
  Out=0;for(TCHAR C:InventoryText){if(C<'0'||C>'9'||Out>(MAX_int64-(C-'0'))/10)return false;Out=Out*10+C-'0';}return true;
 }
 bool InventoryText(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Field,FString& Out,int32 Max,bool Required=true)
 {
  if(!Obj->TryGetStringField(Field,Out)){Out.Empty();return !Required && (!Obj->HasField(Field)||Obj->HasTypedField<EJson::Null>(Field));}
  if(Out.Len()>Max || (Required && Out.IsEmpty()))return false;
  for(TCHAR C:Out)if(C<32 || C==127)return false;return true;
 }
 bool InventoryId(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Field,FString& Out)
 {return InventoryText(Obj,Field,Out,36) && DominonlineRewardProtocol::ValidId(Out);}
 FString InventoryWrite(const TSharedRef<FJsonObject>& Obj)
 {FString Json;FJsonSerializer::Serialize(Obj,TJsonWriterFactory<>::Create(&Json));return Json;}
 bool InventoryColor(const FString& Value,FLinearColor& Out)
 {
  if(Value.Len()!=7 || Value[0]!='#')return false;
  for(int32 I=1;I<7;++I)if(!FChar::IsHexDigit(Value[I]))return false;
  Out=FLinearColor::FromSRGBColor(FColor::FromHex(Value));return true;
 }
}
bool DominonlineInventoryProtocol::ValidKey(const FString& Value,int32 Max)
{
 if(Value.IsEmpty() || Value.Len()>Max || Value[0]<'a' || Value[0]>'z')return false;
 for(TCHAR C:Value)if((C<'a'||C>'z') && (C<'0'||C>'9') && C!='_')return false;return true;
}
FDominonlineNameStyle DominonlineInventoryProtocol::ParseNameStyle(const FString& Metadata)
{
 FDominonlineNameStyle Style;TSharedPtr<FJsonObject> Obj;if(Metadata.Len()>16384 || !InventoryObject(Metadata,Obj))return Style;
 FString Value;if(Obj->TryGetStringField(TEXT("text_color"),Value))InventoryColor(Value,Style.TextColor);
 if(Obj->TryGetStringField(TEXT("outline_color"),Value))InventoryColor(Value,Style.OutlineColor);
 int64 Outline=0;if(InventoryNumber(Obj,TEXT("outline_strength"),Outline))Style.OutlineStrength=static_cast<int32>(FMath::Min<int64>(Outline,2));
 double Glow=0;if(Obj->TryGetNumberField(TEXT("glow_strength"),Glow) && FMath::IsFinite(Glow))Style.GlowStrength=FMath::Clamp(static_cast<float>(Glow),0.f,0.2f);
 Obj->TryGetBoolField(TEXT("animated"),Style.bAnimated);
 // Only local, known aliases; no path or material lookup is ever performed.
 if(Obj->TryGetStringField(TEXT("badge_key"),Value) && (Value.Equals(TEXT("premium"),ESearchCase::CaseSensitive)||Value.Equals(TEXT("champion"),ESearchCase::CaseSensitive)))Style.BadgeKey=Value;
 if(Obj->TryGetStringField(TEXT("frame_key"),Value) && Value.Equals(TEXT("brass"),ESearchCase::CaseSensitive))Style.FrameKey=Value;
 return Style;
}
void DominonlineInventoryProtocol::ParseSeason(const FString& Metadata,const FDateTime& ServerTime,FDominonlineCosmeticItem& Item)
{
 Item.SeasonKey.Empty();Item.bSeasonPass=false;Item.bSeasonSaleOpen=true;
 TSharedPtr<FJsonObject> Obj;if(Metadata.Len()>16384 || !InventoryObject(Metadata,Obj))return;
 FString Season;if(Obj->TryGetStringField(TEXT("season"),Season) && ValidKey(Season,48))Item.SeasonKey=Season;
 // StoreNumbersAsStrings keeps booleans as booleans.
 bool bPass=false;Obj->TryGetBoolField(TEXT("season_pass"),bPass);Item.bSeasonPass=bPass && !Item.SeasonKey.IsEmpty();
 if(!Item.bSeasonPass)return;
 FString FromText,ToText;FDateTime From,To;
 // A pass without a readable window never sells from the client; the server guard decides anyway.
 if(!Obj->TryGetStringField(TEXT("sale_from"),FromText)||!Obj->TryGetStringField(TEXT("sale_to"),ToText)
  ||!FDateTime::ParseIso8601(*FromText,From)||!FDateTime::ParseIso8601(*ToText,To)){Item.bSeasonSaleOpen=false;return;}
 Item.bSeasonSaleOpen=ServerTime>=From && ServerTime<=To;
}
FString DominonlineInventoryProtocol::Body(const FString& Key,const FString& Category,const FString& Request)
{
 auto Obj=MakeShared<FJsonObject>();if(!Key.IsEmpty())Obj->SetStringField(TEXT("cosmetic_key"),Key);
 if(!Category.IsEmpty())Obj->SetStringField(TEXT("slot_category"),Category);
 if(!Request.IsEmpty())Obj->SetStringField(TEXT("purchase_reference"),Request);return InventoryWrite(Obj);
}
bool DominonlineInventoryProtocol::ParseSnapshot(const FString& Json,const FString& OwnUser,FDominonlineInventorySnapshot& Out)
{
 Out={};FDominonlineInventorySnapshot Parsed;TSharedPtr<FJsonObject> Obj;FString Time;FDateTime ServerTime;int64 Level=0;
 const TArray<TSharedPtr<FJsonValue>> *Categories,*Catalog,*Owned,*Equipped;
 if(!InventoryObject(Json,Obj) || !InventoryId(Obj,TEXT("user_id"),Parsed.UserId) || !Parsed.UserId.Equals(OwnUser,ESearchCase::IgnoreCase)
  || !InventoryNumber(Obj,TEXT("profile_level"),Level) || Level<1 || Level>MAX_int32
  || !InventoryText(Obj,TEXT("server_time"),Time,64) || !FDateTime::ParseIso8601(*Time,ServerTime)
  || !Obj->TryGetArrayField(TEXT("categories"),Categories) || Categories->Num()>128
  || !Obj->TryGetArrayField(TEXT("catalog"),Catalog) || Catalog->Num()>1000
  || !Obj->TryGetArrayField(TEXT("owned"),Owned) || Owned->Num()>2000
  || !Obj->TryGetArrayField(TEXT("equipped"),Equipped) || Equipped->Num()>128)return false;
 for(const auto& Value:*Categories)
 {
  const TSharedPtr<FJsonObject>* C=nullptr;if(!Value->TryGetObject(C))return false;FString Key;
  if(!C || !C->IsValid() || !InventoryText(*C,TEXT("category"),Key,48) || !ValidKey(Key,48) || Parsed.Categories.Contains(Key))return false;
  Parsed.Categories.Add(Key);
 }
 TSet<FString> ItemIds,ItemKeys;
 for(const auto& Value:*Catalog)
 {
  const TSharedPtr<FJsonObject>* C=nullptr;if(!Value->TryGetObject(C))return false;if(!C || !C->IsValid())return false;const auto Item=*C;FDominonlineCosmeticItem I;int64 Required=0,Max=0;bool Active=false;
  if(!InventoryId(Item,TEXT("id"),I.ItemId) || ItemIds.Contains(I.ItemId.ToLower()) || !InventoryText(Item,TEXT("item_key"),I.ItemKey,64) || !ValidKey(I.ItemKey) || ItemKeys.Contains(I.ItemKey)
   || !InventoryText(Item,TEXT("display_name"),I.DisplayName,100) || !InventoryText(Item,TEXT("description"),I.Description,1000,false)
   || !InventoryText(Item,TEXT("category"),I.Category,48) || !ValidKey(I.Category,48) || !Parsed.Categories.Contains(I.Category)
   || !InventoryText(Item,TEXT("rarity"),I.Rarity,48) || !ValidKey(I.Rarity,48)
   || !InventoryNumber(Item,TEXT("required_level"),Required) || Required<1 || Required>MAX_int32
   || !Item->TryGetBoolField(TEXT("is_active"),Active) || !Active
   || !Item->TryGetBoolField(TEXT("is_giftable"),I.bGiftable) || !Item->TryGetBoolField(TEXT("is_purchasable_with_coins"),I.bCoinPurchasable)
   || !Item->TryGetBoolField(TEXT("is_tournament_exclusive"),I.bTournamentExclusive) || !Item->TryGetBoolField(TEXT("allow_tournament_coin_purchase"),I.bTournamentCoinPurchase)
   || !Item->TryGetBoolField(TEXT("is_admin_grant_only"),I.bAdminGrantOnly) || !Item->TryGetBoolField(TEXT("is_real_money"),I.bRealMoney)
   || !InventoryText(Item,TEXT("real_money_sku"),I.RealMoneySku,128,false) || !Item->TryGetBoolField(TEXT("is_stackable"),I.bStackable))return false;
  I.RequiredLevel=static_cast<int32>(Required);I.bLockedByLevel=Required>Level;
  I.bHasCoinPrice=!Item->HasTypedField<EJson::Null>(TEXT("coin_price"));
  if(I.bHasCoinPrice && !InventoryNumber(Item,TEXT("coin_price"),I.CoinPrice))return false;
  if(I.bCoinPurchasable && !I.bHasCoinPrice)return false;
  if(Item->HasTypedField<EJson::Null>(TEXT("max_owned")))I.MaxOwned=0;
  else {if(!InventoryNumber(Item,TEXT("max_owned"),Max)||Max<1||Max>MAX_int32)return false;I.MaxOwned=static_cast<int32>(Max);}
  if(!I.bStackable && I.MaxOwned!=1)return false;
  const TSharedPtr<FJsonObject>* Metadata;if(!Item->TryGetObjectField(TEXT("metadata"),Metadata))return false;
  I.Metadata=InventoryWrite(Metadata->ToSharedRef());if(I.Metadata.Len()>16384)return false;I.NameStyle=ParseNameStyle(I.Metadata);
  ParseSeason(I.Metadata,ServerTime,I);
  ItemIds.Add(I.ItemId.ToLower());ItemKeys.Add(I.ItemKey);Parsed.Catalog.Add(I);
 }
 TSet<FString> OwnedIds,InventoryIds;
 for(const auto& Value:*Owned)
 {
  const TSharedPtr<FJsonObject>* C=nullptr;if(!Value->TryGetObject(C))return false;if(!C || !C->IsValid())return false;const auto Row=*C;FDominonlineOwnedCosmetic V;FString User;int64 Qty=0;FDateTime Acquired,Expires;
  if(!InventoryId(Row,TEXT("id"),V.InventoryId) || InventoryIds.Contains(V.InventoryId.ToLower()) || !InventoryId(Row,TEXT("user_id"),User) || !User.Equals(OwnUser,ESearchCase::IgnoreCase)
   || !InventoryId(Row,TEXT("item_id"),V.ItemId) || OwnedIds.Contains(V.ItemId.ToLower()) || !InventoryNumber(Row,TEXT("quantity"),Qty) || Qty<1 || Qty>MAX_int32
   || !InventoryText(Row,TEXT("acquisition_source"),V.AcquisitionSource,32) || !InventoryText(Row,TEXT("acquisition_reference"),V.AcquisitionReference,128,false)
   || !InventoryText(Row,TEXT("acquired_at"),V.AcquiredAt,64) || !FDateTime::ParseIso8601(*V.AcquiredAt,Acquired)
   || !InventoryText(Row,TEXT("expires_at"),V.ExpiresAt,64,false))return false;
  if(!V.ExpiresAt.IsEmpty()){if(!FDateTime::ParseIso8601(*V.ExpiresAt,Expires)||Expires<=Acquired)return false;V.bExpired=Expires<=ServerTime;}
  V.Quantity=static_cast<int32>(Qty);OwnedIds.Add(V.ItemId.ToLower());InventoryIds.Add(V.InventoryId.ToLower());Parsed.Owned.Add(V);
  for(auto& I:Parsed.Catalog)if(I.ItemId.Equals(V.ItemId,ESearchCase::IgnoreCase))I.bOwned=!V.bExpired;
 }
 TSet<FString> Slots;
 for(const auto& Value:*Equipped)
 {
  const TSharedPtr<FJsonObject>* C=nullptr;if(!Value->TryGetObject(C))return false;if(!C || !C->IsValid())return false;FDominonlineEquippedCosmetics E;
  if(!InventoryText(*C,TEXT("category"),E.Category,48)||Slots.Contains(E.Category)||!InventoryId(*C,TEXT("item_id"),E.ItemId))return false;
  auto* Item=Parsed.Catalog.FindByPredicate([&](const auto& I){return I.ItemId.Equals(E.ItemId,ESearchCase::IgnoreCase);});
  if(!Item || !Item->Category.Equals(E.Category,ESearchCase::CaseSensitive) || !Item->bOwned || Item->bLockedByLevel)return false;
  Item->bEquipped=true;Slots.Add(E.Category);Parsed.Equipped.Add(E);
 }
 Out=MoveTemp(Parsed);return true;
}
bool DominonlineInventoryProtocol::ParsePurchase(const FString& Json,const FString& OwnUser,const FString& Key,const FString& Request,FDominonlinePurchaseResult& Out)
{
 Out={};FDominonlinePurchaseResult R;TSharedPtr<FJsonObject> Obj;FString User;int64 Qty=0;
 if(!InventoryObject(Json,Obj)||!InventoryId(Obj,TEXT("user_id"),User)||!User.Equals(OwnUser,ESearchCase::IgnoreCase)
  ||!InventoryId(Obj,TEXT("request_id"),R.RequestId)||!R.RequestId.Equals(Request,ESearchCase::IgnoreCase)
  ||!InventoryId(Obj,TEXT("item_id"),R.ItemId)||!InventoryId(Obj,TEXT("inventory_id"),R.InventoryId)
  ||!InventoryText(Obj,TEXT("item_key"),R.ItemKey,64)||!R.ItemKey.Equals(Key,ESearchCase::CaseSensitive)
  ||!InventoryNumber(Obj,TEXT("amount_paid"),R.AmountPaid)||!InventoryNumber(Obj,TEXT("coin_balance"),R.CoinBalance)
  ||!InventoryNumber(Obj,TEXT("quantity"),Qty)||Qty<1||Qty>MAX_int32||!Obj->TryGetBoolField(TEXT("duplicate"),R.bDuplicate))return false;
 R.Quantity=static_cast<int32>(Qty);Out=R;return true;
}
FString DominonlineInventoryProtocol::SafeError(int32 Status,const FString& Json)
{
 TSharedPtr<FJsonObject> Obj;FString Message;if(InventoryObject(Json,Obj))Obj->TryGetStringField(TEXT("message"),Message);
 if(Message.Equals(TEXT("cosmetic_insufficient_coins"),ESearchCase::CaseSensitive))return TEXT("Coin balansınız kifayət etmir.");
 if(Message.Equals(TEXT("cosmetic_level_locked"),ESearchCase::CaseSensitive))return TEXT("Bu əşya üçün daha yüksək səviyyə tələb olunur.");
 if(Message.Equals(TEXT("cosmetic_already_owned"),ESearchCase::CaseSensitive))return TEXT("Bu əşya artıq sizindir.");
 if(Message.Equals(TEXT("cosmetic_not_owned"),ESearchCase::CaseSensitive))return TEXT("Bu əşya inventarınızda yoxdur.");
 if(Message.Equals(TEXT("cosmetic_category_invalid"),ESearchCase::CaseSensitive))return TEXT("Əşya bu bölməyə uyğun deyil.");
 if(Message.Equals(TEXT("cosmetic_expired"),ESearchCase::CaseSensitive))return TEXT("Əşyanın istifadə müddəti bitib.");
 if(Message.Equals(TEXT("cosmetic_reference_conflict"),ESearchCase::CaseSensitive))return TEXT("Alış istinadı uyğun gəlmir. İnventarı yeniləyin.");
 if(Message.Equals(TEXT("cosmetic_purchase_restricted"),ESearchCase::CaseSensitive)||Message.Equals(TEXT("cosmetic_unavailable"),ESearchCase::CaseSensitive))return TEXT("Bu əşya hazırda alış üçün əlçatan deyil.");
 return DominonlineAccountProtocol::SafeError(Status,Json);
}
