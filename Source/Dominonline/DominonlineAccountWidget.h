#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Types/SlateEnums.h"
#include "Engine/TimerHandle.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineAccountWidget.generated.h"
class UDominonlineAccountSubsystem;
class UEditableTextBox;
class UTextBlock;
class UVerticalBox;
class UHorizontalBox;
class UBorder;
class UButton;
class UProgressBar;
class UDominonlineInventorySubsystem;
class UScrollBox;
class USizeBox;
class UOverlay;
class UWrapBox;
class FViewport;
struct FPlatformRect;
DECLARE_MULTICAST_DELEGATE(FDominonlineMenuSettingsRequest);

UCLASS()
class DOMINONLINE_API UDominonlineAccountWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    bool IsBlockingModalActive() const;
    float GetProfileBottomInDesign(const FVector2D& DesignSize) const;
    void OpenCosmeticsFromMenu();
    void OpenTournamentsFromMenu();
    void OpenProfileFromMenu();
    void SetMenuSummaryVisible(bool bVisible);
    bool HasMenuSettingsShortcut() const { return ProfileSettingsShortcut != nullptr; }
    FDominonlineMenuSettingsRequest OnSettingsRequested;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
private:
 friend struct FDominoNoScrollAccessor;
    UPROPERTY(Transient) TObjectPtr<UWrapBox> AuthColumns;
    UPROPERTY(Transient) TObjectPtr<USizeBox> AuthFieldsColumn;
    UPROPERTY(Transient) TObjectPtr<USizeBox> AuthActionsColumn;
    UPROPERTY(Transient) TObjectPtr<UWrapBox> UtilityColumns;
    UPROPERTY(Transient) TObjectPtr<USizeBox> UtilitySummaryColumn;
    UPROPERTY(Transient) TObjectPtr<USizeBox> UtilityActionsColumn;
    UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
    UPROPERTY(Transient) TObjectPtr<UDominonlineInventorySubsystem> Inventory;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ProfileDisplayName;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> Username;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> DisplayName;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> Email;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> Password;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> Confirmation;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> UsernameRow;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> DisplayNameRow;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> ConfirmationRow;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Form;
    UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Tabs;
    UPROPERTY(Transient) TObjectPtr<UButton> LoginTabButton;
    UPROPERTY(Transient) TObjectPtr<UButton> RegisterTabButton;
    UPROPERTY(Transient) TObjectPtr<UBorder> Gate;
    UPROPERTY(Transient) TObjectPtr<UBorder> ProfileBar;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SubmitLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ProfileLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ProfileLevelCompact;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ProfileBalance;
    UPROPERTY(Transient) TObjectPtr<UButton> Submit;
    UPROPERTY(Transient) TObjectPtr<UButton> GoogleSignIn;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> GoogleSignInLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> GoogleSeparator;
    UPROPERTY(Transient) TObjectPtr<UButton> GuestSignIn;
    UPROPERTY(Transient) TObjectPtr<UButton> GuestExit;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> GuestFeedback;
    UPROPERTY(Transient) TObjectPtr<UButton> Retry;
    UPROPERTY(Transient) TObjectPtr<UButton> Cancel;
    UPROPERTY(Transient) TObjectPtr<UProgressBar> XPBar;
    UPROPERTY(Transient) TObjectPtr<UButton> AdminEntry;
    UPROPERTY(Transient) TObjectPtr<UBorder> UtilityGate;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> UtilityTitle;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> UtilityMessage;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> AdminPlaceholders;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> PasswordForm;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> NewPassword;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> NewConfirmation;
    UPROPERTY(Transient) TObjectPtr<UButton> PasswordSubmit;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> DeleteForm;
    UPROPERTY(Transient) TObjectPtr<UButton> DeleteSubmit;
    UPROPERTY(Transient) TObjectPtr<UScrollBox> AuthScroll;
    UPROPERTY(Transient) TObjectPtr<UScrollBox> UtilityScroll;
    UPROPERTY(Transient) TObjectPtr<USizeBox> AuthCardFrame;
    UPROPERTY(Transient) TObjectPtr<USizeBox> UtilityCardFrame;
    UPROPERTY(Transient) TObjectPtr<USizeBox> AuthDesignFrame;
    UPROPERTY(Transient) TObjectPtr<USizeBox> UtilityDesignFrame;
    UPROPERTY(Transient) TObjectPtr<USizeBox> ProfileFrame;
    UPROPERTY(Transient) TObjectPtr<USizeBox> ProfileDesignFrame;
    UPROPERTY(Transient) TObjectPtr<USizeBox> ProfileIdentityFrame;
    UPROPERTY(Transient) TObjectPtr<USizeBox> ProfileSettingsFrame;
    UPROPERTY(Transient) TObjectPtr<USizeBox> ProfileBalanceFrame;
    UPROPERTY(Transient) TObjectPtr<UOverlay> LayoutLayers;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ProfileWelcomeLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ProfileContextLabel;
    UPROPERTY(Transient) TObjectPtr<UButton> UtilityBackAction;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> ProfileActions;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> ProfileUtilityContent;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ProfileUtilityLabel;
    UPROPERTY(Transient) TObjectPtr<UButton> ProfileUtilityAdminEntry;
    UPROPERTY(Transient) TObjectPtr<UButton> ProfileMenuEntry;
    UPROPERTY(Transient) TObjectPtr<UButton> ProfileSettingsShortcut;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> OtpForm;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> OtpInstructions;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> OtpCode;
    UPROPERTY(Transient) TObjectPtr<UButton> OtpSubmit;
    UPROPERTY(Transient) TObjectPtr<UButton> OtpResend;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> OtpResendLabel;
    UPROPERTY(Transient) TObjectPtr<UButton> OtpBack;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> PasswordVisibilityLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ConfirmationVisibilityLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> NewPasswordVisibilityLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> NewConfirmationVisibilityLabel;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> RenameForm;
    UPROPERTY(Transient) TObjectPtr<UEditableTextBox> RenameName;
    UPROPERTY(Transient) TObjectPtr<UButton> RenameSave;
    UPROPERTY(Transient) TObjectPtr<UButton> ForgotPassword;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> PasswordRow;
    bool bRecoverScreen = false;
    UFUNCTION() void HandleRenameSave();
    UFUNCTION() void HandleForgotPassword();
    bool bAdminScreen = false;
    bool bPasswordScreen = false;
    bool bDeleteScreen = false;
    bool bProfileScreen = false;
    bool bMenuSummaryVisible = true;
    bool bPortraitLayout = false;
    bool bKeyboardVisible = false;
    bool bUpdatingOtpText = false;
    float KeyboardInset = 0.f;
    float XPProgressCurrent = 0.f;
    float XPProgressTarget = 0.f;
    FVector2D LayoutViewportSize = FVector2D::ZeroVector;
    FVector2D LayoutSafeSize = FVector2D::ZeroVector;
    int32 KeyboardLeft = 0, KeyboardTop = 0, KeyboardRight = 0, KeyboardBottom = 0;
    FDelegateHandle KeyboardShownHandle;
    FDelegateHandle KeyboardHiddenHandle;
    FDelegateHandle ViewportResizeHandle;
    FTimerHandle ResendUiTimer;
    bool bRegister = false;
    bool bGuestAttempted = false;
    void Build();
    UFUNCTION() void Refresh();
    void UpdateResponsiveLayout(FVector2D LayoutSize = FVector2D::ZeroVector);
    void HandleViewportResize(FViewport* Viewport, uint32);
    void HandleKeyboardShown(FPlatformRect Rect);
    void HandleKeyboardHidden();
    void ScrollFocusedInputIntoView();
    void RefreshResendLabel();
    void ResetPasswordVisibility();
    UFUNCTION() void HandleState(EDominonlineAuthState NewState);
    UFUNCTION() void HandleInventoryChanged();
    UFUNCTION() void HandleCosmetics();
    UFUNCTION() void HandleTournaments();
    UFUNCTION() void HandleAdminTournaments();
    UFUNCTION() void HandleAdminDashboard();
    UFUNCTION() void HandleAdminPlayers();
    UFUNCTION() void HandleAdminAnnouncements();
    UFUNCTION() void HandleAdminReports();
    UFUNCTION() void HandleAdminSettings();
    void OpenAdminSection(uint8 Section);
    UFUNCTION() void ShowLogin();
    UFUNCTION() void ShowRegister();
    UFUNCTION() void HandleSubmit();
    UFUNCTION() void HandleGoogleSignIn();
    UFUNCTION() void HandleGuestSignIn();
    UFUNCTION() void HandleGuestPressed();
    UFUNCTION() void HandleGuestReleased();
    UFUNCTION() void HandleGuestExit();
    UFUNCTION() void HandleLogout();
    UFUNCTION() void HandleRetry();
    UFUNCTION() void HandleAdminEntry();
    UFUNCTION() void HandlePasswordSettings();
    UFUNCTION() void HandleDeleteSettings();
    UFUNCTION() void HandleDeleteSubmit();
    UFUNCTION() void HandlePasswordSubmit();
    UFUNCTION() void HandleUtilityBack();
    UFUNCTION() void HandleProfileMenu();
    UFUNCTION() void HandleProfileSettings();
    UFUNCTION() void HandleOtpSubmit();
    UFUNCTION() void HandleOtpResend();
    UFUNCTION() void HandleOtpBack();
    UFUNCTION() void HandleOtpChanged(const FText& Text);
    UFUNCTION() void HandleOtpCommitted(const FText& Text, ETextCommit::Type Method);
    UFUNCTION() void TogglePasswordVisibility();
    UFUNCTION() void ToggleConfirmationVisibility();
    UFUNCTION() void ToggleNewPasswordVisibility();
    UFUNCTION() void ToggleNewConfirmationVisibility();
