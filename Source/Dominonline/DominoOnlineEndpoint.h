#pragma once

#include "CoreMinimal.h"

namespace DominoOnlineEndpoint
{
    // Public pins are available to every Android build and to the reviewed Windows
    // Development target. Windows Shipping/Test and other platforms reject them in
    // IsAllowedByCurrentBuild.
    // Since 2026-11-02 these "staging" pins point at the production project and its
    // production Worker, so the beta APK shares accounts with the website. The names
    // are kept to avoid churning every call site; the pairing rule is unchanged.
    inline constexpr TCHAR CompiledStagingBaseUrl[] = TEXT("https://dominonline-secure-pilot.poslandika.workers.dev");
    inline constexpr TCHAR CompiledStagingSupabaseUrl[] = TEXT("https://cgrwidizrbruqaturueb.supabase.co");
    inline constexpr TCHAR CompiledStagingSupabasePublishableKey[] = TEXT("sb_publishable_BohzzBRrBFmqvSYSiVihLQ_yndIxqXK");
    inline constexpr TCHAR CompiledStagingGoogleOAuthRedirect[] = TEXT("com.poslandika.dominonline.auth://oauth/callback");
    inline constexpr int32 CompiledStagingMinimumPasswordLength = 8;

    DOMINONLINE_API bool IsAllowed(const FString& Url, const FString& Environment,
        const FString& ConfiguredUrl, const FString& StagingPin,
        bool bDevelopmentBuild, bool bLocalEditorFixture);
    // Provider selection is separately pinned so a staging Worker cannot be
    // paired with a production or arbitrary Supabase project.
    DOMINONLINE_API bool HasExactStagingProvider(const FString& SupabaseUrl,
        const FString& PublishableKey);
    DOMINONLINE_API bool HasValidStagingAccountConfiguration(const FString& SupabaseUrl,
        const FString& PublishableKey, const FString& GoogleOAuthRedirect,
        int32 MinimumPasswordLength);
    DOMINONLINE_API bool IsAllowedByCurrentBuild(const FString& Url);
}
