#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "DominoMenuLayerGuard.h"
#include "DominonlineSocialWidget.generated.h"

class UHorizontalBox;
class UBorder;
class UScrollBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UDominonlineSocialSubsystem;
class UDominonlineSocialWidget;
class UDominonlineSocialInviteWidget;

/** One action/payload binding per native UMG button, including dynamic rows. */
UCLASS()
class DOMINONLINE_API UDominonlineSocialActionButton : public UButton
{
    GENERATED_BODY()
public:
    void Configure(UUserWidget* InOwner, const FString& InAction, const FString& InPayload = FString());
    const FString& GetPayload() const { return Payload; }
private:
 friend struct FDominoNoScrollAccessor;
    UPROPERTY(Transient) TObjectPtr<UUserWidget> ActionOwner;
    FString Action;
    FString Payload;
    UFUNCTION() void Click();
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FDominoSocialWidgetTestAccessor;
#endif
};

/** Account-only friends and requests sheet. The subsystem owns mounting. */
UCLASS()
class DOMINONLINE_API UDominonlineSocialWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Configure(UDominonlineSocialSubsystem* InSocial);
    void Act(const FString& Action, const FString& Payload = FString());
protected:
    TSharedRef<SWidget> RebuildWidget() override;
    void NativeConstruct() override;
    void NativeDestruct() override;
    void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
 friend struct FDominoNoScrollAccessor;
 UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Pager;
 UPROPERTY(Transient) TObjectPtr<UButton> PagePrev;
 UPROPERTY(Transient) TObjectPtr<UButton> PageNext;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> PageLabel;
 int32 PageIndex=0, PageItems=0;
    int32 ItemsPerPage() const;
 UFUNCTION() void PreviousPage();
 UFUNCTION() void NextPage();
    FDominoMenuLayerGuard MenuLayerGuard;
    TWeakPtr<SWidget> PreviousFocus;
    UPROPERTY(Transient) TObjectPtr<UDominonlineSocialSubsystem> Social;
    UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
    UPROPERTY(Transient) TObjectPtr<UBorder> LayoutPanel;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Rows;
    UPROPERTY(Transient) TObjectPtr<UScrollBox> Scroll;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> NameInput;
    UPROPERTY(Transient) TObjectPtr<UDominonlineSocialActionButton> AddButton;
    UPROPERTY(Transient) TObjectPtr<UDominonlineSocialActionButton> FriendsTab;
    UPROPERTY(Transient) TObjectPtr<UDominonlineSocialActionButton> RequestsTab;
    UPROPERTY(Transient) TObjectPtr<UDominonlineSocialActionButton> BlockedTab;
    UPROPERTY(Transient) TObjectPtr<UDominonlineSocialActionButton> NewspaperTab;
    UPROPERTY(Transient) TObjectPtr<UDominonlineSocialActionButton> TablesTab;
    /** "Bizim stol" name field, re-added to the rows on the Tables tab. */
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> TableNameInput;
    UPROPERTY(Transient) TObjectPtr<UBorder> SafetyOverlay;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> SafetyBody;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> BringFriendHint;
    int64 MyPlayerNumber() const;
    /** "Sənin ID-n: 1234 5678" + copy button; collapsed until the profile has a number. */
    UPROPERTY(Transient) TObjectPtr<UWidget> MyIdRow;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> MyIdText;
    FString SafetyTargetUserId;
    FString SafetyTargetName;
    int32 AnimatedTab=-1;
    bool bRequests = false;
    bool bBlocked = false;
    /** Weekly friend newspaper tab ("Qəzet"). */
    bool bNewspaper = false;
    /** "Bizim stol" tab: named permanent friend tables. */
    bool bTables = false;
    /** Which friend each table's "Seat" button offers (index into the candidates). */
    TMap<FString, int32> SeatPick;
    FString PendingLeaveTable;
    void BuildTables(int32 PerPage, int32& Count, bool bBusy);
    bool bReportReasonStep = false;
    bool bPortrait = false;
    bool bLastCanInvite = false;
    FIntPoint LastViewport = FIntPoint::ZeroValue;
    void Build();
    void UpdateResponsiveLayout(FIntPoint Viewport);
    void RefreshSafetyOverlay();
    void CloseSafetyOverlay();
    void Close();
    UFUNCTION() void Refresh();
    UFUNCTION() void NameChanged(const FText& Text);
    UFUNCTION() void NameCommitted(const FText& Text, ETextCommit::Type Commit);
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FDominoSocialWidgetTestAccessor;
#endif
};

/** A non-modal, safe-area top banner; the subsystem controls menu/lobby scope. */
UCLASS()
class DOMINONLINE_API UDominonlineSocialInviteWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Configure(UDominonlineSocialSubsystem* InSocial);
    void Act(const FString& Action, const FString& Payload = FString());
protected:
    TSharedRef<SWidget> RebuildWidget() override;
    void NativeConstruct() override;
    void NativeDestruct() override;
    void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
private:
    UPROPERTY(Transient) TObjectPtr<UDominonlineSocialSubsystem> Social;
    UPROPERTY(Transient) TObjectPtr<UBorder> Banner;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Caption;
    UPROPERTY(Transient) TObjectPtr<UDominonlineSocialActionButton> JoinButton;
    FString CurrentInvite;
    FString AnimatedInvite;
    float ExpirySeconds = 0.f;
    void Build();
    UFUNCTION() void Refresh();
};
