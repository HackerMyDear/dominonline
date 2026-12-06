#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Containers/Ticker.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineAccountServices.h"
#include "DominonlineAccountSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDominonlineAuthStateChanged, EDominonlineAuthState, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDominonlineProfileRefreshed);

UCLASS()
class DOMINONLINE_API UDominonlineAccountSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override;
    virtual TStatId GetStatId() const override;
    virtual UWorld* GetTickableGameObjectWorld() const override;

    UFUNCTION(BlueprintCallable) void Register(const FString& Username, const FString& DisplayName,
        const FString& Email, const FString& Password, const FString& Confirmation);
    UFUNCTION(BlueprintCallable) void Login(const FString& Email, const FString& Password);
    UFUNCTION(BlueprintCallable) void SignInAsGuest();
    UFUNCTION(BlueprintCallable) void ExitOfflineGuest();
    UFUNCTION(BlueprintCallable) void StartGoogleSignIn();
    UFUNCTION(BlueprintCallable) void CancelGoogleSignIn();
    UFUNCTION(BlueprintCallable) void VerifySignupCode(const FString& Code);
    UFUNCTION(BlueprintCallable) void ResendSignupCode();
    UFUNCTION(BlueprintCallable) void CancelEmailConfirmation();
    UFUNCTION(BlueprintPure) bool HasPendingEmailConfirmation() const { return !PendingConfirmationEmail.IsEmpty(); }
    UFUNCTION(BlueprintPure) FString GetPendingConfirmationEmail() const { return PendingConfirmationEmail; }
    UFUNCTION(BlueprintPure) int32 GetSignupResendSecondsRemaining() const;
    UFUNCTION(BlueprintCallable) void Logout();
    UFUNCTION(BlueprintCallable) void RefreshSession();
    UFUNCTION(BlueprintCallable) void RestoreSavedSession();
    UFUNCTION(BlueprintCallable) void FetchOwnProfile();
    UFUNCTION(BlueprintCallable) void RefreshOwnProfileSilently();
    UFUNCTION(BlueprintCallable) void RetryConnection();
    UFUNCTION(BlueprintCallable) void RenameDisplayName(const FString& NewName);
    UFUNCTION(BlueprintCallable) void RecoverPassword(const FString& Email);
    UFUNCTION(BlueprintCallable) void ChangePassword(const FString& NewPassword, const FString& Confirmation);
    /** Permanently deletes the signed-in account and all of its server data (Google Play deletion policy). */
    UFUNCTION(BlueprintCallable) void DeleteAccount();
    UFUNCTION(BlueprintPure) EDominonlineAuthState GetAuthState() const { return State; }
    UFUNCTION(BlueprintPure) bool IsReady() const { return State == EDominonlineAuthState::Ready && bHasProfile && bRoleVerified && bHasProgression; }
    UFUNCTION(BlueprintPure) bool IsOfflineGuest() const { return State == EDominonlineAuthState::OfflineGuest; }
    UFUNCTION(BlueprintPure) bool IsBusy() const;
    UFUNCTION(BlueprintPure) bool IsRefreshingProfileSilently() const { return bSilentProfileRefreshInFlight || bSilentProfileRefreshQueued; }
    UFUNCTION(BlueprintPure) bool HasSession() const { return !Session.RefreshToken.IsEmpty(); }
    UFUNCTION(BlueprintPure) FDominonlinePlayerProfile GetProfile() const { return Profile; }
    UFUNCTION(BlueprintPure) EDominonlineAccountRole GetAccountRole() const { return bRoleVerified ? AccountRole : EDominonlineAccountRole::Player; }
    UFUNCTION(BlueprintPure) bool IsRoleVerified() const { return bRoleVerified; }
    UFUNCTION(BlueprintPure) bool CanOpenAdminPanel() const { return IsReady() && bRoleVerified && AccountRole == EDominonlineAccountRole::Admin; }
    UFUNCTION(BlueprintPure) FDominonlineLevelProgression GetProgression() const { return Progression; }
    UFUNCTION(BlueprintPure) bool CanUseRequiredLevel(int32 RequiredLevel) const { return IsReady() && RequiredLevel >= 1 && Profile.Level >= RequiredLevel; }
    UFUNCTION(BlueprintPure) bool IsPasswordChangeInProgress() const { return bChangingPassword; }
    UFUNCTION(BlueprintPure) bool IsAccountDeletionInProgress() const { return bDeletingAccount; }
    UFUNCTION(BlueprintPure) FString GetUserMessage() const { return UserMessage; }
    UFUNCTION(BlueprintPure) bool IsSessionPersisted() const { return bSessionPersisted; }
    UPROPERTY(BlueprintAssignable) FDominonlineAuthStateChanged OnAuthStateChanged;
    UPROPERTY(BlueprintAssignable) FDominonlineProfileRefreshed OnProfileRefreshed;
    // Validate an internal transport credential without exposing the stored token.
    bool IsCurrentAccessToken(const FString& Value) const { return IsReady() && !Value.IsEmpty() && Value==Session.AccessToken; }
    // Narrow internal transport bridge. Tokens remain private; reward callbacks
    // are invalidated with the same account generation used by Auth requests.
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendRewardRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendInventoryRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendGiftRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendTournamentRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    /** Friends, presence, room invites and table gifts (Codex, CODEX_SOCIAL_PROMPT.md). */
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendSocialRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    /** Daily bonus, daily tasks, achievement coins and the player's online rating. */
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendDailyRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    /** Rewarded-ad status, grant start and grant result (ADS_PLAN.md). */
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendAdRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendFriendRoomRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    /** Push notification device registration and preferences (Wave 4, Contract B). */
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendPushRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    /** Məhəllə klubları: home, list, create, join, leave, kick (DominoClubsSubsystem). */
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendClubRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    /** Admin / GM RPCs (Docs/ADMIN_GM_PLAN.md). Only a verified admin may send; the server re-checks require_admin(). */
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendAdminRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    /** Global announcements (anonymous allowed) and the signed-in player's personal inbox. */
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendNewsRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    /** True while automation fixtures replaced the network; background pollers stay quiet then. */
    bool UsesTestServices() const { return bTestServices; }
    FSimpleMulticastDelegate OnBeforeLogout;
    bool HasGuestFriendSession() const;
    void EnsureGuestFriendSession(TFunction<void(bool)> Completion);
    bool BeginFriendsVsBots(const FString& MatchId, bool bCreate);