#if WITH_DEV_AUTOMATION_TESTS
public:
    friend struct FDominoAutonomousPerfectionAccessor;
    void ClickGuestForTest();
    void ExitGuestForTest();
    bool IsGuestExitVisibleForTest() const;
    bool IsGuestFeedbackVisibleForTest() const;
    FString GetGuestFeedbackForTest() const;
    void ShowProfileForTest();
    bool IsProfileScreenVisibleForTest() const;
    FString GetCompactProfileNameForTest() const;
    FString GetCompactLevelForTest() const;
    FString GetCompactCoinForTest() const;
    void SetFormForTest(bool bRegistration) { bOtpPreviewForTest = false; bRegister = bRegistration; Refresh(); }
    void FillLoginForTest(const FString& InEmail, const FString& InPassword);
    void SubmitForTest() { HandleSubmit(); }
    bool IsAdminEntryVisibleForTest() const;
    bool IsAdminScreenVisibleForTest() const;
    bool ArePasswordFieldsEmptyForTest() const;
    void OpenAdminForTest() { HandleAdminEntry(); }
    void OpenPasswordForTest() { HandlePasswordSettings(); }
    void CloseUtilityForTest() { HandleUtilityBack(); }
    void ChangePasswordForTest(const FString& PasswordValue, const FString& ConfirmationValue);
    void ShowOtpForTest() { bOtpPreviewForTest = true; Refresh(); }
    bool IsOtpScreenVisibleForTest() const;
    void FillOtpForTest(const FString& Code);
    void ApplyKeyboardForTest(const FPlatformRect& Rect, bool bVisible);
    float GetKeyboardInsetForTest() const { return KeyboardInset; }
    UScrollBox* GetAuthScrollForTest() const { return AuthScroll; }
    UScrollBox* GetUtilityScrollForTest() const { return UtilityScroll; }
    UEditableTextBox* GetEmailFieldForTest() const { return Email; }
    UEditableTextBox* GetConfirmationFieldForTest() const { return Confirmation; }
    bool IsGoogleSignInVisibleForTest() const;
    bool IsGoogleSignInEnabledForTest() const;
    void GoogleSignInForTest() { HandleGoogleSignIn(); }
private:
    bool bOtpPreviewForTest = false;
#endif
};
