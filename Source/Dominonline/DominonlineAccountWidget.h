#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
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

UCLASS()
class DOMINONLINE_API UDominonlineAccountWidget : public UUserWidget
{
    GENERATED_BODY()
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
private:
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
    UPROPERTY(Transient) TObjectPtr<UBorder> Gate;
    UPROPERTY(Transient) TObjectPtr<UBorder> ProfileBar;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SubmitLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> ProfileLabel;
    UPROPERTY(Transient) TObjectPtr<UButton> Submit;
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
    bool bAdminScreen = false;
    bool bPasswordScreen = false;
    bool bRegister = false;
    void Build();
    void Refresh();
    UFUNCTION() void HandleState(EDominonlineAuthState NewState);
    UFUNCTION() void HandleInventoryChanged();
    UFUNCTION() void HandleCosmetics();
    UFUNCTION() void HandleTournaments();
    UFUNCTION() void HandleAdminTournaments();
    UFUNCTION() void ShowLogin();
    UFUNCTION() void ShowRegister();
    UFUNCTION() void HandleSubmit();
    UFUNCTION() void HandleLogout();
    UFUNCTION() void HandleRetry();
    UFUNCTION() void HandleAdminEntry();
    UFUNCTION() void HandlePasswordSettings();
    UFUNCTION() void HandlePasswordSubmit();
    UFUNCTION() void HandleUtilityBack();
#if WITH_DEV_AUTOMATION_TESTS
public:
    void SetFormForTest(bool bRegistration) { bRegister = bRegistration; Refresh(); }
    void FillLoginForTest(const FString& InEmail, const FString& InPassword);
    void SubmitForTest() { HandleSubmit(); }
    bool IsAdminEntryVisibleForTest() const;
    bool IsAdminScreenVisibleForTest() const;
    bool ArePasswordFieldsEmptyForTest() const;
    void OpenAdminForTest() { HandleAdminEntry(); }
    void OpenPasswordForTest() { HandlePasswordSettings(); }
    void CloseUtilityForTest() { HandleUtilityBack(); }
    void ChangePasswordForTest(const FString& PasswordValue, const FString& ConfirmationValue);
#endif
};
