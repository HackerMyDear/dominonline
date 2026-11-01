#if WITH_DEV_AUTOMATION_TESTS
#include "DominoOnlineEndpoint.h"
#include "DominonlineAccountServices.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster95AccountConfigTest,
    "Dominonline.Master95.Unit.AndroidStagingAccountConfiguration",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoMaster95AccountConfigTest::RunTest(const FString&)
{
    const FString StageWorker = DominoOnlineEndpoint::CompiledStagingBaseUrl;
    const FString StageSupabase = DominoOnlineEndpoint::CompiledStagingSupabaseUrl;
    const FString StageKey = DominoOnlineEndpoint::CompiledStagingSupabasePublishableKey;
    const FString StageRedirect = DominoOnlineEndpoint::CompiledStagingGoogleOAuthRedirect;
    const int32 StagePasswordLength = DominoOnlineEndpoint::CompiledStagingMinimumPasswordLength;

    auto ValidAccount = [&](const FString& Supabase, const FString& Key,
        const FString& Redirect, int32 PasswordLength)
    {
        return DominoOnlineEndpoint::HasValidStagingAccountConfiguration(
            Supabase, Key, Redirect, PasswordLength);
    };

    TestTrue(TEXT("Exact staging provider and account policy are valid"),
        ValidAccount(StageSupabase, StageKey, StageRedirect, StagePasswordLength));
    TestFalse(TEXT("Production Supabase project cannot pair with staging"),
        ValidAccount(TEXT("https://cgrwidizrbruqaturueb.supabase.co"), StageKey,
            StageRedirect, StagePasswordLength));
    TestFalse(TEXT("A different publishable key cannot pair with staging"),
        ValidAccount(StageSupabase, TEXT("sb_publishable_unapproved"),
            StageRedirect, StagePasswordLength));
    TestFalse(TEXT("A different OAuth redirect is rejected"),
        ValidAccount(StageSupabase, StageKey, TEXT("unapproved://oauth/callback"),
            StagePasswordLength));
    TestFalse(TEXT("A too-short password policy is rejected"),
        ValidAccount(StageSupabase, StageKey, StageRedirect, 5));
    TestFalse(TEXT("An excessive password policy is rejected"),
        ValidAccount(StageSupabase, StageKey, StageRedirect, 129));
    TestTrue(TEXT("Compiled staging Worker is an allowed Development origin"),
        DominoOnlineEndpoint::IsAllowed(StageWorker, TEXT("Staging"), StageWorker,
            StageWorker, true, false));
    TestFalse(TEXT("Production or arbitrary Worker origin is rejected"),
        DominoOnlineEndpoint::IsAllowed(TEXT("https://production.example.invalid"),
            TEXT("Staging"), StageWorker, StageWorker, true, false));
    TestFalse(TEXT("Non-Development builds reject the staging Worker"),
        DominoOnlineEndpoint::IsAllowed(StageWorker, TEXT("Staging"), StageWorker,
            StageWorker, false, false));

#if UE_BUILD_DEVELOPMENT && PLATFORM_ANDROID
    const auto& Runtime = UDominonlineAccountSettings::Get();
    TestTrue(TEXT("Android Development account provider uses only the compiled staging settings"),
        Runtime.IsValid());
    TestTrue(TEXT("Android Development accepts its compiled Worker pin"),
        DominoOnlineEndpoint::IsAllowedByCurrentBuild(StageWorker));
    TestFalse(TEXT("Android Development rejects any other Worker origin"),
        DominoOnlineEndpoint::IsAllowedByCurrentBuild(TEXT("https://production.example.invalid")));
#endif
    return true;
}
#endif
