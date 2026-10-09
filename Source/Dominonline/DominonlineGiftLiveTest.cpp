#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineInventoryWidget.h"
#include "DominonlineGiftSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
namespace DominonlineGiftLiveInternal
{
 class FTwoPlayers:public IAutomationLatentCommand
 {
  FAutomationTestBase* Test;int32 Phase=0;double Deadline=0,Next=0;
  TStrongObjectPtr<UGameInstance> Owner;TStrongObjectPtr<UDominonlineAccountSubsystem> Account;TStrongObjectPtr<UDominonlineInventorySubsystem> Inventory;TStrongObjectPtr<UDominonlineGiftSubsystem> Gifts;
  FString EmailA,PasswordA,EmailB,PasswordB,UsernameB,SenderId,RecipientId,ReceiptId;FGuid Slot;
  UDominonlineInventoryWidget* Widget() const{for(TObjectIterator<UDominonlineInventoryWidget> It;It;++It)if(!It->IsTemplate()&&It->GetGameInstance()==Owner.Get()&&It->IsInViewport())return *It;return nullptr;}
  bool Busy() const{return Account->IsBusy()||Inventory->IsBusy()||Gifts->IsBusy();}
  void Capture(const TCHAR* Name){FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("GiftingValidation/Screens"),FString(Name)+TEXT(".png"))),true,false);}
  bool Finish(){if(Inventory.IsValid())Inventory->HideCosmetics();if(Account.IsValid())Account->Logout();for(auto* Password:{&PasswordA,&PasswordB}){if(!Password->IsEmpty())FMemory::Memzero(Password->GetCharArray().GetData(),Password->GetCharArray().Num()*sizeof(TCHAR));Password->Empty();}return true;}
 public:
  explicit FTwoPlayers(FAutomationTestBase* T):Test(T){}
  bool Update() override
  {
   const double Now=FPlatformTime::Seconds();
   if(Phase==0){
    for(const auto& C:GEngine->GetWorldContexts())if(C.World()&&(C.WorldType==EWorldType::Game||C.WorldType==EWorldType::PIE)){Owner.Reset(C.World()->GetGameInstance());break;}
    if(!Owner.IsValid()){Test->AddError(TEXT("Game viewport required"));return true;}
    EmailA=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_EMAIL"));PasswordA=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_PASSWORD"));EmailB=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_GIFT_EMAIL_B"));PasswordB=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_GIFT_PASSWORD_B"));UsernameB=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_GIFT_USERNAME_B"));
    if(EmailA.IsEmpty()||PasswordA.IsEmpty()||EmailB.IsEmpty()||PasswordB.IsEmpty()||!FGuid::Parse(FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_SLOT")),Slot)){Test->AddError(TEXT("Two isolated fixture credentials required"));return Finish();}
    Account.Reset(Owner->GetSubsystem<UDominonlineAccountSubsystem>());Inventory.Reset(Owner->GetSubsystem<UDominonlineInventorySubsystem>());Gifts.Reset(Owner->GetSubsystem<UDominonlineGiftSubsystem>());
    Account->InstallTestServices(DominonlineAccountServices::Http(UDominonlineAccountSettings::Get()),DominonlineAccountServices::ProtectedTestStore(Slot));Inventory->InstallAccountForTest(Account.Get());Gifts->InstallForTest(Account.Get(),Inventory.Get(),DominonlineGiftServices::IntentStore());
    Account->Login(EmailA,PasswordA);Deadline=Now+220;Phase=1;return false;
   }
   if(Now>Deadline){Test->AddError(FString::Printf(TEXT("Gift live timeout phase %d: %s / %s"),Phase,*Inventory->GetUserMessage(),*Gifts->GetUserMessage()));return Finish();}
   if(Now<Next||Busy())return false;
   if(Phase==1){if(!Test->TestTrue(TEXT("Sender Ready Level5 coins3000 default ownership"),Account->IsReady()&&Account->GetProfile().Level==5&&Account->GetProfile().Coins==3000&&Inventory->GetSnapshot().Owned.Num()==1))return Finish();SenderId=Account->GetProfile().UserId;Inventory->ShowCosmetics();Capture(TEXT("01-shop-gold-preview"));Phase=2;Next=Now+1;return false;}
   auto* W=Widget();
   if(Phase>=2&&Phase<=7&&!W){Test->AddError(TEXT("Shop widget missing"));return Finish();}
   if(Phase==2){W->ViewForTest(1);Capture(TEXT("02-my-items"));Phase=3;Next=Now+1;return false;}
   if(Phase==3){W->ViewForTest(0);Capture(TEXT("03-premium-name-preview"));Phase=4;Next=Now+1;return false;}
   if(Phase==4){W->BeginBuy(TEXT("name_gold"));Test->TestEqual(TEXT("Buy opens confirmation without spending"),W->ModalForTest(),1);Test->TestEqual(TEXT("No spend before confirmation"),Account->GetProfile().Coins,static_cast<int64>(3000));Capture(TEXT("04-buy-confirmation"));Phase=5;Next=Now+1;return false;}
   if(Phase==5){W->CancelForTest();Test->TestEqual(TEXT("Cancel leaves balance unchanged"),Account->GetProfile().Coins,static_cast<int64>(3000));W->BeginGift(TEXT("name_gold"));W->SearchForTest(UsernameB);Phase=6;return false;}
   if(Phase==6){if(!Test->TestTrue(TEXT("Exact username resolves one lower level recipient"),Gifts->GetRecipients().Num()==1&&Gifts->GetRecipients()[0].Username==UsernameB&&Gifts->GetRecipients()[0].Level==1))return Finish();RecipientId=Gifts->GetRecipients()[0].UserId;Capture(TEXT("05-gift-recipient-search"));Phase=7;Next=Now+1;return false;}
   if(Phase==7){W->SelectForTest();Test->TestEqual(TEXT("Identity selected then gift confirmation"),W->ModalForTest(),3);Capture(TEXT("06-gift-confirmation"));Phase=8;Next=Now+1;return false;}
   if(Phase==8){if(!W){Test->AddError(TEXT("Confirmation widget missing"));return Finish();}W->ConfirmForTest();W->ConfirmForTest();Phase=9;return false;}
   if(Phase==9){if(!Test->TestTrue(TEXT("Live gift exact debit and authoritative refresh"),Account->IsReady()&&Account->GetProfile().Coins==2000&&Gifts->GetReceipt().Cost==1000&&!Gifts->HasPendingGift()&&Inventory->GetSnapshot().Owned.Num()==1))return Finish();ReceiptId=Gifts->GetReceipt().GiftId;Test->TestTrue(TEXT("Sent history one own transaction"),Gifts->GetHistory().Num()==1&&!Gifts->GetHistory()[0].bReceived);Capture(TEXT("07-gift-success"));Phase=10;Next=Now+1;return false;}
   if(Phase==10){Account->Logout();Test->TestTrue(TEXT("Logout clears gift identity history"),Gifts->GetRecipients().IsEmpty()&&Gifts->GetHistory().IsEmpty());Account->Login(EmailB,PasswordB);Phase=11;return false;}
   if(Phase==11){const auto* GoldItem=Inventory->FindItem(TEXT("name_gold"));if(!Test->TestTrue(TEXT("Recipient Level1 owns one locked Gold after login"),Account->IsReady()&&Account->GetProfile().UserId==RecipientId&&GoldItem&&GoldItem->bOwned&&GoldItem->bLockedByLevel&&!Inventory->CanEquip(TEXT("name_gold"))&&Inventory->GetSnapshot().Owned.Num()==2))return Finish();Test->TestTrue(TEXT("Received history and new gift notification"),Gifts->GetHistory().Num()==1&&Gifts->GetHistory()[0].bReceived&&Gifts->GetUnreadCount()==1&&Gifts->GetHistory()[0].GiftId==ReceiptId);Inventory->ShowCosmetics();if(auto* RecipientWidget=Widget())RecipientWidget->ViewForTest(3);Capture(TEXT("08-received-gift"));Phase=12;Next=Now+1;return false;}
   if(Phase==12){Gifts->MarkRead(ReceiptId);Phase=13;return false;}
   if(Phase==13){Test->TestEqual(TEXT("Recipient read marker persisted"),Gifts->GetUnreadCount(),static_cast<int64>(0));Account->Logout();Account->Login(EmailB,PasswordB);Phase=14;return false;}
   if(Phase==14){Test->TestTrue(TEXT("Recipient relogin gift ownership and read state persist"),Inventory->FindItem(TEXT("name_gold"))&&Inventory->FindItem(TEXT("name_gold"))->bOwned&&Gifts->GetUnreadCount()==0);Account->Logout();Account->Login(EmailA,PasswordA);Phase=15;return false;}
   if(Phase==15){Inventory->ShowCosmetics();if(auto* Shop=Widget()){Shop->BeginBuy(TEXT("name_gold"));Shop->ConfirmForTest();Shop->ConfirmForTest();Phase=16;}return false;}
   if(Phase==16){Test->TestTrue(TEXT("Buy confirmation routes one real self purchase independently of prior gift"),Account->IsReady()&&Account->GetProfile().Coins==1000&&Inventory->FindItem(TEXT("name_gold"))&&Inventory->FindItem(TEXT("name_gold"))->bOwned&&Inventory->GetPurchaseResult().AmountPaid==1000&&Inventory->GetSnapshot().Owned.Num()==2);return Finish();}
   return false;
  }
 };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGiftLivePlayers,"Dominonline.Gift.Live.TwoPlayers",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FGiftLivePlayers::RunTest(const FString&){AddInfo(TEXT("Live A/B test; eight rendered screenshots need separate manual visual inspection."));ADD_LATENT_AUTOMATION_COMMAND(DominonlineGiftLiveInternal::FTwoPlayers(this));return true;}
#endif
