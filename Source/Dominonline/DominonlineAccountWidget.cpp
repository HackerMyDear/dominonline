#include "DominonlineAccountWidget.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineNameRenderer.h"
#include "DominonlineAccountSubsystem.h"
#include "DominoPresentationStyle.h"
#include "Engine/GameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
    const FLinearColor Walnut = DominoPresentationStyle::Walnut;
    const FLinearColor Gold = DominoPresentationStyle::AntiqueGold;
    const FLinearColor Ivory = DominoPresentationStyle::Ivory;
}
TSharedRef<SWidget> UDominonlineAccountWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) Build();
    return Super::RebuildWidget();
}
void UDominonlineAccountWidget::NativeConstruct()
{
    Super::NativeConstruct();
    Account = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
    if (Account) Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominonlineAccountWidget::HandleState);
    Inventory=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>():nullptr;
    if(Inventory)Inventory->OnInventoryChanged.AddUniqueDynamic(this,&UDominonlineAccountWidget::HandleInventoryChanged);
    Refresh();
}
void UDominonlineAccountWidget::NativeDestruct()
{
    if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &UDominonlineAccountWidget::HandleState);
    if(Inventory)Inventory->OnInventoryChanged.RemoveDynamic(this,&UDominonlineAccountWidget::HandleInventoryChanged);
    Inventory=nullptr;
    Account = nullptr; Super::NativeDestruct();
}
void UDominonlineAccountWidget::Build()
{
    auto* Root = WidgetTree->ConstructWidget<UOverlay>(); WidgetTree->RootWidget = Root;
    Gate = WidgetTree->ConstructWidget<UBorder>(); Gate->SetBrushColor(Walnut); Gate->SetPadding(FMargin(0));
    auto* GateSlot = Root->AddChildToOverlay(Gate); GateSlot->SetHorizontalAlignment(HAlign_Fill); GateSlot->SetVerticalAlignment(VAlign_Fill);
    auto* Scale = WidgetTree->ConstructWidget<UScaleBox>(); Scale->SetStretch(EStretch::ScaleToFit); Gate->SetContent(Scale);
    auto* Design = WidgetTree->ConstructWidget<USizeBox>(); Design->SetWidthOverride(1280); Design->SetHeightOverride(720); Scale->AddChild(Design);
    auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(); Design->AddChild(Canvas);
    auto* Card = WidgetTree->ConstructWidget<UBorder>(); DominoPresentationStyle::Panel(Card, DominoPresentationStyle::Charcoal); Card->SetPadding(FMargin(30, 18));
    auto* CardSlot = Canvas->AddChildToCanvas(Card); CardSlot->SetAnchors(FAnchors(0.5f)); CardSlot->SetAlignment(FVector2D(0.5,0.5)); CardSlot->SetSize(FVector2D(580,660));
    auto* Content = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Content);
    auto Label = [this](const FString& Text, int32 Size, FLinearColor Color)
    {
        auto* Widget = WidgetTree->ConstructWidget<UTextBlock>(); Widget->SetText(FText::FromString(Text));
        DominoPresentationStyle::BrandText(Widget,Size); Widget->SetColorAndOpacity(Color);
        Widget->SetAutoWrapText(true); return Widget;
    };
    auto* Brand = Label(TEXT("DOMINONLINE"), 34, Gold); Brand->SetJustification(ETextJustify::Center);
    Content->AddChildToVerticalBox(Brand)->SetPadding(FMargin(0,0,0,4));
    auto* Welcome = Label(TEXT("ÇAY EVİNİZƏ XOŞ GƏLMİSİNİZ"), 13, Ivory); Welcome->SetJustification(ETextJustify::Center);
    Content->AddChildToVerticalBox(Welcome)->SetPadding(FMargin(0,0,0,14));
    auto Button = [this, Label](const FString& Text, UTextBlock** OutLabel = nullptr)
    {
        auto* Widget = WidgetTree->ConstructWidget<UButton>(); DominoPresentationStyle::Button(Widget);
        auto Style = Widget->GetStyle(); Style.SetNormalPadding(FMargin(12)).SetPressedPadding(FMargin(12)); Widget->SetStyle(Style);
        auto* Caption = Label(Text, 19, Ivory); Caption->SetColorAndOpacity(FSlateColor::UseForeground()); Caption->SetAutoWrapText(false); Caption->SetJustification(ETextJustify::Center);
        Widget->SetContent(Caption); if (OutLabel) *OutLabel = Caption; return Widget;
    };
    Tabs = WidgetTree->ConstructWidget<UHorizontalBox>(); Content->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0,0,0,10));
    auto* LoginTab = Button(TEXT("DAXİL OL")); auto* RegisterTab = Button(TEXT("QEYDİYYAT"));
    for (auto* Tab : {LoginTab, RegisterTab}) { auto* TabSlot = Tabs->AddChildToHorizontalBox(Tab); TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); TabSlot->SetPadding(FMargin(3,0)); }
    LoginTab->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::ShowLogin);
    RegisterTab->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::ShowRegister);
    Form = WidgetTree->ConstructWidget<UVerticalBox>(); Content->AddChildToVerticalBox(Form);
    const auto FieldFont = Brand->GetFont();
    auto Field = [this, Label, FieldFont](const FString& Text, UEditableTextBox*& Edit, bool bPassword)
    {
        auto* Row = WidgetTree->ConstructWidget<UVerticalBox>(); Form->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,2));
        Row->AddChildToVerticalBox(Label(Text, 14, Ivory));
        Edit = WidgetTree->ConstructWidget<UEditableTextBox>(); Edit->SetIsPassword(bPassword);
        auto EditStyle = Edit->GetWidgetStyle(); auto Font = FieldFont; Font.Size = 19; EditStyle.SetFont(Font);
        const FSlateColor InputInk(DominoPresentationStyle::InputInk);
        EditStyle.SetForegroundColor(InputInk).SetFocusedForegroundColor(InputInk);
        EditStyle.TextStyle.SetColorAndOpacity(InputInk); Edit->SetWidgetStyle(EditStyle);
        auto* Box = WidgetTree->ConstructWidget<USizeBox>(); Box->SetHeightOverride(48); Box->AddChild(Edit); Row->AddChildToVerticalBox(Box);
        return Row;
    };
    UEditableTextBox* Edit = nullptr;
    UsernameRow = Field(TEXT("İstifadəçi adı"), Edit, false); Username = Edit;
    DisplayNameRow = Field(TEXT("Görünən ad"), Edit, false); DisplayName = Edit;
    Field(TEXT("E-poçt"), Edit, false); Email = Edit; Email->KeyboardType = EVirtualKeyboardType::Email;
    Field(TEXT("Parol"), Edit, true); Password = Edit;
    ConfirmationRow = Field(TEXT("Parolu təkrar daxil edin"), Edit, true); Confirmation = Edit;
    UTextBlock* Caption = nullptr;
    Submit = Button(TEXT("DAXİL OL"), &Caption); SubmitLabel = Caption;
    DominoPresentationStyle::Button(Submit, true);
    Content->AddChildToVerticalBox(Submit)->SetPadding(FMargin(0,12,0,6)); Submit->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::HandleSubmit);
    Status = Label(FString(), 14, Ivory); Content->AddChildToVerticalBox(Status)->SetPadding(FMargin(0,4));
    Retry = Button(TEXT("YENİDƏN CƏHD ET")); Content->AddChildToVerticalBox(Retry)->SetPadding(FMargin(0,4)); Retry->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::HandleRetry);
    Cancel = Button(TEXT("GERİ / HESABDAN ÇIX")); Content->AddChildToVerticalBox(Cancel)->SetPadding(FMargin(0,4)); Cancel->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::HandleLogout);

    ProfileBar = WidgetTree->ConstructWidget<UBorder>(); DominoPresentationStyle::Panel(ProfileBar, Walnut.CopyWithNewOpacity(0.97f)); ProfileBar->SetPadding(FMargin(12));
    auto* ProfileFrame = WidgetTree->ConstructWidget<USizeBox>(); ProfileFrame->SetWidthOverride(300); ProfileFrame->AddChild(ProfileBar);
    auto* ProfileSlot = Root->AddChildToOverlay(ProfileFrame); ProfileSlot->SetHorizontalAlignment(HAlign_Right); ProfileSlot->SetVerticalAlignment(VAlign_Top); ProfileSlot->SetPadding(FMargin(12));
    auto* ProfileContent = WidgetTree->ConstructWidget<UVerticalBox>(); ProfileBar->SetContent(ProfileContent);
    ProfileDisplayName=Label(FString(),22,Ivory);ProfileDisplayName->SetWrapTextAt(250);ProfileContent->AddChildToVerticalBox(ProfileDisplayName);
    ProfileLabel = Label(FString(), 18, Ivory); ProfileLabel->SetWrapTextAt(250); ProfileContent->AddChildToVerticalBox(ProfileLabel);
    XPBar = WidgetTree->ConstructWidget<UProgressBar>(); XPBar->SetFillColorAndOpacity(Gold);
    auto* ProgressBox = WidgetTree->ConstructWidget<USizeBox>(); ProgressBox->SetHeightOverride(10); ProgressBox->AddChild(XPBar);
    ProfileContent->AddChildToVerticalBox(ProgressBox)->SetPadding(FMargin(0,8));
    auto* Cosmetics=Button(TEXT("KOSMETİKA"));ProfileContent->AddChildToVerticalBox(Cosmetics)->SetPadding(FMargin(0,4));
    Cosmetics->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleCosmetics);
    auto* TournamentEntry=Button(TEXT("TURNİRLƏR"));ProfileContent->AddChildToVerticalBox(TournamentEntry)->SetPadding(FMargin(0,4));
    TournamentEntry->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleTournaments);
    AdminEntry = Button(TEXT("ADMİN")); ProfileContent->AddChildToVerticalBox(AdminEntry)->SetPadding(FMargin(0,4));
    AdminEntry->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleAdminEntry);
    auto* PasswordSettings = Button(TEXT("PAROLU DƏYİŞ")); ProfileContent->AddChildToVerticalBox(PasswordSettings)->SetPadding(FMargin(0,4));
    PasswordSettings->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandlePasswordSettings);
    auto* Logout = Button(TEXT("HESABDAN ÇIX")); ProfileContent->AddChildToVerticalBox(Logout)->SetPadding(FMargin(0,6,0,0)); Logout->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::HandleLogout);

    UtilityGate = WidgetTree->ConstructWidget<UBorder>(); UtilityGate->SetBrushColor(Walnut.CopyWithNewOpacity(0.98f)); UtilityGate->SetPadding(FMargin(0));
    auto* UtilitySlot = Root->AddChildToOverlay(UtilityGate); UtilitySlot->SetHorizontalAlignment(HAlign_Fill); UtilitySlot->SetVerticalAlignment(VAlign_Fill);
    auto* UtilityScale = WidgetTree->ConstructWidget<UScaleBox>(); UtilityScale->SetStretch(EStretch::ScaleToFit); UtilityGate->SetContent(UtilityScale);
    auto* UtilityDesign = WidgetTree->ConstructWidget<USizeBox>(); UtilityDesign->SetWidthOverride(1280); UtilityDesign->SetHeightOverride(720); UtilityScale->AddChild(UtilityDesign);
    auto* UtilityCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(); UtilityDesign->AddChild(UtilityCanvas);
    auto* UtilityCard = WidgetTree->ConstructWidget<UBorder>(); DominoPresentationStyle::Panel(UtilityCard, DominoPresentationStyle::Charcoal); UtilityCard->SetPadding(FMargin(30,24));
    auto* UtilityCardSlot = UtilityCanvas->AddChildToCanvas(UtilityCard); UtilityCardSlot->SetAnchors(FAnchors(0.5f)); UtilityCardSlot->SetAlignment(FVector2D(0.5f)); UtilityCardSlot->SetSize(FVector2D(620,540));
    auto* UtilityContent = WidgetTree->ConstructWidget<UVerticalBox>(); UtilityCard->SetContent(UtilityContent);
    UtilityTitle = Label(FString(),30,Gold); UtilityContent->AddChildToVerticalBox(UtilityTitle)->SetPadding(FMargin(0,0,0,20));
    AdminPlaceholders = WidgetTree->ConstructWidget<UVerticalBox>(); UtilityContent->AddChildToVerticalBox(AdminPlaceholders);
    // Presentation placeholders only; privileged operations must later reauthorize on the backend.
    auto* AdminTournaments=Button(TEXT("TURNİRLƏRİ İDARƏ ET"));AdminPlaceholders->AddChildToVerticalBox(AdminTournaments)->SetPadding(FMargin(0,5));
    AdminTournaments->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleAdminTournaments);
    for (const auto* Title : {TEXT("Oyunçular"),TEXT("Mükafatlar"),TEXT("İqtisadiyyat"),TEXT("Resurslar"),TEXT("Moderasiya"),TEXT("Kosmetika")})
        AdminPlaceholders->AddChildToVerticalBox(Label(FString(Title)+TEXT("  ·  Tezliklə"),19,Ivory))->SetPadding(FMargin(0,3));
    PasswordForm = WidgetTree->ConstructWidget<UVerticalBox>(); UtilityContent->AddChildToVerticalBox(PasswordForm);
    auto PasswordField = [this,Label,FieldFont](const TCHAR* Title)
    {
        PasswordForm->AddChildToVerticalBox(Label(Title,18,Ivory))->SetPadding(FMargin(0,6));
        auto* Input = WidgetTree->ConstructWidget<UEditableTextBox>(); Input->SetIsPassword(true);
        auto Style = Input->GetWidgetStyle(); auto Font = FieldFont; Font.Size = 20; Style.SetFont(Font);
        const FSlateColor Ink(DominoPresentationStyle::InputInk);
        Style.SetForegroundColor(Ink).SetFocusedForegroundColor(Ink); Style.TextStyle.SetColorAndOpacity(Ink); Input->SetWidgetStyle(Style);
        auto* Box = WidgetTree->ConstructWidget<USizeBox>(); Box->SetHeightOverride(52); Box->AddChild(Input); PasswordForm->AddChildToVerticalBox(Box);
        return Input;
    };
    NewPassword = PasswordField(TEXT("Yeni parol")); NewConfirmation = PasswordField(TEXT("Yeni parolu təsdiqləyin"));
    PasswordSubmit = Button(TEXT("PAROLU YENİLƏ")); PasswordForm->AddChildToVerticalBox(PasswordSubmit)->SetPadding(FMargin(0,16));
    DominoPresentationStyle::Button(PasswordSubmit, true);
    PasswordSubmit->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandlePasswordSubmit);
    UtilityMessage = Label(FString(),18,Ivory); UtilityContent->AddChildToVerticalBox(UtilityMessage)->SetPadding(FMargin(0,12));
    auto* UtilityBack = Button(TEXT("GERİ")); UtilityContent->AddChildToVerticalBox(UtilityBack)->SetPadding(FMargin(0,12));
    UtilityBack->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleUtilityBack);
    Refresh();
}
void UDominonlineAccountWidget::Refresh()
{
    if (!Gate) return;
    const bool bReady = Account && Account->IsReady(), bBusy = Account && Account->IsBusy();
    const bool bCanAdmin = Account && Account->CanOpenAdminPanel();
    if (!bReady) { bAdminScreen = false; bPasswordScreen = false; NewPassword->SetText(FText::GetEmpty()); NewConfirmation->SetText(FText::GetEmpty()); }
    if (!bCanAdmin) bAdminScreen = false;
    AdminEntry->SetVisibility(bCanAdmin ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    UtilityGate->SetVisibility(bReady && (bAdminScreen || bPasswordScreen) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    AdminPlaceholders->SetVisibility(bAdminScreen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    PasswordForm->SetVisibility(bPasswordScreen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    PasswordForm->SetIsEnabled(!bBusy); PasswordSubmit->SetIsEnabled(bReady && !bBusy);
    UtilityTitle->SetText(FText::FromString(bAdminScreen ? TEXT("ADMİN") : TEXT("PAROLU DƏYİŞ")));
    UtilityMessage->SetText(FText::FromString(bAdminScreen ? TEXT("İdarəetmə bölmələri hazırlanır.")
        : Account ? Account->GetUserMessage() : FString()));
    Gate->SetVisibility(bReady ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    ProfileBar->SetVisibility(bReady ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Form->SetIsEnabled(!bBusy); Tabs->SetIsEnabled(!bBusy); Submit->SetIsEnabled(Account && !bBusy);
    UsernameRow->SetVisibility(bRegister ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    DisplayNameRow->SetVisibility(bRegister ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    ConfirmationRow->SetVisibility(bRegister ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    SubmitLabel->SetText(FText::FromString(bRegister ? TEXT("HESAB YARAT") : TEXT("DAXİL OL")));
    Retry->SetVisibility(Account && Account->GetAuthState() == EDominonlineAuthState::AuthError && Account->HasSession() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Cancel->SetVisibility(Account && (Account->HasSession() || bBusy) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    FString Message = Account ? Account->GetUserMessage() : TEXT("Hesab xidməti hazırlanır…");
    if (bBusy) Message = Account->GetAuthState() == EDominonlineAuthState::LoadingProfile ? TEXT("Profil yüklənir…")
        : Account->GetAuthState() == EDominonlineAuthState::RefreshingSession ? TEXT("Sessiya yoxlanılır…") : TEXT("Bir qədər gözləyin…");
    Status->SetText(FText::FromString(Message));
    Status->SetColorAndOpacity(Account && Account->GetAuthState() == EDominonlineAuthState::AuthError
        ? DominoPresentationStyle::DangerText : DominoPresentationStyle::Muted);
    if (bReady)
    {
        const auto Profile = Account->GetProfile();
        const auto Progression = Account->GetProgression();
        const FString XPText = Progression.bHasNextLevel
            ? FString::Printf(TEXT("%lld / %lld XP"),static_cast<long long>(Progression.TotalXP),static_cast<long long>(Progression.NextLevelXP))
            : FString::Printf(TEXT("%lld XP  ·  Son səviyyə"),static_cast<long long>(Progression.TotalXP));
        DominonlineNameRenderer::Apply(ProfileDisplayName,Profile.DisplayName,Inventory?Inventory->GetEquippedNameStyle():FDominonlineNameStyle{});
        ProfileLabel->SetText(FText::FromString(FString::Printf(TEXT("@%s\nSəviyyə %d  ·  %s\n%lld Coin  ·  %s%s"),
            *Profile.Username, Profile.Level, *XPText,static_cast<long long>(Profile.Coins),Inventory?*Inventory->GetEquippedNameLabel():TEXT("Standart ad"),
            Account->IsSessionPersisted() ? TEXT("") : TEXT("\nSessiya yalnız bu açılış üçün saxlanılıb."))));
        XPBar->SetPercent(Progression.ProgressToNextLevel);
    }
}
void UDominonlineAccountWidget::HandleState(EDominonlineAuthState NewState)
{
    if (NewState == EDominonlineAuthState::Unauthenticated)
        for (auto* Edit : {Username.Get(), DisplayName.Get(), Email.Get(), Password.Get(), Confirmation.Get()}) if (Edit) Edit->SetText(FText::GetEmpty());
    if (NewState == EDominonlineAuthState::AwaitingEmailConfirmation || NewState == EDominonlineAuthState::Authenticated) bRegister = false;
    Refresh();
}
void UDominonlineAccountWidget::ShowLogin() { if (!Account || !Account->IsBusy()) { bRegister = false; Password->SetText(FText::GetEmpty()); Confirmation->SetText(FText::GetEmpty()); Refresh(); } }
void UDominonlineAccountWidget::ShowRegister() { if (!Account || !Account->IsBusy()) { bRegister = true; Password->SetText(FText::GetEmpty()); Confirmation->SetText(FText::GetEmpty()); Refresh(); } }
void UDominonlineAccountWidget::HandleSubmit()
{
    if (!Account || Account->IsBusy()) return;
    const FString Pass = Password->GetText().ToString(), Confirm = Confirmation->GetText().ToString();
    if (bRegister) Account->Register(Username->GetText().ToString(), DisplayName->GetText().ToString(), Email->GetText().ToString().TrimStartAndEnd(), Pass, Confirm);
    else Account->Login(Email->GetText().ToString().TrimStartAndEnd(), Pass);
    Password->SetText(FText::GetEmpty()); Confirmation->SetText(FText::GetEmpty());
}
void UDominonlineAccountWidget::HandleLogout() { if (Account) Account->Logout(); bRegister = false; Refresh(); }
void UDominonlineAccountWidget::HandleRetry() { if (Account) Account->RetryConnection(); }
void UDominonlineAccountWidget::HandleInventoryChanged(){Refresh();}
void UDominonlineAccountWidget::HandleCosmetics(){if(Inventory)Inventory->ShowCosmetics();}
void UDominonlineAccountWidget::HandleTournaments(){if(Account&&Account->IsReady())GetGameInstance()->GetSubsystem<UDominonlineTournamentSubsystem>()->Show();}
void UDominonlineAccountWidget::HandleAdminTournaments(){if(Account&&Account->CanOpenAdminPanel())GetGameInstance()->GetSubsystem<UDominonlineTournamentSubsystem>()->Show(true);}
void UDominonlineAccountWidget::HandleAdminEntry()
{
    if (!Account || !Account->CanOpenAdminPanel()) return;
    HandleUtilityBack(); bAdminScreen = true; Refresh();
}
void UDominonlineAccountWidget::HandlePasswordSettings()
{
    if (!Account || !Account->IsReady() || Account->IsBusy()) return;
    HandleUtilityBack(); bPasswordScreen = true; Refresh();
}
void UDominonlineAccountWidget::HandlePasswordSubmit()
{
    if (!Account || !Account->IsReady() || Account->IsBusy()) return;
    FString Pass = NewPassword->GetText().ToString(), Confirm = NewConfirmation->GetText().ToString();
    NewPassword->SetText(FText::GetEmpty()); NewConfirmation->SetText(FText::GetEmpty());
    Account->ChangePassword(Pass,Confirm);
    if (!Pass.IsEmpty()) FMemory::Memzero(Pass.GetCharArray().GetData(),Pass.GetCharArray().Num()*sizeof(TCHAR));
    if (!Confirm.IsEmpty()) FMemory::Memzero(Confirm.GetCharArray().GetData(),Confirm.GetCharArray().Num()*sizeof(TCHAR));
}
void UDominonlineAccountWidget::HandleUtilityBack()
{
    bAdminScreen = false; bPasswordScreen = false;
    NewPassword->SetText(FText::GetEmpty()); NewConfirmation->SetText(FText::GetEmpty()); Refresh();
}
#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineAccountWidget::FillLoginForTest(const FString& InEmail, const FString& InPassword) { Email->SetText(FText::FromString(InEmail)); Password->SetText(FText::FromString(InPassword)); }
bool UDominonlineAccountWidget::IsAdminEntryVisibleForTest() const { return AdminEntry && AdminEntry->GetVisibility() == ESlateVisibility::Visible; }
bool UDominonlineAccountWidget::IsAdminScreenVisibleForTest() const { return UtilityGate && UtilityGate->GetVisibility() == ESlateVisibility::Visible && bAdminScreen; }
bool UDominonlineAccountWidget::ArePasswordFieldsEmptyForTest() const { return NewPassword->GetText().IsEmpty() && NewConfirmation->GetText().IsEmpty(); }
void UDominonlineAccountWidget::ChangePasswordForTest(const FString& PasswordValue,const FString& ConfirmationValue)
{ NewPassword->SetText(FText::FromString(PasswordValue)); NewConfirmation->SetText(FText::FromString(ConfirmationValue)); HandlePasswordSubmit(); }
#endif
