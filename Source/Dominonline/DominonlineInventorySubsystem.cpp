#include "DominonlineInventorySubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventoryWidget.h"
#include "DominoSeason.h"
#include "DominoSeasonalEvents.h"
#include "Engine/GameInstance.h"
#include "Interfaces/IHttpRequest.h"
void UDominonlineInventorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
 Collection.InitializeDependency<UDominonlineAccountSubsystem>();Super::Initialize(Collection);
 Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
 Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineInventorySubsystem::HandleAccountState);
 Account->OnProfileRefreshed.AddUniqueDynamic(this,&UDominonlineInventorySubsystem::RefreshInventory);
 if(Account->IsReady())RefreshInventory();
}
void UDominonlineInventorySubsystem::Deinitialize()
{
 Cancel();HideCosmetics();if(Account){Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineInventorySubsystem::HandleAccountState);Account->OnProfileRefreshed.RemoveDynamic(this,&UDominonlineInventorySubsystem::RefreshInventory);}
 Account=nullptr;OnInventoryChanged.Clear();Super::Deinitialize();
}
void UDominonlineInventorySubsystem::Cancel()
{
 ++Generation;if(Request.IsValid()){Request->OnProcessRequestComplete().Unbind();Request->CancelRequest();Request->SetContent(TArray<uint8>());Request.Reset();}
}
void UDominonlineInventorySubsystem::SetState(EDominonlineInventoryState Value,const FString& Text)
{State=Value;Message=Text;OnInventoryChanged.Broadcast();}
bool UDominonlineInventorySubsystem::CanRequest() const
{return Account && Account->IsReady() && !Account->IsBusy() && !IsBusy();}
const FDominonlineCosmeticItem* UDominonlineInventorySubsystem::FindItem(const FString& Key) const
{return Snapshot.Catalog.FindByPredicate([&](const auto& I){return I.ItemKey.Equals(Key,ESearchCase::CaseSensitive);});}
bool UDominonlineInventorySubsystem::CanPurchase(const FString& Key) const
{
 const auto* I=FindItem(Key);if(!CanRequest()||!I||I->bLockedByLevel||!I->bCoinPurchasable||!I->bHasCoinPrice||I->bAdminGrantOnly||(I->bSeasonPass&&!I->bSeasonSaleOpen)
  ||(I->bTournamentExclusive && !I->bTournamentCoinPurchase)||HasPendingPurchase())return false;
 if(I->bOwned && !I->bStackable)return false;
 if(I->bStackable && I->MaxOwned>0)for(const auto& V:Snapshot.Owned)if(V.ItemId.Equals(I->ItemId,ESearchCase::IgnoreCase)&&V.Quantity>=I->MaxOwned)return false;
 return Account->GetProfile().Coins>=I->CoinPrice;
}
bool UDominonlineInventorySubsystem::CanEquip(const FString& Key) const
{const auto* I=FindItem(Key);return CanRequest() && !HasPendingPurchase() && I && I->bOwned && !I->bLockedByLevel && !I->bEquipped;}
FDominonlineNameStyle UDominonlineInventorySubsystem::GetEquippedNameStyle() const
{for(const auto& I:Snapshot.Catalog)if(I.bEquipped && I.Category.Equals(TEXT("name_style"),ESearchCase::CaseSensitive))return I.NameStyle;return {};}
FString UDominonlineInventorySubsystem::GetEquippedNameLabel() const
{for(const auto& I:Snapshot.Catalog)if(I.bEquipped && I.Category.Equals(TEXT("name_style"),ESearchCase::CaseSensitive))return I.DisplayName;return TEXT("Standart ad");}
void UDominonlineInventorySubsystem::Read(EDominonlineAccountRequest Kind,const FString& Body)
{
 Cancel();const uint64 Stamp=Generation;const FString Own=Account->GetProfile().UserId;const TWeakObjectPtr<UDominonlineInventorySubsystem> Weak(this);
 SetState(Kind==EDominonlineAccountRequest::CosmeticsSnapshot?EDominonlineInventoryState::Loading:EDominonlineInventoryState::Equipping);
 Request=Account->SendInventoryRequest(Kind,Body,[Weak,Stamp,Own](const FDominonlineHttpResult& Response)
 {
  if(!Weak.IsValid()||Weak->Generation!=Stamp)return;auto* Self=Weak.Get();Self->Request.Reset();
  if(!Response.bConnected||Response.Status<200||Response.Status>=300){Self->SetState(EDominonlineInventoryState::Error,DominonlineInventoryProtocol::SafeError(Response.Status,Response.Json));return;}
  FDominonlineInventorySnapshot Parsed;if(!DominonlineInventoryProtocol::ParseSnapshot(Response.Json,Own,Parsed))
  {Self->SetState(EDominonlineInventoryState::Error,TEXT("İnventar cavabı təsdiqlənmədi."));return;}
  Self->Snapshot=MoveTemp(Parsed);Self->PublishSeasonCloths();Self->SetState(EDominonlineInventoryState::Ready);
 });
}
void UDominonlineInventorySubsystem::PublishSeasonCloths() const
{
 // Owned season cloths join the menu's table-cloth cycle; everything else about them stays server-owned.
 TArray<DominoTableCloth::FOwnedCloth> Cloths;
 for(const auto& I:Snapshot.Catalog)
 {
  FLinearColor Tint;
  if(I.bOwned && I.Category.Equals(TEXT("table_cloth"),ESearchCase::CaseSensitive) && DominoSeason::TintFor(I,Tint))
   Cloths.Add({I.ItemKey,I.DisplayName,Tint});
 }
 DominoTableCloth::SetOwnedCosmetics(Cloths);
}
void UDominonlineInventorySubsystem::RefreshInventory()
{if(CanRequest()&&!HasPendingPurchase())Read(EDominonlineAccountRequest::CosmeticsSnapshot,TEXT("{}"));}
void UDominonlineInventorySubsystem::Equip(const FString& Key,const FString& Category)
{
 if(!CanRequest()||HasPendingPurchase())return;
 const auto* I=FindItem(Key);if(!I || !DominonlineInventoryProtocol::ValidKey(Category,48) || !I->Category.Equals(Category,ESearchCase::CaseSensitive))
 {SetState(EDominonlineInventoryState::Error,TEXT("Əşya bu bölməyə uyğun deyil."));return;}
 if(!I->bOwned||I->bLockedByLevel){SetState(EDominonlineInventoryState::Error,TEXT("Əşya sizə məxsus olmalı və səviyyəsi açılmalıdır."));return;}
 Read(EDominonlineAccountRequest::CosmeticsEquip,DominonlineInventoryProtocol::Body(Key,Category));
}
void UDominonlineInventorySubsystem::Unequip(const FString& Category)
{
 if(!CanRequest()||HasPendingPurchase())return;if(!Snapshot.Categories.Contains(Category)){SetState(EDominonlineInventoryState::Error,TEXT("Əşya bu bölməyə uyğun deyil."));return;}
 Read(EDominonlineAccountRequest::CosmeticsUnequip,DominonlineInventoryProtocol::Body(FString(),Category));
}
void UDominonlineInventorySubsystem::Purchase(const FString& Key)
{
 if(!CanRequest())return;
 if(!PendingKey.IsEmpty() && !PendingKey.Equals(Key,ESearchCase::CaseSensitive))
 {SetState(EDominonlineInventoryState::Error,TEXT("Əvvəlki alışın nəticəsini yoxlamaq üçün yenidən cəhd edin."));return;}
 if(PendingKey.IsEmpty())
 {
  if(!CanPurchase(Key)){SetState(EDominonlineInventoryState::Error,TEXT("Alış üçün səviyyəni, sahibliyi və Coin balansını yoxlayın."));return;}
  PendingKey=Key;PendingReference=FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens).ToLower();
 }
 Cancel();const uint64 Stamp=Generation;const FString Own=Account->GetProfile().UserId;const FString Reference=PendingReference;
 const TWeakObjectPtr<UDominonlineInventorySubsystem> Weak(this);SetState(EDominonlineInventoryState::Purchasing);
 Request=Account->SendInventoryRequest(EDominonlineAccountRequest::CosmeticsPurchase,DominonlineInventoryProtocol::Body(Key,FString(),Reference),[Weak,Stamp,Own,Key,Reference](const FDominonlineHttpResult& Response)
 {
  if(!Weak.IsValid()||Weak->Generation!=Stamp)return;auto* Self=Weak.Get();Self->Request.Reset();
  if(!Response.bConnected||Response.Status<200||Response.Status>=300)
  {
   // Connectivity/5xx keeps the exact purchase UUID; deterministic rejection can be retried after conditions change.
   if(Response.bConnected && Response.Status>=400 && Response.Status<500){Self->PendingKey.Empty();Self->PendingReference.Empty();}
   Self->SetState(EDominonlineInventoryState::Error,DominonlineInventoryProtocol::SafeError(Response.Status,Response.Json));return;
  }
  FDominonlinePurchaseResult Parsed;
  if(!DominonlineInventoryProtocol::ParsePurchase(Response.Json,Own,Key,Reference,Parsed))
  {Self->SetState(EDominonlineInventoryState::Error,TEXT("Alış cavabı təsdiqlənmədi. Yenidən cəhd edin."));return;}
  Self->Receipt=Parsed;Self->PendingKey.Empty();Self->PendingReference.Empty();Self->SetState(EDominonlineInventoryState::Ready);
  // Receipts are historical. Fetch profile and then inventory again; no local coin arithmetic.
  Self->Account->RefreshOwnProfileSilently();
 });
}
void UDominonlineInventorySubsystem::Retry()
{if(!PendingKey.IsEmpty())Purchase(PendingKey);else RefreshInventory();}
void UDominonlineInventorySubsystem::HandleAccountState(EDominonlineAuthState AuthState)
{
 if(!Account||!Account->HasSession()||AuthState==EDominonlineAuthState::Unauthenticated)
 {Cancel();Snapshot={};Receipt={};PendingKey.Empty();PendingReference.Empty();PublishSeasonCloths();HideCosmetics();SetState(EDominonlineInventoryState::Idle);}
 else if(Account->IsReady())RefreshInventory();
 else if(IsBusy()){Cancel();SetState(EDominonlineInventoryState::Error,TEXT("Sessiya yoxlanılır. İnventarı yenidən açın."));}
}
void UDominonlineInventorySubsystem::ShowCosmetics()
{
 if(!Account||!Account->IsReady()||!GetWorld())return;
 if(!Presentation)Presentation=CreateWidget<UDominonlineInventoryWidget>(GetGameInstance(),UDominonlineInventoryWidget::StaticClass());
 if(Presentation && !Presentation->IsInViewport())Presentation->AddToViewport(160);
 if(State==EDominonlineInventoryState::Idle||State==EDominonlineInventoryState::Error)RefreshInventory();
}
void UDominonlineInventorySubsystem::HideCosmetics()
{if(Presentation)Presentation->RemoveFromParent();Presentation=nullptr;}
#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineInventorySubsystem::InstallAccountForTest(UDominonlineAccountSubsystem* InAccount)
{
 Cancel();HideCosmetics();if(Account){Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineInventorySubsystem::HandleAccountState);Account->OnProfileRefreshed.RemoveDynamic(this,&UDominonlineInventorySubsystem::RefreshInventory);}
 Account=InAccount;Snapshot={};Receipt={};PendingKey.Empty();PendingReference.Empty();
 UiActions.Empty();
 if(Account){Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineInventorySubsystem::HandleAccountState);Account->OnProfileRefreshed.AddUniqueDynamic(this,&UDominonlineInventorySubsystem::RefreshInventory);}
 SetState(EDominonlineInventoryState::Idle);if(Account && Account->IsReady())RefreshInventory();
}
#endif
