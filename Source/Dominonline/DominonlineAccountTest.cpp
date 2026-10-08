#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    const FString FixtureId = TEXT("11111111-1111-4111-8111-111111111111");
    FString SessionJson(int32 Lifetime = 3600)
    {
        return FString::Printf(TEXT("{\"access_token\":\"header.payload.signature\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":%d,\"user\":{\"id\":\"%s\",\"user_metadata\":{\"role\":\"admin\"}}}"), Lifetime, *FixtureId);
    }
    FString ProfileJson() { return TEXT("[{\"id\":\"11111111-1111-4111-8111-111111111111\",\"username\":\"player_one\",\"display_name\":\"Player\",\"level\":1,\"xp\":0,\"coins\":0}]"); }
    FString ProgressionJson() { return TEXT("[{\"level\":1,\"total_xp\":0,\"level_start_xp\":0,\"next_level\":2,\"next_level_xp\":100}]"); }
    class FMemoryStore : public IDominonlineSessionStore
    {
    public:
        FString Refresh;
        int32 Saves = 0;
        bool bCanSave = true;
        bool bCanClear = true;
        bool Load(FString& Out) override { Out = Refresh; return !Refresh.IsEmpty(); }
        bool Save(const FString& Value) override { ++Saves; if (!bCanSave) return false; Refresh = Value; return true; }
        bool Clear() override { if (!bCanClear) return false; Refresh.Empty(); return true; }
    };
    class FMockTransport : public IDominonlineAccountTransport
    {
    public:
        struct FPending { EDominonlineAccountRequest Kind; FString Body, Id; FDominonlineHttpCompletion Callback; };
        TArray<FPending> Pending;
        int32 Sent = 0;
        TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString& Body,
            const FString&, const FString& Id, FDominonlineHttpCompletion Completion) override
        { ++Sent; Pending.Add({Kind, Body, Id, MoveTemp(Completion)}); return nullptr; }
        void Reply(int32 Status, const FString& Json, bool bConnected = true)
        { if (Pending.IsEmpty()) return; auto Request = MoveTemp(Pending[0]); Pending.RemoveAt(0); Request.Callback({bConnected, Status, Json}); }
    };
    struct FFixture
    {
        TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};
        TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(Owner.Get())};
        TSharedRef<FMockTransport> Http = MakeShared<FMockTransport>();
        TSharedRef<FMemoryStore> Store = MakeShared<FMemoryStore>();
        FFixture() { Account->InstallTestServices(Http, Store); }
        void Verify(const TCHAR* Role = TEXT("\"player\"")) { Http->Reply(200,Role); Http->Reply(200,ProgressionJson()); }
        void Ready(const TCHAR* Role = TEXT("\"player\"")) { Account->Login(TEXT("player@example.invalid"), TEXT("fixture-password")); Http->Reply(200, SessionJson()); Http->Reply(200, ProfileJson()); Verify(Role); }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountProtocolTest, "Dominonline.Account.Unit.Protocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountProtocolTest::RunTest(const FString&)
{
    using namespace DominonlineAccountProtocol;
    TestTrue(TEXT("Project publishable client config loads"),UDominonlineAccountSettings::Get().IsValid());
    TestTrue(TEXT("Username accepts ASCII boundaries"), ValidUsername(TEXT("a_1")) && ValidUsername(FString::ChrN(20,'a')));
    for (const auto Value : {TEXT("ab"), TEXT("bad-name"), TEXT("bad name"), TEXT("oyunçu"), TEXT("abc\n")}) TestFalse(TEXT("Invalid username rejected"), ValidUsername(Value));
    TestFalse(TEXT("Username maximum enforced"), ValidUsername(FString::ChrN(21,'a')));
    TestTrue(TEXT("Basic email accepted"), ValidEmail(TEXT("player+tag@example.invalid")));
    for (const auto Value : {TEXT("no-email"), TEXT("a@@b.com"), TEXT("a@b"), TEXT(" a@b.com"), TEXT("a b@c.com")}) TestFalse(TEXT("Malformed email rejected"), ValidEmail(Value));
    FString Error;
    TestFalse(TEXT("Confirmation must match"), ValidateRegistration(TEXT("player_one"),TEXT("Player"),TEXT("a@b.com"),TEXT("long-password"),TEXT("different"),8,Error));
    TestFalse(TEXT("Password minimum enforced"), ValidateRegistration(TEXT("player_one"),TEXT("Player"),TEXT("a@b.com"),TEXT("short"),TEXT("short"),8,Error));
    TestTrue(TEXT("Valid registration accepted"), ValidateRegistration(TEXT("player_one"),TEXT("Player"),TEXT("a@b.com"),TEXT("long-password"),TEXT("long-password"),8,Error));
    FDominonlineSession Session; bool Confirmation = false;
    TestTrue(TEXT("Session response parsed"), ParseSession(SessionJson(),1000,Session,false,Confirmation));
    TestEqual(TEXT("Expiry derived from server lifetime"), Session.ExpiresAt, static_cast<int64>(4600));
    TestFalse(TEXT("Fresh session does not refresh"), Session.NeedsRefresh(1000));
    TestTrue(TEXT("Expired session refreshes"), Session.NeedsRefresh(4600));
    TestFalse(TEXT("Header control characters rejected"), ParseSession(SessionJson().Replace(TEXT("header.payload.signature"), TEXT("header\\r\\ninjected")),1000,Session,false,Confirmation));
    TestFalse(TEXT("Malformed session fails closed"), ParseSession(TEXT("{\"access_token\":\"only\"}"),1000,Session,false,Confirmation));
    TestFalse(TEXT("Malformed parse clears previous token"), !Session.AccessToken.IsEmpty());
    TestTrue(TEXT("GoTrue pending signup user response parsed"), ParseSession(TEXT("{\"id\":\"11111111-1111-4111-8111-111111111111\"}"),1000,Session,true,Confirmation) && Confirmation);
    TestTrue(TEXT("Pending signup has no session"), Session.RefreshToken.IsEmpty());
    FDominonlinePlayerProfile Profile;
    TestTrue(TEXT("Own profile parsed"), ParseProfile(ProfileJson(), FixtureId, Profile));
    TestFalse(TEXT("Other identity rejected"), ParseProfile(ProfileJson(),TEXT("22222222-2222-4222-8222-222222222222"),Profile));
    TestFalse(TEXT("Empty profile does not fake readiness"), ParseProfile(TEXT("[]"),FixtureId,Profile));
    TestFalse(TEXT("Multiple profiles rejected"), ParseProfile(TEXT("[{},{}]"),FixtureId,Profile));
    FString Huge = ProfileJson().Replace(TEXT("\"xp\":0"), TEXT("\"xp\":9223372036854775807"));
    TestTrue(TEXT("64-bit XP retains exact value beyond double precision"), ParseProfile(Huge,FixtureId,Profile) && Profile.XP == MAX_int64);
    TestFalse(TEXT("64-bit overflow rejected"), ParseProfile(Huge.Replace(TEXT("9223372036854775807"),TEXT("9223372036854775808")),FixtureId,Profile));
    TestFalse(TEXT("Negative economy response rejected"), ParseProfile(ProfileJson().Replace(TEXT("\"coins\":0"),TEXT("\"coins\":-1")),FixtureId,Profile));
    TestFalse(TEXT("Raw error text never displayed"), SafeError(500,TEXT("{\"msg\":\"secret-fixture-detail\"}")).Contains(TEXT("secret-fixture-detail")));
    TestTrue(TEXT("Email confirmation error translated"), SafeError(400,TEXT("{\"code\":\"email_not_confirmed\"}")).Contains(TEXT("təsdiq")));
    TestTrue(TEXT("Profile endpoint is SELECT-only"), DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::Profile,FixtureId).StartsWith(TEXT("/rest/v1/profiles?select=")));
    TestFalse(TEXT("Signup metadata has no economy grant"), SignupBody(TEXT("player_one"),TEXT("Player"),TEXT("a@b.com"),TEXT("fixture")).Contains(TEXT("coins")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountFlowTest, "Dominonline.Account.Unit.StateAndSecurity",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountFlowTest::RunTest(const FString&)
{
    FFixture F;
    TestEqual(TEXT("First launch is unauthenticated"), F.Account->GetAuthState(), EDominonlineAuthState::Unauthenticated);
    F.Account->Register(TEXT("player_one"),TEXT("Player"),TEXT("player@example.invalid"),TEXT("fixture-password"),TEXT("fixture-password"));
    TestEqual(TEXT("Register starts explicit state"),F.Account->GetAuthState(),EDominonlineAuthState::Registering);
    F.Http->Reply(200,TEXT("{\"id\":\"11111111-1111-4111-8111-111111111111\"}"));
    TestEqual(TEXT("No fake success for confirmation"),F.Account->GetAuthState(),EDominonlineAuthState::AwaitingEmailConfirmation);
    TestFalse(TEXT("Confirmation cannot pass main menu gate"),F.Account->IsReady());
    F.Account->Login(TEXT("player@example.invalid"),TEXT("wrong-password"));
    F.Http->Reply(400,TEXT("{\"code\":\"invalid_credentials\"}"));
    TestEqual(TEXT("Wrong password becomes sanitized error"),F.Account->GetAuthState(),EDominonlineAuthState::AuthError);
    F.Account->Login(TEXT("player@example.invalid"),TEXT("fixture-password"));
    TestEqual(TEXT("Login state"),F.Account->GetAuthState(),EDominonlineAuthState::LoggingIn);
    F.Http->Reply(200,SessionJson());
    TestEqual(TEXT("Auth does not bypass profile loading"),F.Account->GetAuthState(),EDominonlineAuthState::LoadingProfile);
    TestTrue(TEXT("Own request ID comes from Auth response"), F.Http->Pending[0].Id == FixtureId);
    TestTrue(TEXT("Profile request carries no mutation body"), F.Http->Pending[0].Body.IsEmpty());
    F.Http->Reply(200,ProfileJson());
    F.Verify();
    TestTrue(TEXT("Ready only after own profile"),F.Account->IsReady());
    TestEqual(TEXT("Untrusted metadata cannot grant admin"),F.Account->GetAccountRole(),EDominonlineAccountRole::Player);
    TestTrue(TEXT("Refresh saved without a password"),F.Store->Refresh == TEXT("fixture-refresh") && !F.Store->Refresh.Contains(TEXT("password")));
    F.Account->FetchOwnProfile(); F.Http->Reply(401,TEXT("{}"));
    TestEqual(TEXT("401 triggers refresh"),F.Account->GetAuthState(),EDominonlineAuthState::RefreshingSession);
    const int32 SingleFlight = F.Http->Sent; F.Account->RefreshSession();
    TestEqual(TEXT("Parallel refresh suppressed"),F.Http->Sent,SingleFlight);
    F.Http->Reply(200,SessionJson()); F.Http->Reply(401,TEXT("{}"));
    TestEqual(TEXT("Second 401 stops refresh loop"),F.Account->GetAuthState(),EDominonlineAuthState::AuthError);
    TestFalse(TEXT("Invalid session and persistence cleared"),F.Account->HasSession() || !F.Store->Refresh.IsEmpty());
    F.Ready(); F.Account->Logout();
    TestEqual(TEXT("Logout immediate, independent of network"),F.Account->GetAuthState(),EDominonlineAuthState::Unauthenticated);
    TestTrue(TEXT("Logout clears profile and protected cache"),F.Account->GetProfile().UserId.IsEmpty() && F.Store->Refresh.IsEmpty() && !F.Account->HasSession());
    F.Http->Reply(0,FString(),false);
    TestEqual(TEXT("Remote logout failure cannot resurrect session"),F.Account->GetAuthState(),EDominonlineAuthState::Unauthenticated);
    F.Account->Login(TEXT("player@example.invalid"),TEXT("fixture-password")); F.Account->Logout(); F.Http->Reply(200,SessionJson());
    TestFalse(TEXT("Late login after logout is discarded"),F.Account->HasSession());
    TestNull(TEXT("No economy setter RPC"),F.Account->FindFunction(TEXT("SetCoins")));
    TestNull(TEXT("No XP setter RPC"),F.Account->FindFunction(TEXT("SetXP")));
    TestNull(TEXT("No level setter RPC"),F.Account->FindFunction(TEXT("SetLevel")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountRestoreTest, "Dominonline.Account.Unit.RestoreExpiryAndPersistence",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountRestoreTest::RunTest(const FString&)
{
    FFixture F; F.Store->Refresh = TEXT("saved-refresh"); F.Account->RestoreSavedSession();
    TestEqual(TEXT("Restore validates by refresh"),F.Http->Pending[0].Kind,EDominonlineAccountRequest::Refresh);
    F.Http->Reply(200,SessionJson()); F.Http->Reply(200,ProfileJson());
    F.Verify();
    TestTrue(TEXT("Valid restored account reaches ready"),F.Account->IsReady());
    F.Account->Logout(); F.Http->Reply(204,FString()); F.Store->Refresh = TEXT("revoked-refresh"); F.Account->RestoreSavedSession();
    F.Http->Reply(400,TEXT("{\"code\":\"refresh_token_not_found\"}"));
    TestTrue(TEXT("Revoked restore clears all tokens"),!F.Account->HasSession() && F.Store->Refresh.IsEmpty());
    F.Account->Login(TEXT("player@example.invalid"),TEXT("fixture-password")); F.Http->Reply(200,SessionJson(1));
    TestEqual(TEXT("Expired token never reaches profile request"),F.Http->Pending[0].Kind,EDominonlineAccountRequest::Refresh);
    const int32 Before = F.Http->Sent; F.Http->Reply(200,SessionJson(1));
    TestEqual(TEXT("Unusable refreshed token stops after one refresh"),F.Http->Sent,Before);
    TestFalse(TEXT("Unusable session cannot enter menu"),F.Account->IsReady());
    F.Store->bCanSave = false; F.Ready();
    TestTrue(TEXT("Storage failure remains memory-only without plaintext fallback"),F.Account->IsReady() && !F.Account->IsSessionPersisted() && F.Store->Refresh.IsEmpty());
    F.Account->Logout(); F.Http->Reply(204,FString());
    FFixture CleanupFailure; CleanupFailure.Ready(); CleanupFailure.Store->bCanClear = false;
    CleanupFailure.Account->Logout(); CleanupFailure.Http->Reply(500,FString(),false);
    TestTrue(TEXT("Local logout still gates account when protected storage cannot be cleared"),
        !CleanupFailure.Account->HasSession() && !CleanupFailure.Account->IsReady() && !CleanupFailure.Account->GetUserMessage().IsEmpty());
    const int32 SentBeforeFailedClear = CleanupFailure.Http->Sent;
    CleanupFailure.Account->Login(TEXT("player@example.invalid"),TEXT("fixture-password"));
    TestEqual(TEXT("Cannot replace account while an old protected session cannot be cleared"),CleanupFailure.Http->Sent,SentBeforeFailedClear);
    CleanupFailure.Store->bCanClear = true; CleanupFailure.Account->Logout();
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountRoleProgressionTest, "Dominonline.Account.Unit.RoleAndProgression",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountRoleProgressionTest::RunTest(const FString&)
{
    using namespace DominonlineAccountProtocol;
    EDominonlineAccountRole Role;
    TestTrue(TEXT("Backend player parsed"),ParseRole(TEXT("\"player\""),Role) && Role==EDominonlineAccountRole::Player);
    TestTrue(TEXT("Backend admin parsed"),ParseRole(TEXT("\"admin\""),Role) && Role==EDominonlineAccountRole::Admin);
    for (auto Invalid : {TEXT("\"owner\""),TEXT("\"Admin\""),TEXT("{\"role\":\"admin\"}"),TEXT("null"),TEXT("[]")})
        TestTrue(TEXT("Malformed role resets to Player"),!ParseRole(Invalid,Role) && Role==EDominonlineAccountRole::Player);
    FDominonlinePlayerProfile Profile; FDominonlineLevelProgression Progress;
    ParseProfile(ProfileJson(),FixtureId,Profile);
    TestTrue(TEXT("Level one next threshold parsed"),ParseProgression(ProgressionJson(),Profile,Progress));
    TestTrue(TEXT("Initial progress is zero with next level at 100"),Progress.ProgressToNextLevel==0.f && Progress.NextLevelXP==100 && Progress.NextLevel==2);
    Profile.Level=3; Profile.XP=250;
    const FString Mid = TEXT("[{\"level\":3,\"total_xp\":250,\"level_start_xp\":200,\"next_level\":4,\"next_level_xp\":300}]");
    TestTrue(TEXT("Mid-level progress uses interval between cumulative thresholds"),ParseProgression(Mid,Profile,Progress) && FMath::IsNearlyEqual(Progress.ProgressToNextLevel,0.5f));
    TestFalse(TEXT("Stale profile versus progression rejected"),ParseProgression(Mid.Replace(TEXT("\"total_xp\":250"),TEXT("\"total_xp\":251")),Profile,Progress));
    TestFalse(TEXT("Nonincreasing threshold rejected"),ParseProgression(Mid.Replace(TEXT("\"next_level_xp\":300"),TEXT("\"next_level_xp\":250")),Profile,Progress));
    TestFalse(TEXT("One null next field rejected"),ParseProgression(Mid.Replace(TEXT("\"next_level\":4"),TEXT("\"next_level\":null")),Profile,Progress));
    Profile.Level=5; Profile.XP=MAX_int64;
    TestTrue(TEXT("Max known level preserves bigint and has full bar without invented threshold"),ParseProgression(
        TEXT("[{\"level\":5,\"total_xp\":9223372036854775807,\"level_start_xp\":400,\"next_level\":null,\"next_level_xp\":null}]"),Profile,Progress)
        && !Progress.bHasNextLevel && Progress.TotalXP==MAX_int64 && Progress.ProgressToNextLevel==1.f);

    FFixture F;
    F.Account->Login(TEXT("player@example.invalid"),TEXT("fixture-password"));
    F.Http->Reply(200,SessionJson()); F.Http->Reply(200,ProfileJson());
    TestFalse(TEXT("Own profile alone cannot pass role gate"),F.Account->IsReady() || F.Account->CanOpenAdminPanel());
    TestFalse(TEXT("Auth metadata does not verify role"),F.Account->IsRoleVerified());
    TestEqual(TEXT("Own role RPC uses no target ID body"),F.Http->Pending[0].Body,FString(TEXT("{}")));
    F.Http->Reply(200,TEXT("\"admin\""));
    TestFalse(TEXT("Admin route waits for all backend reads"),F.Account->CanOpenAdminPanel());
    F.Http->Reply(200,ProgressionJson());
    TestTrue(TEXT("Verified backend Admin can route"),F.Account->IsReady() && F.Account->CanOpenAdminPanel());
    TestTrue(TEXT("Future required-level predicate is read-only"),F.Account->CanUseRequiredLevel(1) && !F.Account->CanUseRequiredLevel(2) && !F.Account->CanUseRequiredLevel(0));
    F.Account->FetchOwnProfile();
    TestFalse(TEXT("Refreshing profile clears prior Admin verification"),F.Account->CanOpenAdminPanel() || F.Account->IsRoleVerified());
    F.Http->Reply(200,ProfileJson()); F.Http->Reply(200,TEXT("\"player\"")); F.Http->Reply(200,ProgressionJson());
    TestTrue(TEXT("Backend role revocation removes Admin route"),F.Account->IsReady() && !F.Account->CanOpenAdminPanel());
    F.Account->FetchOwnProfile(); F.Http->Reply(200,ProfileJson()); F.Http->Reply(500,TEXT("{\"role\":\"admin\"}"));
    TestFalse(TEXT("Role network error fails closed"),F.Account->IsReady() || F.Account->CanOpenAdminPanel() || F.Account->IsRoleVerified());
    F.Account->RetryConnection(); F.Http->Reply(200,ProfileJson()); F.Http->Reply(200,TEXT("\"admin\""));
    F.Account->Logout(); F.Http->Reply(200,ProgressionJson());
    TestFalse(TEXT("Late progression response cannot restore Admin"),F.Account->CanOpenAdminPanel() || F.Account->IsRoleVerified());
    TestNull(TEXT("No client AddXP function"),F.Account->FindFunction(TEXT("AddXP")));
    TestNull(TEXT("No client SetXP function"),F.Account->FindFunction(TEXT("SetXP")));
    TestNull(TEXT("No client SetLevel function"),F.Account->FindFunction(TEXT("SetLevel")));
    TestTrue(TEXT("Role endpoint has no UUID argument"),DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::Role,FixtureId)==TEXT("/rest/v1/rpc/get_my_role"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountPasswordTest,"Dominonline.Account.Unit.PasswordChange",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountPasswordTest::RunTest(const FString&)
{
    using namespace DominonlineAccountProtocol;
    FString Error;
    TestFalse(TEXT("Short password denied"),ValidatePasswordChange(TEXT("short"),TEXT("short"),8,Error));
    TestFalse(TEXT("Mismatched confirmation denied"),ValidatePasswordChange(TEXT("new-fixture-password"),TEXT("mismatch"),8,Error));
    TestFalse(TEXT("Oversized password denied"),ValidatePasswordChange(FString::ChrN(1025,'x'),FString::ChrN(1025,'x'),8,Error));
    TestTrue(TEXT("Valid password change accepted"),ValidatePasswordChange(TEXT("new-fixture-password"),TEXT("new-fixture-password"),8,Error));
    TestFalse(TEXT("Different Auth UUID rejected"),ParsePasswordUpdate(TEXT("{\"id\":\"22222222-2222-4222-8222-222222222222\"}"),FixtureId));
    FFixture F;
    F.Account->ChangePassword(TEXT("new-fixture-password"),TEXT("new-fixture-password"));
    TestEqual(TEXT("Unauthenticated password attempt sends nothing"),F.Http->Sent,0);
    F.Ready();
    int32 Before=F.Http->Sent;
    F.Account->ChangePassword(TEXT("short"),TEXT("short"));
    TestTrue(TEXT("Invalid password keeps verified account and sends nothing"),F.Account->IsReady() && F.Http->Sent==Before);
    F.Account->ChangePassword(TEXT("new-fixture-password"),TEXT("new-fixture-password"));
    TestEqual(TEXT("Password change uses Auth update endpoint"),F.Http->Pending[0].Kind,EDominonlineAccountRequest::ChangePassword);
    TestTrue(TEXT("Busy password operation is serialized"),F.Account->IsPasswordChangeInProgress() && F.Account->IsBusy());
    const FString Saved=F.Store->Refresh;
    F.Account->ChangePassword(TEXT("other-fixture-password"),TEXT("other-fixture-password"));
    TestEqual(TEXT("Duplicate password request suppressed"),F.Http->Sent,Before+1);
    F.Http->Reply(422,TEXT("{\"error_code\":\"weak_password\",\"msg\":\"sensitive backend detail\"}"));
    TestTrue(TEXT("Password failure sanitized and account retained"),F.Account->IsReady() && !F.Account->IsBusy() && !F.Account->GetUserMessage().Contains(TEXT("sensitive")));
    TestEqual(TEXT("Persistence only contains unchanged refresh token"),F.Store->Refresh,Saved);
    F.Account->ChangePassword(TEXT("new-fixture-password"),TEXT("new-fixture-password"));
    F.Http->Reply(200,TEXT("{\"id\":\"11111111-1111-4111-8111-111111111111\"}"));
    TestTrue(TEXT("Own Auth password success reported"),F.Account->IsReady() && F.Account->GetUserMessage()==TEXT("Parol yeniləndi."));
    F.Account->ChangePassword(TEXT("new-fixture-password"),TEXT("new-fixture-password")); F.Account->Logout();
    F.Http->Reply(200,TEXT("{\"id\":\"11111111-1111-4111-8111-111111111111\"}"));
    TestFalse(TEXT("Late password response cannot resurrect logout"),F.Account->IsReady() || F.Account->HasSession());
    return true;
}
#if PLATFORM_WINDOWS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountProtectedStoreTest, "Dominonline.Account.Unit.ProtectedStorage",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountProtectedStoreTest::RunTest(const FString&)
{
    const FGuid Slot = FGuid::NewGuid();
    const auto Store = DominonlineAccountServices::ProtectedTestStore(Slot);
    const FString Fixture = TEXT("a-test-refresh-token-that-must-be-encrypted");
    const FString Path = FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Accounts"),TEXT("Test-")+Slot.ToString(EGuidFormats::Digits)+TEXT(".dpapi"));
    TestTrue(TEXT("OS protected store saves"),Store->Save(Fixture));
    TArray<uint8> Disk;
    TestTrue(TEXT("Protected ciphertext file exists"),FFileHelper::LoadFileToArray(Disk,*Path));
    const FTCHARToUTF8 Plain(*Fixture);
    bool Found = false;
    for (int32 Index=0; Index+Plain.Length()<=Disk.Num(); ++Index)
        if (FMemory::Memcmp(Disk.GetData()+Index,Plain.Get(),Plain.Length())==0) Found=true;
    TestFalse(TEXT("Refresh token does not appear as plaintext on disk"),Found);
    FString Loaded;
    TestTrue(TEXT("Separate store instance decrypts the OS protected session"),DominonlineAccountServices::ProtectedTestStore(Slot)->Load(Loaded));
    TestEqual(TEXT("Decrypted refresh token matches"),Loaded,Fixture);
    TestTrue(TEXT("Protected store clears"),Store->Clear());
    TestFalse(TEXT("Cleared store cannot restore"),Store->Load(Loaded));
    return true;
}
#endif
#endif
