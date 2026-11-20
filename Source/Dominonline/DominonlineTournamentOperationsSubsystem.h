#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineAccountServices.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineTournamentOperationsTypes.h"
#include "DominonlineTournamentOperationsSubsystem.generated.h"
class UDominonlineAccountSubsystem;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDomTournamentOperationsChanged);
/** Own-session operations only. No server credential, launch decision or result submission. */
UCLASS()
class DOMINONLINE_API UDominonlineTournamentOperationsSubsystem:public UGameInstanceSubsystem{
 GENERATED_BODY()
public:
 void Initialize(FSubsystemCollectionBase& C)override;void Deinitialize()override;
 UFUNCTION(BlueprintCallable) void Fetch(const FString& TournamentId);
 UFUNCTION(BlueprintCallable) void FetchNotifications(int32 Offset=0);
 UFUNCTION(BlueprintCallable) void MarkRead(const FString& NotificationId);
 UFUNCTION(BlueprintCallable) void Search(const FString& TournamentId,const FString& Username);
 void Mutate(EDominonlineAccountRequest Kind,const TSharedRef<class FJsonObject>& Body);
 UFUNCTION(BlueprintCallable) void RetryPending();
 UFUNCTION(BlueprintPure) bool IsBusy()const{return bBusy;}
 UFUNCTION(BlueprintPure) int32 UnreadCount()const{return Unread;}
 bool HasPending()const{return !PendingBody.IsEmpty();}bool CanAdmin()const;
 const FDomTournamentOperations& Data()const{return Snapshot;}
 const TArray<FDomTournamentNotification>& Notifications()const{return Notices;}
 const TArray<FDomTournamentMember>& Players()const{return SearchRows;}
 const FString& Message()const{return Error;}
 bool MoreNotifications()const{return bMore;}int32 NotificationOffset()const{return NoticeOffset;}
 UPROPERTY(BlueprintAssignable) FDomTournamentOperationsChanged OnOperationsChanged;
#if WITH_DEV_AUTOMATION_TESTS
 void InstallAccountForTest(UDominonlineAccountSubsystem* A);
#endif
private:
 UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Request;FDomTournamentOperations Snapshot;
 TArray<FDomTournamentNotification> Notices;TArray<FDomTournamentMember> SearchRows;
 FString Owner,Selected,Error,PendingBody;EDominonlineAccountRequest PendingKind=EDominonlineAccountRequest::TournamentTeamCreate;
 uint64 Generation=0;int32 Unread=0,NoticeOffset=0;bool bBusy=false,bMore=false,bBlocked=false,bRefreshPending=false,bRefreshTournament=false;
 bool CanRequest()const;void Cancel();void Changed(const FString& Text=FString());
 void Send(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
 FString IntentPath()const;bool SaveIntent()const;bool LoadIntent();
 UFUNCTION()void HandleAccount(EDominonlineAuthState State);
 UFUNCTION() void HandleProfileRefreshed();
};
