#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominonlineRewardTypes.h"
#include "DominonlineRewardWidget.generated.h"
class UDominonlineRewardSubsystem;
class UTextBlock;
class UButton;
class UProgressBar;
class UHorizontalBox;
class UBorder;
class USizeBox;
UCLASS()
class DOMINONLINE_API UDominonlineRewardWidget : public UUserWidget
{
 GENERATED_BODY()
public:
#if WITH_DEV_AUTOMATION_TESTS
 FString SummaryForTest() const;
 FString LevelUpForTest() const;
 bool AdEnabledForTest() const;
 FString PreviewProgressForTest() const;
 FString XPRewardCardForTest() const;
 FString CoinRewardCardForTest() const;
 bool RewardCardsVisibleForTest() const;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
 bool IsPreviewModeForTest() const { return bPreviewMode; }
#endif
#endif
#if WITH_EDITOR && !UE_BUILD_SHIPPING
 void PresentPreview(const FDominonlineRewardPreviewData& Data);
#endif
protected:
 virtual TSharedRef<SWidget> RebuildWidget() override;
 virtual void NativeConstruct() override;
 virtual void NativeDestruct() override;
 virtual void NativeTick(const FGeometry& MyGeometry,float InDeltaTime) override;
 virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override;
 void UpdateResponsiveLayout(FIntPoint Viewport);
private:
 friend struct FDominoNoScrollAccessor;
 UPROPERTY(Transient) TObjectPtr<UDominonlineRewardSubsystem> Rewards;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Summary;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> ResultHeading;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> LevelUp;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Message;
 UPROPERTY(Transient) TObjectPtr<UButton> Normal;
 UPROPERTY(Transient) TObjectPtr<UButton> Ad;
 UPROPERTY(Transient) TObjectPtr<UButton> Retry;
 UPROPERTY(Transient) TObjectPtr<UButton> Back;
 UPROPERTY(Transient) TObjectPtr<UButton> PreviewReset;
 UPROPERTY(Transient) TObjectPtr<UButton> PreviewReplay;
 UPROPERTY(Transient) TObjectPtr<UWidget> TrophyMotif;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> PreviewMarker;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> PreviewOutcome;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> PreviewScore;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> PreviewXPReward;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> PreviewCoinReward;
 UPROPERTY(Transient) TObjectPtr<UHorizontalBox> PreviewRewardCards;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> PreviewProgressText;
 UPROPERTY(Transient) TObjectPtr<UProgressBar> PreviewProgressBar;
 UPROPERTY(Transient) TObjectPtr<USizeBox> PreviewProgressSize;
 UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
 UPROPERTY(Transient) TObjectPtr<UBorder> ResultFrame;
 FIntPoint LastLayoutViewport = FIntPoint::ZeroValue;
 FString AnimatedEvent;
 int64 AnimatedCoins=-1;
 bool bPortraitLayout = false;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
 FDominonlineRewardPreviewData PreviewData;
 float PreviewElapsed=0.f;
 bool bPreviewMode=false;
 void UpdatePreviewAnimation();
#endif
 void Build();
 UFUNCTION() void Refresh(EDominonlineRewardState State);
 UFUNCTION() void ClaimNormal();
 UFUNCTION() void ClaimAd();
 UFUNCTION() void RetryRequest();
 UFUNCTION() void Close();
#if WITH_EDITOR && !UE_BUILD_SHIPPING
 UFUNCTION() void ResetPreview();
 UFUNCTION() void ReplayPreviewAnimation();
#endif
};
