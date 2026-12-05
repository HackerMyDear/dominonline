#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardSubsystem.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "GenericPlatform/GenericPlatformHttp.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    const FString FixtureId = TEXT("11111111-1111-4111-8111-111111111111");
    FString SessionJson(int32 Lifetime = 3600)
    {
        return FString::Printf(TEXT("{\"access_token\":\"header.payload.signature\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":%d,\"user\":{\"id\":\"%s\",\"user_metadata\":{\"role\":\"admin\"}}}"), Lifetime, *FixtureId);
    }
    FString ProfileJson(int32 Coins = 0)
    {
        return FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"player_one\",\"display_name\":\"Player\",\"level\":1,\"xp\":0,\"coins\":%d}]"),
            *FixtureId, Coins);
    }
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
        void Reply(int32 Status, const FString& Json, bool bConnected = true, int32 RetryAfterSeconds = 0)
        { if (Pending.IsEmpty()) return; auto Request = MoveTemp(Pending[0]); Pending.RemoveAt(0); Request.Callback({bConnected, Status, Json, RetryAfterSeconds}); }
    };
    class FMemoryOAuthStore : public IDominonlineOAuthFlowStore
    {
    public:
        FString Record;
        int32 Saves = 0, Clears = 0;
        bool Load(FString& Out) override { Out = Record; return !Record.IsEmpty(); }
        bool Save(const FString& Value) override { ++Saves; Record = Value; return true; }
        bool Clear() override { ++Clears; Record.Empty(); return true; }
    };
    class FMockOAuthBrowser : public IDominonlineOAuthBrowser
    {
    public:
        FString LastUrl;
        int32 Opens = 0;
        bool bCanOpen = true;
        bool Open(const FString& Url) override { ++Opens; LastUrl = Url; return bCanOpen; }
    };
    struct FFixture
    {
        TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};
        TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(Owner.Get())};
        TSharedRef<FMockTransport> Http = MakeShared<FMockTransport>();
        TSharedRef<FMemoryStore> Store = MakeShared<FMemoryStore>();
        TSharedRef<FMemoryOAuthStore> OAuthStore = MakeShared<FMemoryOAuthStore>();
        TSharedRef<FMockOAuthBrowser> Browser = MakeShared<FMockOAuthBrowser>();
        FFixture() { Account->InstallTestServices(Http, Store); Account->InstallGoogleTestServices(OAuthStore,Browser); }
        void Verify(const TCHAR* Role = TEXT("\"player\"")) { Http->Reply(200,Role); Http->Reply(200,ProgressionJson()); }
        void Ready(const TCHAR* Role = TEXT("\"player\"")) { Account->Login(TEXT("player@example.invalid"), TEXT("fixture-password")); Http->Reply(200, SessionJson()); Http->Reply(200, ProfileJson()); Verify(Role); }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountSilentProfileCoalescesTest, "Dominonline.Account.Unit.SilentProfileRefreshCoalesces",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountSilentProfileCoalescesTest::RunTest(const FString&)
{
    using ERequest = EDominonlineAccountRequest;
    FFixture F;
    F.Ready();
    const auto ExpectRequest = [&](const TCHAR* Phase, ERequest Kind)
    {
        return TestEqual(Phase, F.Http->Pending.Num(), 1) && TestEqual(Phase, F.Http->Pending[0].Kind, Kind);
    };

    F.Account->RefreshOwnProfileSilently();
    F.Account->RefreshOwnProfileSilently();
    if (!ExpectRequest(TEXT("Two quick refreshes start one profile read"), ERequest::Profile)) return false;
    TestTrue(TEXT("Pending refresh leaves the account usable"), F.Account->IsReady() && !F.Account->IsBusy());
    F.Http->Reply(200, ProfileJson(25));
    if (!ExpectRequest(TEXT("Role validates before the follow-up"), ERequest::Role)) return false;
    F.Http->Reply(200, TEXT("\"player\""));
    if (!ExpectRequest(TEXT("Progression validates before the follow-up"), ERequest::Progression)) return false;
    TestEqual(TEXT("Partial read retains the prior balance"), F.Account->GetProfile().Coins, int64(0));
    F.Http->Reply(200, ProgressionJson());
    TestEqual(TEXT("First refresh publishes its balance"), F.Account->GetProfile().Coins, int64(25));
    if (!ExpectRequest(TEXT("First refresh starts exactly one follow-up"), ERequest::Profile)) return false;
    F.Http->Reply(200, ProfileJson(50));
    F.Verify();
    TestEqual(TEXT("Follow-up publishes the newer balance"), F.Account->GetProfile().Coins, int64(50));
    TestTrue(TEXT("Refresh queue drains while the account remains Ready"), F.Http->Pending.IsEmpty() && F.Account->IsReady());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountSilentProfileFailureTest, "Dominonline.Account.Unit.SilentProfileRefreshFailureAndRenewal",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountSilentProfileFailureTest::RunTest(const FString&)
{
    FFixture F;
    F.Ready(TEXT("\"admin\""));
    F.Account->RefreshOwnProfileSilently();
    F.Http->Reply(200, ProfileJson(25));
    F.Http->Reply(200, TEXT("\"player\""));
    F.Http->Reply(0, FString(), false);
    TestTrue(TEXT("Offline progression leaves the prior profile and role usable"),
        F.Account->IsReady() && F.Account->GetProfile().Coins == 0 && F.Account->CanOpenAdminPanel());
    TestTrue(TEXT("Offline read leaves the account message untouched"), F.Account->GetUserMessage().IsEmpty());

    F.Account->RefreshOwnProfileSilently();
    F.Http->Reply(401, TEXT("{}"));
    if (!TestEqual(TEXT("Unauthorized profile starts one renewal"), F.Http->Pending.Num(), 1)) return false;
    TestEqual(TEXT("Renewal uses the refresh endpoint"), F.Http->Pending[0].Kind, EDominonlineAccountRequest::Refresh);
    TestTrue(TEXT("Renewal keeps the account Ready"), F.Account->IsReady());
    F.Http->Reply(200, SessionJson().Replace(TEXT("fixture-refresh"), TEXT("rotated-refresh")));
    TestEqual(TEXT("Silent renewal saves the rotated credential"), F.Store->Refresh, FString(TEXT("rotated-refresh")));
    TestTrue(TEXT("Renewal preserves profile until the new snapshot arrives"),
        F.Account->IsReady() && F.Account->GetProfile().Coins == 0);
    F.Http->Reply(200, ProfileJson(50));
    F.Verify();
    TestTrue(TEXT("Retried read publishes the complete verified snapshot"),
        F.Account->IsReady() && F.Account->GetProfile().Coins == 50 && !F.Account->CanOpenAdminPanel());

    F.Account->RefreshOwnProfileSilently();
    F.Http->Reply(401, TEXT("{}"));
    F.Http->Reply(0, FString(), false);
    TestTrue(TEXT("Offline renewal preserves the account and balance"),
        F.Account->IsReady() && F.Account->GetProfile().Coins == 50);
    F.Account->RunTransientRefreshRetryForTest();
    if (!TestEqual(TEXT("Offline renewal schedules one retry"), F.Http->Pending.Num(), 1)) return false;
    TestEqual(TEXT("Retry renews the session"), F.Http->Pending[0].Kind, EDominonlineAccountRequest::Refresh);
    F.Http->Reply(200, SessionJson());
    F.Account->RefreshOwnProfileSilently();
    F.Account->Logout();
    F.Http->Reply(200, ProfileJson(75));
    F.Http->Reply(204, FString());
    TestTrue(TEXT("Logout discards the pending read and queued refresh"),
        F.Account->GetAuthState() == EDominonlineAuthState::Unauthenticated
        && F.Account->GetProfile().UserId.IsEmpty() && F.Http->Pending.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountGoogleProtocolTest,"Dominonline.Account.Unit.GoogleOAuthProtocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountGoogleProtocolTest::RunTest(const FString&)
{
    using namespace DominonlineAccountProtocol;
    const FString RedirectBase = TEXT("com.poslandika.dominonline.auth://oauth/callback");
    FString State, Verifier, Challenge;
    TestTrue(TEXT("PKCE material generated"),CreateGooglePkce(State,Verifier,Challenge));
    TestTrue(TEXT("Verifier and state carry strong bounded entropy"),State.Len()==64 && Verifier.Len()==64 && Challenge.Len()==43);
    const FString Redirect = GoogleRedirectForState(RedirectBase,State);
    const FString Url = GoogleAuthorizeUrl(TEXT("https://cgrwidizrbruqaturueb.supabase.co"),RedirectBase,State,Challenge);
    TestTrue(TEXT("Authorize request uses Google and S256 PKCE"),Url.Contains(TEXT("provider=google"))
        && Url.Contains(TEXT("code_challenge_method=s256")) && Url.Contains(FGenericPlatformHttp::UrlEncode(Redirect)));
    TestFalse(TEXT("Authorization URL never exposes verifier"),Url.Contains(Verifier));
    FString Code; bool bCancelled=false,bProviderError=false;
    TestTrue(TEXT("Exact callback state accepts code"),ParseGoogleCallback(Redirect+TEXT("?code=fixture-code"),RedirectBase,State,Code,bCancelled,bProviderError)
        && Code==TEXT("fixture-code") && !bCancelled && !bProviderError);
    TestFalse(TEXT("Mismatched state path rejected"),ParseGoogleCallback(RedirectBase+TEXT("/wrong-state?code=fixture-code"),RedirectBase,State,Code,bCancelled,bProviderError));
    TestFalse(TEXT("Duplicate code rejected"),ParseGoogleCallback(Redirect+TEXT("?code=one&code=two"),RedirectBase,State,Code,bCancelled,bProviderError));
    TestTrue(TEXT("Provider cancellation is sanitized"),ParseGoogleCallback(Redirect+TEXT("?error=access_denied"),RedirectBase,State,Code,bCancelled,bProviderError)
        && bCancelled && !bProviderError);
    TestTrue(TEXT("Fragment-form provider cancellation is sanitized"),ParseGoogleCallback(Redirect+TEXT("#error=access_denied"),RedirectBase,State,Code,bCancelled,bProviderError)
        && bCancelled && !bProviderError);
    TestFalse(TEXT("Authorization code is never accepted from a fragment"),ParseGoogleCallback(Redirect+TEXT("#code=fixture-code"),RedirectBase,State,Code,bCancelled,bProviderError));
    const FString Body = GoogleCodeExchangeBody(TEXT("fixture-code"),Verifier);
    TestTrue(TEXT("PKCE exchange carries code and verifier"),Body.Contains(TEXT("auth_code")) && Body.Contains(TEXT("code_verifier")));
    TestEqual(TEXT("PKCE token endpoint"),DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::GoogleCodeExchange,FString()),
        FString(TEXT("/auth/v1/token?grant_type=pkce")));
    TestFalse(TEXT("Raw provider payload never displayed"),SafeGoogleExchangeError(500,TEXT("{\"message\":\"secret-provider-text\"}")).Contains(TEXT("secret-provider-text")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountGoogleFlowTest,"Dominonline.Account.Unit.GoogleOAuthFlow",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountGoogleFlowTest::RunTest(const FString&)
{
    FFixture F;
    auto CallbackBase = [this](const FString& Url)
    {
        const int32 Start = Url.Find(TEXT("redirect_to="),ESearchCase::CaseSensitive,ESearchDir::FromStart);
        if (!TestTrue(TEXT("Authorize URL contains redirect"),Start != INDEX_NONE)) return FString();
        const int32 ValueStart = Start+12;
        const int32 End = Url.Find(TEXT("&"),ESearchCase::CaseSensitive,ESearchDir::FromStart,ValueStart);
        return FGenericPlatformHttp::UrlDecode(Url.Mid(ValueStart,End==INDEX_NONE ? MAX_int32 : End-ValueStart));
    };
    F.Account->StartGoogleSignIn();
    TestEqual(TEXT("Google browser opens once"),F.Browser->Opens,1);
    TestEqual(TEXT("Google start is single-flight"),F.Account->GetAuthState(),EDominonlineAuthState::StartingGoogleSignIn);
    TestTrue(TEXT("Pending flow is protected-store payload"),F.OAuthStore->Saves==1 && !F.OAuthStore->Record.IsEmpty());
    const int32 BeforeDuplicateTap=F.Browser->Opens; F.Account->StartGoogleSignIn();
    TestEqual(TEXT("Repeated tap cannot open another request"),F.Browser->Opens,BeforeDuplicateTap);

    FString Callback = CallbackBase(F.Browser->LastUrl)+TEXT("?code=fixture-google-code");
    F.Account->HandleGoogleCallbackForTest(Callback);
    if (!TestEqual(TEXT("Callback starts one PKCE exchange"),F.Http->Pending.Num(),1)) return false;
    TestEqual(TEXT("Callback uses PKCE endpoint"),F.Http->Pending[0].Kind,EDominonlineAccountRequest::GoogleCodeExchange);
    TestTrue(TEXT("Verifier consumed before network response"),F.OAuthStore->Record.IsEmpty());
    const int32 SentAfterCallback=F.Http->Sent; F.Account->HandleGoogleCallbackForTest(Callback);
    TestEqual(TEXT("Duplicate callback cannot exchange twice"),F.Http->Sent,SentAfterCallback);
    F.Http->Reply(0,FString(),false);
    TestEqual(TEXT("Network failure is recoverable sanitized error"),F.Account->GetAuthState(),EDominonlineAuthState::AuthError);
    TestFalse(TEXT("Failed exchange creates no session"),F.Account->HasSession());

    F.Account->StartGoogleSignIn();
    F.Account->HandleGoogleCallbackForTest(CallbackBase(F.Browser->LastUrl)+TEXT("?code=second-google-code"));
    if (!TestEqual(TEXT("Second callback starts one exchange"),F.Http->Pending.Num(),1)) return false;
    F.Http->Reply(200,SessionJson()); F.Http->Reply(200,ProfileJson()); F.Verify();
    TestTrue(TEXT("Google session reuses profile role progression gates"),F.Account->IsReady());
    TestEqual(TEXT("Google success message is explicit"),F.Account->GetUserMessage(),FString(TEXT("Giriş uğurla tamamlandı.")));

    F.Account->Logout(); F.Http->Reply(204,FString());
    F.Account->StartGoogleSignIn(); F.Account->CancelGoogleSignIn();
    TestEqual(TEXT("Cancellation restores login state"),F.Account->GetAuthState(),EDominonlineAuthState::Unauthenticated);
    TestTrue(TEXT("Cancellation clears pending verifier"),F.OAuthStore->Record.IsEmpty());

    F.Account->StartGoogleSignIn();
    F.Account->HandleGoogleCallbackForTest(CallbackBase(F.Browser->LastUrl)+TEXT("?error=access_denied"));
    TestEqual(TEXT("Provider denial is treated as cancellation"),F.Account->GetAuthState(),EDominonlineAuthState::Unauthenticated);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountOfflineGuestTest, "Dominonline.Account.Unit.OfflineGuest",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountOfflineGuestTest::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> UnconfiguredOwner{NewObject<UGameInstance>()};
    TStrongObjectPtr<UDominonlineAccountSubsystem> UnconfiguredGuest{
        NewObject<UDominonlineAccountSubsystem>(UnconfiguredOwner.Get())};
    UnconfiguredGuest->SignInAsGuest();
    TestTrue(TEXT("Offline guest entry is independent of account-provider readiness"),
        UnconfiguredGuest->IsOfflineGuest());
    TestFalse(TEXT("Unconfigured guest never has a remote session"),
        UnconfiguredGuest->HasSession());

    FFixture F;
    F.Store->Refresh = TEXT("fixture-persisted-refresh");
    F.Account->SignInAsGuest();
    TestTrue(TEXT("Guest has an explicit offline state"), F.Account->IsOfflineGuest());
    TestFalse(TEXT("Offline guest has no authenticated session"), F.Account->HasSession());
    TestFalse(TEXT("Offline guest never passes authenticated Ready gate"), F.Account->IsReady());
    TestFalse(TEXT("Offline guest has no verified server role"), F.Account->IsRoleVerified());
    TestTrue(TEXT("Guest entry clears a prior protected refresh record"), F.Store->Refresh.IsEmpty());
    TestEqual(TEXT("Guest entry sends no Auth or multiplayer request"), F.Http->Sent, 0);
    F.Account->HandleGoogleCallbackForTest(
        TEXT("com.poslandika.dominonline.auth://oauth/callback/stale-flow?code=fixture-code"));
    TestTrue(TEXT("Late OAuth callback cannot replace the offline guest"), F.Account->IsOfflineGuest());
    TestEqual(TEXT("Late OAuth callback sends no exchange"), F.Http->Sent, 0);
    F.Account->RestoreSavedSession();
    TestTrue(TEXT("Pending restore cannot replace offline guest"), F.Account->IsOfflineGuest());
    TestEqual(TEXT("Restore sends no request while offline guest is active"), F.Http->Sent, 0);
    F.Account->ExitOfflineGuest();
    TestEqual(TEXT("Guest can return to sign-in"), F.Account->GetAuthState(), EDominonlineAuthState::Unauthenticated);
    F.Account->Login(TEXT("fixture@example.invalid"), TEXT("fixture-password"));
    TestEqual(TEXT("Account sign-in remains available after guest exit"), F.Account->GetAuthState(), EDominonlineAuthState::LoggingIn);
    TestEqual(TEXT("Only explicit account sign-in creates an Auth request"), F.Http->Sent, 1);

    FFixture InterruptedLogin;
    InterruptedLogin.Account->Login(TEXT("fixture@example.invalid"), TEXT("fixture-password"));
    TestEqual(TEXT("Fixture login is pending before guest entry"),
        InterruptedLogin.Account->GetAuthState(), EDominonlineAuthState::LoggingIn);
    InterruptedLogin.Account->SignInAsGuest();
    TestTrue(TEXT("Guest entry cancels an in-flight account login"),
        InterruptedLogin.Account->IsOfflineGuest());
    InterruptedLogin.Http->Reply(200, SessionJson());
    TestTrue(TEXT("Late login response cannot replace the offline guest"),
        InterruptedLogin.Account->IsOfflineGuest());
    TestFalse(TEXT("Cancelled login creates no guest session"),
        InterruptedLogin.Account->HasSession());

    FFixture FailedCleanup;
    FailedCleanup.Store->Refresh = TEXT("fixture-persisted-refresh");
    FailedCleanup.Store->bCanClear = false;
    FailedCleanup.Account->SignInAsGuest();
    TestEqual(TEXT("Protected-store cleanup failure blocks guest entry"), FailedCleanup.Account->GetAuthState(), EDominonlineAuthState::AuthError);
    TestFalse(TEXT("Failed cleanup grants no session or authenticated readiness"), FailedCleanup.Account->HasSession() || FailedCleanup.Account->IsReady());
    TestTrue(TEXT("Failed cleanup reports a visible guest-specific error"), FailedCleanup.Account->GetUserMessage().Contains(TEXT("Qonaq rejimi")));
    TestEqual(TEXT("Failed cleanup sends no Auth request"), FailedCleanup.Http->Sent, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuestFriendSessionWave6Test, "Dominonline.Account.Wave6.GuestFriendSession",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FGuestFriendSessionWave6Test::RunTest(const FString&)
{
    FFixture F;
    F.Account->SignInAsGuest();
    TestEqual(TEXT("Offline guest entry makes no request"), F.Http->Sent, 0);
    bool bGuestReady = false;
    F.Account->EnsureGuestFriendSession([&](bool bOk) { bGuestReady = bOk; });
    if (!TestEqual(TEXT("Friend room requests an anonymous session"), F.Http->Pending.Num(), 1)) return false;
    TestEqual(TEXT("Anonymous signup endpoint"), F.Http->Pending[0].Kind, EDominonlineAccountRequest::GuestSignup);
    TestEqual(TEXT("Anonymous signup has an empty JSON object"), F.Http->Pending[0].Body, FString(TEXT("{}")));
    F.Http->Reply(200, SessionJson());
    TestTrue(TEXT("Guest friend credentials are available"), bGuestReady && F.Account->HasGuestFriendSession());
    TestTrue(TEXT("Guest stays in the guest UI"), F.Account->IsOfflineGuest());
    TestFalse(TEXT("Guest never receives a regular session"), F.Account->HasSession() || F.Account->IsReady());
    TestEqual(TEXT("Guest refresh token is not persisted"), F.Store->Saves, 0);
    F.Account->SendFriendRoomRequest(EDominonlineAccountRequest::FriendRoomList, TEXT("{}"), [](const auto&) {});
    if (!TestEqual(TEXT("Guest can use the friend room RPC"), F.Http->Pending.Num(), 1)) return false;
    TestEqual(TEXT("Friend RPC uses anonymous user ID"), F.Http->Pending[0].Id, FixtureId);
    F.Account->SendRewardRequest(EDominonlineAccountRequest::RewardLookup, TEXT("{}"), [](const auto&) {});
    TestEqual(TEXT("Reward RPC is blocked in guest mode"), F.Http->Pending.Num(), 1);
    F.Account->ExitOfflineGuest();
    TestFalse(TEXT("Guest exit clears the scoped credentials"), F.Account->HasGuestFriendSession());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOnlineRewardWave6Test, "Dominonline.Reward.Wave6.AuthorityAndRetry",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FOnlineRewardWave6Test::RunTest(const FString&)
{
    FFixture F;
    F.Ready();
    auto* Reward = NewObject<UDominonlineRewardSubsystem>(F.Owner.Get());
    Reward->InstallAccountForTest(F.Account.Get());
    const FString MatchId = TEXT("0123456789abcdef0123456789abcdef");
    Reward->RequestOnlineMatchReward(MatchId, false);
    if (!TestEqual(TEXT("Completion begins an authoritative lookup"), F.Http->Pending.Num(), 1)) return false;
    TestTrue(TEXT("Worker ID is normalized for the UUID RPC"), F.Http->Pending[0].Body.Contains(
        TEXT("01234567-89ab-cdef-0123-456789abcdef")));
    for (const float Delay : {2.f, 5.f, 10.f, 20.f})
    {
        F.Http->Reply(400, TEXT("{\"message\":\"reward_completion_unverified\"}"));
        TestTrue(TEXT("Event race schedules another lookup"), Reward->RunOnlineRetryForTest());
        if (!TestEqual(TEXT("Only one lookup is outstanding"), F.Http->Pending.Num(), 1)) return false;
        const int32 Retry = Delay == 2.f ? 0 : Delay == 5.f ? 1 : Delay == 10.f ? 2 : 3;
        TestEqual(TEXT("Backoff uses Wave 6 schedule"), UDominonlineRewardSubsystem::OnlineRetryDelay(Retry), Delay);
    }
    F.Http->Reply(400, TEXT("{\"message\":\"reward_completion_unverified\"}"));
    TestFalse(TEXT("Missing events stop after the fourth retry"), Reward->RunOnlineRetryForTest());
    TestEqual(TEXT("Repeated result rendering cannot restart lookup"), F.Http->Pending.Num(), 0);
    Reward->RequestOnlineMatchReward(MatchId, false);
    TestEqual(TEXT("Result rendering is idempotent"), F.Http->Pending.Num(), 0);
    return true;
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
    TestEqual(TEXT("Profile without a player ID keeps 0"), Profile.PlayerNumber, int64(0));
    TestTrue(TEXT("Profile with player ID parsed"), ParseProfile(ProfileJson().Replace(TEXT("\"coins\":0"), TEXT("\"coins\":0,\"player_number\":48213907")), FixtureId, Profile)
        && Profile.PlayerNumber == 48213907);
    TestTrue(TEXT("Invalid player ID never blocks sign-in"), ParseProfile(ProfileJson().Replace(TEXT("\"coins\":0"), TEXT("\"coins\":0,\"player_number\":\"x\"")), FixtureId, Profile)
        && Profile.PlayerNumber == 0);
    TestTrue(TEXT("Profile request asks for the player ID"), DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::Profile, FixtureId).Contains(TEXT("player_number")));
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountTransientRefreshRecoveryTest, "Dominonline.Account.Unit.TransientRefreshRecovery",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountTransientRefreshRecoveryTest::RunTest(const FString&)
{
    for (const int32 Status : { 0, 500 })
    {
        FFixture F;
        F.Ready();
        const FString SavedRefresh = F.Store->Refresh;
        F.Account->RefreshSession();
        F.Http->Reply(Status, TEXT("{}"), Status != 0);

        const FString Prefix = FString::Printf(TEXT("Transient refresh %d"), Status);
        TestTrue(Prefix + TEXT(" preserves the in-memory refresh token"), F.Account->HasSession());
        TestEqual(Prefix + TEXT(" preserves protected token storage"), F.Store->Refresh, SavedRefresh);
        TestEqual(Prefix + TEXT(" remains a recoverable account error"), F.Account->GetAuthState(), EDominonlineAuthState::AuthError);
        TestTrue(Prefix + TEXT(" explains automatic recovery"), F.Account->GetUserMessage().Contains(TEXT("avtomatik")));

        const int32 SentBeforeRetry = F.Http->Sent;
        F.Account->RunTransientRefreshRetryForTest();
        TestEqual(Prefix + TEXT(" schedules exactly one retry"), F.Http->Sent, SentBeforeRetry + 1);
        if (!TestEqual(Prefix + TEXT(" retries the Auth refresh endpoint"), F.Http->Pending[0].Kind, EDominonlineAccountRequest::Refresh)) return false;
        F.Http->Reply(200, SessionJson()); F.Http->Reply(200, ProfileJson()); F.Verify();
        TestTrue(Prefix + TEXT(" returns to a verified ready session"), F.Account->IsReady());
    }

    for (const int32 Status : { 400, 401, 403 })
    {
        FFixture F;
        F.Ready();
        F.Account->RefreshSession();
        F.Http->Reply(Status, TEXT("{}"));
        const FString Prefix = FString::Printf(TEXT("Hard refresh failure %d"), Status);
        TestFalse(Prefix + TEXT(" clears the invalid session"), F.Account->HasSession());
        TestTrue(Prefix + TEXT(" clears protected token storage"), F.Store->Refresh.IsEmpty());
        const int32 SentAfterFailure = F.Http->Sent;
        F.Account->RunTransientRefreshRetryForTest();
        TestEqual(Prefix + TEXT(" never schedules an automatic retry"), F.Http->Sent, SentAfterFailure);
    }

    FFixture Logout;
    Logout.Ready();
    Logout.Account->RefreshSession();
    Logout.Http->Reply(500, TEXT("{}"));
    Logout.Account->Logout();
    const int32 SentAfterLogout = Logout.Http->Sent;
    Logout.Account->RunTransientRefreshRetryForTest();
    TestTrue(TEXT("Logout cancels a queued transient refresh retry"), !Logout.Account->HasSession() && Logout.Store->Refresh.IsEmpty());
    TestEqual(TEXT("Logout leaves no automatic refresh retry behind"), Logout.Http->Sent, SentAfterLogout);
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountDeletionTest,"Dominonline.Account.Unit.SelfServiceDeletion",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountDeletionTest::RunTest(const FString&)
{
    FFixture F;
    F.Account->DeleteAccount();
    TestEqual(TEXT("Signed-out deletion sends nothing"),F.Http->Sent,0);
    F.Ready();
    const int32 Before=F.Http->Sent;
    F.Account->DeleteAccount();
    TestEqual(TEXT("Deletion calls the own-account RPC"),F.Http->Pending[0].Kind,EDominonlineAccountRequest::DeleteAccount);
    TestTrue(TEXT("Deletion carries the server confirm token"),F.Http->Pending[0].Body.Contains(TEXT("DELETE_MY_ACCOUNT")));
    TestTrue(TEXT("Deletion is serialized"),F.Account->IsAccountDeletionInProgress() && F.Account->IsBusy());
    F.Account->DeleteAccount();
    TestEqual(TEXT("Duplicate deletion suppressed"),F.Http->Sent,Before+1);
    F.Http->Reply(403,TEXT("{\"code\":\"42501\",\"message\":\"admin_account\"}"));
    TestTrue(TEXT("Admin refusal keeps the account signed in"),F.Account->IsReady() && !F.Account->IsBusy() && F.Account->GetUserMessage().Contains(TEXT("Admin")));
    F.Account->DeleteAccount();
    F.Http->Reply(0,FString(),false);
    TestTrue(TEXT("Offline failure keeps the account"),F.Account->IsReady() && F.Account->HasSession());
    F.Account->DeleteAccount();
    F.Http->Reply(200,TEXT("{\"deleted\":true}"));
    TestTrue(TEXT("Deleted account signs out and forgets the session"),!F.Account->IsReady() && !F.Account->HasSession() && F.Store->Refresh.IsEmpty());
    TestTrue(TEXT("Deletion is confirmed to the player"),F.Account->GetUserMessage().Contains(TEXT("silindi")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountSignupOtpProtocolTest,"Dominonline.Account.Unit.SignupOtpProtocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountSignupOtpProtocolTest::RunTest(const FString&)
{
    using namespace DominonlineAccountProtocol;
    TestTrue(TEXT("Leading zero code remains six digits"),ValidSignupCode(TEXT("000123")));
    for (const TCHAR* Invalid : {TEXT(""),TEXT("12345"),TEXT("1234567"),TEXT("123a56"),TEXT("１２３４５６"),TEXT("123 56")})
        TestFalse(TEXT("Malformed or non-ASCII code cannot reach Auth"),ValidSignupCode(Invalid));
    const FString Verify = VerifySignupBody(TEXT("player@example.invalid"),TEXT("000123"));
    TestTrue(TEXT("Signup OTP names email/token and uses signup verification type"),
        Verify.Contains(TEXT("\"email\"")) && Verify.Contains(TEXT("\"token\"")) && Verify.Contains(TEXT("\"signup\"")));
    TestFalse(TEXT("Verification never sends password, chosen UUID or passwordless creation"),
        Verify.Contains(TEXT("password")) || Verify.Contains(TEXT("create_user")) || Verify.Contains(TEXT("magiclink")) || Verify.Contains(FixtureId));
    const FString Resend = ResendSignupBody(TEXT("player@example.invalid"));
    TestTrue(TEXT("Resend confirms existing signup"),Resend.Contains(TEXT("signup")) && !Resend.Contains(TEXT("password")) && !Resend.Contains(TEXT("token")));
    TestEqual(TEXT("Verify uses POST REST verification endpoint"),DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::VerifySignup,FString()),FString(TEXT("/auth/v1/verify")));
    TestEqual(TEXT("Resend never performs a second signup"),DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::ResendSignup,FString()),FString(TEXT("/auth/v1/resend")));
    TestTrue(TEXT("Unconfirmed password login recognized"),RequiresEmailConfirmation(TEXT("{\"code\":\"email_not_confirmed\"}")));
    TestFalse(TEXT("Other login failures do not fabricate confirmation"),RequiresEmailConfirmation(TEXT("{\"code\":\"invalid_credentials\"}")));
    TestTrue(TEXT("Expiry contract explicitly describes invalid-or-expired ambiguity"),SafeSignupCodeError(403,TEXT("{\"error_code\":\"otp_expired\"}")).Contains(TEXT("vaxtı bitib")));
    TestFalse(TEXT("Raw backend values are never displayed"),SafeSignupCodeError(400,TEXT("{\"msg\":\"fixture-sensitive-detail\"}")).Contains(TEXT("fixture-sensitive-detail")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountSignupOtpFlowTest,"Dominonline.Account.Unit.SignupOtpFlow",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountSignupOtpFlowTest::RunTest(const FString&)
{
    FFixture F;
    F.Account->Register(TEXT("player_one"),TEXT("Player"),TEXT("player@example.invalid"),TEXT("fixture-password"),TEXT("fixture-password"));
    TestEqual(TEXT("Registration sends existing signup request"),F.Http->Pending[0].Kind,EDominonlineAccountRequest::Signup);
    F.Http->Reply(200,TEXT("{\"id\":\"11111111-1111-4111-8111-111111111111\"}"));
    TestTrue(TEXT("Pending verification retains only email and cannot pass profile gate"),F.Account->HasPendingEmailConfirmation() && !F.Account->HasSession() && !F.Account->IsReady() && F.Store->Refresh.IsEmpty());
    TestEqual(TEXT("Confirmation email matches signup"),F.Account->GetPendingConfirmationEmail(),FString(TEXT("player@example.invalid")));
    const int32 BeforeInvalid = F.Http->Sent;
    F.Account->VerifySignupCode(TEXT("12345"));
    TestEqual(TEXT("Incomplete code never reaches network"),F.Http->Sent,BeforeInvalid);
    F.Account->VerifySignupCode(TEXT("000123"));
    TestEqual(TEXT("Verification serializes an explicit busy state"),F.Account->GetAuthState(),EDominonlineAuthState::VerifyingEmail);
    TestEqual(TEXT("Verification request is signup verification"),F.Http->Pending[0].Kind,EDominonlineAccountRequest::VerifySignup);
    F.Account->VerifySignupCode(TEXT("000123"));
    TestEqual(TEXT("Duplicate verify tap suppressed"),F.Http->Sent,BeforeInvalid+1);
    F.Http->Reply(422,TEXT("{\"error_code\":\"invalid_otp\"}"));
    TestTrue(TEXT("Invalid code remains on verification without a session"),F.Account->GetAuthState()==EDominonlineAuthState::AwaitingEmailConfirmation && !F.Account->HasSession() && F.Account->GetUserMessage().Contains(TEXT("düzgün deyil")));
    F.Account->VerifySignupCode(TEXT("000123")); F.Http->Reply(403,TEXT("{\"error_code\":\"otp_expired\"}"));
    TestTrue(TEXT("Expired code can recover through resend"),F.Account->HasPendingEmailConfirmation() && F.Account->GetUserMessage().Contains(TEXT("vaxtı bitib")));
    F.Account->VerifySignupCode(TEXT("000123")); F.Http->Reply(200,SessionJson());
    TestTrue(TEXT("Successful OTP saves only refresh token and loads original own UUID"),F.Account->HasSession() && !F.Account->HasPendingEmailConfirmation() && F.Http->Pending[0].Kind==EDominonlineAccountRequest::Profile && F.Http->Pending[0].Id==FixtureId && F.Store->Refresh==TEXT("fixture-refresh"));
    TestFalse(TEXT("Verification session alone cannot bypass backend readiness"),F.Account->IsReady());
    F.Http->Reply(200,ProfileJson()); F.Verify();
    TestTrue(TEXT("Verified original profile reaches ready with successful feedback"),F.Account->IsReady() && F.Account->GetProfile().UserId==FixtureId && F.Account->GetUserMessage().Contains(TEXT("təsdiqləndi")));
    FFixture Restart;
    Restart.Store->Refresh = F.Store->Refresh; Restart.Account->RestoreSavedSession();
    Restart.Http->Reply(200,SessionJson()); Restart.Http->Reply(200,ProfileJson()); Restart.Verify();
    TestTrue(TEXT("Restart restores verified identity via rotating refresh path"),Restart.Account->IsReady() && Restart.Account->GetProfile().UserId==FixtureId);
    F.Account->Logout(); F.Http->Reply(204,FString()); F.Ready();
    TestTrue(TEXT("Logout then existing confirmed login still reaches original profile"),F.Account->IsReady() && F.Account->GetProfile().UserId==FixtureId);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountSignupOtpRecoveryTest,"Dominonline.Account.Unit.SignupOtpRecovery",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountSignupOtpRecoveryTest::RunTest(const FString&)
{
    FFixture F;
    F.Account->Register(TEXT("player_one"),TEXT("Player"),TEXT("player@example.invalid"),TEXT("fixture-password"),TEXT("fixture-password"));
    F.Http->Reply(200,TEXT("{\"id\":\"11111111-1111-4111-8111-111111111111\"}"));
    const int32 AfterSignup = F.Http->Sent;
    F.Account->ResendSignupCode();
    TestEqual(TEXT("Initial 60-second cooldown prevents immediate email resend"),F.Http->Sent,AfterSignup);
    TestTrue(TEXT("Cooldown is elapsed time and bounded"),F.Account->GetSignupResendSecondsRemaining()>0 && F.Account->GetSignupResendSecondsRemaining()<=60);
    F.Account->ExpireSignupCooldownForTest(); F.Account->ResendSignupCode();
    TestEqual(TEXT("Expired cooldown permits resend of existing signup"),F.Http->Pending[0].Kind,EDominonlineAccountRequest::ResendSignup);
    F.Account->ResendSignupCode();
    TestEqual(TEXT("Repeated resend suppressed while single request in flight"),F.Http->Sent,AfterSignup+1);
    F.Http->Reply(200,TEXT("{}"));
    TestTrue(TEXT("Resend returns to verification with cooldown and generic delivery wording"),F.Account->GetAuthState()==EDominonlineAuthState::AwaitingEmailConfirmation && F.Account->GetSignupResendSecondsRemaining()>0);
    F.Account->ExpireSignupCooldownForTest(); F.Account->ResendSignupCode();
    F.Http->Reply(429,TEXT("{\"code\":\"over_email_send_rate_limit\"}"),true,120);
    TestTrue(TEXT("Server Retry-After lengthens local resend guard"),F.Account->GetSignupResendSecondsRemaining()>60 && F.Account->GetSignupResendSecondsRemaining()<=120);
    F.Account->VerifySignupCode(TEXT("000123")); F.Http->Reply(0,FString(),false);
    TestTrue(TEXT("Network interruption preserves pending email without invented authentication"),F.Account->HasPendingEmailConfirmation() && !F.Account->IsBusy() && !F.Account->HasSession() && F.Account->GetUserMessage().Contains(TEXT("bağlantısı")));
    F.Account->VerifySignupCode(TEXT("000123")); F.Account->CancelEmailConfirmation(); F.Http->Reply(200,SessionJson());
    TestTrue(TEXT("Back cancels in-flight verification; late session cannot resurrect account"),F.Account->GetAuthState()==EDominonlineAuthState::Unauthenticated && !F.Account->HasSession() && !F.Account->HasPendingEmailConfirmation());
    F.Account->Login(TEXT("player@example.invalid"),TEXT("fixture-password")); F.Http->Reply(400,TEXT("{\"code\":\"email_not_confirmed\"}"));
    TestTrue(TEXT("After restart unconfirmed password login reopens existing identity verification"),F.Account->GetAuthState()==EDominonlineAuthState::AwaitingEmailConfirmation && F.Account->HasPendingEmailConfirmation());
    F.Account->ResendSignupCode();
    TestEqual(TEXT("Resume uses resend and cannot create a duplicate user"),F.Http->Pending[0].Kind,EDominonlineAccountRequest::ResendSignup);
    F.Http->Reply(200,TEXT("{}")); F.Account->CancelEmailConfirmation();
    F.Account->Register(TEXT("player_one"),TEXT("Player"),TEXT("player@example.invalid"),TEXT("fixture-password"),TEXT("fixture-password"));
    F.Http->Reply(422,TEXT("{\"code\":\"user_already_exists\"}"));
    TestTrue(TEXT("Explicit already-confirmed response creates no session/profile mutation"),!F.Account->HasSession() && !F.Account->HasPendingEmailConfirmation() && F.Account->GetUserMessage().Contains(TEXT("daxil olun")));
    F.Ready(); TestTrue(TEXT("Already-confirmed identity uses unchanged password login"),F.Account->IsReady() && F.Account->GetProfile().UserId==FixtureId);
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

#if WITH_DEV_AUTOMATION_TESTS
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountRenameProtocolTest, "Dominonline.Account.Unit.RenameProtocol",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountRenameProtocolTest::RunTest(const FString&)
{
    using namespace DominonlineAccountProtocol;
    TestTrue(TEXT("Trimmed Unicode name accepted"), ValidDisplayName(TEXT("  Əli Şükür  ")));
    TestFalse(TEXT("Empty name rejected"), ValidDisplayName(TEXT("   ")));
    TestFalse(TEXT("Control rejected before trimming"), ValidDisplayName(TEXT("\tName")));
    TestTrue(TEXT("64 characters accepted"), ValidDisplayName(FString::ChrN(64, TCHAR(0x0259))));
    TestFalse(TEXT("65 characters rejected"), ValidDisplayName(FString::ChrN(65, 'a')));
    FString Astral; for (int32 I=0; I<33; ++I) { Astral.AppendChar(TCHAR(0xD83D)); Astral.AppendChar(TCHAR(0xDE00)); }
    TestFalse(TEXT("UI cannot create a name the profile parser would reject"), ValidDisplayName(Astral));
    TestTrue(TEXT("Rename reply validated"), ParseDisplayNameUpdate(TEXT("{\"display_name\":\"Əli\"}"), TEXT("Əli")));
    TestFalse(TEXT("Wrong reply rejected"), ParseDisplayNameUpdate(TEXT("{\"display_name\":\"Other\"}"), TEXT("Əli")));
    TestFalse(TEXT("Error reply rejected"), ParseDisplayNameUpdate(TEXT("{\"error\":\"name_invalid\"}"), TEXT("Əli")));
    TSharedPtr<FJsonObject> Body;
    TestTrue(TEXT("Rename body is JSON"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(RenameBody(TEXT("  A\"B  "))), Body));
    if (!Body.IsValid()) return false;
    TestEqual(TEXT("Rename trims and escapes quotes"), Body->GetStringField(TEXT("new_name")), FString(TEXT("A\"B")));
    TestEqual(TEXT("Rename sends one field"), Body->Values.Num(), 1);
    Body.Reset();
    TestTrue(TEXT("Recovery body is JSON"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(RecoverBody(TEXT(" player@example.invalid "))), Body));
    if (!Body.IsValid()) return false;
    TestEqual(TEXT("Recovery trims email"), Body->GetStringField(TEXT("email")), FString(TEXT("player@example.invalid")));
    TestEqual(TEXT("Recovery sends one field"), Body->Values.Num(), 1);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountRenameFlowTest, "Dominonline.Account.Unit.RenameFlow",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountRenameFlowTest::RunTest(const FString&)
{
    FFixture F; F.Ready();
    F.Account->RenameDisplayName(TEXT("  New Name  "));
    if (!TestEqual(TEXT("Rename pending"), F.Http->Pending.Num(), 1)) return false;
    TestEqual(TEXT("Rename request"), F.Http->Pending[0].Kind, EDominonlineAccountRequest::ProfileRename);
    TestTrue(TEXT("Mutation blocks duplicates"), F.Account->IsBusy());
    F.Http->Reply(200, TEXT("{\"error\":\"name_rate_limited\"}"));
    TestTrue(TEXT("RPC error retains ready profile"), F.Account->IsReady() && !F.Account->IsBusy());
    TestEqual(TEXT("Failed rename retains name"), F.Account->GetProfile().DisplayName, FString(TEXT("Player")));
    F.Account->RenameDisplayName(TEXT("New Name"));
    F.Http->Reply(200, TEXT("{\"display_name\":\"New Name\"}"));
    if (!TestEqual(TEXT("Profile reload pending"), F.Http->Pending.Num(), 1)) return false;
    TestEqual(TEXT("Rename refreshes profile"), F.Http->Pending[0].Kind, EDominonlineAccountRequest::Profile);
    // Replace only the display name (FString::Replace ignores case and would also hit "player_one").
    F.Http->Reply(200, ProfileJson().Replace(TEXT("\"display_name\":\"Player\""), TEXT("\"display_name\":\"New Name\""))); F.Verify();
    TestEqual(TEXT("Refresh publishes renamed profile"), F.Account->GetProfile().DisplayName, FString(TEXT("New Name")));
    F.Account->RenameDisplayName(TEXT("Another"));
    F.Account->Logout();
    F.Http->Reply(200, TEXT("{\"display_name\":\"Another\"}"));
    TestEqual(TEXT("Late rename cannot restore logged-out session"), F.Account->GetAuthState(), EDominonlineAuthState::Unauthenticated);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountRecoverFlowTest, "Dominonline.Account.Unit.RecoverFlow",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountRecoverFlowTest::RunTest(const FString&)
{
    FFixture F;
    F.Account->RecoverPassword(TEXT("invalid"));
    TestEqual(TEXT("Invalid email sends nothing"), F.Http->Pending.Num(), 0);
    F.Account->RecoverPassword(TEXT("player@example.invalid"));
    if (!TestEqual(TEXT("Recovery pending"), F.Http->Pending.Num(), 1)) return false;
    TestEqual(TEXT("Recovery endpoint"), F.Http->Pending[0].Kind, EDominonlineAccountRequest::PasswordRecover);
    F.Http->Reply(200, TEXT("{}"));
    const FString Message = F.Account->GetUserMessage();
    F.Account->RecoverPassword(TEXT("unknown@example.invalid"));
    F.Http->Reply(400, TEXT("{\"error_code\":\"user_not_found\"}"));
    TestEqual(TEXT("Email existence never disclosed"), F.Account->GetUserMessage(), Message);
    TestFalse(TEXT("Recovery leaves busy state"), F.Account->IsBusy());
    return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
    class FAccountCredentialCapture : public FMockTransport
    {
    public:
        FString Access;
        TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString& Body,
            const FString& Token, const FString& Id, FDominonlineHttpCompletion Completion) override
        {
            Access = Token;
            return FMockTransport::Send(Kind, Body, Token, Id, MoveTemp(Completion));
        }
    };
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAccountMutationCredentialsTest, "Dominonline.Account.Unit.MutationCredentials",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAccountMutationCredentialsTest::RunTest(const FString&)
{
    FFixture F;
    auto Http = MakeShared<FAccountCredentialCapture>();
    F.Http = Http; F.Account->InstallTestServices(Http, F.Store); F.Ready();
    const int32 Sent = Http->Sent;
    F.Account->RenameDisplayName(TEXT("\tInvalid"));
    TestEqual(TEXT("Invalid rename never sent"), Http->Sent, Sent);
    F.Account->RenameDisplayName(TEXT("New Name"));
    TestEqual(TEXT("Rename uses current bearer"), Http->Access, FString(TEXT("header.payload.signature")));
    F.Account->Logout(); Http->Pending.Empty();
    F.Account->RecoverPassword(TEXT("player@example.invalid"));
    TestTrue(TEXT("Recovery sends no bearer"), Http->Access.IsEmpty());
    if (!TestEqual(TEXT("One recovery request"), Http->Pending.Num(), 1)) return false;
    TestTrue(TEXT("Recovery sends no user ID"), Http->Pending[0].Id.IsEmpty());
    TestEqual(TEXT("Recovery endpoint"), DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::PasswordRecover, FString()), FString(TEXT("/auth/v1/recover")));
    TestEqual(TEXT("Rename endpoint"), DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::ProfileRename, FixtureId), FString(TEXT("/rest/v1/rpc/set_my_display_name")));
    F.Account->Logout();
    Http->Reply(200, TEXT("{}"));
    TestTrue(TEXT("Cancelled recovery cannot post a message"), F.Account->GetUserMessage().IsEmpty());
    F.Account->SignInAsGuest();
    const int32 BeforeGuestRename = Http->Sent;
    F.Account->RenameDisplayName(TEXT("Guest Name"));
    TestEqual(TEXT("Offline guest cannot rename"), Http->Sent, BeforeGuestRename);
    return true;
}
#endif