#if WITH_DEV_AUTOMATION_TESTS
    void InstallTestServices(TSharedRef<IDominonlineAccountTransport> InTransport, TSharedRef<IDominonlineSessionStore> InStore);
    void InstallGoogleTestServices(TSharedRef<IDominonlineOAuthFlowStore> InStore, TSharedRef<IDominonlineOAuthBrowser> InBrowser);
    void HandleGoogleCallbackForTest(const FString& Uri) { HandleActivatedByProtocol(Uri, PLATFORMUSERID_NONE); }
    void HandleGoogleForegroundForTest() { HandleApplicationForegrounded(); }
    void ExpireSignupCooldownForTest() { NextSignupResendTime = 0.; }
    void RunTransientRefreshRetryForTest();
#endif
private:
    friend class UDominoTransportSubsystem;
    friend class UDominoQuickPlaySubsystem;
public:
    /** Account-owned credential bridge; UI never receives an access token. */
    bool BeginCloudflareOnline(const FString& BaseUrl, const FString& MatchId, bool bCreate, bool bChaos = false);
private:
    EDominonlineAuthState State = EDominonlineAuthState::Unauthenticated;
    FDominonlineSession Session;
    FDominonlineSession GuestFriendSession;
    bool bGuestFriendRequestPending = false;
    FDominonlinePlayerProfile Profile;
    FDominonlineLevelProgression Progression;
    EDominonlineAccountRole AccountRole = EDominonlineAccountRole::Player;
    FString UserMessage;
    // Pending signup retains only the email in memory. No password or OTP is
    // persisted; after restart an unconfirmed password login reopens this flow.
    FString PendingConfirmationEmail;
    double NextSignupResendTime = 0.;
    bool bHasProfile = false;
    bool bRoleVerified = false;
    bool bHasProgression = false;
    bool bRenamingDisplayName = false;
    bool bRecoveringPassword = false;
    bool bChangingPassword = false;
    bool bDeletingAccount = false;
    bool bSessionPersisted = false;
    bool bSignupVerifiedThisSession = false;
    bool bGoogleAuthenticatedThisSession = false;
    bool bWaitingForGoogleReturn = false;
    bool bRefreshRetryPending = false;
    bool bSilentProfileRefreshInFlight = false;
    bool bSilentProfileRefreshQueued = false;
    bool bConfigured = false;
    bool bTestServices = false;
    int32 MinimumPasswordLength = 8;
    int32 RefreshAttempts = 0;
    int32 TransientRefreshRetryCount = 0;
    double NextRefreshRetryTime = 0.;
    uint64 Generation = 0;
    TSharedPtr<IDominonlineAccountTransport> Transport;
    TSharedPtr<IDominonlineSessionStore> Store;
    TSharedPtr<IDominonlineOAuthFlowStore> OAuthStore;
    TSharedPtr<IDominonlineOAuthBrowser> OAuthBrowser;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> ActiveRequest;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> SilentProfileRequest;
    FTSTicker::FDelegateHandle RestoreTicker;
    FTSTicker::FDelegateHandle GoogleReturnTicker;
    FDelegateHandle ProtocolActivationHandle;
    FDelegateHandle ForegroundHandle;
    FString SupabaseUrl;
    FString GoogleRedirectBase;
    FString GoogleOAuthState;
    FString GoogleCodeVerifier;
    int64 GoogleOAuthExpiresAt = 0;
    void SetState(EDominonlineAuthState NewState, const FString& Message = FString());
    void CancelRequest();
    bool ClearLocalSession();
    bool CheckConfiguration();
    void AuthRequest(EDominonlineAccountRequest Kind, const FString& Body);
    void BeginRefresh();
    void BeginSilentSessionRefresh();
    void FinishSilentProfileRefresh();
    void BeginProfileFetch();
    void BeginRoleFetch(FDominonlinePlayerProfile NewProfile);
    void BeginProgressionFetch(FDominonlinePlayerProfile NewProfile, EDominonlineAccountRole NewRole);
    void ClearBackendPresentation();
    void ScheduleTransientRefreshRetry(int32 RetryAfterSeconds);
    void ClearTransientRefreshRetry();
    bool HandleReadFailure(const FDominonlineHttpResult& Result);
    void HandleProfileParseFailure(const TCHAR* Message);
    bool ParseRefreshedSession(const FString& Json, FDominonlineSession& NewSession) const;
    void SaveSession(FDominonlineSession&& NewSession);
    void AcceptSession(FDominonlineSession&& NewSession);
    void Send(EDominonlineAccountRequest Kind, const FString& Body, FDominonlineHttpCompletion Completion, bool bSilent = false);
    bool SavePendingGoogleFlow();
    bool LoadPendingGoogleFlow();
    void ClearPendingGoogleFlow(bool bClearProtectedStore = true);
    void HandleActivatedByProtocol(const FString& Uri, FPlatformUserId UserId);
    void HandleApplicationForegrounded();
};
