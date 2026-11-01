#if WITH_DEV_AUTOMATION_TESTS
#include "DominoOnlineEndpoint.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoMaster9EndpointTest, "Dominonline.Master9.Unit.EndpointIsolation",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoMaster9EndpointTest::RunTest(const FString&)
{
    const FString Stage = DominoOnlineEndpoint::CompiledStagingBaseUrl;
    auto Allowed = [&](const FString& Url, const FString& Mode, const FString& Config,
        const FString& Pin, bool bDev = true, bool bFixture = false)
    { return DominoOnlineEndpoint::IsAllowed(Url, Mode, Config, Pin, bDev, bFixture); };
    TestTrue(TEXT("Reviewed staging pin and config must both match"), Allowed(Stage,TEXT("Staging"),Stage,Stage));
    TestFalse(TEXT("Empty compiled pin disables remote access"), Allowed(Stage,TEXT("Staging"),Stage,TEXT("")));
    TestFalse(TEXT("Shipping/Test refuse staging"), Allowed(Stage,TEXT("Staging"),Stage,Stage,false));
    TestFalse(TEXT("Production mode is disabled"), Allowed(Stage,TEXT("Production"),Stage,Stage));
    TestFalse(TEXT("Local development refuses remote access"), Allowed(Stage,TEXT("LocalDevelopment"),Stage,Stage));
    TestFalse(TEXT("Direct transport cannot bypass the pin"), Allowed(TEXT("https://production.example.invalid"),TEXT("Staging"),Stage,Stage));
    TestFalse(TEXT("Config cannot redirect a compiled build"), Allowed(Stage,TEXT("Staging"),TEXT("https://other.invalid"),Stage));
    for (const FString& Bad : {FString(TEXT("http://staging.invalid")),FString(Stage+TEXT("/path")),
        FString(Stage+TEXT("?token=x")),FString(TEXT("https://user@staging.invalid")),FString(Stage+TEXT(":443"))})
        TestFalse(TEXT("Pins reject cleartext/paths/credentials/queries/ports"), Allowed(Bad,TEXT("Staging"),Bad,Bad));
    TestTrue(TEXT("Isolated Editor loopback fixture remains available"),
        Allowed(TEXT("http://127.0.0.1:18786"),TEXT(""),TEXT(""),TEXT(""),true,true));
    TestFalse(TEXT("Physical Android has no cleartext fixture bypass"),
        Allowed(TEXT("http://127.0.0.1:18786"),TEXT("LocalDevelopment"),TEXT(""),TEXT("")));
    TestEqual(TEXT("Staging endpoint is pinned to the verified isolated Worker"),Stage,FString(TEXT("https://dominonline-multiplayer-staging.poslandika.workers.dev")));
    TestEqual(TEXT("Staging account pin uses the isolated Supabase project"),FString(DominoOnlineEndpoint::CompiledStagingSupabaseUrl),FString(TEXT("https://hlqwjmijgnodkrzsabpm.supabase.co")));
    TestTrue(TEXT("Exact staging provider pair is accepted"), DominoOnlineEndpoint::HasExactStagingProvider(
        DominoOnlineEndpoint::CompiledStagingSupabaseUrl,DominoOnlineEndpoint::CompiledStagingSupabasePublishableKey));
    TestFalse(TEXT("Staging Worker cannot pair with the production Supabase project"),
        DominoOnlineEndpoint::HasExactStagingProvider(TEXT("https://cgrwidizrbruqaturueb.supabase.co"),DominoOnlineEndpoint::CompiledStagingSupabasePublishableKey));
    TestFalse(TEXT("Staging provider cannot use an arbitrary publishable key"),
        DominoOnlineEndpoint::HasExactStagingProvider(DominoOnlineEndpoint::CompiledStagingSupabaseUrl,TEXT("sb_publishable_not_the_staging_key")));
    return true;
}

#endif
