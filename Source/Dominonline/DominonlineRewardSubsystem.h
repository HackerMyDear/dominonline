#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineRewardTypes.h"
#include "DominonlineRewardSubsystem.generated.h"
class UDominonlineAccountSubsystem;
class UDominonlineRewardWidget;
class UDominonlineRewardPreviewPanel;
class UTextBlock;
class UWorld;
class IHttpRequest;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDominonlineRewardChanged,EDominonlineRewardState,State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDominonlinePendingRewardAnnounced,int64,Coins,const FString&,Announcement);

struct DOMINONLINE_API FDominonlinePendingMatchReward
{
 FString EventId;
 FString MatchId;
 int64 Coins=0;
 int64 XP=0;
 FString CreatedAt;
};

/** Non-modal auto-dismissing top banner announcing recovered previous-match rewards. */
UCLASS()
class DOMINONLINE_API UDominonlineRewardToastWidget : public UUserWidget
{
 GENERATED_BODY()
public:
 void SetAnnouncement(const FString& InText);
protected:
 virtual TSharedRef<SWidget> RebuildWidget() override;
private:
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Caption;
 FString PendingText;
 void BuildTree();
};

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
 /** Queries list_my_pending_match_rewards and auto-claims any unclaimed online match rewards. */
 UFUNCTION(BlueprintCallable) void CheckPendingMatchRewards();
 /** Called when the player leaves the online match-end screen before the reward is claimed. */
 void NotifyLeftOnlineMatchEnd(const FString& AuthoritativeMatchId);
 bool IsOnlineRewardLookupInProgress(const FString& AuthoritativeMatchId) const;
 FString GetOnlineRewardNotice(const FString& AuthoritativeMatchId) const;
 static FString FormatOnlineRewardId(const FString& AuthoritativeMatchId);
 static float OnlineRetryDelay(int32 Retry);
 static bool ParsePendingMatchRewards(const FString& Json, TArray<FDominonlinePendingMatchReward>& OutRewards);
 /** Registers the start of a vs-computer match with the server for offline coin verification. */
 /** ComputerLevel 1-7 lets the server pay that ladder level's reward; 0 keeps the base reward. */
 UFUNCTION(BlueprintCallable) void BeginOfflineMatch(int32 ComputerLevel = 0);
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
 UFUNCTION(BlueprintPure) FString GetPendingRewardAnnouncement() const { return PendingRewardAnnouncement; }
 UFUNCTION(BlueprintPure) bool IsBusy() const { return State==EDominonlineRewardState::LoadingEvent || State==EDominonlineRewardState::Claiming; }
 UFUNCTION(BlueprintPure) bool IsAdOptionAvailable() const { return bAdProviderIntegrated && Event.bAdAvailable && Event.bEnabled; }
 UPROPERTY(BlueprintAssignable) FDominonlineRewardChanged OnRewardChanged;
 UPROPERTY(BlueprintAssignable) FDominonlinePendingRewardAnnounced OnPendingRewardAnnounced;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
 bool OpenDeveloperPreviewPanel();
 bool ShowDeveloperPreview(EDominonlineRewardPreviewKind Kind);
 void ResetDeveloperPreview();
 bool IsDeveloperPreviewActive() const { return bDeveloperPreviewActive; }
#endif
#if WITH_DEV_AUTOMATION_TESTS
 bool RunOnlineRetryForTest();
 bool HasScheduledPendingRewardCheckForTest() const { return PendingCheckHandle.IsValid(); }
 bool RunPendingRewardCheckForTest();
 void SimulatePostLoadMapForTest(UWorld* LoadedWorld) { HandlePostLoadMap(LoadedWorld); }
 void InstallAccountForTest(UDominonlineAccountSubsystem* InAccount,bool bTestAdProvider=false);
#if WITH_EDITOR && !UE_BUILD_SHIPPING
 bool StartDeveloperPreviewForTest(EDominonlineRewardPreviewKind Kind);
#endif
#endif
private:
 UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
 UPROPERTY(Transient) TObjectPtr<UDominonlineRewardWidget> Presentation;
 UPROPERTY(Transient) TObjectPtr<UDominonlineRewardToastWidget> AnnouncementBanner;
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
 int32 OfflineComputerLevel=0;
 bool bLastRewarded=false;
 bool bAdProviderIntegrated=false; // No fake production watched-ad path.
 uint64 Generation=0;
 uint64 OfflineGeneration=0;
 uint64 PendingGeneration=0;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Request;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> OfflineRequest;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> PendingRewardsRequest;
 TArray<FDominonlinePendingMatchReward> PendingRewardQueue;
 FString PendingCheckOwner, PendingRewardAnnouncement;
 int64 PendingClaimedCoins=0;
 bool bPendingListInFlight=false;
 bool bClaimingPendingRewards=false;
 bool bPendingFollowUpAfterOnlineMatch=false;
 void SetState(EDominonlineRewardState NewState,const FString& Text=FString());
 FTSTicker::FDelegateHandle OnlineRetryHandle;
 FTSTicker::FDelegateHandle PendingCheckHandle;
 FTSTicker::FDelegateHandle AnnouncementDismissHandle;
 FDelegateHandle PostLoadMapHandle;
 FString LastOnlineMatchId, OnlineRewardNotice;
 int32 OnlineLookupRetry = 0;
 bool bOnlineLookup = false, bFriendsVsBotsLookup = false;
 void LookupMatchReward();
 bool ScheduleOnlineLookup();
 void SchedulePendingRewardCheck(float DelaySeconds=0.f);
 void ClaimNextPendingMatchReward(const FString& Owner);
 void FinishPendingMatchRewards();
 void ShowPendingRewardAnnouncement(const FString& Text);
 void HidePendingRewardAnnouncement();
 void Cancel();
 void CancelOffline();
 void CancelPendingRewards();
 void HandlePostLoadMap(UWorld* LoadedWorld);
 void Claim(bool bRewarded);
 UFUNCTION() void HandleAccountState(EDominonlineAuthState AuthState);
};
