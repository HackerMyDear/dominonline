#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineAccountServices.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineInventoryTypes.h"
#include "DominonlineInventorySubsystem.generated.h"
class UDominonlineAccountSubsystem;
class UDominonlineInventoryWidget;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDominonlineInventoryChanged);
UCLASS()
class DOMINONLINE_API UDominonlineInventorySubsystem : public UGameInstanceSubsystem
{
 GENERATED_BODY()
public:
 void Initialize(FSubsystemCollectionBase& Collection) override;
 void Deinitialize() override;
 UFUNCTION(BlueprintCallable) void RefreshInventory();
 UFUNCTION(BlueprintCallable) void Purchase(const FString& ItemKey);
 UFUNCTION(BlueprintCallable) void Equip(const FString& ItemKey,const FString& Category);
 UFUNCTION(BlueprintCallable) void Unequip(const FString& Category);
 UFUNCTION(BlueprintCallable) void Retry();
 UFUNCTION(BlueprintCallable) void ShowCosmetics();
 UFUNCTION(BlueprintCallable) void HideCosmetics();
 UFUNCTION(BlueprintPure) FDominonlineInventorySnapshot GetSnapshot() const {return Snapshot;}
 UFUNCTION(BlueprintPure) EDominonlineInventoryState GetInventoryState() const {return State;}
 UFUNCTION(BlueprintPure) FDominonlinePurchaseResult GetPurchaseResult() const {return Receipt;}
 UFUNCTION(BlueprintPure) FString GetUserMessage() const {return Message;}
 UFUNCTION(BlueprintPure) bool HasPendingPurchase() const {return !PendingKey.IsEmpty();}
 UFUNCTION(BlueprintPure) bool IsBusy() const {return State==EDominonlineInventoryState::Loading||State==EDominonlineInventoryState::Purchasing||State==EDominonlineInventoryState::Equipping;}
 UFUNCTION(BlueprintPure) bool CanPurchase(const FString& ItemKey) const;
 UFUNCTION(BlueprintPure) bool CanEquip(const FString& ItemKey) const;
 UFUNCTION(BlueprintPure) FDominonlineNameStyle GetEquippedNameStyle() const;
 UFUNCTION(BlueprintPure) FString GetEquippedNameLabel() const;
 UPROPERTY(BlueprintAssignable) FDominonlineInventoryChanged OnInventoryChanged;
 const FDominonlineCosmeticItem* FindItem(const FString& Key) const;
#if WITH_DEV_AUTOMATION_TESTS
 void InstallAccountForTest(UDominonlineAccountSubsystem* InAccount);
 void RecordUiActionForTest(const FString& Action){UiActions.Add(Action);}
 bool HasUiActionForTest(const FString& Action) const{return UiActions.Contains(Action);}
#endif
private:
 UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
 UPROPERTY(Transient) TObjectPtr<UDominonlineInventoryWidget> Presentation;
 FDominonlineInventorySnapshot Snapshot;
 FDominonlinePurchaseResult Receipt;
 EDominonlineInventoryState State=EDominonlineInventoryState::Idle;
 FString Message,PendingKey,PendingReference;
 uint64 Generation=0;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Request;
#if WITH_DEV_AUTOMATION_TESTS
 TSet<FString> UiActions;
#endif
 void Cancel();
 void SetState(EDominonlineInventoryState Value,const FString& Text=FString());
 bool CanRequest() const;
 void Read(EDominonlineAccountRequest Kind,const FString& Body);
 void PublishSeasonCloths() const;
 UFUNCTION() void HandleAccountState(EDominonlineAuthState AuthState);
};
