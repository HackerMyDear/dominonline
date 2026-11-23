#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineRewardTypes.h"
#include "DominonlineRewardSubsystem.generated.h"
class UDominonlineAccountSubsystem;
class UDominonlineRewardWidget;
class UDominonlineRewardPreviewPanel;
class IHttpRequest;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDominonlineRewardChanged,EDominonlineRewardState,State);
UCLASS()
class DOMINONLINE_API UDominonlineRewardSubsystem : public UGameInstanceSubsystem
{
 GENERATED_BODY()
public:
 virtual void Initialize(FSubsystemCollectionBase& Collection) override;
 virtual void Deinitialize() override;
 // Gameplay adapter emits only an opaque completed match ID. It does not
 // certify completion: the server must already have a trusted event for it.
 UFUNCTION(BlueprintCallable) void RequestCompletedMatchReward(const FString& CompletedMatchId);
 void RequestOnlineMatchReward(const FString& AuthoritativeMatchId, bool bFriendsVsBots);
 FString GetOnlineRewardNotice(const FString& AuthoritativeMatchId) const;
 static FString FormatOnlineRewardId(const FString& AuthoritativeMatchId);
 static float OnlineRetryDelay(int32 Retry);
 /** Registers the start of a vs-computer match with the server for offline coin verification. */
 UFUNCTION(BlueprintCallable) void BeginOfflineMatch();
 /** Reports completion of a vs-computer match; on rewarded=true triggers the standard match reward claim flow. */
 UFUNCTION(BlueprintCallable) void FinishOfflineMatch(bool bWon);
 UFUNCTION(BlueprintCallable) void ClaimNormalReward();
 UFUNCTION(BlueprintCallable) void ClaimRewardedAlternative();
 UFUNCTION(BlueprintCallable) void RetryRewardRequest();
 UFUNCTION(BlueprintCallable) void ShowRewardPresentation();
 UFUNCTION(BlueprintCallable) void HideRewardPresentation();
 UFUNCTION(BlueprintPure) EDominonlineRewardState GetRewardState() const { return State; }
 UFUNCTION(BlueprintPure) FDominonlineRewardEvent GetRewardEvent() const { return Event; }
 UFUNCTION(BlueprintPure) FDominonlineRewardResult GetRewardResult() const { return Result; }
 UFUNCTION(BlueprintPure) FString GetRewardMessage() const { return Message; }
 UFUNCTION(BlueprintPure) bool IsBusy() const { return State==EDominonlineRewardState::LoadingEvent || State==EDominonlineRewardState::Claiming; }
 UFUNCTION(BlueprintPure) bool IsAdOptionAvailable() const { return bAdProviderIntegrated && Event.bAdAvailable && Event.bEnabled; }
 UPROPERTY(BlueprintAssignable) FDominonlineRewardChanged OnRewardChanged;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
 bool OpenDeveloperPreviewPanel();
 bool ShowDeveloperPreview(EDominonlineRewardPreviewKind Kind);
 void ResetDeveloperPreview();
 bool IsDeveloperPreviewActive() const { return bDeveloperPreviewActive; }
#endif
#if WITH_DEV_AUTOMATION_TESTS
 bool RunOnlineRetryForTest();
 void InstallAccountForTest(UDominonlineAccountSubsystem* InAccount,bool bTestAdProvider=false);
#if WITH_EDITOR && !UE_BUILD_SHIPPING
 bool StartDeveloperPreviewForTest(EDominonlineRewardPreviewKind Kind);
#endif
#endif
private:
 UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
 UPROPERTY(Transient) TObjectPtr<UDominonlineRewardWidget> Presentation;
 UPROPERTY(Transient) TObjectPtr<UDominonlineRewardPreviewPanel> DeveloperPanel;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
 FDominonlineRewardPreviewData DeveloperPreviewData;
 bool bDeveloperPreviewActive=false;
 bool IsDeveloperPreviewContextAllowed() const;
 bool StartDeveloperPreview(EDominonlineRewardPreviewKind Kind,bool bRequirePIEContext,bool bPresentWidget);
#endif
 EDominonlineRewardState State=EDominonlineRewardState::Idle;
 FDominonlineRewardEvent Event;
 FDominonlineRewardResult Result;
 FString MatchId,OwnUser,Message;
 FString OfflineMatchId,OfflineMatchOwner;
 bool bPendingOfflineMatchBegin=false;
 bool bLastRewarded=false;
 bool bAdProviderIntegrated=false; // No fake production watched-ad path.
 uint64 Generation=0;
 uint64 OfflineGeneration=0;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Request;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> OfflineRequest;
 void SetState(EDominonlineRewardState NewState,const FString& Text=FString());
 FTSTicker::FDelegateHandle OnlineRetryHandle;
 FString LastOnlineMatchId, OnlineRewardNotice;
 int32 OnlineLookupRetry = 0;
 bool bOnlineLookup = false, bFriendsVsBotsLookup = false;
 void LookupMatchReward();
 bool ScheduleOnlineLookup();
 void Cancel();
 void CancelOffline();
 void Claim(bool bRewarded);
 UFUNCTION() void HandleAccountState(EDominonlineAuthState AuthState);
};
