#pragma once

#include "CoreMinimal.h"

namespace DominoOnlineEndpoint
{
    // Public staging pins are available only to the reviewed Windows and Android
    // Development targets. Shipping, Test and other platforms reject them in
    // IsAllowedByCurrentBuild.
    inline constexpr TCHAR CompiledStagingBaseUrl[] = TEXT("https://dominonline-multiplayer-staging.poslandika.workers.dev");
    inline constexpr TCHAR CompiledStagingSupabaseUrl[] = TEXT("https://hlqwjmijgnodkrzsabpm.supabase.co");
    inline constexpr TCHAR CompiledStagingSupabasePublishableKey[] = TEXT("sb_publishable_xciZZNlip84FKQ4kqjUmyQ_kqRfEdII");
    inline constexpr TCHAR CompiledStagingGoogleOAuthRedirect[] = TEXT("com.yourcompany.dominonline.auth://oauth/callback");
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
