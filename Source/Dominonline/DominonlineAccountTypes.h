#pragma once

#include "CoreMinimal.h"
#include "DominonlineAccountTypes.generated.h"

UENUM(BlueprintType)
enum class EDominonlineAuthState : uint8
{
    Unauthenticated, Registering, LoggingIn, AwaitingEmailConfirmation,
    Authenticated, LoadingProfile, Ready, RefreshingSession, AuthError,
    VerifyingEmail, ResendingEmail, StartingGoogleSignIn, ExchangingGoogleCode,
    SigningInAsGuest, OfflineGuest
};

// Retrieved from the own-role backend RPC; metadata never grants authorization.
UENUM(BlueprintType)
enum class EDominonlineAccountRole : uint8 { Player, Admin };

USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlinePlayerProfile
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString UserId;
    UPROPERTY(BlueprintReadOnly) FString Username;
    UPROPERTY(BlueprintReadOnly) FString DisplayName;
    UPROPERTY(BlueprintReadOnly) int32 Level = 1;
    UPROPERTY(BlueprintReadOnly) int64 XP = 0;
    UPROPERTY(BlueprintReadOnly) int64 Coins = 0;
    /** Random unique 8-digit player ID used to add friends; 0 when the server has not sent one. */
    UPROPERTY(BlueprintReadOnly) int64 PlayerNumber = 0;
};

USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominonlineLevelProgression
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 Level = 1;
    UPROPERTY(BlueprintReadOnly) int64 TotalXP = 0;
    UPROPERTY(BlueprintReadOnly) int64 LevelStartXP = 0;
    UPROPERTY(BlueprintReadOnly) bool bHasNextLevel = false;
    UPROPERTY(BlueprintReadOnly) int32 NextLevel = 0;
    UPROPERTY(BlueprintReadOnly) int64 NextLevelXP = 0;
    UPROPERTY(BlueprintReadOnly) float ProgressToNextLevel = 0.f;
};

// Internal session data, deliberately not reflected or exposed to Blueprint/UI.
struct FDominonlineSession
{
    FString AccessToken;
    FString RefreshToken;
    FString UserId;
    int64 ExpiresAt = 0;
    bool NeedsRefresh(int64 Now) const { return AccessToken.IsEmpty() || ExpiresAt <= Now + 60; }
    void Clear();
};

namespace DominonlineAccountProtocol
{
    DOMINONLINE_API bool ValidUsername(const FString& Value);
    DOMINONLINE_API bool ValidEmail(const FString& Value);
    DOMINONLINE_API bool ValidateRegistration(const FString& Username, const FString& DisplayName,
        const FString& Email, const FString& Password, const FString& Confirmation, int32 MinimumLength, FString& Error);
    DOMINONLINE_API bool ParseSession(const FString& Json, int64 Now, FDominonlineSession& Session,
        bool bAllowConfirmation, bool& bAwaitingConfirmation);
    DOMINONLINE_API bool ParseProfile(const FString& Json, const FString& ExpectedUserId, FDominonlinePlayerProfile& Profile);
    DOMINONLINE_API bool ParseRole(const FString& Json, EDominonlineAccountRole& Role);
    DOMINONLINE_API bool ParseProgression(const FString& Json, const FDominonlinePlayerProfile& Profile, FDominonlineLevelProgression& Progression);
    DOMINONLINE_API bool ValidatePasswordChange(const FString& Password, const FString& Confirmation, int32 MinimumLength, FString& Error);
    DOMINONLINE_API bool ParsePasswordUpdate(const FString& Json, const FString& ExpectedUserId);
    DOMINONLINE_API FString SafeError(int32 Status, const FString& Json, bool bSignup = false);
    DOMINONLINE_API FString LoginBody(const FString& Email, const FString& Password);
    DOMINONLINE_API FString SignupBody(const FString& Username, const FString& DisplayName, const FString& Email, const FString& Password);
    DOMINONLINE_API FString GuestSignupBody(const FString& Username);
    DOMINONLINE_API FString RefreshBody(const FString& RefreshToken);
    DOMINONLINE_API FString PasswordBody(const FString& Password);
    DOMINONLINE_API bool ValidSignupCode(const FString& Code);
    DOMINONLINE_API bool RequiresEmailConfirmation(const FString& Json);
    DOMINONLINE_API FString VerifySignupBody(const FString& Email, const FString& Code);
    DOMINONLINE_API FString ResendSignupBody(const FString& Email);
    DOMINONLINE_API FString SafeSignupCodeError(int32 Status, const FString& Json);
    DOMINONLINE_API bool CreateGooglePkce(FString& State, FString& Verifier, FString& Challenge);
    DOMINONLINE_API FString GoogleRedirectForState(const FString& RedirectBase, const FString& State);
    DOMINONLINE_API FString GoogleAuthorizeUrl(const FString& SupabaseUrl, const FString& RedirectBase,
        const FString& State, const FString& Challenge);
    DOMINONLINE_API bool ParseGoogleCallback(const FString& CallbackUri, const FString& RedirectBase,
        const FString& ExpectedState, FString& AuthorizationCode, bool& bCancelled, bool& bProviderError);
    DOMINONLINE_API FString GoogleCodeExchangeBody(const FString& AuthorizationCode, const FString& Verifier);
    DOMINONLINE_API FString SafeGoogleExchangeError(int32 Status, const FString& Json);
}

namespace DominonlineAccountProtocol
{
    DOMINONLINE_API bool ValidDisplayName(const FString& Name);
    DOMINONLINE_API FString RenameBody(const FString& Name);
    DOMINONLINE_API FString RecoverBody(const FString& Email);
    DOMINONLINE_API bool ParseDisplayNameUpdate(const FString& Json, const FString& ExpectedName);
}
