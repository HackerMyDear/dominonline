#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Containers/Ticker.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineAccountServices.h"
#include "DominonlineAccountSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDominonlineAuthStateChanged, EDominonlineAuthState, State);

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
    UFUNCTION(BlueprintCallable) void Logout();
    UFUNCTION(BlueprintCallable) void RefreshSession();
    UFUNCTION(BlueprintCallable) void RestoreSavedSession();
    UFUNCTION(BlueprintCallable) void FetchOwnProfile();
    UFUNCTION(BlueprintCallable) void RetryConnection();
    UFUNCTION(BlueprintCallable) void ChangePassword(const FString& NewPassword, const FString& Confirmation);
    UFUNCTION(BlueprintPure) EDominonlineAuthState GetAuthState() const { return State; }
    UFUNCTION(BlueprintPure) bool IsReady() const { return State == EDominonlineAuthState::Ready && bHasProfile && bRoleVerified && bHasProgression; }
    UFUNCTION(BlueprintPure) bool IsBusy() const;
    UFUNCTION(BlueprintPure) bool HasSession() const { return !Session.RefreshToken.IsEmpty(); }
    UFUNCTION(BlueprintPure) FDominonlinePlayerProfile GetProfile() const { return Profile; }
    UFUNCTION(BlueprintPure) EDominonlineAccountRole GetAccountRole() const { return bRoleVerified ? AccountRole : EDominonlineAccountRole::Player; }
    UFUNCTION(BlueprintPure) bool IsRoleVerified() const { return bRoleVerified; }
    UFUNCTION(BlueprintPure) bool CanOpenAdminPanel() const { return IsReady() && bRoleVerified && AccountRole == EDominonlineAccountRole::Admin; }
    UFUNCTION(BlueprintPure) FDominonlineLevelProgression GetProgression() const { return Progression; }
    UFUNCTION(BlueprintPure) bool CanUseRequiredLevel(int32 RequiredLevel) const { return IsReady() && RequiredLevel >= 1 && Profile.Level >= RequiredLevel; }
    UFUNCTION(BlueprintPure) bool IsPasswordChangeInProgress() const { return bChangingPassword; }
    UFUNCTION(BlueprintPure) FString GetUserMessage() const { return UserMessage; }
    UFUNCTION(BlueprintPure) bool IsSessionPersisted() const { return bSessionPersisted; }
    UPROPERTY(BlueprintAssignable) FDominonlineAuthStateChanged OnAuthStateChanged;
    // Narrow internal transport bridge. Tokens remain private; reward callbacks
    // are invalidated with the same account generation used by Auth requests.
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendRewardRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendInventoryRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendGiftRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> SendTournamentRequest(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);

#if WITH_DEV_AUTOMATION_TESTS
    void InstallTestServices(TSharedRef<IDominonlineAccountTransport> InTransport, TSharedRef<IDominonlineSessionStore> InStore);
#endif
private:
    EDominonlineAuthState State = EDominonlineAuthState::Unauthenticated;
    FDominonlineSession Session;
    FDominonlinePlayerProfile Profile;
    FDominonlineLevelProgression Progression;
    EDominonlineAccountRole AccountRole = EDominonlineAccountRole::Player;
    FString UserMessage;
    bool bHasProfile = false;
    bool bRoleVerified = false;
    bool bHasProgression = false;
    bool bChangingPassword = false;
    bool bSessionPersisted = false;
    bool bConfigured = false;
    int32 MinimumPasswordLength = 8;
    int32 RefreshAttempts = 0;
    uint64 Generation = 0;
    TSharedPtr<IDominonlineAccountTransport> Transport;
    TSharedPtr<IDominonlineSessionStore> Store;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> ActiveRequest;
    FTSTicker::FDelegateHandle RestoreTicker;
    void SetState(EDominonlineAuthState NewState, const FString& Message = FString());
    void CancelRequest();
    bool ClearLocalSession();
    bool CheckConfiguration();
    void AuthRequest(EDominonlineAccountRequest Kind, const FString& Body);
    void BeginRefresh();
    void BeginProfileFetch();
    void BeginRoleFetch();
    void BeginProgressionFetch();
    void ClearBackendPresentation();
    bool HandleReadFailure(const FDominonlineHttpResult& Result);
    void AcceptSession(FDominonlineSession&& NewSession);
    void Send(EDominonlineAccountRequest Kind, const FString& Body, FDominonlineHttpCompletion Completion);
};
