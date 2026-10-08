#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominonlineRewardTypes.h"
#include "DominonlineRewardWidget.generated.h"
class UDominonlineRewardSubsystem;
class UTextBlock;
class UButton;
UCLASS()
class DOMINONLINE_API UDominonlineRewardWidget : public UUserWidget
{
 GENERATED_BODY()
public:
#if WITH_DEV_AUTOMATION_TESTS
 FString SummaryForTest() const;
 FString LevelUpForTest() const;
 bool AdEnabledForTest() const;
#endif
protected:
 virtual TSharedRef<SWidget> RebuildWidget() override;
 virtual void NativeConstruct() override;
 virtual void NativeDestruct() override;
private:
 UPROPERTY(Transient) TObjectPtr<UDominonlineRewardSubsystem> Rewards;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Summary;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> LevelUp;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Message;
 UPROPERTY(Transient) TObjectPtr<UButton> Normal;
 UPROPERTY(Transient) TObjectPtr<UButton> Ad;
 UPROPERTY(Transient) TObjectPtr<UButton> Retry;
 void Build();
 UFUNCTION() void Refresh(EDominonlineRewardState State);
 UFUNCTION() void ClaimNormal();
 UFUNCTION() void ClaimAd();
 UFUNCTION() void RetryRequest();
 UFUNCTION() void Close();
};
