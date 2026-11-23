#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Widget.h"
#include "DominoMatchEndWidget.generated.h"

class UTextBlock;
class UButton;
class UBorder;
class USizeBox;
class ADominoPlayerController;
class UDominonlineAdsSubsystem;
class SDominoConfetti;

/** A one-shot burst of gold and teal paper for a won match. Presentation only. */
UCLASS()
class DOMINONLINE_API UDominoConfettiWidget : public UWidget
{
    GENERATED_BODY()
public:
    void Burst();
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    TSharedPtr<SDominoConfetti> Slate;
    double BurstAt = -100.0;
};

/** Final match screen: the outcome, the set tally and the way back to play. Presentation only. */
UCLASS()
class DOMINONLINE_API UDominoMatchEndWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    /** ComputerLevel is the ladder level played (0 outside the ladder); UnlockedLevel is what this win opened. */
    void Present(bool bShow, bool bLocalTeamWon, int32 OurSets, int32 TheirSets, int32 OurScore, int32 TheirScore,
        bool bCanRematch, int32 ComputerLevel, int32 UnlockedLevel, ADominoPlayerController* Controller);
    bool IsShown() const { return bShown; }
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
private:
    UPROPERTY(Transient) TObjectPtr<ADominoPlayerController> OwnerController;
    UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
    UPROPERTY(Transient) TObjectPtr<UBorder> Frame;
    UPROPERTY(Transient) TObjectPtr<UWidget> Trophy;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Outcome;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Sets;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Subline;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Kicker;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Progress;
    UPROPERTY(Transient) TObjectPtr<UButton> RematchButton;
    UPROPERTY(Transient) TObjectPtr<UButton> MenuButton;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> RematchCaption;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> MenuCaption;
    UPROPERTY(Transient) TObjectPtr<UDominoConfettiWidget> Confetti;
    UPROPERTY(Transient) TObjectPtr<UBorder> ProgressChip;
    FIntPoint LastLayoutViewport = FIntPoint::ZeroValue;
    bool bPortraitLayout = false;
    bool bShown = false, bWon = false, bLeaving = false;
    double ShownAt = -1.0;
    int32 NextLevel = INDEX_NONE;
    bool bComputerMatch = false;
    static bool IsOfflineComputerMatch(bool bCanRematch, int32 ComputerLevel, bool bStandalone, bool bOnlineOrHosted);
    UDominonlineAdsSubsystem* GetAds() const;
    void UpdateActionAvailability();
    void LeaveMatch(TFunction<void(ADominoPlayerController&)> Action);
#if WITH_DEV_AUTOMATION_TESTS
    friend class FDominoAdsMatchEndWidgetTest;
#endif
    void BuildTree();
    void UpdateResponsiveLayout(FIntPoint Viewport);
    UFUNCTION() void HandleRematch();
    UFUNCTION() void HandleMenu();
};
