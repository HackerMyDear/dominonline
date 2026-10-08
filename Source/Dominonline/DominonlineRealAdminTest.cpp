#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountWidget.h"
#include "DominoMainMenuWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
namespace
{
 // Opt-in observer only. Real credentials are entered by the user in the
 // existing widget; this command never reads, submits or changes passwords.
 // The operator supplies only a backend-confirmed UUID after provisioning.
 class FInteractiveAdminCommand final : public IAutomationLatentCommand
 {
  FAutomationTestBase* Test;
  TStrongObjectPtr<UGameInstance> Owner;
  TStrongObjectPtr<UDominonlineAccountSubsystem> Account;
  TWeakObjectPtr<UDominonlineAccountWidget> Widget;
  TWeakObjectPtr<UDominoMainMenuWidget> Menu;
  FString ExpectedId,LastStage;
  int32 Phase=0;
  double Deadline=0,Next=0;
  bool bObservedLogin=false;
  FString Output(const TCHAR* Name) const {return FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("RealAdminValidation"),Name);}
  void Status(const FString& Stage,bool Complete=false)
  {
   if(Stage==LastStage && !Complete)return;LastStage=Stage;
   auto Json=MakeShared<FJsonObject>();Json->SetStringField(TEXT("stage"),Stage);
   Json->SetBoolField(TEXT("complete"),Complete);Json->SetBoolField(TEXT("password_captured"),false);
   Json->SetBoolField(TEXT("fresh_login_observed"),bObservedLogin);
   Json->SetStringField(TEXT("user_id"),Account.IsValid()?Account->GetProfile().UserId:FString());
   Json->SetBoolField(TEXT("ready"),Account.IsValid() && Account->IsReady());
   Json->SetBoolField(TEXT("role_verified"),Account.IsValid() && Account->IsRoleVerified());
   Json->SetBoolField(TEXT("admin_role"),Account.IsValid() && Account->CanOpenAdminPanel());
   Json->SetBoolField(TEXT("admin_entry_visible"),Widget.IsValid() && Widget->IsAdminEntryVisibleForTest());
   Json->SetBoolField(TEXT("admin_panel_open"),Widget.IsValid() && Widget->IsAdminScreenVisibleForTest());
   Json->SetBoolField(TEXT("password_change_executed"),false);
   FString Text;FJsonSerializer::Serialize(Json,TJsonWriterFactory<>::Create(&Text));
   FFileHelper::SaveStringToFile(Text,*Output(TEXT("InteractiveStatus.json")));
  }
  void Capture(const TCHAR* Name)
  {FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(Output(Name)),true,false);}
 public:
  explicit FInteractiveAdminCommand(FAutomationTestBase* InTest):Test(InTest){}
  bool Update() override
  {
   const double Now=FPlatformTime::Seconds();
   if(Phase==0)
   {
    if(FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_REAL_ADMIN_VALIDATION"))!=TEXT("1"))
    {Test->AddError(TEXT("Interactive real-admin observer requires explicit opt-in. Use the dedicated launcher."));return true;}
    for(const auto& C:GEngine->GetWorldContexts())if(C.World() && (C.WorldType==EWorldType::Game || C.WorldType==EWorldType::PIE)){Owner.Reset(C.World()->GetGameInstance());break;}
    if(!Owner.IsValid()){Test->AddError(TEXT("Interactive validation requires the game viewport."));return true;}
    Account.Reset(Owner->GetSubsystem<UDominonlineAccountSubsystem>());
    for(TObjectIterator<UDominonlineAccountWidget> It;It;++It)if(!It->IsTemplate() && It->GetGameInstance()==Owner.Get())Widget=*It;
    for(TObjectIterator<UDominoMainMenuWidget> It;It;++It)if(!It->IsTemplate() && It->GetGameInstance()==Owner.Get() && It->IsInViewport())Menu=*It;
    if(!Account.IsValid() || !Widget.IsValid() || !Menu.IsValid()){Test->AddError(TEXT("Existing account/menu widgets missing."));return true;}
    Deadline=Now+3600;Phase=1;Status(TEXT("waiting_for_registration_confirmation_and_backend_provisioning"));return false;
   }
   if(Now>Deadline){Status(TEXT("interactive_timeout"));Test->AddError(TEXT("Interactive validation expired before user completion."));return true;}
   if(Now<Next)return false;
   if(Phase==1)
   {
    FString Id;
    if(!FFileHelper::LoadFileToString(Id,*Output(TEXT("ExpectedAdminUuid.txt"))))return false;
    Id.TrimStartAndEndInline();FGuid Guid;
    if(!FGuid::ParseExact(Id,EGuidFormats::DigitsWithHyphens,Guid) || !Guid.IsValid())
    {Status(TEXT("invalid_operator_uuid"));Test->AddError(TEXT("Provisioned UUID must be valid."));return true;}
    ExpectedId=Id;
    // A login after role assignment proves ordinary Auth -> profile -> role.
    // Log out only the intended account; other users must switch themselves.
    if(Account->HasSession() && Account->GetProfile().UserId.Equals(ExpectedId,ESearchCase::IgnoreCase))Account->Logout();
    Phase=2;Status(TEXT("waiting_for_fresh_admin_login"));return false;
   }
   if(Phase==2)
   {
    if(Account->GetAuthState()==EDominonlineAuthState::LoggingIn)bObservedLogin=true;
    if(!Account->IsReady())return false;
    if(!Account->GetProfile().UserId.Equals(ExpectedId,ESearchCase::IgnoreCase)){Status(TEXT("switch_to_provisioned_account_in_normal_ui"));return false;}
    if(!bObservedLogin){Status(TEXT("fresh_login_required"));return false;}
    const bool Valid=Test->TestTrue(TEXT("Fresh normal Auth login resolves backend Admin role"),Account->IsRoleVerified() && Account->GetAccountRole()==EDominonlineAccountRole::Admin && Account->CanOpenAdminPanel());
    Test->TestTrue(TEXT("Real Admin entry visible"),Widget->IsAdminEntryVisibleForTest());
    Test->TestTrue(TEXT("Existing main menu Ready gate opens"),Menu->IsMenuSurfaceVisibleForTest());
    Test->TestTrue(TEXT("Password-change fields begin empty; observer never fills them"),Widget->ArePasswordFieldsEmptyForTest());
    if(!Valid){Status(TEXT("backend_admin_role_missing"));return true;}
    Capture(TEXT("RealAdminEntry.png"));Phase=3;Status(TEXT("click_admin_button_in_game"));Next=Now+1;return false;
   }
   if(Phase==3)
   {
    if(!Account->IsReady() || !Account->GetProfile().UserId.Equals(ExpectedId,ESearchCase::IgnoreCase))return false;
    if(!Widget->IsAdminScreenVisibleForTest())return false;
    Test->TestTrue(TEXT("User interaction opens the existing Admin placeholder panel"),Account->CanOpenAdminPanel() && Widget->IsAdminScreenVisibleForTest());
    Capture(TEXT("RealAdminPanel.png"));Status(TEXT("real_admin_login_role_entry_and_manual_route_passed"),true);Phase=4;Next=Now+1;return false;
   }
   // Leave the real account, session and panel intact for the user's inspection.
   return true;
  }
 };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInteractiveRealAdmin,"Dominonline.Account.Live.InteractiveRealAdmin",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FInteractiveRealAdmin::RunTest(const FString&)
{ADD_LATENT_AUTOMATION_COMMAND(FInteractiveAdminCommand(this));return true;}
#endif
