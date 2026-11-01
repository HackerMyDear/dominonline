#include "DominoOnlineEndpoint.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"

bool DominoOnlineEndpoint::IsAllowed(const FString& Url, const FString& Environment,
    const FString& ConfiguredUrl, const FString& StagingPin,
    bool bDevelopmentBuild, bool bLocalEditorFixture)
{
    // Existing isolated native Editor harnesses never acquire remote access.
    if (bLocalEditorFixture && Url == TEXT("http://127.0.0.1:18786")) return true;
    if (!bDevelopmentBuild || Environment != TEXT("Staging") || StagingPin.IsEmpty() ||
        Url != StagingPin || ConfiguredUrl != StagingPin) return false;
    // A pin is a single HTTPS origin, without credentials, paths or escapes.
    if (!StagingPin.StartsWith(TEXT("https://"), ESearchCase::CaseSensitive)) return false;
    const FString Host = StagingPin.Mid(8);
    if (Host.IsEmpty() || Host.StartsWith(TEXT(".")) || Host.EndsWith(TEXT(".")) ||
        !Host.Contains(TEXT(".")) || Host.Contains(TEXT(".."))) return false;
    for (TCHAR C : Host)
        if (!((C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('0') && C <= TEXT('9')) ||
            C == TEXT('.') || C == TEXT('-'))) return false;
    return true;
}

bool DominoOnlineEndpoint::HasExactStagingProvider(const FString& SupabaseUrl,
    const FString& PublishableKey)
{
    return SupabaseUrl == CompiledStagingSupabaseUrl
        && PublishableKey == CompiledStagingSupabasePublishableKey;
}

bool DominoOnlineEndpoint::HasValidStagingAccountConfiguration(const FString& SupabaseUrl,
    const FString& PublishableKey, const FString& GoogleOAuthRedirect,
    int32 MinimumPasswordLength)
{
    return HasExactStagingProvider(SupabaseUrl, PublishableKey)
        && GoogleOAuthRedirect == CompiledStagingGoogleOAuthRedirect
        && MinimumPasswordLength >= 6 && MinimumPasswordLength <= 128;
}

bool DominoOnlineEndpoint::IsAllowedByCurrentBuild(const FString& Url)
{
#if UE_BUILD_DEVELOPMENT && PLATFORM_ANDROID
    // This Development APK has one compiled staging origin. A missing or stale
    // runtime INI cannot select production, a cleartext endpoint, or another host.
    return IsAllowed(Url, TEXT("Staging"), CompiledStagingBaseUrl,
        CompiledStagingBaseUrl, true, false);
#else
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
    if (FParse::Param(FCommandLine::Get(), TEXT("DominonlineStaging")))
        return IsAllowed(Url, TEXT("Staging"), CompiledStagingBaseUrl,
            CompiledStagingBaseUrl, true, false);
#endif
    bool bLocalFixture = false;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    bLocalFixture = FParse::Param(FCommandLine::Get(), TEXT("DominoMaster6Worker")) ||
        FParse::Param(FCommandLine::Get(), TEXT("DominoMaster8Worker"));
#endif
    FString Environment, ConfiguredUrl;
    GConfig->GetString(TEXT("Dominonline.Online"), TEXT("Environment"), Environment, GGameIni);
    GConfig->GetString(TEXT("Dominonline.Online"), TEXT("BaseUrl"), ConfiguredUrl, GGameIni);
#if UE_BUILD_DEVELOPMENT && (PLATFORM_WINDOWS || PLATFORM_ANDROID)
    return IsAllowed(Url, Environment, ConfiguredUrl, CompiledStagingBaseUrl,
        true, bLocalFixture);
#else
    return IsAllowed(Url, Environment, ConfiguredUrl, CompiledStagingBaseUrl,
        false, bLocalFixture);
#endif
#endif
}
