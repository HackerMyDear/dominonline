#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineTournamentWidget.h"
#include "DominonlineTournamentServerBridge.h"
#include "DominonlineTournamentCompletionTestSupport.h"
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
namespace DominonlineTournamentMatchLiveInternal
{
 class FMatchIntegration:public IAutomationLatentCommand
 {
  FAutomationTestBase* Test;int32 Phase=0;double Deadline=0,Next=0;
  TStrongObjectPtr<UGameInstance> GI;TStrongObjectPtr<UDominonlineAccountSubsystem> Account;TStrongObjectPtr<UDominonlineInventorySubsystem> Inventory;TStrongObjectPtr<UDominonlineTournamentSubsystem> Tournament;
  TArray<TWeakObjectPtr<ADominoGameMode>> Modes;UDominonlineTournamentServerBridge* Bridge=nullptr;
  FString Root,Tid,PartA,PartB,PartC,EmailA,EmailB,EmailC,EmailAdmin,Password,ResponseFile;TArray<FString> MatchIds;FGuid Slot;FDominonlineHttpCompletion Waiting;
  UDominonlineTournamentWidget* Widget()const{for(TObjectIterator<UDominonlineTournamentWidget> It;It;++It)if(!It->IsTemplate()&&It->GetGameInstance()==GI.Get()&&It->IsInViewport())return *It;return nullptr;}
  void Capture(const TCHAR* Name,float Scroll=0){if(auto* W=Widget())W->ScrollForTest(Scroll);FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TournamentMatchValidation/Screens"),FString(Name)+TEXT(".png"))),true,false);}
  void Login(const FString& Email){Tournament->Hide();Account->Logout();Account->Login(Email,Password);}
  void SendTrustedFixture(const FString& Endpoint,const FString& Body,FDominonlineHttpCompletion Done){if(Waiting){Test->AddError(TEXT("Fixture broker overlapping request"));Done({false,0,FString()});return;}const FString Id=FGuid::NewGuid().ToString(EGuidFormats::Digits);ResponseFile=FPaths::Combine(Root,TEXT("responses"),Id+TEXT(".json"));auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("endpoint"),Endpoint);O->SetObjectField(TEXT("body"),DominonlineTournamentProtocol::Object(Body).ToSharedRef());const FString Path=FPaths::Combine(Root,TEXT("requests"),Id+TEXT(".json")),Temp=Path+TEXT(".tmp");if(!FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(O),*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)||!IFileManager::Get().Move(*Path,*Temp,true,true,false,true)){Test->AddError(TEXT("Fixture broker request not saved"));Done({false,0,FString()});return;}Waiting=MoveTemp(Done);}
  bool NewMatch(int32 Index){auto* Mode=GI->GetWorld()->SpawnActor<ADominoGameMode>();if(!Mode)return false;Modes.Add(Mode);Bridge=Mode->GetTournamentServerBridge();return Bridge->InstallFixtureTransport([this](const FString& E,const FString& B,FDominonlineHttpCompletion C){SendTrustedFixture(E,B,MoveTemp(C));})&&Bridge->AssignAndBind(Tid,MatchIds[Index],TEXT("solo_1v1"));}
  bool Finish(){Waiting=nullptr;if(Tournament.IsValid())Tournament->Hide();if(Account.IsValid())Account->Logout();for(auto Mode:Modes)if(Mode.IsValid())Mode->Destroy();Modes.Empty();if(!Password.IsEmpty())FMemory::Memzero(Password.GetCharArray().GetData(),Password.GetCharArray().Num()*sizeof(TCHAR));Password.Empty();return true;}
 public:
  explicit FMatchIntegration(FAutomationTestBase* In):Test(In){}
  bool Update()override
  {
   const double Now=FPlatformTime::Seconds();
   if(Phase==0){for(const auto& C:GEngine->GetWorldContexts())if(C.World()&&(C.WorldType==EWorldType::Game||C.WorldType==EWorldType::PIE)){GI.Reset(C.World()->GetGameInstance());break;}if(!GI.IsValid()){Test->AddError(TEXT("Rendered GameInstance required"));return true;}
    Root=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TM_FIXTURE_ROOT"));EmailA=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_EMAIL"));EmailB=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TM_B_EMAIL"));EmailC=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TM_C_EMAIL"));EmailAdmin=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TOUR_ADMIN_EMAIL"));Password=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_PASSWORD"));
    FString Json;const TSharedPtr<FJsonObject>* Parts=nullptr;const TArray<TSharedPtr<FJsonValue>>* Matches=nullptr;if(Password.IsEmpty()||Root.IsEmpty()||!FGuid::Parse(FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_SLOT")),Slot)||!FFileHelper::LoadFileToString(Json,*FPaths::Combine(Root,TEXT("Fixture.json")))){Test->AddError(TEXT("Explicit isolated fixtures required"));return Finish();}
    auto O=DominonlineTournamentProtocol::Object(Json);if(!O||!O->TryGetStringField(TEXT("tournament_id"),Tid)||!O->TryGetObjectField(TEXT("participants"),Parts)||!O->TryGetArrayField(TEXT("match_ids"),Matches)||Matches->Num()!=3){Test->AddError(TEXT("Fixture identities malformed"));return Finish();}PartA=(*Parts)->GetStringField(TEXT("A"));PartB=(*Parts)->GetStringField(TEXT("B"));PartC=(*Parts)->GetStringField(TEXT("C"));for(const auto& M:*Matches)MatchIds.Add(M->AsString());
    Account.Reset(GI->GetSubsystem<UDominonlineAccountSubsystem>());Inventory.Reset(GI->GetSubsystem<UDominonlineInventorySubsystem>());Tournament.Reset(GI->GetSubsystem<UDominonlineTournamentSubsystem>());Account->InstallTestServices(DominonlineAccountServices::Http(UDominonlineAccountSettings::Get()),DominonlineAccountServices::ProtectedTestStore(Slot));Inventory->InstallAccountForTest(Account.Get());Tournament->InstallAccountForTest(Account.Get());Account->Login(EmailA,Password);Deadline=Now+480;Phase=1;return false;
   }
   if(Now>Deadline){Test->AddError(FString::Printf(TEXT("Integration timeout phase %d; %s"),Phase,*Tournament->GetMessage()));return Finish();}
   if(Waiting&&IFileManager::Get().FileExists(*ResponseFile)){FString Json;if(!FFileHelper::LoadFileToString(Json,*ResponseFile)){Test->AddError(TEXT("Fixture response unreadable"));return Finish();}IFileManager::Get().Delete(*ResponseFile,false,true,true);auto Done=MoveTemp(Waiting);Waiting=nullptr;Done({true,200,Json});}
   if(Now<Next||Account->IsBusy()||Inventory->IsBusy()||Tournament->IsBusy()||Waiting)return false;
   if(Phase==1){Tournament->Show();Phase=101;return false;}if(Phase==101){Tournament->FetchDetails(Tid);Phase=2;return false;}
   if(Phase==2){if(!Test->TestTrue(TEXT("Player ready own match"),Tournament->GetDetails().OwnRegistration.Id==PartA&&DominonlineTournamentMatchProtocol::OwnState(Tournament->GetDetails())==TEXT("ready")))return Finish();if(auto* W=Widget())W->Act(TEXT("bracket"));Phase=3;Next=Now+1;return false;}
   if(Phase==3){Capture(TEXT("01-ready-bracket-highlight"));Phase=4;Next=Now+1;return false;}
   if(Phase==4){if(!Test->TestTrue(TEXT("Dedicated-server boundary simulated with fixture transport"),NewMatch(0)))return Finish();Phase=5;return false;}
   if(Phase==5){if(!Bridge->GameContext().IsValid())return false;Tournament->FetchDetails(Tid);Phase=6;return false;}
   if(Phase==6){Test->TestEqual(TEXT("Assigned match in progress"),DominonlineTournamentMatchProtocol::OwnState(Tournament->GetDetails()),FString(TEXT("in_progress")));Capture(TEXT("02-in-progress"));Phase=7;Next=Now+1;return false;}
   if(Phase==7){Test->TestTrue(TEXT("Existing Domino rules complete A over B"),FDominonlineTournamentCompletionTestAccessor::Complete(*Modes[0].Get(),EDominoTeam::TeamA).IsSuccess());Phase=8;return false;}
   if(Phase==8){if(!Bridge->Receipt().Accepted)return false;Test->TestEqual(TEXT("Server forwards once"),Bridge->ForwardedForTest(),1);Tournament->FetchDetails(Tid);Phase=9;return false;}
   if(Phase==9){Test->TestTrue(TEXT("A advances exactly one win; awaits other semifinal"),Tournament->GetDetails().OwnRegistration.Wins==1&&DominonlineTournamentMatchProtocol::OwnState(Tournament->GetDetails())==TEXT("waiting"));Login(EmailB);Phase=10;return false;}
   if(Phase==10){Tournament->Show();Phase=1001;return false;}if(Phase==1001){Tournament->FetchDetails(Tid);Phase=11;return false;}
   if(Phase==11){Test->TestTrue(TEXT("B eliminated exact one loss and range3-4"),Tournament->GetDetails().OwnRegistration.Id==PartB&&Tournament->GetDetails().OwnRegistration.Losses==1&&Tournament->GetDetails().OwnRegistration.PlacementFrom==3&&DominonlineTournamentMatchProtocol::OwnState(Tournament->GetDetails())==TEXT("eliminated"));if(auto* W=Widget())W->Act(TEXT("bracket"));Phase=12;Next=Now+1;return false;}
   if(Phase==12){Capture(TEXT("03-eliminated"));Phase=13;Next=Now+1;return false;}
   if(Phase==13){if(!Test->TestTrue(TEXT("Second semifinal assigned"),NewMatch(1)))return Finish();Phase=14;return false;}
   if(Phase==14){if(!Bridge->GameContext().IsValid())return false;Test->TestTrue(TEXT("Existing Domino rules C over D"),FDominonlineTournamentCompletionTestAccessor::Complete(*Modes[1].Get(),EDominoTeam::TeamA).IsSuccess());Phase=15;return false;}
   if(Phase==15){if(!Bridge->Receipt().Accepted)return false;Login(EmailA);Phase=16;return false;}
   if(Phase==16){Tournament->Show();Phase=1601;return false;}if(Phase==1601){Tournament->FetchDetails(Tid);Phase=17;return false;}
   if(Phase==17){const auto* M=DominonlineTournamentMatchProtocol::NextMatch(Tournament->GetDetails());if(!Test->TestTrue(TEXT("Final correct A C slots"),M&&M->Round==2&&M->ParticipantA==PartA&&M->ParticipantB==PartC))return Finish();if(auto* W=Widget())W->Act(TEXT("bracket"));Phase=18;Next=Now+1;return false;}
   if(Phase==18){Capture(TEXT("04-final-ready"),650);Phase=19;Next=Now+1;return false;}
   if(Phase==19){if(!Test->TestTrue(TEXT("Final assigned"),NewMatch(2)))return Finish();Phase=20;return false;}
   if(Phase==20){if(!Bridge->GameContext().IsValid())return false;Test->TestTrue(TEXT("Existing Domino rules A over C"),FDominonlineTournamentCompletionTestAccessor::Complete(*Modes[2].Get(),EDominoTeam::TeamA).IsSuccess());Phase=21;return false;}
   if(Phase==21){if(!Bridge->Receipt().Accepted)return false;FDominonlineTournamentCompletionTestAccessor::Complete(*Modes[2].Get(),EDominoTeam::TeamA);Test->TestEqual(TEXT("Final event replay no extra forwarding"),Bridge->ForwardedForTest(),1);Tournament->FetchDetails(Tid);Phase=22;return false;}
   if(Phase==22){const auto& D=Tournament->GetDetails();if(!Test->TestTrue(TEXT("Trusted completion refreshed champion and own reward"),D.Tournament.Status==TEXT("completed")&&DominonlineTournamentMatchProtocol::OwnState(D)==TEXT("champion")&&D.OwnRewards.Num()==1&&D.OwnRewards[0].Coins==100&&D.OwnRewards[0].XP==25))return Finish();Phase=23;return false;}
   if(Phase==23){Test->TestEqual(TEXT("Authoritative refreshed balance290"),Account->GetProfile().Coins,static_cast<int64>(290));if(auto* W=Widget())W->Act(TEXT("details_local"));Phase=24;Next=Now+1;return false;}
   if(Phase==24){Capture(TEXT("05-champion"),260);Phase=25;Next=Now+1;return false;}
   if(Phase==25){Login(EmailAdmin);Phase=26;return false;}
   if(Phase==26){if(!Test->TestTrue(TEXT("Disposable Admin verified"),Account->CanOpenAdminPanel()))return Finish();Tournament->Show(true);Phase=2601;return false;}if(Phase==2601){Tournament->FetchDetails(Tid);Phase=27;return false;}
   if(Phase==27){if(auto* W=Widget())W->Act(TEXT("bracket"));Test->TestTrue(TEXT("Admin completion audits"),Tournament->GetDetails().MatchAudit.Num()==3);Phase=28;Next=Now+1;return false;}
   if(Phase==28){Capture(TEXT("06-admin-match-monitor"));Phase=29;Next=Now+1;return false;}
   if(Phase==29){Capture(TEXT("07-admin-results-audit"),950);Phase=30;Next=Now+1;return false;}
   if(Phase==30){if(auto* W=Widget()){W->Act(TEXT("dispute"),MatchIds[2]);W->FillForTest(TEXT("reason"),TEXT("Final nəticəsi nəzərdən keçirilsin; aşağı mərhələlər dəyişdirilməsin."));}Phase=31;Next=Now+1;return false;}
   if(Phase==31){Capture(TEXT("08-admin-dispute-audit-foundation"));Phase=32;Next=Now+1;return false;}
   if(Phase==32){if(auto* W=Widget())W->Act(TEXT("save_dispute"));Phase=33;return false;}
   if(Phase==33){Test->TestTrue(TEXT("Dispute audit preserves champion"),Tournament->GetDetails().MatchAudit.Num()==4&&Tournament->GetDetails().Tournament.ChampionParticipant==PartA);Test->AddInfo(TEXT("Existing Domino completion -> trusted fixture broker -> service_role-only RPC -> bracket/rewards -> refreshed Player/Admin UI. Eight real screenshots require manual inspection."));return Finish();}
   return false;
  }
 };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTournamentMatchLive,"Dominonline.Tournament.Live.MatchIntegration",EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::ProductFilter)
bool FTournamentMatchLive::RunTest(const FString&){ADD_LATENT_AUTOMATION_COMMAND(DominonlineTournamentMatchLiveInternal::FMatchIntegration(this));return true;}
#endif
