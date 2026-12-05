#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominoMenuLayerGuard.h"
#include "DominoInboxWidget.generated.h"

class UBorder;
class UButton;
class UHorizontalBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UDominoNewsSubsystem;

/** Player inbox (admin messages and automatic "Admin sənə 500 coin verdi." notes) and the full text of
 *  active announcements. Server text is shown as plain text only. Paged, never scrolls. */
UCLASS()
class DOMINONLINE_API UDominoInboxWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void RefreshFromNews();
    void ShowAnnouncements(bool bInAnnouncements);
    void Act(const FString& Action);
#if WITH_DEV_AUTOMATION_TESTS
    int32 GetVisibleRowCountForTest() const;
    bool IsShowingAnnouncementsForTest() const { return bAnnouncements; }
    FString GetBodyTextForTest() const;
#endif
protected:
    TSharedRef<SWidget> RebuildWidget() override;
    void NativeConstruct() override;
    void NativeDestruct() override;
    void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
    FDominoMenuLayerGuard MenuLayerGuard;
    UPROPERTY(Transient) TObjectPtr<UDominoNewsSubsystem> News;
    UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
    UPROPERTY(Transient) TObjectPtr<UBorder> LayoutPanel;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Body;
    UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Tabs;
    TArray<UButton*> TabButtons; // owned by the widget tree
    UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Pager;
    UPROPERTY(Transient) TObjectPtr<UButton> PagePrev;
    UPROPERTY(Transient) TObjectPtr<UButton> PageNext;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> PageLabel;
    bool bAnnouncements = false;
    bool bPortrait = false;
    int32 PageIndex = 0;
    FIntPoint LastViewport = FIntPoint::ZeroValue;
    FDelegateHandle NewsHandle;
    void Build();
    void Rebuild();
    UFUNCTION() void Close();
    UTextBlock* Label(const FString& Text, int32 Size, const FLinearColor& Color, bool bServerText);
    UFUNCTION() void PreviousPage();
    UFUNCTION() void NextPage();
    UFUNCTION() void ShowMessagesTab();
    UFUNCTION() void ShowAnnouncementsTab();
};
