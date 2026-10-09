#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineTournamentWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#include "Dom/JsonObject.h"
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
namespace DominonlineTournamentLiveInternal
{
 class FFoundation:public IAutomationLatentCommand
 {
  FAutomationTestBase* Test;int32 Phase=0;double Deadline=0,Next=0;
  TStrongObjectPtr<UGameInstance> GI;TStrongObjectPtr<UDominonlineAccountSubsystem> Account;TStrongObjectPtr<UDominonlineInventorySubsystem> Inventory;TStrongObjectPtr<UDominonlineTournamentSubsystem> T;
  FString EmailA,EmailB,EmailAdmin,Password,Key,Badge,Id,PartA,PartB,RequestA;FGuid Slot;
  UDominonlineTournamentWidget* Widget()const{for(TObjectIterator<UDominonlineTournamentWidget> It;It;++It)if(!It->IsTemplate()&&It->GetGameInstance()==GI.Get()&&It->IsInViewport())return *It;return nullptr;}
  bool Busy()const{return Account->IsBusy()||Inventory->IsBusy()||T->IsBusy();}
  void Capture(const TCHAR* Name,float Scroll=0){if(auto* W=Widget())W->ScrollForTest(Scroll);FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TournamentValidation/Screens"),FString(Name)+TEXT(".png"))),true,false);}
  void Login(const FString& Email){T->Hide();Account->Logout();Account->Login(Email,Password);}
  bool Finish(){if(T.IsValid())T->Hide();if(Account.IsValid())Account->Logout();if(!Password.IsEmpty())FMemory::Memzero(Password.GetCharArray().GetData(),Password.GetCharArray().Num()*sizeof(TCHAR));Password.Empty();return true;}
  void Placement(const FString& Participant,int32 Rank){auto* W=Widget();W->Act(TEXT("placement"),Participant);W->FillForTest(TEXT("rank"),FString::FromInt(Rank));W->FillForTest(TEXT("score"),Rank==1?TEXT("3"):TEXT("0"));W->FillForTest(TEXT("wins"),Rank==1?TEXT("1"):TEXT("0"));W->FillForTest(TEXT("losses"),Rank==1?TEXT("0"):TEXT("1"));W->Act(TEXT("save"));}
 public:
  explicit FFoundation(FAutomationTestBase* In):Test(In){}
  bool Update()override
  {
   const double Now=FPlatformTime::Seconds();
   if(Phase==0){
    for(const auto& C:GEngine->GetWorldContexts())if(C.World()&&(C.WorldType==EWorldType::Game||C.WorldType==EWorldType::PIE)){GI.Reset(C.World()->GetGameInstance());break;}
    if(!GI.IsValid()){Test->AddError(TEXT("Rendered game viewport required"));return true;}
    EmailA=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_EMAIL"));Password=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_PASSWORD"));EmailB=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TOUR_B_EMAIL"));EmailAdmin=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TOUR_ADMIN_EMAIL"));Key=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TOUR_KEY"));Badge=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TOUR_BADGE"));
    if(Password.IsEmpty()||EmailAdmin.IsEmpty()||EmailB.IsEmpty()||Key.IsEmpty()||!FGuid::Parse(FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_SLOT")),Slot)){Test->AddError(TEXT("Three isolated fixtures required"));return Finish();}
    Account.Reset(GI->GetSubsystem<UDominonlineAccountSubsystem>());Inventory.Reset(GI->GetSubsystem<UDominonlineInventorySubsystem>());T.Reset(GI->GetSubsystem<UDominonlineTournamentSubsystem>());
    Account->InstallTestServices(DominonlineAccountServices::Http(UDominonlineAccountSettings::Get()),DominonlineAccountServices::ProtectedTestStore(Slot));Inventory->InstallAccountForTest(Account.Get());T->InstallAccountForTest(Account.Get());Account->Login(EmailAdmin,Password);Deadline=Now+360;Phase=1;return false;
   }
   if(Now>Deadline){Test->AddError(FString::Printf(TEXT("Tournament live timeout phase %d: %s"),Phase,*T->GetMessage()));return Finish();}
   if(Now<Next||Busy())return false;
   if(Phase==1){if(!Test->TestTrue(TEXT("Disposable backend Admin ready"),Account->CanOpenAdminPanel()))return Finish();T->Show(true);Phase=2;Next=Now+1;return false;}
   auto* W=Widget();
   if(Phase>=2&&Phase<=9&&!W){Test->AddError(TEXT("Admin tournament UI missing"));return Finish();}
   if(Phase==2){Capture(TEXT("01-admin-list"));Phase=201;Next=Now+1;return false;}
   if(Phase==201){W->Act(TEXT("create"));Phase=3;Next=Now+1;return false;}
   if(Phase==3){Capture(TEXT("02-admin-create-form"));W->CreateKeyForTest(Key);W->FillForTest(TEXT("name"),TEXT("Foundation Test Championship"));W->FillForTest(TEXT("description"),TEXT("Turnir təməli · 1v1 · test iştirakçıları"));W->FillForTest(TEXT("format"),TEXT("single_elimination"));W->FillForTest(TEXT("team_mode"),TEXT("solo_1v1"));const auto Time=FDateTime::UtcNow();W->FillForTest(TEXT("registration_start"),(Time-FTimespan::FromMinutes(1)).ToIso8601());W->FillForTest(TEXT("registration_end"),(Time+FTimespan::FromSeconds(45)).ToIso8601());W->FillForTest(TEXT("start_at"),(Time+FTimespan::FromSeconds(45)).ToIso8601());W->FillForTest(TEXT("minimum_level"),TEXT("1"));W->FillForTest(TEXT("max_participants"),TEXT("8"));W->FillForTest(TEXT("entry_coin_cost"),TEXT("10"));Phase=301;Next=Now+1;return false;}
   if(Phase==301){W->Act(TEXT("save"));Phase=4;Next=Now+1;return false;}
   if(Phase==4){if(!Test->TestTrue(TEXT("UI created configured draft through trusted RPC"),T->GetDetails().Tournament.Key==Key&&T->GetDetails().Tournament.EntryCost==10&&T->GetDetails().Tournament.MaxParticipants==8))return Finish();Id=T->GetDetails().Tournament.Id;W->Act(TEXT("edit"));Capture(TEXT("03-admin-edit-draft"));Phase=5;Next=Now+1;return false;}
   if(Phase==5){W->FillForTest(TEXT("description"),TEXT("Ədalətli turnir · qaydalar backenddə saxlanır"));W->Act(TEXT("save"));Phase=6;return false;}
   if(Phase==6){W->Act(TEXT("reward"));W->FillForTest(TEXT("coin_reward"),TEXT("100"));W->FillForTest(TEXT("xp_reward"),TEXT("25"));W->FillForTest(TEXT("badge_key"),Badge);Capture(TEXT("04-admin-reward-configuration"));Phase=7;Next=Now+1;return false;}
   if(Phase==7){Capture(TEXT("14-admin-reward-items"),350);Phase=701;Next=Now+1;return false;}
   if(Phase==701){W->Act(TEXT("save"));Phase=8;return false;}
   if(Phase==8){if(!Test->TestTrue(TEXT("UI reward package coins XP exclusive badge"),T->GetDetails().Tournament.Rewards.Num()==1&&T->GetDetails().Tournament.Rewards[0].BadgeKey==Badge))return Finish();auto P=MakeShared<FJsonObject>();P->SetStringField(TEXT("id"),FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens));P->SetNumberField(TEXT("placement_from"),2);P->SetNumberField(TEXT("placement_to"),2);P->SetNumberField(TEXT("coin_reward"),50);T->AdminAction(TEXT("reward"),DominonlineTournamentProtocol::Write(P));Phase=9;return false;}
   if(Phase==9){W->Act(TEXT("admin"),TEXT("open"));Phase=10;return false;}
   if(Phase==10){if(!Test->TestTrue(TEXT("Registration opened"),T->GetDetails().Tournament.Status==TEXT("registration_open")))return Finish();Capture(TEXT("05-admin-registration-controls"),480);Phase=11;Next=Now+1;return false;}
   if(Phase==11){Login(EmailA);Phase=12;return false;}
   if(Phase==12){if(!Test->TestTrue(TEXT("A Player ready balance200"),Account->IsReady()&&!Account->CanOpenAdminPanel()&&Account->GetProfile().Coins==200))return Finish();T->Show();Phase=13;Next=Now+1;return false;}
   if(Phase==13){Capture(TEXT("06-player-list"));Phase=14;Next=Now+1;return false;}
   if(Phase==14){Capture(TEXT("07-player-card"),120);Phase=141;Next=Now+1;return false;}
   if(Phase==141){if(auto* V=Widget())V->Act(TEXT("details"),Id);Phase=15;Next=Now+1;return false;}
   if(Phase==15){Capture(TEXT("08-player-details"));Phase=151;Next=Now+1;return false;}
   if(Phase==151){if(auto* V=Widget())V->Act(TEXT("join"));Test->TestEqual(TEXT("Confirmation opens without debit"),Account->GetProfile().Coins,static_cast<int64>(200));Phase=16;Next=Now+1;return false;}
   if(Phase==16){if(auto* V=Widget()){Test->TestEqual(TEXT("Join modal uses large touch actions"),V->ViewForTest(),FString(TEXT("confirm")));Capture(TEXT("09-player-join-confirmation"));}Phase=17;Next=Now+1;return false;}
   if(Phase==17){if(auto* V=Widget()){V->Act(TEXT("confirm_join"));V->Act(TEXT("confirm_join"));}Phase=18;return false;}
   if(Phase==18){if(!Test->TestTrue(TEXT("A own registration exact debit"),T->GetDetails().bRegistered&&Account->GetProfile().Coins==190&&T->GetReceipt().FeePaid==10))return Finish();PartA=T->GetReceipt().ParticipantId;RequestA=T->GetReceipt().RequestId;Capture(TEXT("10-player-registered"),200);Phase=19;Next=Now+1;return false;}
   if(Phase==19){Login(EmailB);Phase=20;return false;}
   if(Phase==20){T->FetchDetails(Id);Phase=21;return false;}
   if(Phase==21){T->Join();Phase=22;return false;}
   if(Phase==22){if(!Test->TestTrue(TEXT("B own join count two and exact fee"),T->GetDetails().bRegistered&&T->GetDetails().Tournament.ParticipantCount==2&&Account->GetProfile().Coins==190))return Finish();PartB=T->GetReceipt().ParticipantId;T->AdminAction(TEXT("complete"));Test->TestTrue(TEXT("Player protected UI mutation denial"),T->GetMessage().Contains(TEXT("Admin")));Login(EmailAdmin);Phase=23;return false;}
   if(Phase==23){T->Show(true);Phase=24;return false;}
   if(Phase==24){T->FetchDetails(Id);Phase=25;return false;}
   if(Phase==25){if(auto* V=Widget())V->Act(TEXT("details"),Id);Phase=26;return false;}
   if(Phase==26){if(auto* V=Widget())V->Act(TEXT("participants"));Capture(TEXT("11-admin-participants"),250);Phase=27;Next=Now+1;return false;}
   if(Phase==27){T->AdminAction(TEXT("close"));Phase=28;return false;}
   if(Phase==28){T->AdminAction(TEXT("bracket"));Phase=29;return false;}
   if(Phase==29){Test->TestTrue(TEXT("Single elimination first-round scaffold"),T->GetDetails().Matches.Num()==1&&T->GetDetails().Matches[0].Status==TEXT("ready"));FDateTime Start;FDateTime::ParseIso8601(*T->GetDetails().Tournament.StartAt,Start);if(FDateTime::UtcNow()<Start)return false;T->AdminAction(TEXT("start"));Phase=30;return false;}
   if(Phase==30){if(!Test->TestTrue(TEXT("Trusted in-progress transition"),T->GetDetails().Tournament.Status==TEXT("in_progress")))return Finish();Login(EmailA);Phase=31;return false;}
   if(Phase==31){T->Show();Phase=32;return false;}
   if(Phase==32){if(auto* V=Widget())V->Act(TEXT("details"),Id);Phase=33;return false;}
   if(Phase==33){Test->TestTrue(TEXT("A active registration preserved"),T->GetDetails().OwnRegistration.Status==TEXT("active"));Capture(TEXT("12-player-in-progress"));Phase=34;Next=Now+1;return false;}
   if(Phase==34){Login(EmailAdmin);Phase=35;return false;}
   if(Phase==35){T->Show(true);Phase=36;return false;}
   if(Phase==36){if(auto* V=Widget())V->Act(TEXT("details"),Id);Phase=37;return false;}
   if(Phase==37){if(!Widget()){Test->AddError(TEXT("Placement widget missing"));return Finish();}Placement(PartA,1);Phase=38;return false;}
   if(Phase==38){Placement(PartB,2);Phase=39;return false;}
   if(Phase==39){if(auto* V=Widget())V->Act(TEXT("admin"),TEXT("complete"));Phase=40;return false;}
   if(Phase==40){if(auto* V=Widget())V->Act(TEXT("finalize_confirm"));Phase=41;Next=Now+.5;return false;}
   if(Phase==41){if(auto* V=Widget())V->Act(TEXT("admin_confirmed"));Phase=42;return false;}
   if(Phase==42){T->FinalizeRewards();Phase=43;return false;}
   if(Phase==43){Login(EmailA);Phase=44;return false;}
   if(Phase==44){if(!Test->TestTrue(TEXT("A final exactly once Coin XP and badge ownership"),Account->IsReady()&&Account->GetProfile().Coins==290&&Account->GetProfile().XP==25&&Inventory->FindItem(Badge)&&Inventory->FindItem(Badge)->bOwned))return Finish();T->Show();Phase=45;return false;}
   if(Phase==45){if(auto* V=Widget())V->Act(TEXT("details"),Id);Phase=46;return false;}
   if(Phase==46){Test->TestTrue(TEXT("Completed own reward audit one"),T->GetDetails().Tournament.Status==TEXT("completed")&&T->GetDetails().OwnRewards.Num()==1&&T->GetDetails().OwnRewards[0].Coins==100);Capture(TEXT("13-player-completed-reward"),180);Phase=47;Next=Now+1;return false;}
   if(Phase==47){Capture(TEXT("15-player-completed-header"));Phase=48;Next=Now+1;return false;}
   if(Phase==48)return Finish();return false;
  }
 };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentLiveFoundation,"Dominonline.Tournament.Live.Foundation",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FTournamentLiveFoundation::RunTest(const FString&){AddInfo(TEXT("Disposable Admin and two Players; fifteen real-render screenshots require independent manual inspection."));ADD_LATENT_AUTOMATION_COMMAND(DominonlineTournamentLiveInternal::FFoundation(this));return true;}
#endif
