#include "DominonlineGiftSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineRewardTypes.h"
#include "Engine/GameInstance.h"
#include "Interfaces/IHttpRequest.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
void UDominonlineGiftSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
 Collection.InitializeDependency<UDominonlineInventorySubsystem>();Super::Initialize(Collection);
 Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();Inventory=GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>();Store=DominonlineGiftServices::IntentStore();
 Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineGiftSubsystem::HandleAccount);
 Account->OnProfileRefreshed.AddUniqueDynamic(this,&UDominonlineGiftSubsystem::RefreshHistory);Inventory->OnInventoryChanged.AddUniqueDynamic(this,&UDominonlineGiftSubsystem::HandleInventory);
 if(Account->IsReady()){LoadPending();RefreshHistory();}
}
void UDominonlineGiftSubsystem::Deinitialize()
{Cancel();if(Account){Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineGiftSubsystem::HandleAccount);Account->OnProfileRefreshed.RemoveDynamic(this,&UDominonlineGiftSubsystem::RefreshHistory);}if(Inventory)Inventory->OnInventoryChanged.RemoveDynamic(this,&UDominonlineGiftSubsystem::HandleInventory);OnGiftChanged.Clear();Super::Deinitialize();}
void UDominonlineGiftSubsystem::Cancel(){++Generation;if(Request.IsValid()){Request->OnProcessRequestComplete().Unbind();Request->CancelRequest();Request.Reset();}}
void UDominonlineGiftSubsystem::SetState(EDominonlineGiftState Value,const FString& Message){State=Value;UserMessage=Message;OnGiftChanged.Broadcast();}
bool UDominonlineGiftSubsystem::CanRequest() const{return Account&&Account->IsReady()&&!Account->IsBusy()&&!IsBusy();}
bool UDominonlineGiftSubsystem::CanGift(const FString& Key) const
{const auto* I=Inventory?Inventory->FindItem(Key):nullptr;return CanRequest()&&Inventory&&!Inventory->IsBusy()&&I&&!HasPendingGift()&&DominonlineGiftProtocol::Giftable(*I,Account->GetProfile().Level,Account->GetProfile().Coins);}
void UDominonlineGiftSubsystem::LoadPending()
{
 if(!Account||!Account->IsReady()||!Store.IsValid())return;const FString Own=Account->GetProfile().UserId;if(LoadedOwner==Own)return;
 LoadedOwner=Own;Pending={};bool Exists=false;bIntentBlocked=!Store->Load(Own,Pending,Exists);
 if(bIntentBlocked)SetState(EDominonlineGiftState::Error,TEXT("Saxlanmış hədiyyə sorğusu oxunmadı. Yeni ödəniş bloklanıb."));
}
void UDominonlineGiftSubsystem::Lookup(const FString& Username)
{
 if(!CanRequest()||HasPendingGift())return;const FString Exact=Username.TrimStartAndEnd();Recipients.Empty();
 if(!DominonlineGiftProtocol::ValidUsername(Exact)){SetState(EDominonlineGiftState::Error,TEXT("Dəqiq istifadəçi adını daxil edin (3–20 simvol)."));return;}
 Cancel();const uint64 Stamp=Generation;const TWeakObjectPtr<UDominonlineGiftSubsystem> Weak(this);SetState(EDominonlineGiftState::LookingUp);
 Request=Account->SendGiftRequest(EDominonlineAccountRequest::GiftLookup,DominonlineGiftProtocol::FieldBody(TEXT("exact_username"),Exact),[Weak,Stamp,Exact](const FDominonlineHttpResult& R){
  if(!Weak.IsValid()||Weak->Generation!=Stamp)return;auto* S=Weak.Get();S->Request.Reset();
  if(!R.bConnected||R.Status<200||R.Status>=300){S->SetState(EDominonlineGiftState::Error,DominonlineGiftProtocol::SafeError(R.Status,R.Json));return;}
  TArray<FDominonlineGiftRecipient> Parsed;if(!DominonlineGiftProtocol::ParseLookup(R.Json,Exact,Parsed)){S->SetState(EDominonlineGiftState::Error,TEXT("Alıcı cavabı təsdiqlənmədi."));return;}
  S->Recipients=MoveTemp(Parsed);S->SetState(EDominonlineGiftState::Ready,S->Recipients.IsEmpty()?TEXT("İstifadəçi tapılmadı."):FString());
 });
}
void UDominonlineGiftSubsystem::SendGift(const FString& Key,const FString& RecipientId,const FString& Message)
{
 if(!CanGift(Key))return;const auto* R=Recipients.FindByPredicate([&](const auto& V){return V.UserId.Equals(RecipientId,ESearchCase::IgnoreCase);});
 if(!R){SetState(EDominonlineGiftState::Error,TEXT("Dəqiq axtarışdan alıcı seçin."));return;}
 if(R->UserId.Equals(Account->GetProfile().UserId,ESearchCase::IgnoreCase)){SetState(EDominonlineGiftState::Error,TEXT("Özünüzə hədiyyə göndərə bilməzsiniz."));return;}
 const FString Clean=Message.TrimStartAndEnd();if(!DominonlineGiftProtocol::ValidMessage(Clean)){SetState(EDominonlineGiftState::Error,TEXT("Mesaj 80 simvoladək sadə mətn olmalıdır."));return;}
 Pending={Account->GetProfile().UserId,R->UserId,R->Username.ToLower(),Key,FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens).ToLower(),Clean};
 SubmitPending();
}
void UDominonlineGiftSubsystem::SubmitPending()
{
 if(!CanRequest()||bIntentBlocked||Pending.Reference.IsEmpty()||!Pending.OwnerId.Equals(Account->GetProfile().UserId,ESearchCase::IgnoreCase)||!Store.IsValid())return;
 if(!Store->Save(Pending)){SetState(EDominonlineGiftState::Error,TEXT("Hədiyyə sorğusu saxlanmadı. Coin xərclənmədi; yenidən cəhd edin."));return;}
 Cancel();const uint64 Stamp=Generation;const FDominonlineGiftIntent Intent=Pending;const TWeakObjectPtr<UDominonlineGiftSubsystem> Weak(this);SetState(EDominonlineGiftState::Sending);
 Request=Account->SendGiftRequest(EDominonlineAccountRequest::GiftSend,DominonlineGiftProtocol::Body(Intent),[Weak,Stamp,Intent](const FDominonlineHttpResult& R){
  if(!Weak.IsValid()||Weak->Generation!=Stamp)return;auto* S=Weak.Get();S->Request.Reset();
  if(!R.bConnected||R.Status<200||R.Status>=300){
   TSharedPtr<FJsonObject> O;FString Code;if(FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(R.Json),O)&&O.IsValid())O->TryGetStringField(TEXT("message"),Code);
   const TArray<FString> Rejections={TEXT("gift_self_denied"),TEXT("gift_insufficient_coins"),TEXT("gift_level_required"),TEXT("gift_sender_too_new"),TEXT("gift_already_owned"),TEXT("gift_not_giftable"),TEXT("gift_item_unavailable"),TEXT("gift_invalid_message"),TEXT("gift_quantity_limit"),TEXT("gift_recipient_not_found")};
   if(R.bConnected&&R.Status>=400&&R.Status<500&&Rejections.Contains(Code)&&S->Store->Clear(Intent.OwnerId))S->Pending={};
   S->SetState(EDominonlineGiftState::Error,DominonlineGiftProtocol::SafeError(R.Status,R.Json));return;
  }
  FDominonlineGiftReceipt Parsed;if(!DominonlineGiftProtocol::ParseReceipt(R.Json,Intent,Parsed)){S->SetState(EDominonlineGiftState::Error,TEXT("Qəbz təsdiqlənmədi. Eyni sorğu ilə yenidən cəhd edin."));return;}
  S->Receipt=MoveTemp(Parsed);if(S->Store->Clear(Intent.OwnerId))S->Pending={};
  S->SetState(EDominonlineGiftState::Success,TEXT("Hədiyyə göndərildi!"));
  // Historical receipt balances never overwrite the authoritative profile.
  S->Account->RefreshOwnProfileSilently();
 });
}
void UDominonlineGiftSubsystem::RetryPending(){LoadPending();SubmitPending();}
void UDominonlineGiftSubsystem::RefreshHistory()
{
 if(!CanRequest())return;LoadPending();Cancel();const uint64 Stamp=Generation;const FString Own=Account->GetProfile().UserId;const TWeakObjectPtr<UDominonlineGiftSubsystem> Weak(this);
 SetState(EDominonlineGiftState::Loading);
 Request=Account->SendGiftRequest(EDominonlineAccountRequest::GiftHistory,TEXT("{\"history_limit\":50}"),[Weak,Stamp,Own](const FDominonlineHttpResult& R){
  if(!Weak.IsValid()||Weak->Generation!=Stamp)return;auto* S=Weak.Get();S->Request.Reset();
  if(!R.bConnected||R.Status<200||R.Status>=300){S->SetState(EDominonlineGiftState::Error,DominonlineGiftProtocol::SafeError(R.Status,R.Json));return;}
  TArray<FDominonlineGiftHistoryRow> Parsed;int64 Count=0;if(!DominonlineGiftProtocol::ParseHistory(R.Json,Own,Parsed,Count)){S->SetState(EDominonlineGiftState::Error,TEXT("Hədiyyə tarixçəsi təsdiqlənmədi."));return;}
  S->History=MoveTemp(Parsed);S->Unread=Count;
  S->SetState(S->Receipt.GiftId.IsEmpty()?EDominonlineGiftState::Ready:EDominonlineGiftState::Success,
   S->HasPendingGift()?TEXT("Əvvəlki hədiyyənin nəticəsini eyni sorğu ilə yoxlayın."):Count>0?FString::Printf(TEXT("%lld yeni hədiyyəniz var. GƏLƏN bölməsini açın."),static_cast<long long>(Count)):FString());
 });
}
void UDominonlineGiftSubsystem::MarkRead(const FString& GiftId)
{
 if(!CanRequest()||!DominonlineRewardProtocol::ValidId(GiftId))return;
 Cancel();const uint64 Stamp=Generation;const TWeakObjectPtr<UDominonlineGiftSubsystem> Weak(this);SetState(EDominonlineGiftState::Loading);
 Request=Account->SendGiftRequest(EDominonlineAccountRequest::GiftRead,DominonlineGiftProtocol::FieldBody(TEXT("gift_id"),GiftId),[Weak,Stamp](const FDominonlineHttpResult& R){
  if(!Weak.IsValid()||Weak->Generation!=Stamp)return;auto* S=Weak.Get();S->Request.Reset();S->SetState(EDominonlineGiftState::Ready);
  if(R.bConnected&&R.Status>=200&&R.Status<300)S->RefreshHistory();else S->SetState(EDominonlineGiftState::Error,DominonlineGiftProtocol::SafeError(R.Status,R.Json));
 });
}
void UDominonlineGiftSubsystem::HandleAccount(EDominonlineAuthState AuthState)
{
 if(!Account||!Account->HasSession()||AuthState==EDominonlineAuthState::Unauthenticated){Cancel();Recipients.Empty();History.Empty();Pending={};Receipt={};LoadedOwner.Empty();Unread=0;bIntentBlocked=false;SetState(EDominonlineGiftState::Idle);}
 else if(Account->IsReady()){LoadPending();RefreshHistory();}
 else if(IsBusy()){Cancel();SetState(EDominonlineGiftState::Error,TEXT("Sessiyanı yoxlayıb yenidən cəhd edin."));}
}
void UDominonlineGiftSubsystem::HandleInventory(){if(Inventory&&Inventory->GetInventoryState()==EDominonlineInventoryState::Ready)RefreshHistory();}
#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineGiftSubsystem::InstallForTest(UDominonlineAccountSubsystem* InAccount,UDominonlineInventorySubsystem* InInventory,TSharedRef<IDominonlineGiftIntentStore> InStore)
{
 Cancel();if(Account){Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineGiftSubsystem::HandleAccount);Account->OnProfileRefreshed.RemoveDynamic(this,&UDominonlineGiftSubsystem::RefreshHistory);}if(Inventory)Inventory->OnInventoryChanged.RemoveDynamic(this,&UDominonlineGiftSubsystem::HandleInventory);
 Account=InAccount;Inventory=InInventory;Store=InStore;Pending={};Receipt={};LoadedOwner.Empty();Recipients.Empty();History.Empty();Unread=0;bIntentBlocked=false;State=EDominonlineGiftState::Idle;
 if(Account){Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineGiftSubsystem::HandleAccount);Account->OnProfileRefreshed.AddUniqueDynamic(this,&UDominonlineGiftSubsystem::RefreshHistory);}if(Inventory)Inventory->OnInventoryChanged.AddUniqueDynamic(this,&UDominonlineGiftSubsystem::HandleInventory);
 if(Account&&Account->IsReady()){LoadPending();RefreshHistory();}
}
#endif
