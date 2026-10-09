#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineInventoryWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
namespace DominonlineInventoryLiveInternal
{
 class FInventoryLiveCommand:public IAutomationLatentCommand
 {
  FAutomationTestBase* Test;bool Manual=false;int32 Phase=0;double Deadline=0,Next=0;
  TStrongObjectPtr<UGameInstance> Owner;TStrongObjectPtr<UDominonlineAccountSubsystem> Account;TStrongObjectPtr<UDominonlineInventorySubsystem> Inventory;
  FString Email,Password;FGuid Slot;
  bool Wait() const{return Account->IsBusy()||Inventory->IsBusy();}
  void Capture(const TCHAR* Name)
  {FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("InventoryValidation/Screens"),FString(Name)+TEXT(".png"))),true,false);}
  bool Finish(){if(Inventory.IsValid())Inventory->HideCosmetics();if(Account.IsValid())Account->Logout();if(!Password.IsEmpty())FMemory::Memzero(Password.GetCharArray().GetData(),Password.GetCharArray().Num()*sizeof(TCHAR));Password.Empty();return true;}
 public:
  explicit FInventoryLiveCommand(FAutomationTestBase* InTest,bool InManual=false):Test(InTest),Manual(InManual){}
  bool Update() override
  {
   const double Now=FPlatformTime::Seconds();
   if(Phase==0)
   {
    for(const auto& Context:GEngine->GetWorldContexts())if(Context.World()&&(Context.WorldType==EWorldType::Game||Context.WorldType==EWorldType::PIE)){Owner.Reset(Context.World()->GetGameInstance());break;}
    if(!Owner.IsValid()){Test->AddError(TEXT("Live inventory requires game viewport."));return true;}
    Email=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_EMAIL"));Password=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_PASSWORD"));
    if(Email.IsEmpty()||Password.IsEmpty()||!FGuid::Parse(FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_SLOT")),Slot)){Test->AddError(TEXT("Isolated inventory fixture credentials required."));return Finish();}
    Account.Reset(Owner->GetSubsystem<UDominonlineAccountSubsystem>());Inventory.Reset(Owner->GetSubsystem<UDominonlineInventorySubsystem>());
    Account->InstallTestServices(DominonlineAccountServices::Http(UDominonlineAccountSettings::Get()),DominonlineAccountServices::ProtectedTestStore(Slot));
    Inventory->InstallAccountForTest(Account.Get());Account->Login(Email,Password);Deadline=Now+(Manual?600:150);Phase=1;return false;
   }
   if(Now>Deadline){Test->AddError(TEXT("Live inventory fixture timed out."));return Finish();}
   if(Now<Next||Wait())return false;
   if(Phase==1)
   {
    Test->AddInfo(FString::Printf(TEXT("Inventory fixture precheck: auth=%d, inventory=%d, catalog=%d, owned=%d, coins=%lld; %s / %s"),static_cast<int32>(Account->GetAuthState()),static_cast<int32>(Inventory->GetInventoryState()),Inventory->GetSnapshot().Catalog.Num(),Inventory->GetSnapshot().Owned.Num(),static_cast<long long>(Account->GetProfile().Coins),*Account->GetUserMessage(),*Inventory->GetUserMessage()));
    if(!Test->TestTrue(TEXT("Live Player Auth and default snapshot Ready"),Account->IsReady()&&Account->GetAccountRole()==EDominonlineAccountRole::Player&&Inventory->GetInventoryState()==EDominonlineInventoryState::Ready&&Inventory->GetSnapshot().Catalog.Num()==6&&Inventory->GetSnapshot().Owned.Num()==1&&Account->GetProfile().Coins==2000))return Finish();
    Inventory->ShowCosmetics();Capture(TEXT("01-default-level5-catalog"));Phase=Manual?100:2;Next=Now+1;return false;
   }
   if(Phase==2){Inventory->Purchase(TEXT("name_gold"));Phase=3;return false;}
   if(Phase==3)
   {
    const auto* InventoryGoldItem=Inventory->FindItem(TEXT("name_gold"));
    if(!Test->TestTrue(TEXT("Live purchase uses own Auth and authoritative 1000 balance"),InventoryGoldItem&&InventoryGoldItem->bOwned&&Account->IsReady()&&Account->GetProfile().Coins==1000&&Inventory->GetPurchaseResult().AmountPaid==1000))return Finish();
    Inventory->Equip(TEXT("name_gold"),TEXT("name_style"));Phase=4;return false;
   }
   if(Phase==4)
   {
    const auto* InventoryGoldItem=Inventory->FindItem(TEXT("name_gold"));if(!Test->TestTrue(TEXT("Live equipped Gold"),InventoryGoldItem&&InventoryGoldItem->bEquipped))return Finish();
    Capture(TEXT("02-gold-owned-equipped"));Phase=5;Next=Now+1;return false;
   }
   if(Phase==5)
   {
    Inventory->HideCosmetics();Capture(TEXT("03-profile-gold-name"));Phase=6;Next=Now+1;return false;
   }
   if(Phase==6){Account->RefreshSession();Phase=7;return false;}
   if(Phase==7)
   {
    Test->TestTrue(TEXT("Session refresh preserves equipment and balance"),Inventory->FindItem(TEXT("name_gold"))&&Inventory->FindItem(TEXT("name_gold"))->bEquipped&&Account->GetProfile().Coins==1000);
    Account->Logout();Test->TestTrue(TEXT("Logout clears inventory and name defaults"),Inventory->GetSnapshot().Catalog.IsEmpty()&&Inventory->GetEquippedNameStyle().OutlineStrength==0);
    Account->Login(Email,Password);Phase=8;return false;
   }
   if(Phase==8)
   {
    if(!Test->TestTrue(TEXT("Login restores owned and equipped Gold"),Account->IsReady()&&Inventory->FindItem(TEXT("name_gold"))&&Inventory->FindItem(TEXT("name_gold"))->bEquipped&&Inventory->GetSnapshot().Owned.Num()==2))return Finish();
    Inventory->ShowCosmetics();
    for(TObjectIterator<UDominonlineInventoryWidget> It;It;++It)if(!It->IsTemplate()&&It->GetGameInstance()==Owner.Get()&&It->IsInViewport())
    {Test->TestEqual(TEXT("Functional name filter has two cards"),It->CardCountForTest(),2);It->FilterForTest(TEXT("drink"));Test->TestEqual(TEXT("Drink filter has two cards"),It->CardCountForTest(),2);}
    Capture(TEXT("04-drinks-after-login"));Phase=9;Next=Now+1;return false;
   }
   if(Phase==9)
   {
    for(TObjectIterator<UDominonlineInventoryWidget> It;It;++It)if(!It->IsTemplate()&&It->GetGameInstance()==Owner.Get()&&It->IsInViewport())It->FilterForTest(TEXT("snack"));
    Capture(TEXT("05-level10-locked-snack"));Phase=10;Next=Now+1;return false;
   }
   if(Phase==10)
   {
    for(TObjectIterator<UDominonlineInventoryWidget> It;It;++It)if(!It->IsTemplate()&&It->GetGameInstance()==Owner.Get()&&It->IsInViewport())It->FilterForTest(TEXT("special"));
    Capture(TEXT("06-level20-locked-special"));Phase=11;Next=Now+1;return false;
   }
   if(Phase==11){Inventory->Unequip(TEXT("name_style"));Phase=12;return false;}
   if(Phase==12){Test->TestEqual(TEXT("Live name unequip restores Standard"),Inventory->GetEquippedNameLabel(),FString(TEXT("Standart ad")));Inventory->Equip(TEXT("name_gold"),TEXT("name_style"));Phase=13;return false;}
   if(Phase==100)
   {
    const auto* InventoryGoldItem=Inventory->FindItem(TEXT("name_gold"));
    FString Status=TEXT("Disposable Level5 / 2000 Coin fixture. Click Gold AL, then SEC; visit all five filters, then GERI.");
    const bool Bought=InventoryGoldItem && InventoryGoldItem->bOwned && Inventory->HasUiActionForTest(TEXT("buy:name_gold"));
    const bool Equipped=InventoryGoldItem && InventoryGoldItem->bEquipped && Inventory->HasUiActionForTest(TEXT("equip:name_gold"));
    bool Filters=true;for(const auto* Category:{TEXT("name_style"),TEXT("table_prop"),TEXT("drink"),TEXT("snack"),TEXT("special")})
     Filters=Filters&&Inventory->HasUiActionForTest(FString(TEXT("filter:"))+Category);
    if(Bought)Status=TEXT("Gold purchase observed. Select Gold, visit all five filters, then close with GERI.");
    if(Equipped)Status=TEXT("Gold purchase/equip observed. Visit AD, MASA, ICKI, CEREZ, XUSUSI, then GERI.");
    FFileHelper::SaveStringToFile(Status,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("InventoryValidation/ManualStatus.txt")));
    if(!Bought||!Equipped||!Filters||!Inventory->HasUiActionForTest(TEXT("close")))return false;
    Test->TestEqual(TEXT("Physical UI Gold buy deducted exact1000"),Account->GetProfile().Coins,static_cast<int64>(1000));
    Test->TestTrue(TEXT("Physical click purchase/equip/five filters/back observed"),true);
    Capture(TEXT("07-manual-gold-profile"));Phase=101;Next=Now+1;return false;
   }
   if(Phase==101)
   {FFileHelper::SaveStringToFile(TEXT("PASS: physical mouse/keyboard callbacks for Gold purchase/equip, five filters and Back; Android touch remains device-untested."),*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("InventoryValidation/ManualStatus.txt")));return Finish();}
   return Finish();
  }
 };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryLive,"Dominonline.Inventory.Live.PlayerFixture",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FInventoryLive::RunTest(const FString&){AddInfo(TEXT("Live disposable Player fixture; screenshots require separate visual inspection and physical input validation."));ADD_LATENT_AUTOMATION_COMMAND(DominonlineInventoryLiveInternal::FInventoryLiveCommand(this));return true;}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryManual,"Dominonline.Inventory.Manual.PlayerFixture",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FInventoryManual::RunTest(const FString&){ADD_LATENT_AUTOMATION_COMMAND(DominonlineInventoryLiveInternal::FInventoryLiveCommand(this,true));return true;}
#endif
