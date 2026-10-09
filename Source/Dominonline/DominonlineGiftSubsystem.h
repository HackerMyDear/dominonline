#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineAccountServices.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineGiftTypes.h"
#include "DominonlineGiftSubsystem.generated.h"
class UDominonlineAccountSubsystem;
class UDominonlineInventorySubsystem;
UENUM(BlueprintType)
enum class EDominonlineGiftState:uint8 { Idle,Loading,LookingUp,Sending,Ready,Success,Error };
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDominonlineGiftChanged);
UCLASS()
class DOMINONLINE_API UDominonlineGiftSubsystem:public UGameInstanceSubsystem
{
 GENERATED_BODY()
public:
 void Initialize(FSubsystemCollectionBase& Collection) override;
 void Deinitialize() override;
 UFUNCTION(BlueprintCallable) void Lookup(const FString& Username);
 UFUNCTION(BlueprintCallable) void SendGift(const FString& ItemKey,const FString& RecipientId,const FString& Message);
 UFUNCTION(BlueprintCallable) void RefreshHistory();
 UFUNCTION(BlueprintCallable) void MarkRead(const FString& GiftId);
 UFUNCTION(BlueprintCallable) void RetryPending();
 UFUNCTION(BlueprintPure) bool IsBusy() const{return State==EDominonlineGiftState::Loading||State==EDominonlineGiftState::LookingUp||State==EDominonlineGiftState::Sending;}
 UFUNCTION(BlueprintPure) bool CanGift(const FString& ItemKey) const;
 UFUNCTION(BlueprintPure) bool HasPendingGift() const{return !Pending.Reference.IsEmpty()||bIntentBlocked;}
 UFUNCTION(BlueprintPure) FString GetUserMessage() const{return UserMessage;}
 UFUNCTION(BlueprintPure) EDominonlineGiftState GetGiftState() const{return State;}
 UFUNCTION(BlueprintPure) int64 GetUnreadCount() const{return Unread;}
 const TArray<FDominonlineGiftRecipient>& GetRecipients() const{return Recipients;}
 const TArray<FDominonlineGiftHistoryRow>& GetHistory() const{return History;}
 const FDominonlineGiftReceipt& GetReceipt() const{return Receipt;}
 UPROPERTY(BlueprintAssignable) FDominonlineGiftChanged OnGiftChanged;
#if WITH_DEV_AUTOMATION_TESTS
 void InstallForTest(UDominonlineAccountSubsystem* InAccount,UDominonlineInventorySubsystem* InInventory,TSharedRef<IDominonlineGiftIntentStore> InStore);
 const FDominonlineGiftIntent& PendingForTest() const{return Pending;}
#endif
private:
 UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
 UPROPERTY(Transient) TObjectPtr<UDominonlineInventorySubsystem> Inventory;
 TSharedPtr<IDominonlineGiftIntentStore> Store;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Request;
 TArray<FDominonlineGiftRecipient> Recipients;
 TArray<FDominonlineGiftHistoryRow> History;
 FDominonlineGiftIntent Pending;
 FDominonlineGiftReceipt Receipt;
 FString LoadedOwner,UserMessage;
 int64 Unread=0;uint64 Generation=0;bool bIntentBlocked=false;
 EDominonlineGiftState State=EDominonlineGiftState::Idle;
 void Cancel();
 void SetState(EDominonlineGiftState Value,const FString& Message=FString());
 bool CanRequest() const;
 void LoadPending();
 void SubmitPending();
 UFUNCTION() void HandleAccount(EDominonlineAuthState AuthState);
 UFUNCTION() void HandleInventory();
};
