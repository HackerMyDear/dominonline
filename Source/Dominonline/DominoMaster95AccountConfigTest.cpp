#if WITH_DEV_AUTOMATION_TESTS
#include "DominoOnlineEndpoint.h"
#include "DominonlineAccountServices.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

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
    // The pins moved to production on 2026-11-02; the retired staging project must not pair.
    TestFalse(TEXT("Retired staging Supabase project cannot pair with the pinned key"),
        ValidAccount(TEXT("https://hlqwjmijgnodkrzsabpm.supabase.co"), StageKey,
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

#if PLATFORM_ANDROID
    const auto& Runtime = UDominonlineAccountSettings::Get();
    TestTrue(TEXT("Android account provider uses only the compiled settings"),
        Runtime.IsValid());
    TestTrue(TEXT("Android accepts its compiled Worker pin"),
        DominoOnlineEndpoint::IsAllowedByCurrentBuild(StageWorker));
    TestFalse(TEXT("Android rejects any other Worker origin"),
        DominoOnlineEndpoint::IsAllowedByCurrentBuild(TEXT("https://production.example.invalid")));
#endif

    // The Shipping beta AAB must use the same compiled pins as the Development APK:
    // a Development-only Android gate empties the account config and blocks the Worker.
    for (const TCHAR* File : { TEXT("DominoOnlineEndpoint.cpp"), TEXT("DominonlineAccountServices.cpp"),
        TEXT("DominoOnlineTransport.cpp") })
    {
        FString Source;
        const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Source/Dominonline"), File);
        TestTrue(FString::Printf(TEXT("%s is readable"), File), FFileHelper::LoadFileToString(Source, *Path));
        TestFalse(FString::Printf(TEXT("%s pins Android in every build configuration"), File),
            Source.Contains(TEXT("UE_BUILD_DEVELOPMENT && PLATFORM_ANDROID\n"))
            || Source.Contains(TEXT("UE_BUILD_DEVELOPMENT && PLATFORM_ANDROID\r\n")));
    }
    return true;
}
#endif
