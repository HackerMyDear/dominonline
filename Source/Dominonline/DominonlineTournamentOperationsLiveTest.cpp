#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineTournamentOperationsSubsystem.h"
#include "DominonlineTournamentWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#include "Dom/JsonObject.h"
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
namespace DomTournamentOpsLive{
 class FOperations:public IAutomationLatentCommand{
  FAutomationTestBase* Test;int32 Phase=0;double Deadline=0,Next=0;
  TStrongObjectPtr<UGameInstance> GI;TStrongObjectPtr<UDominonlineAccountSubsystem> Account;TStrongObjectPtr<UDominonlineInventorySubsystem> Inventory;TStrongObjectPtr<UDominonlineTournamentSubsystem> Tournament;TStrongObjectPtr<UDominonlineTournamentOperationsSubsystem> Operations;
  FString Root,Tid,Partner,EmailA,EmailB,EmailAdmin,Password,ResponseFile,Match;FGuid Slot;bool Waiting=false;TSharedPtr<FJsonObject> Response;
  UDominonlineTournamentWidget* Widget()const{for(TObjectIterator<UDominonlineTournamentWidget> It;It;++It)if(!It->IsTemplate()&&It->GetGameInstance()==GI.Get()&&It->IsInViewport())return *It;return nullptr;}
  void Act(const TCHAR* A,const FString& V=FString()){if(auto* W=Widget())W->Act(A,V);else Test->AddError(TEXT("Rendered tournament widget missing"));}
  void Fill(const TCHAR* Key,const FString& Value){if(auto* W=Widget())W->FillForTest(Key,Value);}
  void Capture(const TCHAR* Name,float Scroll=0){if(auto* W=Widget())W->ScrollForTest(Scroll);FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TournamentOperationsValidation/Screens"),FString(Name)+TEXT(".png"))),true,false);Next=FPlatformTime::Seconds()+1;}
  void Login(const FString& Email){Tournament->Hide();Account->Logout();Account->Login(Email,Password);}
  void Broker(const TCHAR* Action){auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("tournament_id"),Tid);O->SetStringField(TEXT("action"),Action);O->SetStringField(TEXT("match_id"),Match);const FString Id=FGuid::NewGuid().ToString(EGuidFormats::Digits),Path=FPaths::Combine(Root,TEXT("requests"),Id+TEXT(".json")),Temp=Path+TEXT(".tmp");ResponseFile=FPaths::Combine(Root,TEXT("responses"),Id+TEXT(".json"));Response.Reset();Waiting=FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(O),*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)&&IFileManager::Get().Move(*Path,*Temp,true,true,false,true);if(!Waiting)Test->AddError(TEXT("Scoped fixture broker unavailable"));}
  bool Finish(){if(Tournament.IsValid())Tournament->Hide();if(Account.IsValid())Account->Logout();if(!Password.IsEmpty())FMemory::Memzero(Password.GetCharArray().GetData(),Password.GetCharArray().Num()*sizeof(TCHAR));Password.Empty();return true;}
 public:
  explicit FOperations(FAutomationTestBase* T):Test(T){}
  bool Update()override{
   const double Now=FPlatformTime::Seconds();
   if(Phase==0){for(const auto& C:GEngine->GetWorldContexts())if(C.World()&&(C.WorldType==EWorldType::Game||C.WorldType==EWorldType::PIE)){GI.Reset(C.World()->GetGameInstance());break;}if(!GI.IsValid()){Test->AddError(TEXT("Rendered GameInstance required"));return true;}
    Root=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_OP_FIXTURE_ROOT"));EmailA=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_EMAIL"));EmailB=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_OP_B_EMAIL"));EmailAdmin=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TOUR_ADMIN_EMAIL"));Password=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_PASSWORD"));FString Json;
    if(Password.IsEmpty()||Root.IsEmpty()||!FGuid::Parse(FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_SLOT")),Slot)||!FFileHelper::LoadFileToString(Json,*FPaths::Combine(Root,TEXT("Fixture.json")))){Test->AddError(TEXT("Explicit isolated fixtures required"));return Finish();}
    auto O=DominonlineTournamentProtocol::Object(Json);if(!O||!O->TryGetStringField(TEXT("tournament_id"),Tid)||!O->TryGetStringField(TEXT("partner_username"),Partner)){Test->AddError(TEXT("Fixture identities malformed"));return Finish();}
    Account.Reset(GI->GetSubsystem<UDominonlineAccountSubsystem>());Inventory.Reset(GI->GetSubsystem<UDominonlineInventorySubsystem>());Tournament.Reset(GI->GetSubsystem<UDominonlineTournamentSubsystem>());Operations.Reset(GI->GetSubsystem<UDominonlineTournamentOperationsSubsystem>());Account->InstallTestServices(DominonlineAccountServices::Http(UDominonlineAccountSettings::Get()),DominonlineAccountServices::ProtectedTestStore(Slot));Inventory->InstallAccountForTest(Account.Get());Tournament->InstallAccountForTest(Account.Get());Operations->InstallAccountForTest(Account.Get());Account->Login(EmailA,Password);Deadline=Now+480;Phase=1;return false;
   }
   if(Now>Deadline){Test->AddError(FString::Printf(TEXT("Operations timeout phase%d; %s"),Phase,*Operations->Message()));return Finish();}
   if(Waiting&&IFileManager::Get().FileExists(*ResponseFile)){FString Json;FFileHelper::LoadFileToString(Json,*ResponseFile);IFileManager::Get().Delete(*ResponseFile,false,true,true);Response=DominonlineTournamentProtocol::Object(Json);Waiting=false;}
   if(Now<Next||Account->IsBusy()||Inventory->IsBusy()||Tournament->IsBusy()||Operations->IsBusy()||Waiting)return false;
   // Each screenshot is taken from the actual native widget after real own-session requests.
   if(Phase==1||Phase==12||Phase==16||Phase==25||Phase==29||Phase==40){if(!Test->TestTrue(TEXT("Own session restored ready"),Account->IsReady()))return Finish();Tournament->Show(Phase==40);++Phase;return false;}
   if(Phase==2||Phase==13||Phase==17||Phase==26||Phase==30||Phase==41){Tournament->FetchDetails(Tid);Operations->Fetch(Tid);++Phase;return false;}
   if(Phase==3){Act(TEXT("op_operations"));Phase=4;return false;}
   if(Phase==4){Act(TEXT("op_create"));Fill(TEXT("team_name"),TEXT("AB Dostlar"));Capture(TEXT("01-team-creation"));Phase=5;return false;}
   if(Phase==5){Act(TEXT("op_create_save"));Phase=6;return false;}
   if(Phase==6){if(!Test->TestTrue(TEXT("Own captain forming team"),Operations->Data().OwnTeam.Status==TEXT("forming")&&Operations->Data().OwnTeam.IsCaptain(Account->GetProfile().UserId)))return Finish();Act(TEXT("op_search"));Fill(TEXT("username"),Partner);Capture(TEXT("02-player-search"));Phase=7;return false;}
   if(Phase==7){Act(TEXT("op_search_submit"));Phase=8;return false;}
   if(Phase==8){if(!Test->TestTrue(TEXT("Bounded username search finds fixture partner"),Operations->Players().ContainsByPredicate([&](const auto& P){return P.Username==Partner;})))return Finish();Capture(TEXT("03-invite-search-result"));Phase=9;return false;}
   if(Phase==9){Act(TEXT("op_invite"),Partner);Phase=10;return false;}
   if(Phase==10){if(!Test->TestTrue(TEXT("Outgoing invitation pending"),Operations->Data().Invitations.Num()==1&&Operations->Data().Invitations[0].Status==TEXT("pending")))return Finish();Capture(TEXT("04-pending-invite"));Phase=11;return false;}
   if(Phase==11){Login(EmailB);Phase=12;return false;}
   if(Phase==14){Act(TEXT("op_operations"));Phase=140;return false;}
   if(Phase==140){if(!Test->TestTrue(TEXT("Own incoming invitation"),Operations->Data().Invitations.Num()==1&&Operations->Data().Invitations[0].Incoming(Account->GetProfile().UserId)))return Finish();Capture(TEXT("05-incoming-invite"));Phase=141;return false;}
   if(Phase==141){Act(TEXT("op_accept"),Operations->Data().Invitations[0].Id);Phase=15;return false;}
   if(Phase==15){if(!Test->TestTrue(TEXT("Accepted exact pair"),Operations->Data().OwnTeam.Members.Num()==2))return Finish();Login(EmailA);Phase=16;return false;}
   if(Phase==18){Act(TEXT("op_operations"));Phase=180;return false;}
   if(Phase==180){if(!Test->TestTrue(TEXT("Captain registration eligibility"),Operations->Data().OwnTeam.CanRegister(Account->GetProfile().UserId)))return Finish();Capture(TEXT("06-accepted-team"));Phase=19;return false;}
   if(Phase==19){Act(TEXT("op_register"));Capture(TEXT("07-team-registration"));Phase=20;return false;}
   if(Phase==20){Act(TEXT("op_register_save"));Phase=21;return false;}
   if(Phase==21){if(!Test->TestTrue(TEXT("UI atomic registration refreshed actual balance800"),Operations->Data().OwnTeam.Status==TEXT("registered")&&Account->GetProfile().Coins==800))return Finish();Capture(TEXT("07b-registered-captain-transfer"));Phase=210;return false;}
   if(Phase==210){const auto* P=Operations->Data().OwnTeam.Members.FindByPredicate([&](const auto& V){return V.UserId!=Account->GetProfile().UserId;});if(!P)return Finish();Act(TEXT("op_transfer"),P->UserId);Phase=211;return false;}
   if(Phase==211){if(!Test->TestFalse(TEXT("Registered captain transferred to partner"),Operations->Data().OwnTeam.IsCaptain(Account->GetProfile().UserId)))return Finish();Login(EmailB);Phase=212;return false;}
   if(Phase==212){Tournament->Show();Phase=213;return false;}
   if(Phase==213){Tournament->FetchDetails(Tid);Operations->Fetch(Tid);Phase=214;return false;}
   if(Phase==214){Act(TEXT("op_operations"));Phase=215;return false;}
   if(Phase==215){if(!Test->TestTrue(TEXT("Partner now verified captain"),Operations->Data().OwnTeam.IsCaptain(Account->GetProfile().UserId)))return Finish();const auto* P=Operations->Data().OwnTeam.Members.FindByPredicate([&](const auto& V){return V.UserId!=Account->GetProfile().UserId;});if(!P)return Finish();Act(TEXT("op_transfer"),P->UserId);Phase=216;return false;}
   if(Phase==216){Login(EmailA);Phase=217;return false;}
   if(Phase==217){Tournament->Show();Phase=218;return false;}
   if(Phase==218){Tournament->FetchDetails(Tid);Operations->Fetch(Tid);Phase=219;return false;}
   if(Phase==219){if(!Test->TestTrue(TEXT("Registered captain returns without another payment"),Operations->Data().OwnTeam.IsCaptain(Account->GetProfile().UserId)&&Account->GetProfile().Coins==800))return Finish();Act(TEXT("op_operations"));Phase=220;return false;}
   if(Phase==220){Broker(TEXT("prepare_ui_fixture"));Phase=22;return false;}
   if(Phase==22){bool Prepared=false;if(!Test->TestTrue(TEXT("Scoped fixture schedule prepared"),Response&&Response->TryGetBoolField(TEXT("prepared"),Prepared)&&Prepared&&Response->TryGetStringField(TEXT("match_id"),Match)))return Finish();Tournament->FetchDetails(Tid);Operations->Fetch(Tid);Phase=23;return false;}
   if(Phase==23){if(!Test->TestEqual(TEXT("Checkin open"),Operations->Data().CheckInState,FString(TEXT("open"))))return Finish();Capture(TEXT("08-check-in"));Phase=230;return false;}
   if(Phase==230){Capture(TEXT("08b-check-in-action"),350);Phase=231;return false;}
   if(Phase==231){Act(TEXT("op_check_in"));Phase=24;return false;}
   if(Phase==24){if(!Test->TestTrue(TEXT("Own team1of2 checkin"),Operations->Data().OwnTeam.CheckedInCount==1))return Finish();Login(EmailB);Phase=25;return false;}
   if(Phase==27){Act(TEXT("op_operations"));Phase=270;return false;}
   if(Phase==270){Act(TEXT("op_check_in"));Phase=271;return false;}
   if(Phase==271){Act(TEXT("op_ready"),Match);Phase=28;return false;}
   if(Phase==28){Login(EmailA);Phase=29;return false;}
   if(Phase==31){Act(TEXT("op_operations"));Phase=310;return false;}
   if(Phase==310){if(!Test->TestTrue(TEXT("Three ready and own pair checked"),Operations->Data().Matches.Num()==1&&Operations->Data().Matches[0].ReadyCount==3&&Operations->Data().OwnTeam.CheckedInCount==2))return Finish();Capture(TEXT("09-scheduled-match"),450);Phase=32;return false;}
   if(Phase==32){Act(TEXT("op_ready"),Match);Phase=33;return false;}
   if(Phase==33){if(!Test->TestTrue(TEXT("Four ready readable; launch remains server-only"),Operations->Data().Matches.Num()==1&&Operations->Data().Matches[0].CanLaunch&&Operations->Data().Matches[0].ReadyCount==4))return Finish();Capture(TEXT("10-ready"),420);Phase=34;return false;}
   if(Phase==34){Broker(TEXT("eligibility_only"));Phase=35;return false;}
   if(Phase==35){bool Eligible=false;if(!Test->TestTrue(TEXT("Trusted eligibility only; no fake match result"),Response&&Response->TryGetBoolField(TEXT("can_launch"),Eligible)&&Eligible))return Finish();Act(TEXT("op_notifications"));Phase=36;return false;}
   if(Phase==36){if(!Test->TestTrue(TEXT("Own durable notifications unread"),Operations->UnreadCount()>0&&!Operations->Notifications().IsEmpty()))return Finish();Capture(TEXT("11-notifications"));Phase=37;return false;}
   if(Phase==37){Act(TEXT("op_notice_read"),Operations->Notifications()[0].Id);Phase=38;return false;}
   if(Phase==38){if(!Test->TestTrue(TEXT("Mark-read visible"),Operations->Notifications()[0].Read))return Finish();Login(EmailAdmin);Phase=40;return false;}
   if(Phase==42){if(!Test->TestTrue(TEXT("Verified disposable Admin"),Account->CanOpenAdminPanel()&&Operations->Data().Teams.Num()==2))return Finish();Act(TEXT("op_admin_teams"));Capture(TEXT("12-admin-teams"));Phase=43;return false;}
   if(Phase==43){Capture(TEXT("12b-admin-teams-lower"),350);Phase=44;return false;}
   if(Phase==44){Act(TEXT("op_schedule"),Match);Capture(TEXT("13-admin-scheduling"));Phase=45;return false;}
   if(Phase==45){Capture(TEXT("13b-admin-schedule-action"),350);Phase=46;return false;}
   if(Phase==46){const auto T=FDateTime::UtcNow();Fill(TEXT("scheduled_at"),(T+FTimespan::FromMinutes(5)).ToIso8601());Fill(TEXT("ready_window_opens_at"),T.ToIso8601());Fill(TEXT("ready_deadline_at"),(T+FTimespan::FromMinutes(20)).ToIso8601());Fill(TEXT("grace_deadline_at"),(T+FTimespan::FromMinutes(25)).ToIso8601());Act(TEXT("op_schedule_save"));Phase=47;return false;}
   if(Phase==47){if(!Test->TestTrue(TEXT("Real Admin schedule mutation clears prior readiness"),Operations->Data().Matches.Num()==1&&Operations->Data().Matches[0].Revision==2&&Operations->Data().Matches[0].ReadyCount==0))return Finish();Capture(TEXT("14-admin-rescheduled"),400);Phase=48;return false;}
   if(Phase==48){Test->AddInfo(TEXT("Real team/invite/registration/check-in/readiness/notifications and DB-verified Admin scheduling views. Four real players ready; no server allocation or invented results. Eighteen native screenshots require manual inspection."));return Finish();}
   return false;
  }
 };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentOperationsLive,"Dominonline.Tournament.Live.Operations",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FTournamentOperationsLive::RunTest(const FString&){ADD_LATENT_AUTOMATION_COMMAND(DomTournamentOpsLive::FOperations(this));return true;}
#endif
