#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DominoMenuLayerGuard.h"
#include "DominoAdminSubsystem.h"
#include "DominoAdminPanelWidget.generated.h"

class UBorder;
class UEditableTextBox;
class UHorizontalBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UWrapBox;

/** One action string per button, including rebuilt rows. */
UCLASS()
class DOMINONLINE_API UDominoAdminActionButton : public UButton
{
    GENERATED_BODY()
public:
    void Configure(class UDominoAdminPanelWidget* InOwner, const FString& InAction);
    const FString& GetAction() const { return Action; }
private:
    UPROPERTY(Transient) TObjectPtr<class UDominoAdminPanelWidget> ActionOwner;
    FString Action;
    UFUNCTION() void Click();
};

/**
 * In-game admin / GM panel: dashboard, players (search, card, GM actions),
 * announcements, reports and settings. Every write asks for confirmation first;
 * the server re-checks the admin role on every call. Paged, never scrolls.
 */
UCLASS()
class DOMINONLINE_API UDominoAdminPanelWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Configure(UDominoAdminSubsystem* InAdmin);
    void ShowSection(UDominoAdminSubsystem::ESection InSection);
    void Act(const FString& Action);
#if WITH_DEV_AUTOMATION_TESTS
    UDominoAdminSubsystem::ESection GetSectionForTest() const { return Section; }
    bool HasActionForTest(const FString& Action) const;
    bool ClickActionForTest(const FString& Action);
    void SetInputForTest(FName Name, const FString& Value);
    bool IsConfirmOpenForTest() const;
    FString GetConfirmTextForTest() const;
    FString GetAllTextForTest() const;
    FString GetStatusForTest() const;
    /** Desired height of the panel content and the height the design leaves for it. */
    void GetFitForTest(float& Desired, float& Available) const;
    void SetPortraitForTest(bool bInPortrait);
#endif
protected:
    TSharedRef<SWidget> RebuildWidget() override;
    void NativeConstruct() override;
    void NativeDestruct() override;
    void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
    FDominoMenuLayerGuard MenuLayerGuard;
    UPROPERTY(Transient) TObjectPtr<UDominoAdminSubsystem> Admin;
    UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
    UPROPERTY(Transient) TObjectPtr<UBorder> LayoutPanel;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Body;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;
    UPROPERTY(Transient) TObjectPtr<UBorder> ConfirmLayer;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ConfirmText;
    UPROPERTY(Transient) TMap<FName, TObjectPtr<UEditableTextBox>> Inputs;
    TArray<UButton*> TabButtons; // owned by the widget tree
    TFunction<void()> PendingConfirm;
    UDominoAdminSubsystem::ESection Section = UDominoAdminSubsystem::ESection::Dashboard;
    int32 PlayerTab = 0;
    int32 PageA = 0, PageB = 0;
    FString AnnouncementStyle = TEXT("info");
    int32 AnnouncementHours = 24;
    FString SelectedReport;
    bool bPortrait = false;
    FIntPoint LastViewport = FIntPoint::ZeroValue;
    FDelegateHandle AdminHandle;

    void Build();
    void Rebuild();
    void Close();
    void LoadSection();
    void Ask(const FString& Question, TFunction<void()> OnConfirm);
    FString InputText(FName Name) const;
    int64 InputNumber(FName Name) const;

    // Builders
    UTextBlock* Label(const FString& Text, int32 Size, const FLinearColor& Color, bool bServerText = false);
    UDominoAdminActionButton* MakeAction(const FString& Caption, const FString& Action, int32 Kind = 1, bool bServerCaption = false);
    UWidget* Touch(UWidget* Content, float Width = 0.f);
    UWidget* Field(FName Name, float Width = 0.f);
    UDominoAdminActionButton* MakeRow(const FString& Title, const FString& Detail, const FString& Action, const FString& Chip = FString(), bool bChipGold = false);
    UHorizontalBox* MiniPager(const TCHAR* Prefix, int32& Page, int32 Items, int32 PerPage);
    void Columns(UVerticalBox*& Left, UVerticalBox*& Right);
    UHorizontalBox* ButtonRow(const TArray<UWidget*>& Buttons);
    void BuildDashboard();
    void BuildPlayers();
    void BuildPlayerCard();
    void BuildAnnouncements();
    void BuildReports();
    void BuildSettings();
};
