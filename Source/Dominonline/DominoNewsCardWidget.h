#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominoNewsCardWidget.generated.h"

class UButton;
class UBorder;
class UTextBlock;
class UDominoNewsSubsystem;
class UDominoGlassBorder;

/**
 * Main-menu card: the active global announcement (also for guests; tap = full
 * text, several rotate) and the player's inbox with an unread badge. Collapses
 * itself when there is nothing to show, so the menu layout stays unchanged.
 */
UCLASS()
class DOMINONLINE_API UDominoNewsCardWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    /** True when the card has something to show at this orientation. */
    bool HasContent(bool bPortrait) const;
    void SetCompact(bool bInCompact);
#if WITH_DEV_AUTOMATION_TESTS
    FString GetTitleForTest() const;
    FString GetBadgeForTest() const;
    bool IsInboxButtonVisibleForTest() const;
    void ClickAnnouncementForTest() { HandleAnnouncementClicked(); }
    void ClickInboxForTest() { HandleInboxClicked(); }
#endif
protected:
    TSharedRef<SWidget> RebuildWidget() override;
    void NativeConstruct() override;
    void NativeDestruct() override;
    void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
private:
    UPROPERTY(Transient) TObjectPtr<UDominoNewsSubsystem> News;
    UPROPERTY(Transient) TObjectPtr<UDominoGlassBorder> Card;
    UPROPERTY(Transient) TObjectPtr<UButton> AnnouncementButton;
    UPROPERTY(Transient) TObjectPtr<UBorder> StyleChip;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> StyleChipText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> CounterText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> BodyText;
    UPROPERTY(Transient) TObjectPtr<UButton> InboxButton;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> InboxLabel;
    UPROPERTY(Transient) TObjectPtr<UBorder> BadgeChip;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> BadgeText;
    FDelegateHandle NewsHandle;
    int32 Current = 0;
    float RotateTimer = 0.f;
    bool bCompact = false;
    void Build();
    void Refresh();
    UFUNCTION() void HandleAnnouncementClicked();
    UFUNCTION() void HandleInboxClicked();
};
