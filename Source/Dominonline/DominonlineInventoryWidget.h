#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DominonlineInventoryWidget.generated.h"
class UDominonlineInventorySubsystem;
class UTextBlock;
class UVerticalBox;
UCLASS()
class DOMINONLINE_API UDominonlineCosmeticActionButton : public UButton
{
 GENERATED_BODY()
public:
 void Configure(UDominonlineInventorySubsystem* InInventory,const FString& InKey,const FString& InCategory,int32 InAction);
private:
 UPROPERTY(Transient) TObjectPtr<UDominonlineInventorySubsystem> Inventory;
 FString Key,Category;int32 Action=0;
 UFUNCTION() void HandleAction();
};
UCLASS()
class DOMINONLINE_API UDominonlineInventoryWidget : public UUserWidget
{
 GENERATED_BODY()
protected:
 TSharedRef<SWidget> RebuildWidget() override;
 void NativeConstruct() override;
 void NativeDestruct() override;
private:
 UPROPERTY(Transient) TObjectPtr<UDominonlineInventorySubsystem> Inventory;
 UPROPERTY(Transient) TObjectPtr<UVerticalBox> Cards;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Balance;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Preview;
 FString Filter=TEXT("name_style");
 void Build();
 UFUNCTION() void Refresh();
 UFUNCTION() void Close();
 UFUNCTION() void Retry();
 UFUNCTION() void Names();
 UFUNCTION() void Tables();
 UFUNCTION() void Drinks();
 UFUNCTION() void Snacks();
 UFUNCTION() void Special();
#if WITH_DEV_AUTOMATION_TESTS
public:
 void FilterForTest(const FString& Category){Filter=Category;Refresh();}
 FString PreviewForTest() const;
 int32 CardCountForTest() const;
#endif
};
