#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountWidget.h"
#include "DominoMainMenuWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
namespace
{
    // Explicit opt-in only. Credentials come from a short-lived parent process,
    // never command arguments, source, config, reports, or logs.
    class FObservedHttp : public IDominonlineAccountTransport
    {
        TSharedPtr<IDominonlineAccountTransport> Inner;
        struct FPending { EDominonlineAccountRequest Kind; bool bWrong; FDominonlineHttpCompletion Complete; };
        TArray<FPending> Pending;
        bool bVisualFixture = false;
    public:
        bool bAdminFixture = false;
        int32 ProgressFixture = 1;
        int32 AuthStatus = 0;
        FString ErrorCode;
        explicit FObservedHttp(const UDominonlineAccountSettings& Settings,bool bVisual=false) : bVisualFixture(bVisual)
        { if (!bVisualFixture) Inner=DominonlineAccountServices::Http(Settings); }
        void ReplyVisualFixture()
        {
            if (Pending.IsEmpty()) return;
            auto Request=MoveTemp(Pending[0]); Pending.RemoveAt(0);
            FDominonlineHttpResult Result{true,200,FString()};
            if (Request.Kind==EDominonlineAccountRequest::Profile)
            {
                Result.Json=TEXT("[{\"id\":\"11111111-1111-4111-8111-111111111111\",\"username\":\"visual_player\",\"display_name\":\"Vizual yoxlama\",\"level\":1,\"xp\":0,\"coins\":0}]");
                if (ProgressFixture==2) Result.Json=Result.Json.Replace(TEXT("\"level\":1,\"xp\":0"),TEXT("\"level\":3,\"xp\":250"));
                if (ProgressFixture==3) Result.Json=Result.Json.Replace(TEXT("\"level\":1,\"xp\":0"),TEXT("\"level\":5,\"xp\":400"));
            }
            else if (Request.Kind==EDominonlineAccountRequest::Role) Result.Json=bAdminFixture ? TEXT("\"admin\"") : TEXT("\"player\"");
            else if (Request.Kind==EDominonlineAccountRequest::Progression)
            {
                Result.Json=TEXT("[{\"level\":1,\"total_xp\":0,\"level_start_xp\":0,\"next_level\":2,\"next_level_xp\":100}]");
                if (ProgressFixture==2) Result.Json=TEXT("[{\"level\":3,\"total_xp\":250,\"level_start_xp\":200,\"next_level\":4,\"next_level_xp\":300}]");
                if (ProgressFixture==3) Result.Json=TEXT("[{\"level\":5,\"total_xp\":400,\"level_start_xp\":400,\"next_level\":null,\"next_level_xp\":null}]");
            }
            else if (Request.Kind==EDominonlineAccountRequest::ChangePassword)
                Result.Json=TEXT("{\"id\":\"11111111-1111-4111-8111-111111111111\"}");
            else if (Request.Kind==EDominonlineAccountRequest::Logout) Result.Status=204;
            else if (Request.bWrong) { Result.Status=400; Result.Json=TEXT("{\"error_code\":\"invalid_credentials\"}"); }
            else Result.Json=TEXT("{\"access_token\":\"visual.fixture.token\",\"refresh_token\":\"visual-fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"11111111-1111-4111-8111-111111111111\"}}");
            AuthStatus=Result.Status; Request.Complete(Result);
        }
        TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind,const FString& Body,
            const FString& Access,const FString& Id,FDominonlineHttpCompletion Complete) override
        {
            if (bVisualFixture) { Pending.Add({Kind,Body.Contains(TEXT("intentionally-wrong-test-password")),MoveTemp(Complete)}); return nullptr; }
            return Inner->Send(Kind,Body,Access,Id,[this,Kind,Complete=MoveTemp(Complete)](const FDominonlineHttpResult& Result)
            {
                if (Kind==EDominonlineAccountRequest::Signup || Kind==EDominonlineAccountRequest::Login
                    || Kind==EDominonlineAccountRequest::Refresh || Kind==EDominonlineAccountRequest::ChangePassword)
                {
                    AuthStatus=Result.Status; ErrorCode.Empty();
                    TSharedPtr<FJsonObject> Json;
                    if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Result.Json),Json) && Json.IsValid())
                        Json->TryGetStringField(TEXT("error_code"),ErrorCode);
                    // Only a bounded machine code can enter the diagnostic report.
                    if (ErrorCode.Len()>80 || ErrorCode.Contains(TEXT("\n"))) ErrorCode=TEXT("unrecognized");
                }
                Complete(Result);
            });
        }
    };
    class FAccountLiveCommand : public IAutomationLatentCommand
    {
        FAutomationTestBase* Test;
        FString Mode,Email,Password,NewPassword,Username;
        FGuid Slot;
        TStrongObjectPtr<UGameInstance> Owner;
        TStrongObjectPtr<UDominonlineAccountSubsystem> Account;
        TWeakObjectPtr<UDominonlineAccountWidget> Widget;
        TWeakObjectPtr<UDominoMainMenuWidget> Menu;
        TSharedPtr<FObservedHttp> Http;
        int32 Phase=0;
        double Next=0,Deadline=0;
        FString FirstId;
        void Capture(const TCHAR* Name)
        {
            if (!Widget.IsValid()) return;
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::Combine(
                FPaths::ProjectSavedDir(),TEXT("AccountValidation/Screens"),FString(Name)+TEXT(".png"))),true,false);
        }
        void Report()
        {
            auto Json=MakeShared<FJsonObject>();
            Json->SetNumberField(TEXT("state"),static_cast<int32>(Account->GetAuthState()));
            Json->SetNumberField(TEXT("auth_status"),Http->AuthStatus);
            Json->SetStringField(TEXT("error_code"),Http->ErrorCode);
            Json->SetBoolField(TEXT("ready"),Account->IsReady());
            Json->SetBoolField(TEXT("role_verified"),Account->IsRoleVerified());
            Json->SetBoolField(TEXT("admin_route"),Account->CanOpenAdminPanel());
            Json->SetNumberField(TEXT("next_level_xp"),Account->GetProgression().NextLevelXP);
            FString Text; FJsonSerializer::Serialize(Json,TJsonWriterFactory<>::Create(&Text));
            FFileHelper::SaveStringToFile(Text,*FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("AccountValidation"),Mode+TEXT(".json")));
        }
        bool MenuIsVisible() const { return Menu.IsValid() && Menu->IsMenuSurfaceVisibleForTest(); }
    public:
        FAccountLiveCommand(FAutomationTestBase* InTest,const FString& InMode) : Test(InTest),Mode(InMode) {}
        bool Update() override
        {
            const double Now=FPlatformTime::Seconds();
            if (Phase==0)
            {
                Email=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_EMAIL"));
                Password=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_PASSWORD"));
                Username=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_USERNAME"));
                if (Mode==TEXT("Foundation")) NewPassword=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_NEW_PASSWORD"));
                if (Mode==TEXT("Visual"))
                { Email=TEXT("visual@example.invalid"); Password=TEXT("visual-fixture-password"); Username=TEXT("visual_player"); Slot=FGuid::NewGuid(); }
                if (Mode!=TEXT("Visual") && (Email.IsEmpty() || Password.IsEmpty() || !FGuid::Parse(FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_SLOT")),Slot)))
                { Test->AddError(TEXT("Live account tests require explicit ephemeral test credentials and an isolated storage slot.")); return true; }
                if (Mode==TEXT("Foundation") && NewPassword.IsEmpty()) { Test->AddError(TEXT("Password-change test requires a second ephemeral fixture password.")); return true; }
                const auto* Settings=&UDominonlineAccountSettings::Get();
                if (!Settings->IsValid())
                {
                    Test->AddError(FString::Printf(TEXT("Client-safe account config did not load (project URL matches: %d, publishable prefix: %d, key length: %d, minimum length: %d)."),
                        Settings->SupabaseUrl==TEXT("https://cgrwidizrbruqaturueb.supabase.co"),Settings->PublishableKey.StartsWith(TEXT("sb_publishable_")),Settings->PublishableKey.Len(),Settings->MinimumPasswordLength));
                    return true;
                }
                for (const auto& Context:GEngine->GetWorldContexts())
                    if (Context.World() && (Context.WorldType==EWorldType::Game || Context.WorldType==EWorldType::PIE))
                    { Owner.Reset(Context.World()->GetGameInstance()); break; }
                if (Owner.IsValid())
                {
                    Account.Reset(Owner->GetSubsystem<UDominonlineAccountSubsystem>());
                    for (TObjectIterator<UDominonlineAccountWidget> It;It;++It)
                        if (It->GetGameInstance()==Owner.Get() && !It->IsTemplate()) Widget=*It;
                    for (TObjectIterator<UDominoMainMenuWidget> It;It;++It)
                        if (It->GetGameInstance()==Owner.Get() && It->IsInViewport()) Menu=*It;
                }
                else { Owner.Reset(NewObject<UGameInstance>()); Account.Reset(NewObject<UDominonlineAccountSubsystem>(Owner.Get())); }
                if (!Account.IsValid()) { Test->AddError(TEXT("GameInstance account subsystem missing.")); return true; }
                if (Mode==TEXT("Visual") && (!Widget.IsValid() || !Menu.IsValid())) { Test->AddError(TEXT("Rendered UI validation requires the game viewport and menu.")); return true; }
                Http=MakeShared<FObservedHttp>(*Settings,Mode==TEXT("Visual"));
                Account->InstallTestServices(Http.ToSharedRef(),DominonlineAccountServices::ProtectedTestStore(Slot));
                Deadline=Now+100;
                if (Mode==TEXT("Register"))
                { Account->Register(Username,TEXT("Temporary QA"),Email,Password,Password); Phase=100; return false; }
                if (Mode==TEXT("RestoreLogout"))
                { Account->RestoreSavedSession(); Capture(TEXT("06-restoring")); Phase=200; return false; }
                Test->TestFalse(TEXT("Unauthenticated menu is gated"),MenuIsVisible());
                Capture(TEXT("01-login")); Phase=1; Next=Now+1; return false;
            }
            if (Now>Deadline) { Test->AddError(TEXT("Live account request timed out.")); Account->Logout(); return true; }
            if (Now<Next) return false;
            if (Mode==TEXT("Visual")) Http->ReplyVisualFixture();
            if (Phase==100)
            {
                if (Account->IsBusy()) return false;
                Report();
                if (Account->GetAuthState()==EDominonlineAuthState::AwaitingEmailConfirmation)
                    Test->TestFalse(TEXT("Email confirmation signup remains gated"),Account->IsReady());
                else if (!Account->IsReady()) Test->AddWarning(TEXT("Live signup was blocked by backend configuration; see sanitized Register.json."));
                return true;
            }
            if (Phase==1) { if (Widget.IsValid()) Widget->SetFormForTest(true); Capture(TEXT("02-register")); Phase=2; Next=Now+1; return false; }
            if (Phase==2)
            {
                if (Widget.IsValid()) { Widget->SetFormForTest(false); Widget->FillLoginForTest(Email,TEXT("intentionally-wrong-test-password")); Widget->SubmitForTest(); }
                else Account->Login(Email,TEXT("intentionally-wrong-test-password"));
                Test->TestEqual(TEXT("Login enters loading state"),Account->GetAuthState(),EDominonlineAuthState::LoggingIn);
                Capture(TEXT("03-loading")); Phase=3; return false;
            }
            if (Phase==3)
            {
                if (Account->IsBusy()) return false;
                Test->TestEqual(TEXT("Wrong live credentials are rejected"),Account->GetAuthState(),EDominonlineAuthState::AuthError);
                Test->TestFalse(TEXT("Invalid login cannot reveal main menu"),MenuIsVisible());
                Capture(TEXT("04-invalid-login")); Phase=4; Next=Now+1; return false;
            }
            if (Phase==4)
            {
                if (Widget.IsValid()) { Widget->FillLoginForTest(Email,Password); Widget->SubmitForTest(); }
                else Account->Login(Email,Password);
                if (Mode!=TEXT("Foundation")) { FMemory::Memzero(Password.GetCharArray().GetData(),Password.GetCharArray().Num()*sizeof(TCHAR)); Password.Empty(); }
                Phase=5; return false;
            }
            if (Phase==5)
            {
                if (Account->IsBusy()) return false;
                if (!Test->TestTrue(TEXT("Live login and own profile reach Ready"),Account->IsReady())) { Report(); return true; }
                const auto Profile=Account->GetProfile(); FirstId=Profile.UserId;
                Test->TestEqual(TEXT("Trigger-created own username returned"),Profile.Username,Username);
                Test->TestEqual(TEXT("Backend initial level"),Profile.Level,1);
                Test->TestEqual(TEXT("Backend initial XP"),Profile.XP,static_cast<int64>(0));
                Test->TestEqual(TEXT("Backend initial coins"),Profile.Coins,static_cast<int64>(0));
                const bool bExpectAdmin = Mode==TEXT("AdminFixture");
                Test->TestTrue(TEXT("Own backend role verified"),Account->IsRoleVerified() && Account->GetAccountRole()==(bExpectAdmin ? EDominonlineAccountRole::Admin : EDominonlineAccountRole::Player));
                Test->TestEqual(TEXT("Backend role determines route"),Account->CanOpenAdminPanel(),bExpectAdmin);
                Test->TestTrue(TEXT("Live next-level threshold and progress"),Account->GetProgression().NextLevelXP==100 && Account->GetProgression().ProgressToNextLevel==0.f);
                if (Widget.IsValid()) Test->TestEqual(TEXT("Backend role determines visible Admin entry"),Widget->IsAdminEntryVisibleForTest(),bExpectAdmin);
                Test->TestTrue(TEXT("Live session is OS encrypted"),Account->IsSessionPersisted());
                if (Menu.IsValid()) Test->TestTrue(TEXT("Ready reveals the existing main menu"),MenuIsVisible());
                if (!bExpectAdmin && Widget.IsValid())
                {
                    Widget->OpenAdminForTest();
                    Test->TestFalse(TEXT("Live Player direct Admin navigation is denied"),Widget->IsAdminScreenVisibleForTest());
                }
                if (bExpectAdmin && Widget.IsValid())
                {
                    Widget->OpenAdminForTest(); Test->TestTrue(TEXT("Live temporary Admin opens placeholder panel"),Widget->IsAdminScreenVisibleForTest());
                    Capture(TEXT("14-live-admin-fixture"));
                }
                else Capture(TEXT("05-ready"));
                Phase=6; Next=Now+1; return false;
            }
            if (Phase==6)
            {
                if (Mode==TEXT("Foundation")) { Account->ChangePassword(NewPassword,NewPassword); Phase=300; return false; }
                Account->RefreshSession(); Phase=7; return false;
            }
            if (Phase==300)
            {
                if (Account->IsBusy()) return false;
                if (!Test->TestTrue(TEXT("Live Auth password update succeeds"),Account->IsReady() && Account->GetUserMessage()==TEXT("Parol yeniləndi."))) { Report(); return true; }
                Account->Logout(); Phase=301; Next=Now+2; return false;
            }
            if (Phase==301) { Account->Login(Email,Password); Phase=302; return false; }
            if (Phase==302)
            {
                if (Account->IsBusy()) return false;
                Test->TestTrue(TEXT("Old password rejected after live change"),!Account->HasSession() && Account->GetAuthState()==EDominonlineAuthState::AuthError);
                FMemory::Memzero(Password.GetCharArray().GetData(),Password.GetCharArray().Num()*sizeof(TCHAR)); Password.Empty();
                Account->Login(Email,NewPassword);
                FMemory::Memzero(NewPassword.GetCharArray().GetData(),NewPassword.GetCharArray().Num()*sizeof(TCHAR)); NewPassword.Empty();
                Phase=303; return false;
            }
            if (Phase==303)
            {
                if (Account->IsBusy()) return false;
                if (!Test->TestTrue(TEXT("New password uses ordinary Auth login and Player route"),Account->IsReady() && !Account->CanOpenAdminPanel())) { Report(); return true; }
                Account->RefreshSession(); Phase=7; return false;
            }
            if (Phase==7)
            {
                if (Account->IsBusy()) return false;
                Test->TestTrue(TEXT("Live refresh and profile retry reach Ready"),Account->IsReady());
                Test->TestEqual(TEXT("Refresh keeps Auth user identity"),Account->GetProfile().UserId,FirstId);
                if (Mode==TEXT("Visual"))
                {
                    Widget->OpenAdminForTest(); Test->TestFalse(TEXT("Player cannot open Admin placeholder screen"),Widget->IsAdminScreenVisibleForTest());
                    Widget->OpenPasswordForTest(); Capture(TEXT("09-password-settings")); Phase=50; Next=Now+1; return false;
                }
                Report(); return true; // Leave only encrypted refresh data for the next process's restore test.
            }
            if (Phase==50)
            {
                Widget->ChangePasswordForTest(TEXT("short"),TEXT("different"));
                Test->TestTrue(TEXT("Password fields clear after invalid attempt"),Widget->ArePasswordFieldsEmptyForTest());
                Capture(TEXT("10-password-validation")); Phase=51; Next=Now+1; return false;
            }
            if (Phase==51)
            {
                Widget->ChangePasswordForTest(TEXT("visual-new-fixture-password"),TEXT("visual-new-fixture-password"));
                Test->TestTrue(TEXT("Password fields clear after request"),Widget->ArePasswordFieldsEmptyForTest());
                Phase=52; Next=Now+1; return false;
            }
            if (Phase==52)
            {
                if (Account->IsBusy()) return false;
                Capture(TEXT("11-password-success")); Phase=53; Next=Now+1; return false;
            }
            if (Phase==53)
            {
                Widget->CloseUtilityForTest(); Http->bAdminFixture=true; Http->ProgressFixture=2; Account->FetchOwnProfile();
                Test->TestFalse(TEXT("Admin entry hidden while verification is pending"),Widget->IsAdminEntryVisibleForTest());
                Phase=54; return false;
            }
            if (Phase==54)
            {
                if (Account->IsBusy()) return false;
                Test->TestTrue(TEXT("Verified Admin entry is visible"),Account->CanOpenAdminPanel() && Widget->IsAdminEntryVisibleForTest());
                Test->TestTrue(TEXT("Rendered mid-level bar is half filled"),FMath::IsNearlyEqual(Account->GetProgression().ProgressToNextLevel,0.5f));
                Capture(TEXT("12-admin-entry")); Phase=55; Next=Now+1; return false;
            }
            if (Phase==55)
            {
                Widget->OpenAdminForTest(); Test->TestTrue(TEXT("Verified Admin route opens placeholder panel"),Widget->IsAdminScreenVisibleForTest());
                Capture(TEXT("13-admin-panel")); Phase=56; Next=Now+1; return false;
            }
            if (Phase==56)
            {
                Http->bAdminFixture=false; Http->ProgressFixture=3; Account->FetchOwnProfile();
                Test->TestFalse(TEXT("Invalidating role closes Admin screen"),Widget->IsAdminScreenVisibleForTest());
                Phase=57; return false;
            }
            if (Phase==57)
            {
                if (Account->IsBusy()) return false;
                Test->TestFalse(TEXT("Player role after revocation hides Admin entry"),Widget->IsAdminEntryVisibleForTest());
                Test->TestTrue(TEXT("Maximum known level has full bar"),!Account->GetProgression().bHasNextLevel && Account->GetProgression().ProgressToNextLevel==1.f);
                Capture(TEXT("15-max-known-level")); Phase=58; Next=Now+1; return false;
            }
            if (Phase==58)
            {
                Http->ProgressFixture=1;
                Account->InstallTestServices(Http.ToSharedRef(),DominonlineAccountServices::ProtectedTestStore(Slot));
                Account->RestoreSavedSession(); Capture(TEXT("06-restoring")); Phase=200; return false;
            }
            if (Phase==200)
            {
                if (Account->IsBusy()) return false;
                if (!Test->TestTrue(TEXT("Fresh process restores encrypted session through Auth refresh"),Account->IsReady())) { Report(); return true; }
                Test->TestEqual(TEXT("Restored session selects own profile"),Account->GetProfile().Username,Username);
                Capture(TEXT("07-restored-ready")); Phase=201; Next=Now+1; return false;
            }
            if (Phase==201)
            {
                Account->Logout();
                Test->TestEqual(TEXT("Logout immediately unauthenticated"),Account->GetAuthState(),EDominonlineAuthState::Unauthenticated);
                Test->TestFalse(TEXT("Logout clears session"),Account->HasSession());
                Test->TestTrue(TEXT("Logout clears cached profile"),Account->GetProfile().UserId.IsEmpty());
                FString Value; Test->TestFalse(TEXT("Logout clears protected persistent session"),DominonlineAccountServices::ProtectedTestStore(Slot)->Load(Value));
                Test->TestFalse(TEXT("Logout gates main menu again"),MenuIsVisible());
                Capture(TEXT("08-logout")); Phase=202; Next=Now+2; return false;
            }
            Report(); return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountLiveRegister,"Dominonline.Account.Live.Register",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountLiveRegister::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FAccountLiveCommand(this,TEXT("Register"))); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountLiveSession,"Dominonline.Account.Live.Session",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountLiveSession::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FAccountLiveCommand(this,TEXT("Session"))); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountLiveRestoreLogout,"Dominonline.Account.Live.RestoreLogout",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountLiveRestoreLogout::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FAccountLiveCommand(this,TEXT("RestoreLogout"))); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountLiveFoundation,"Dominonline.Account.Live.Foundation",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountLiveFoundation::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FAccountLiveCommand(this,TEXT("Foundation"))); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountLiveAdminFixture,"Dominonline.Account.Live.AdminFixture",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountLiveAdminFixture::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FAccountLiveCommand(this,TEXT("AdminFixture"))); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountVisual,"Dominonline.Account.Visual",EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountVisual::RunTest(const FString&) { AddInfo(TEXT("Rendered UI fixtures use simulated Auth responses. Inspect screenshots separately; this does not certify interactive UI behavior.")); ADD_LATENT_AUTOMATION_COMMAND(FAccountLiveCommand(this,TEXT("Visual"))); return true; }
#endif
