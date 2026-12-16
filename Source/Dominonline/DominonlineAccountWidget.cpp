#include "DominonlineAccountWidget.h"
#include "DominoUiKit.h"
#include "DominoGlass.h"
#include "DominoUiMotion.h"
#include "DominoText.h"
#include "Internationalization/Internationalization.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominoAdminSubsystem.h"
#include "DominonlineNameRenderer.h"
#include "DominonlineAccountSubsystem.h"
#include "DominoPresentationStyle.h"
#include "DominoMobilePresentation.h"
#include "DominoTileFaceWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "TimerManager.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplication.h"
#include "Components/Border.h"
#include "Components/BackgroundBlur.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/SafeZone.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    const FLinearColor GoogleWhite=FLinearColor::White;
    const FLinearColor GoogleHover(0.96f,0.96f,0.96f);
    const FLinearColor GooglePressedFill(0.91f,0.92f,0.93f);
    const FLinearColor GoogleInk(0.18f,0.18f,0.18f);
    const FLinearColor Gold = DominoPresentationStyle::AntiqueGold;
    const FLinearColor Ivory = DominoPresentationStyle::Ivory;

    void StyleAccountInput(UEditableTextBox* Input, const FSlateFontInfo& Font)
    {
        DominoPresentationStyle::Input(Input);
        auto Style = Input->GetWidgetStyle();
        Style.SetFont(Font);
        Style.SetPadding(FMargin(14.f,10.f));
        Style.SetForegroundColor(FSlateColor(Ivory)).SetFocusedForegroundColor(FSlateColor(Ivory));
        Style.TextStyle.SetColorAndOpacity(FSlateColor(Ivory));
        Input->SetWidgetStyle(Style);
    }

    void StyleAuthChoice(UButton* Button, bool bSelected = false)
    {
        DominoUi::StyleTile(Button,bSelected);
    }

    void StyleAccountPrimary(UButton* Button)
    {
        DominoUi::StyleButton(Button,DominoUi::EButtonKind::Primary);
        auto Style=Button->GetStyle();
        Style.SetNormalPadding(FMargin(14.f,18.f)).SetPressedPadding(FMargin(14.f,18.f));
        Button->SetStyle(Style);
    }
}
bool UDominonlineAccountWidget::IsBlockingModalActive() const
{
    return (Gate && Gate->GetVisibility() == ESlateVisibility::Visible)
        || (UtilityGate && UtilityGate->GetVisibility() == ESlateVisibility::Visible);
}
float UDominonlineAccountWidget::GetProfileBottomInDesign(const FVector2D& DesignSize) const
{
    if (!ProfileFrame || !ProfileBar || ProfileBar->GetVisibility() == ESlateVisibility::Collapsed) return 0.f;
    const FGeometry Viewport = UWidgetLayoutLibrary::GetViewportWidgetGeometry(this);
    const FGeometry Profile = ProfileFrame->GetCachedGeometry();
    if (Viewport.GetLocalSize().Y > 0.f && Profile.GetLocalSize().Y > 0.f)
    {
        const FVector2D Bottom = Viewport.AbsoluteToLocal(Profile.LocalToAbsolute(FVector2D(0.f, Profile.GetLocalSize().Y)));
        return Bottom.Y * DesignSize.Y / Viewport.GetLocalSize().Y;
    }
    return bPortraitLayout ? 330.f : 322.f;
}
TSharedRef<SWidget> UDominonlineAccountWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) Build();
    return Super::RebuildWidget();
}
void UDominonlineAccountWidget::NativeConstruct()
{
    Super::NativeConstruct();
    FInternationalization::Get().OnCultureChanged().AddWeakLambda(this,[this](){Refresh();});
    Account = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
    if (Account)
    {
        Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominonlineAccountWidget::HandleState);
        Account->OnProfileRefreshed.AddUniqueDynamic(this, &UDominonlineAccountWidget::Refresh);
    }
    Inventory=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>():nullptr;
    if(Inventory)Inventory->OnInventoryChanged.AddUniqueDynamic(this,&UDominonlineAccountWidget::HandleInventoryChanged);
    if (FSlateApplication::IsInitialized())
    {
        if (auto Application = FSlateApplication::Get().GetPlatformApplication())
        {
            KeyboardShownHandle = Application->OnVirtualKeyboardShown().AddUObject(this,&UDominonlineAccountWidget::HandleKeyboardShown);
            KeyboardHiddenHandle = Application->OnVirtualKeyboardHidden().AddUObject(this,&UDominonlineAccountWidget::HandleKeyboardHidden);
        }
    }
    ViewportResizeHandle = FViewport::ViewportResizedEvent.AddUObject(this,&UDominonlineAccountWidget::HandleViewportResize);
    UpdateResponsiveLayout();
    Refresh();
}
void UDominonlineAccountWidget::NativeDestruct()
{
    FInternationalization::Get().OnCultureChanged().RemoveAll(this);
    if (Account)
    {
        Account->OnAuthStateChanged.RemoveDynamic(this, &UDominonlineAccountWidget::HandleState);
        Account->OnProfileRefreshed.RemoveDynamic(this, &UDominonlineAccountWidget::Refresh);
    }
    if(Inventory)Inventory->OnInventoryChanged.RemoveDynamic(this,&UDominonlineAccountWidget::HandleInventoryChanged);
    FViewport::ViewportResizedEvent.Remove(ViewportResizeHandle);
    if (FSlateApplication::IsInitialized())
        if (auto Application = FSlateApplication::Get().GetPlatformApplication())
        {
            Application->OnVirtualKeyboardShown().Remove(KeyboardShownHandle);
            Application->OnVirtualKeyboardHidden().Remove(KeyboardHiddenHandle);
        }
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(ResendUiTimer);
    Inventory=nullptr;
    Account = nullptr; Super::NativeDestruct();
}
void UDominonlineAccountWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (RenameForm) RenameForm->SetIsEnabled(Account && !Account->IsBusy() && !Account->IsRefreshingProfileSilently());
    const FVector2D LocalSize=MyGeometry.GetLocalSize();
    const FVector2D SafeSize=LayoutLayers ? LayoutLayers->GetCachedGeometry().GetLocalSize() : FVector2D::ZeroVector;
    // DrawWidget/offscreen rendering has no game viewport. The same local
    // geometry also keeps DPI-scaled Android layouts in Slate units.
    if (LocalSize.X>0.f && LocalSize.Y>0.f
        && (!LocalSize.Equals(LayoutViewportSize,0.5f) || !SafeSize.Equals(LayoutSafeSize,0.5f)))
        UpdateResponsiveLayout(LocalSize);
    if (!XPBar || InDeltaTime <= 0.f) return;
    const float Blend = 1.f - FMath::Exp(-10.f * InDeltaTime);
    XPProgressCurrent = FMath::Lerp(XPProgressCurrent, XPProgressTarget, Blend);
    if (FMath::IsNearlyEqual(XPProgressCurrent, XPProgressTarget, 0.001f)) XPProgressCurrent = XPProgressTarget;
    XPBar->SetPercent(XPProgressCurrent);
}
void UDominonlineAccountWidget::Build()
{
    auto* Root = WidgetTree->ConstructWidget<UOverlay>(); WidgetTree->RootWidget = Root;
    Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    auto* Safe = WidgetTree->ConstructWidget<USafeZone>();
    Safe->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    auto* SafeSlot = Root->AddChildToOverlay(Safe); SafeSlot->SetHorizontalAlignment(HAlign_Fill); SafeSlot->SetVerticalAlignment(VAlign_Fill);
    auto* Layers = WidgetTree->ConstructWidget<UOverlay>(); LayoutLayers=Layers; Safe->SetContent(Layers); Root = Layers;
    Layers->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Gate = WidgetTree->ConstructWidget<UBorder>(); Gate->SetBrushColor(DominoPresentationStyle::MenuTint); Gate->SetPadding(FMargin(0));
    auto* GateSlot = Root->AddChildToOverlay(Gate); GateSlot->SetHorizontalAlignment(HAlign_Fill); GateSlot->SetVerticalAlignment(VAlign_Fill);
    auto* AuthBlur = WidgetTree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass(), TEXT("AuthBackgroundBlur"));
    AuthBlur->SetBlurStrength(DominoPresentationStyle::IsGlassBlurEnabled()?2.5f:0.f);
    AuthBlur->SetLowQualityFallbackBrush(FSlateRoundedBoxBrush(DominoPresentationStyle::GlassFillStrong,0.f));
    Gate->SetBrush(FSlateRoundedBoxBrush(DominoPresentationStyle::GlassFillStrong,0.f)); Gate->SetContent(AuthBlur);
    AuthScroll = WidgetTree->ConstructWidget<UScrollBox>(); AuthBlur->SetContent(AuthScroll);
    AuthScroll->SetAllowOverscroll(false); AuthScroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
    AuthScroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll);
    AuthScroll->SetNavigationDestination(EDescendantScrollDestination::Center);
    AuthCardFrame = WidgetTree->ConstructWidget<USizeBox>(); AuthCardFrame->SetWidthOverride(580);
    auto* CardFrameSlot = Cast<UScrollBoxSlot>(AuthScroll->AddChild(AuthCardFrame));
    CardFrameSlot->SetHorizontalAlignment(HAlign_Center); CardFrameSlot->SetVerticalAlignment(VAlign_Center);
    CardFrameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); CardFrameSlot->SetPadding(FMargin(16,24));
    auto* AuthScale = WidgetTree->ConstructWidget<UScaleBox>(); AuthScale->SetStretch(EStretch::ScaleToFitX); AuthCardFrame->AddChild(AuthScale);
    AuthDesignFrame = WidgetTree->ConstructWidget<USizeBox>(); AuthDesignFrame->SetWidthOverride(580); AuthScale->AddChild(AuthDesignFrame);
    auto* Card = DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Strong); Card->SetPadding(FMargin(20,16));
    AuthDesignFrame->AddChild(Card);
    auto* Content = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Content);
    auto Label = [this](const FString& Text, int32 Size, FLinearColor Color)
    {
        auto* Widget = WidgetTree->ConstructWidget<UTextBlock>(); Widget->SetText(DominoText::Text(Text));
        if (Size >= 22) DominoPresentationStyle::BrandText(Widget, Size);
        else DominoPresentationStyle::Text(Widget, FMath::Max(15,Size), Color);
        Widget->SetColorAndOpacity(Color);
        Widget->SetAutoWrapText(true); return Widget;
    };
    Content->AddChildToVerticalBox(DominoUi::MakeScreenHeader(*WidgetTree,DominoText::Text(TEXT("Hesab")),false,false))->SetPadding(FMargin(0,0,0,4));
    auto* Welcome = Label(TEXT("ÇAYXANAYA XOŞ GƏLMİSİNİZ"), 13, DominoPresentationStyle::TextDim); Welcome->SetJustification(ETextJustify::Center);
    Content->AddChildToVerticalBox(Welcome)->SetPadding(FMargin(0,0,0,14));
    auto Button = [this, Label](const FString& Text, UTextBlock** OutLabel = nullptr)
    {
        auto* Widget = WidgetTree->ConstructWidget<UButton>(); DominoUi::StyleButton(Widget,DominoUi::EButtonKind::Secondary);DominoUiMotion::AttachPress(Widget);
        auto Style = Widget->GetStyle(); Style.SetNormalPadding(FMargin(12,18)).SetPressedPadding(FMargin(12,18)); Widget->SetStyle(Style);
        auto* Caption = Label(Text, 19, Ivory); DominoPresentationStyle::BrandText(Caption, 19); Caption->SetColorAndOpacity(FSlateColor::UseForeground()); Caption->SetAutoWrapText(true); Caption->SetJustification(ETextJustify::Center);
        Widget->SetContent(Caption); if (OutLabel) *OutLabel = Caption; return Widget;
    };
    GuestSignIn = Button(TEXT("QONAQ KİMİ DAVAM ET"));
    StyleAccountPrimary(GuestSignIn); StyleAuthChoice(GuestSignIn);
    Content->AddChildToVerticalBox(GuestSignIn)->SetPadding(FMargin(0,4,0,12));
    GuestSignIn->OnPressed.AddDynamic(this,&UDominonlineAccountWidget::HandleGuestPressed);
    GuestSignIn->OnReleased.AddDynamic(this,&UDominonlineAccountWidget::HandleGuestReleased);
    GuestSignIn->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleGuestSignIn);
    GuestFeedback = Label(FString(),14,DominoPresentationStyle::DangerText);
    GuestFeedback->SetVisibility(ESlateVisibility::Collapsed);
    Content->AddChildToVerticalBox(GuestFeedback)->SetPadding(FMargin(0,0,0,8));
    Tabs = WidgetTree->ConstructWidget<UHorizontalBox>(); Content->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0,0,0,10));
    // The tab differs from the "DAXİL OL" submit button below it.
    auto* LoginTab = Button(TEXT("GİRİŞ"));
    auto* RegisterTab = Button(TEXT("QEYDİYYAT"));
    LoginTabButton = LoginTab; RegisterTabButton = RegisterTab;
    for (auto* Tab : {LoginTab, RegisterTab}) { auto* TabSlot = Tabs->AddChildToHorizontalBox(DominoUi::TouchTarget(*WidgetTree,Tab)); TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); TabSlot->SetPadding(FMargin(3,0)); }
    LoginTab->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::ShowLogin);
    RegisterTab->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::ShowRegister);
    Form = WidgetTree->ConstructWidget<UVerticalBox>(); Content->AddChildToVerticalBox(Form);
    const auto FieldFont = Welcome->GetFont();
    TArray<UButton*> PasswordButtons;
    TArray<UTextBlock*> PasswordButtonLabels;
    auto Field = [this, Label, Button, FieldFont, &PasswordButtons, &PasswordButtonLabels](const FString& Text, UEditableTextBox*& Edit, bool bPassword)
    {
        auto* Row = WidgetTree->ConstructWidget<UVerticalBox>(); Form->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,2));
        Row->AddChildToVerticalBox(Label(Text, 15, Ivory));
        Edit = WidgetTree->ConstructWidget<UEditableTextBox>(); Edit->SetIsPassword(bPassword);
        auto Font = FieldFont; Font.Size = 19; StyleAccountInput(Edit,Font);
        auto* Box = WidgetTree->ConstructWidget<USizeBox>(); Box->SetHeightOverride(56);
        auto* InputRow = WidgetTree->ConstructWidget<UHorizontalBox>(); Box->AddChild(InputRow);
        InputRow->AddChildToHorizontalBox(Edit)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        if (bPassword)
        {
            UTextBlock* ToggleCaption = nullptr; auto* Toggle = Button(TEXT("GÖSTƏR"),&ToggleCaption);
            DominoPresentationStyle::BrandText(ToggleCaption,15);
            auto ToggleStyle = Toggle->GetStyle(); ToggleStyle.SetNormalPadding(FMargin(4)).SetPressedPadding(FMargin(4)); Toggle->SetStyle(ToggleStyle);
            auto* ToggleBox = WidgetTree->ConstructWidget<USizeBox>(); ToggleBox->SetWidthOverride(88); ToggleBox->SetHeightOverride(56); ToggleBox->AddChild(Toggle);
            InputRow->AddChildToHorizontalBox(ToggleBox)->SetPadding(FMargin(6,0,0,0));
            PasswordButtons.Add(Toggle); PasswordButtonLabels.Add(ToggleCaption);
        }
        Row->AddChildToVerticalBox(Box);
        return Row;
    };
    UEditableTextBox* Edit = nullptr;
    UsernameRow = Field(TEXT("İstifadəçi adı"), Edit, false); Username = Edit;
    DisplayNameRow = Field(TEXT("Görünən ad"), Edit, false); DisplayName = Edit;
    Field(TEXT("E-poçt"), Edit, false); Email = Edit; Email->KeyboardType = EVirtualKeyboardType::Email;
    PasswordRow = Field(TEXT("Parol"), Edit, true); Password = Edit;
    ConfirmationRow = Field(TEXT("Parolu təkrar daxil edin"), Edit, true); Confirmation = Edit;
    PasswordVisibilityLabel = PasswordButtonLabels[0]; ConfirmationVisibilityLabel = PasswordButtonLabels[1];
    PasswordButtons[0]->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::TogglePasswordVisibility);
    PasswordButtons[1]->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::ToggleConfirmationVisibility);

    OtpForm = WidgetTree->ConstructWidget<UVerticalBox>(); Content->AddChildToVerticalBox(OtpForm);
    OtpForm->AddChildToVerticalBox(Label(TEXT("E-POÇTU TƏSDİQLƏYİN"),24,Gold))->SetPadding(FMargin(0,8));
    OtpInstructions = Label(FString(),16,Ivory); OtpForm->AddChildToVerticalBox(OtpInstructions)->SetPadding(FMargin(0,8));
    OtpCode = WidgetTree->ConstructWidget<UEditableTextBox>(); OtpCode->KeyboardType = EVirtualKeyboardType::Number;
    OtpCode->SetHintText(DominoText::Text(TEXT("6 rəqəm"))); OtpCode->SetJustification(ETextJustify::Center);
    auto OtpFont = FieldFont; OtpFont.Size = 28; StyleAccountInput(OtpCode,OtpFont);
    auto* OtpBox = WidgetTree->ConstructWidget<USizeBox>(); OtpBox->SetHeightOverride(56); OtpBox->AddChild(OtpCode); OtpForm->AddChildToVerticalBox(OtpBox);
    OtpCode->OnTextChanged.AddDynamic(this,&UDominonlineAccountWidget::HandleOtpChanged);
    OtpCode->OnTextCommitted.AddDynamic(this,&UDominonlineAccountWidget::HandleOtpCommitted);
    OtpSubmit = Button(TEXT("KODU TƏSDİQLƏ")); StyleAccountPrimary(OtpSubmit);
    OtpForm->AddChildToVerticalBox(OtpSubmit)->SetPadding(FMargin(0,14,0,4)); OtpSubmit->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleOtpSubmit);
    UTextBlock* ResendCaption = nullptr; OtpResend = Button(TEXT("YENİ KOD GÖNDƏR"),&ResendCaption); OtpResendLabel = ResendCaption;
    OtpForm->AddChildToVerticalBox(OtpResend)->SetPadding(FMargin(0,4)); OtpResend->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleOtpResend);
    OtpBack = Button(TEXT("GERİ — DAXİL OL")); OtpForm->AddChildToVerticalBox(OtpBack)->SetPadding(FMargin(0,4)); OtpBack->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleOtpBack);
    UTextBlock* Caption = nullptr;
    Submit = Button(TEXT("DAXİL OL"), &Caption); SubmitLabel = Caption;
    StyleAccountPrimary(Submit);
    Content->AddChildToVerticalBox(Submit)->SetPadding(FMargin(0,12,0,6)); Submit->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::HandleSubmit);
    ForgotPassword = Button(TEXT("Forgot password"));
    Content->AddChildToVerticalBox(ForgotPassword)->SetPadding(FMargin(0,4));
    ForgotPassword->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleForgotPassword);
    GoogleSeparator = Label(TEXT("VƏ YA"),12,DominoPresentationStyle::Muted); GoogleSeparator->SetJustification(ETextJustify::Center);
    Content->AddChildToVerticalBox(GoogleSeparator)->SetPadding(FMargin(0,4));
    GoogleSignIn = WidgetTree->ConstructWidget<UButton>();DominoUiMotion::AttachPress(GoogleSignIn);
    auto GoogleStyle = GoogleSignIn->GetStyle();
    auto GoogleNormal = GoogleStyle.Normal; GoogleNormal.TintColor = FSlateColor(GoogleWhite);
    auto GoogleHovered = GoogleStyle.Hovered; GoogleHovered.TintColor = FSlateColor(GoogleHover);
    auto GooglePressed = GoogleStyle.Pressed; GooglePressed.TintColor = FSlateColor(GooglePressedFill);
    GoogleStyle.SetNormal(GoogleNormal).SetHovered(GoogleHovered).SetPressed(GooglePressed);
    GoogleStyle.SetNormalPadding(FMargin(12,8)).SetPressedPadding(FMargin(12,8)); GoogleSignIn->SetStyle(GoogleStyle);
    auto* GoogleRow = WidgetTree->ConstructWidget<UHorizontalBox>(); GoogleSignIn->SetContent(GoogleRow);
    auto* GoogleMark = WidgetTree->ConstructWidget<UImage>();
    UTexture2D* GoogleMarkTexture = LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/V2/Auth/T_GoogleG_Official.T_GoogleG_Official"));
    ensureMsgf(GoogleMarkTexture,TEXT("Official Google sign-in mark is missing"));
    GoogleMark->SetBrushFromTexture(GoogleMarkTexture,true);
    GoogleMark->SetDesiredSizeOverride(FVector2D(32,32));
    auto* MarkBox = WidgetTree->ConstructWidget<USizeBox>(); MarkBox->SetWidthOverride(44); MarkBox->SetHeightOverride(40); MarkBox->AddChild(GoogleMark);
    GoogleRow->AddChildToHorizontalBox(MarkBox)->SetVerticalAlignment(VAlign_Center);
    GoogleSignInLabel = Label(TEXT("Google ilə davam et"),17,GoogleInk);
    GoogleSignInLabel->SetJustification(ETextJustify::Center); GoogleSignInLabel->SetAutoWrapText(true);
    auto* GoogleTextSlot = GoogleRow->AddChildToHorizontalBox(GoogleSignInLabel);
    GoogleTextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); GoogleTextSlot->SetVerticalAlignment(VAlign_Center);
    Content->AddChildToVerticalBox(GoogleSignIn)->SetPadding(FMargin(0,4,0,6));
    GoogleSignIn->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleGoogleSignIn);
    Status = Label(FString(), 14, Ivory); Content->AddChildToVerticalBox(Status)->SetPadding(FMargin(0,4));
    Retry = Button(TEXT("YENİDƏN CƏHD ET")); Content->AddChildToVerticalBox(Retry)->SetPadding(FMargin(0,4)); Retry->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::HandleRetry);
    Cancel = Button(TEXT("GERİ / HESABDAN ÇIX")); Content->AddChildToVerticalBox(Cancel)->SetPadding(FMargin(0,4)); Cancel->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::HandleLogout);

    // The same fields/actions form two columns on a wide screen and wrap on a phone.
    AuthColumns=WidgetTree->ConstructWidget<UWrapBox>();AuthColumns->SetExplicitWrapSize(true);Content->AddChildToVerticalBox(AuthColumns);
    auto* Fields=WidgetTree->ConstructWidget<UVerticalBox>();auto* Actions=WidgetTree->ConstructWidget<UVerticalBox>();
    AuthFieldsColumn=WidgetTree->ConstructWidget<USizeBox>();AuthFieldsColumn->SetContent(Fields);
    AuthActionsColumn=WidgetTree->ConstructWidget<USizeBox>();AuthActionsColumn->SetContent(Actions);
    AuthColumns->AddChildToWrapBox(AuthFieldsColumn)->SetPadding(FMargin(4));AuthColumns->AddChildToWrapBox(AuthActionsColumn)->SetPadding(FMargin(4));
    for(UWidget* FieldWidget:{static_cast<UWidget*>(Form.Get()),static_cast<UWidget*>(OtpForm.Get())}){FieldWidget->RemoveFromParent();Fields->AddChildToVerticalBox(FieldWidget);}
    // Error text and its recovery buttons go under the fields: the actions column is already full, and there they ran off screen.
    for(UWidget* RecoveryWidget:{static_cast<UWidget*>(Status.Get()),static_cast<UWidget*>(Retry.Get()),static_cast<UWidget*>(Cancel.Get())}){RecoveryWidget->RemoveFromParent();UWidget* LayoutRecovery=Cast<UButton>(RecoveryWidget)?static_cast<UWidget*>(DominoUi::TouchTarget(*WidgetTree,RecoveryWidget)):RecoveryWidget;Fields->AddChildToVerticalBox(LayoutRecovery)->SetPadding(FMargin(0,3));}
    for(UWidget* ActionWidget:{static_cast<UWidget*>(GuestSignIn.Get()),static_cast<UWidget*>(GuestFeedback.Get()),static_cast<UWidget*>(Submit.Get()),static_cast<UWidget*>(ForgotPassword.Get()),static_cast<UWidget*>(GoogleSeparator.Get()),static_cast<UWidget*>(GoogleSignIn.Get())}){ActionWidget->RemoveFromParent();UWidget* LayoutAction=Cast<UButton>(ActionWidget)?static_cast<UWidget*>(DominoUi::TouchTarget(*WidgetTree,ActionWidget)):ActionWidget;Actions->AddChildToVerticalBox(LayoutAction)->SetPadding(FMargin(0,3));}

    // The Stitch welcome card uses only the signed-in player's live account
    // data. Its whole identity area opens the existing account sheet.
    ProfileBar = DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Panel);
    ProfileBar->SetPadding(FMargin(0)); ProfileBar->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    ProfileFrame = WidgetTree->ConstructWidget<USizeBox>(); ProfileFrame->SetWidthOverride(380); ProfileFrame->SetHeightOverride(200);
    auto* ProfileScale = WidgetTree->ConstructWidget<UScaleBox>(); ProfileScale->SetStretch(EStretch::ScaleToFitX); ProfileFrame->SetContent(ProfileScale);
    ProfileDesignFrame = WidgetTree->ConstructWidget<USizeBox>(); ProfileDesignFrame->SetWidthOverride(380); ProfileDesignFrame->SetHeightOverride(200); ProfileScale->SetContent(ProfileDesignFrame); ProfileDesignFrame->SetContent(ProfileBar);
    auto* ProfileSlot = Root->AddChildToOverlay(ProfileFrame); ProfileSlot->SetHorizontalAlignment(HAlign_Left); ProfileSlot->SetVerticalAlignment(VAlign_Top);
    auto* ProfileCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(); ProfileBar->SetContent(ProfileCanvas);
    FButtonStyle HeaderStyle;
    HeaderStyle.SetNormal(FSlateRoundedBoxBrush(FLinearColor::Transparent,10.f));
    HeaderStyle.SetHovered(FSlateRoundedBoxBrush(DominoPresentationStyle::GlassHover,10.f));
    HeaderStyle.SetPressed(FSlateRoundedBoxBrush(DominoPresentationStyle::GlassPressed,10.f));
    HeaderStyle.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,1,0,0));
    ProfileMenuEntry = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("ProfileAccountShortcut"));
    ProfileMenuEntry->SetStyle(HeaderStyle);DominoUiMotion::AttachPress(ProfileMenuEntry);
    ProfileMenuEntry->SetToolTipText(DominoText::Text(TEXT("Hesab və səviyyə məlumatları")));
    ProfileIdentityFrame = WidgetTree->ConstructWidget<USizeBox>(); ProfileIdentityFrame->SetContent(ProfileMenuEntry);
    ProfileCanvas->AddChildToCanvas(ProfileIdentityFrame);
    auto* Identity = WidgetTree->ConstructWidget<UHorizontalBox>(); ProfileMenuEntry->SetContent(Identity);
    if (auto* IdentityButtonSlot=Cast<UButtonSlot>(Identity->Slot))
    { IdentityButtonSlot->SetHorizontalAlignment(HAlign_Fill); IdentityButtonSlot->SetVerticalAlignment(VAlign_Center); }
    auto* AvatarFrame = WidgetTree->ConstructWidget<UBorder>();
    AvatarFrame->SetBrush(FSlateRoundedBoxBrush(DominoPresentationStyle::GlassPressed,12.f,DominoPresentationStyle::Mint,2.f));
    AvatarFrame->SetPadding(FMargin(12));
    auto* Avatar=WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>(); Avatar->Configure(EDominoPresentationGlyph::Mature,48.f); Avatar->SetVisibility(ESlateVisibility::HitTestInvisible);
    AvatarFrame->SetContent(Avatar);
    auto* AvatarSize=WidgetTree->ConstructWidget<USizeBox>(); AvatarSize->SetWidthOverride(80.f); AvatarSize->SetHeightOverride(88.f); AvatarSize->SetContent(AvatarFrame);
    Identity->AddChildToHorizontalBox(AvatarSize)->SetVerticalAlignment(VAlign_Center);
    auto* IdentityText = WidgetTree->ConstructWidget<UVerticalBox>();
    auto* IdentitySlot=Identity->AddChildToHorizontalBox(IdentityText);
    IdentitySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); IdentitySlot->SetPadding(FMargin(16,0,0,0)); IdentitySlot->SetVerticalAlignment(VAlign_Center);
    ProfileWelcomeLabel=Label(TEXT("XOŞ GƏLMİSİNİZ"),13,DominoPresentationStyle::TextDim);
    ProfileWelcomeLabel->SetAutoWrapText(false); IdentityText->AddChildToVerticalBox(ProfileWelcomeLabel)->SetPadding(FMargin(0,0,0,3));
    ProfileDisplayName=Label(FString(),27,Ivory);
    ProfileDisplayName->SetAutoWrapText(false);
    ProfileDisplayName->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
    IdentityText->AddChildToVerticalBox(ProfileDisplayName);
    ProfileLevelCompact=Label(FString(),17,DominoPresentationStyle::TextDim);
    DominoPresentationStyle::Text(ProfileLevelCompact,17,DominoPresentationStyle::TextDim);
    ProfileLevelCompact->SetAutoWrapText(false); IdentityText->AddChildToVerticalBox(ProfileLevelCompact);
    ProfileMenuEntry->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleProfileMenu);
    auto* CoinSurface=WidgetTree->ConstructWidget<UBorder>();
    CoinSurface->SetBrush(FSlateRoundedBoxBrush(DominoPresentationStyle::GlassFillStrong,9.f));
    CoinSurface->SetPadding(FMargin(16,8));
    ProfileBalanceFrame = WidgetTree->ConstructWidget<USizeBox>(); ProfileBalanceFrame->SetContent(CoinSurface); ProfileCanvas->AddChildToCanvas(ProfileBalanceFrame);
    auto* BalanceRow=WidgetTree->ConstructWidget<UHorizontalBox>(); CoinSurface->SetContent(BalanceRow);
    // A small gold coin marks the balance so it does not read as another settings control.
    auto* CoinRim=WidgetTree->ConstructWidget<UBorder>();
    CoinRim->SetBrush(FSlateRoundedBoxBrush(Gold,13.f,DominoPresentationStyle::GoldGlow,1.5f)); CoinRim->SetPadding(FMargin(6.f));
    auto* CoinFace=WidgetTree->ConstructWidget<UBorder>();
    CoinFace->SetBrush(FSlateRoundedBoxBrush(DominoPresentationStyle::GoldContainer,7.f,DominoPresentationStyle::OnGold.CopyWithNewOpacity(.55f),1.5f));
    CoinRim->SetContent(CoinFace); CoinRim->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* CoinSize=WidgetTree->ConstructWidget<USizeBox>(); CoinSize->SetWidthOverride(26.f); CoinSize->SetHeightOverride(26.f); CoinSize->SetContent(CoinRim);
    auto* CoinSlot=BalanceRow->AddChildToHorizontalBox(CoinSize); CoinSlot->SetVerticalAlignment(VAlign_Center); CoinSlot->SetPadding(FMargin(0,0,10,0));
    ProfileBalance = Label(FString(),23,Gold);
    ProfileBalance->SetAutoWrapText(false);
    BalanceRow->AddChildToHorizontalBox(ProfileBalance)->SetVerticalAlignment(VAlign_Center);
    ProfileContextLabel=Label(TEXT("ÇAYXANA HESABINIZ"),12,DominoPresentationStyle::TextDim);
    ProfileContextLabel->SetAutoWrapText(false); ProfileContextLabel->SetJustification(ETextJustify::Right);
    auto* ContextSlot=BalanceRow->AddChildToHorizontalBox(ProfileContextLabel); ContextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); ContextSlot->SetVerticalAlignment(VAlign_Center);
    ProfileSettingsShortcut=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("ProfileSettingsShortcut"));
    auto SettingsStyle=HeaderStyle;
    SettingsStyle.SetNormal(FSlateRoundedBoxBrush(DominoPresentationStyle::GlassRaised,12.f,Gold.CopyWithNewOpacity(0.30f),1.f));
    ProfileSettingsShortcut->SetStyle(SettingsStyle);DominoUiMotion::AttachPress(ProfileSettingsShortcut);
    ProfileSettingsShortcut->SetToolTipText(DominoText::Text(TEXT("AYARLAR")));
    auto* SettingsGlyph=WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
    SettingsGlyph->Configure(EDominoPresentationGlyph::Settings,34.f); SettingsGlyph->SetVisibility(ESlateVisibility::HitTestInvisible);
    ProfileSettingsShortcut->SetContent(SettingsGlyph);
    ProfileSettingsFrame=WidgetTree->ConstructWidget<USizeBox>(); ProfileSettingsFrame->SetContent(ProfileSettingsShortcut); ProfileCanvas->AddChildToCanvas(ProfileSettingsFrame);
    ProfileSettingsShortcut->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleProfileSettings);
    ProfileLabel = Label(FString(),17,Ivory); DominoPresentationStyle::Text(ProfileLabel,17,Ivory);
    XPBar = WidgetTree->ConstructWidget<UProgressBar>(); XPBar->SetFillColorAndOpacity(DominoPresentationStyle::Mint);
    auto* ProgressBox = WidgetTree->ConstructWidget<USizeBox>(); ProgressBox->SetHeightOverride(10); ProgressBox->AddChild(XPBar);
    ProfileActions = WidgetTree->ConstructWidget<UVerticalBox>();
    auto* Cosmetics=Button(TEXT("KOSMETİKA"));ProfileActions->AddChildToVerticalBox(Cosmetics)->SetPadding(FMargin(0,4));
    Cosmetics->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleCosmetics);
    auto* TournamentEntry=Button(TEXT("TURNİRLƏR"));ProfileActions->AddChildToVerticalBox(TournamentEntry)->SetPadding(FMargin(0,4));
    TournamentEntry->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleTournaments);
    AdminEntry = Button(TEXT("ADMİN")); ProfileActions->AddChildToVerticalBox(AdminEntry)->SetPadding(FMargin(0,4));
    AdminEntry->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleAdminEntry);
    auto* PasswordSettings = Button(TEXT("PAROLU DƏYİŞ")); ProfileActions->AddChildToVerticalBox(PasswordSettings)->SetPadding(FMargin(0,4));
    PasswordSettings->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandlePasswordSettings);
    auto* Logout = Button(TEXT("HESABDAN ÇIX")); ProfileActions->AddChildToVerticalBox(Logout)->SetPadding(FMargin(0,6,0,0)); Logout->OnClicked.AddDynamic(this, &UDominonlineAccountWidget::HandleLogout);

    UtilityGate = WidgetTree->ConstructWidget<UBorder>(); UtilityGate->SetBrushColor(DominoPresentationStyle::MenuTint); UtilityGate->SetPadding(FMargin(0));
    auto* UtilitySlot = Root->AddChildToOverlay(UtilityGate); UtilitySlot->SetHorizontalAlignment(HAlign_Fill); UtilitySlot->SetVerticalAlignment(VAlign_Fill);
    auto* UtilityOverlay = WidgetTree->ConstructWidget<UOverlay>(); UtilityGate->SetContent(UtilityOverlay);
    UtilityScroll = WidgetTree->ConstructWidget<UScrollBox>();
    auto* UtilityScrollSlot = UtilityOverlay->AddChildToOverlay(UtilityScroll); UtilityScrollSlot->SetHorizontalAlignment(HAlign_Fill); UtilityScrollSlot->SetVerticalAlignment(VAlign_Fill);
    UtilityScroll->SetAllowOverscroll(false); UtilityScroll->SetScrollBarVisibility(ESlateVisibility::Collapsed); UtilityScroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll);
    UtilityScroll->SetNavigationDestination(EDescendantScrollDestination::Center);
    UtilityCardFrame = WidgetTree->ConstructWidget<USizeBox>(); UtilityCardFrame->SetWidthOverride(620);
    auto* UtilityFrameSlot = Cast<UScrollBoxSlot>(UtilityScroll->AddChild(UtilityCardFrame));
    UtilityFrameSlot->SetHorizontalAlignment(HAlign_Center); UtilityFrameSlot->SetVerticalAlignment(VAlign_Center);
    UtilityFrameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic)); UtilityFrameSlot->SetPadding(FMargin(16,24));
    auto* UtilityScale = WidgetTree->ConstructWidget<UScaleBox>(); UtilityScale->SetStretch(EStretch::ScaleToFitX); UtilityCardFrame->AddChild(UtilityScale);
    UtilityDesignFrame = WidgetTree->ConstructWidget<USizeBox>(); UtilityDesignFrame->SetWidthOverride(620); UtilityScale->AddChild(UtilityDesignFrame);
    auto* UtilityCard = DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Strong);UtilityCard->SetPadding(FMargin(24,24));
    UtilityDesignFrame->AddChild(UtilityCard);
    auto* UtilityContent = WidgetTree->ConstructWidget<UVerticalBox>(); UtilityCard->SetContent(UtilityContent);
    UButton* UtilityBack=nullptr;UTextBlock* HeaderTitle=nullptr;
    UtilityContent->AddChildToVerticalBox(DominoUi::MakeScreenHeader(*WidgetTree,DominoText::Text(TEXT("Hesab")),true,false,nullptr,&UtilityBack,&HeaderTitle))->SetPadding(FMargin(0,0,0,14));
    UtilityTitle=HeaderTitle;UtilityBackAction=UtilityBack;
    UtilityBack->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleUtilityBack);
    ProfileUtilityContent = WidgetTree->ConstructWidget<UVerticalBox>(); UtilityContent->AddChildToVerticalBox(ProfileUtilityContent);
    auto* IdentityRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    ProfileUtilityContent->AddChildToVerticalBox(IdentityRow)->SetPadding(FMargin(0,0,0,14));
    auto* PortraitFrame = WidgetTree->ConstructWidget<UBorder>();
    PortraitFrame->SetBrush(FSlateRoundedBoxBrush(DominoPresentationStyle::GlassPressed,12.f,DominoPresentationStyle::Mint,2.f));
    PortraitFrame->SetPadding(FMargin(9));
    auto* PortraitGlyph = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
    PortraitGlyph->Configure(EDominoPresentationGlyph::Mature,46.f);
    PortraitGlyph->SetVisibility(ESlateVisibility::HitTestInvisible); PortraitFrame->SetContent(PortraitGlyph);
    auto* PortraitSize = WidgetTree->ConstructWidget<USizeBox>(); PortraitSize->SetWidthOverride(78.f);
    PortraitSize->SetHeightOverride(78.f); PortraitSize->SetContent(PortraitFrame);
    auto* PortraitSlot=IdentityRow->AddChildToHorizontalBox(PortraitSize);
    PortraitSlot->SetPadding(FMargin(0,0,14,0)); PortraitSlot->SetVerticalAlignment(VAlign_Center);
    ProfileUtilityLabel = Label(FString(),16,Ivory);
    DominoPresentationStyle::Text(ProfileUtilityLabel,16,Ivory);
    auto* UtilityIdentitySlot=IdentityRow->AddChildToHorizontalBox(ProfileUtilityLabel); UtilityIdentitySlot->SetVerticalAlignment(VAlign_Center); UtilityIdentitySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    DominoPresentationStyle::Text(ProfileLabel,15,DominoPresentationStyle::TextDim);
    auto StatsRow=DominoUi::MakeListRow(*WidgetTree,EDominoPresentationGlyph::Trophy,FText::GetEmpty(),FText::GetEmpty(),false,false);
    StatsRow.Title->SetVisibility(ESlateVisibility::Collapsed);
    auto* StatsContent=StatsRow.Button->GetContent();StatsContent->RemoveFromParent();
    auto* StatsCopy=Cast<UVerticalBox>(StatsRow.Detail->GetParent());StatsCopy->AddChildToVerticalBox(ProfileLabel);
    auto* StatsCard=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Panel);StatsCard->SetContent(StatsContent);
    ProfileUtilityContent->AddChildToVerticalBox(StatsCard)->SetPadding(FMargin(0,0,0,8));
    ProfileUtilityContent->AddChildToVerticalBox(ProgressBox)->SetPadding(FMargin(0,0,0,14));
    auto AccountAction = [this](const TCHAR* Caption)
    {
        auto Row=DominoUi::MakeListRow(*WidgetTree,EDominoPresentationGlyph::Mature,DominoText::Text(Caption),FText::GetEmpty(),false,false);
        DominoPresentationStyle::Text(Row.Title,18);Row.Title->SetAutoWrapText(false);Row.Title->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        auto Style=Row.Button->GetStyle();Style.SetNormalPadding(FMargin(12,8)).SetPressedPadding(FMargin(12,8));Row.Button->SetStyle(Style);
        UButton* Action=Row.Button;
        return Action;
    };
    auto* UtilityCosmetics = AccountAction(TEXT("KOSMETİKA")); ProfileUtilityContent->AddChildToVerticalBox(UtilityCosmetics)->SetPadding(FMargin(0,3)); UtilityCosmetics->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleCosmetics);
    auto* UtilityTournaments = AccountAction(TEXT("TURNİRLƏR")); ProfileUtilityContent->AddChildToVerticalBox(UtilityTournaments)->SetPadding(FMargin(0,3)); UtilityTournaments->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleTournaments);
    ProfileUtilityAdminEntry = AccountAction(TEXT("ADMİN")); ProfileUtilityContent->AddChildToVerticalBox(ProfileUtilityAdminEntry)->SetPadding(FMargin(0,3)); ProfileUtilityAdminEntry->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleAdminEntry);
    auto* UtilityPasswordSettings = AccountAction(TEXT("PAROLU DƏYİŞ")); ProfileUtilityContent->AddChildToVerticalBox(UtilityPasswordSettings)->SetPadding(FMargin(0,3)); UtilityPasswordSettings->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandlePasswordSettings);
    RenameForm = WidgetTree->ConstructWidget<UVerticalBox>();
    ProfileUtilityContent->AddChildToVerticalBox(RenameForm)->SetPadding(FMargin(0,2));
    // The field's hint names it; a separate heading did not fit on 720p phones.
    RenameName = WidgetTree->ConstructWidget<UEditableTextBox>();
    auto RenameFont = FieldFont; RenameFont.Size = 19; StyleAccountInput(RenameName,RenameFont);
    RenameName->SetHintText(DominoText::Text(TEXT("New display name")));
    auto* RenameBox = WidgetTree->ConstructWidget<USizeBox>(); RenameBox->SetHeightOverride(48); RenameBox->AddChild(RenameName);
    RenameForm->AddChildToVerticalBox(RenameBox);
    RenameSave = Button(TEXT("Save")); RenameForm->AddChildToVerticalBox(RenameSave)->SetPadding(FMargin(0,4));
    RenameSave->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleRenameSave);
    auto* UtilityLogout = AccountAction(TEXT("HESABDAN ÇIX")); ProfileUtilityContent->AddChildToVerticalBox(UtilityLogout)->SetPadding(FMargin(0,3)); UtilityLogout->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleLogout);
    auto* UtilityDelete = AccountAction(TEXT("HESABI SİL")); ProfileUtilityContent->AddChildToVerticalBox(UtilityDelete)->SetPadding(FMargin(0,4,0,3)); UtilityDelete->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleDeleteSettings);
    DominoUi::StyleButton(UtilityDelete,DominoUi::EButtonKind::Danger);
    UtilityColumns=WidgetTree->ConstructWidget<UWrapBox>();UtilityColumns->SetExplicitWrapSize(true);
    auto* Summary=WidgetTree->ConstructWidget<UVerticalBox>();auto* UtilityActions=WidgetTree->ConstructWidget<UVerticalBox>();
    UtilitySummaryColumn=WidgetTree->ConstructWidget<USizeBox>();UtilitySummaryColumn->SetContent(Summary);
    UtilityActionsColumn=WidgetTree->ConstructWidget<USizeBox>();UtilityActionsColumn->SetContent(UtilityActions);
    // Snapshot before removing children from the stack.
    const auto ProfileChildren=ProfileUtilityContent->GetAllChildren();
    for(int32 I=0;I<ProfileChildren.Num();++I){auto* Child=ProfileChildren[I];Child->RemoveFromParent();(I<3?Summary:UtilityActions)->AddChildToVerticalBox(Child)->SetPadding(FMargin(0,3));}
    ProfileUtilityContent->AddChildToVerticalBox(UtilityColumns);
    UtilityColumns->AddChildToWrapBox(UtilitySummaryColumn)->SetPadding(FMargin(4));UtilityColumns->AddChildToWrapBox(UtilityActionsColumn)->SetPadding(FMargin(4));
    AdminPlaceholders = WidgetTree->ConstructWidget<UVerticalBox>(); UtilityContent->AddChildToVerticalBox(AdminPlaceholders);
    // Admin / GM sections (Docs/ADMIN_GM_PLAN.md). Each opens the full admin panel; the server's
    // require_admin() re-checks every call, so these buttons are convenience, not security.
    {
        auto* AdminGrid=WidgetTree->ConstructWidget<UWrapBox>();AdminGrid->SetExplicitWrapSize(true);AdminGrid->SetWrapSize(572.f);
        AdminPlaceholders->AddChildToVerticalBox(AdminGrid);
        auto AdminSection=[this,Button,AdminGrid](const TCHAR* Caption,bool bPrimary)
        {
            auto* Entry=Button(Caption); if(bPrimary) StyleAccountPrimary(Entry);
            auto* Box=WidgetTree->ConstructWidget<USizeBox>();Box->SetWidthOverride(280.f);Box->SetMinDesiredHeight(64.f);Box->SetContent(Entry);
            AdminGrid->AddChildToWrapBox(Box)->SetPadding(FMargin(3.f));
            return Entry;
        };
        AdminSection(TEXT("PANEL · RƏQƏMLƏR"),true)->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleAdminDashboard);
        AdminSection(TEXT("OYUNÇULAR · GM"),true)->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleAdminPlayers);
        AdminSection(TEXT("ELANLAR"),false)->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleAdminAnnouncements);
        AdminSection(TEXT("ŞİKAYƏTLƏR"),false)->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleAdminReports);
        AdminSection(TEXT("AYARLAR · KUBOK"),false)->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleAdminSettings);
        AdminSection(TEXT("TURNİRLƏRİ İDARƏ ET"),false)->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleAdminTournaments);
    }
    PasswordForm = WidgetTree->ConstructWidget<UVerticalBox>(); UtilityContent->AddChildToVerticalBox(PasswordForm);
    auto PasswordField = [this,Label,Button,FieldFont,&PasswordButtons,&PasswordButtonLabels](const TCHAR* Title)
    {
        PasswordForm->AddChildToVerticalBox(Label(Title,18,Ivory))->SetPadding(FMargin(0,6));
        auto* Input = WidgetTree->ConstructWidget<UEditableTextBox>(); Input->SetIsPassword(true);
        auto Font = FieldFont; Font.Size = 20; StyleAccountInput(Input,Font);
        auto* Box = WidgetTree->ConstructWidget<USizeBox>(); Box->SetHeightOverride(56);
        auto* InputRow = WidgetTree->ConstructWidget<UHorizontalBox>(); Box->AddChild(InputRow);
        InputRow->AddChildToHorizontalBox(Input)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        UTextBlock* ToggleCaption = nullptr; auto* Toggle = Button(TEXT("GÖSTƏR"),&ToggleCaption); DominoPresentationStyle::BrandText(ToggleCaption,15);
        auto ToggleStyle = Toggle->GetStyle(); ToggleStyle.SetNormalPadding(FMargin(4)).SetPressedPadding(FMargin(4)); Toggle->SetStyle(ToggleStyle);
        auto* ToggleBox = WidgetTree->ConstructWidget<USizeBox>(); ToggleBox->SetWidthOverride(88); ToggleBox->SetHeightOverride(56); ToggleBox->AddChild(Toggle);
        InputRow->AddChildToHorizontalBox(ToggleBox)->SetPadding(FMargin(6,0,0,0)); PasswordForm->AddChildToVerticalBox(Box);
        PasswordButtons.Add(Toggle); PasswordButtonLabels.Add(ToggleCaption);
        return Input;
    };
    NewPassword = PasswordField(TEXT("Yeni parol")); NewConfirmation = PasswordField(TEXT("Yeni parolu təsdiqləyin"));
    NewPasswordVisibilityLabel = PasswordButtonLabels[2]; NewConfirmationVisibilityLabel = PasswordButtonLabels[3];
    PasswordButtons[2]->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::ToggleNewPasswordVisibility);
    PasswordButtons[3]->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::ToggleNewConfirmationVisibility);
    PasswordSubmit = Button(TEXT("PAROLU YENİLƏ")); PasswordForm->AddChildToVerticalBox(PasswordSubmit)->SetPadding(FMargin(0,16));
    StyleAccountPrimary(PasswordSubmit);
    PasswordSubmit->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandlePasswordSubmit);
    // Account deletion: one warning and one destructive confirm; the server also requires the confirm token.
    DeleteForm = WidgetTree->ConstructWidget<UVerticalBox>(); UtilityContent->AddChildToVerticalBox(DeleteForm);
    DeleteForm->AddChildToVerticalBox(Label(TEXT("Hesabınız həmişəlik silinəcək: profil, səviyyə və XP, Coin, kosmetika, hədiyyələr, otaqlar və turnir qeydiyyatları. Bu əməliyyat geri qaytarılmır."),18,Ivory))->SetPadding(FMargin(0,6));
    DeleteSubmit = Button(TEXT("HESABI HƏMİŞƏLİK SİL")); DominoPresentationStyle::DestructiveButton(DeleteSubmit);
    // Preserve a 44-pixel touch target after the portrait menu-scale transform.
    auto DeleteStyle=DeleteSubmit->GetStyle();
    DeleteStyle.SetNormalPadding(FMargin(12.f,18.f)).SetPressedPadding(FMargin(12.f,19.f,12.f,17.f));
    DeleteSubmit->SetStyle(DeleteStyle);
    DeleteForm->AddChildToVerticalBox(DeleteSubmit)->SetPadding(FMargin(0,16));
    DeleteSubmit->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleDeleteSubmit);
    UtilityMessage = Label(FString(),18,Ivory); UtilityContent->AddChildToVerticalBox(UtilityMessage)->SetPadding(FMargin(0,12));
    GuestExit = Button(TEXT("HESABA DAXİL OL"));
    StyleAccountPrimary(GuestExit);
    auto* GuestExitSlot = Root->AddChildToOverlay(GuestExit);
    GuestExitSlot->SetHorizontalAlignment(HAlign_Right);
    GuestExitSlot->SetVerticalAlignment(VAlign_Top);
    GuestExitSlot->SetPadding(FMargin(12,12));
    GuestExit->OnClicked.AddDynamic(this,&UDominonlineAccountWidget::HandleGuestExit);
    UpdateResponsiveLayout(); Refresh();DominoUiMotion::EnterPanel(AuthDesignFrame);
}
void UDominonlineAccountWidget::Refresh()
{
    if (!Gate) return;
    if(auto* Blur=Cast<UBackgroundBlur>(GetWidgetFromName(TEXT("AuthBackgroundBlur"))))Blur->SetBlurStrength(DominoPresentationStyle::IsGlassBlurEnabled()?2.5f:0.f);
    const ESlateVisibility PreviousAuthVisibility=Gate->GetVisibility();
    const ESlateVisibility PreviousUtilityVisibility=UtilityGate->GetVisibility();
    const FString PreviousUtilityTitle=UtilityTitle->GetText().ToString();
    const bool bReady = Account && Account->IsReady(), bBusy = Account && Account->IsBusy();
    const bool bOfflineGuest = Account && Account->IsOfflineGuest();
    const bool bCanAdmin = Account && Account->CanOpenAdminPanel();
    bool bOtp = Account && Account->HasPendingEmailConfirmation()
        && (Account->GetAuthState()==EDominonlineAuthState::AwaitingEmailConfirmation
            || Account->GetAuthState()==EDominonlineAuthState::VerifyingEmail || Account->GetAuthState()==EDominonlineAuthState::ResendingEmail);
#if WITH_DEV_AUTOMATION_TESTS
    bOtp = bOtp || bOtpPreviewForTest;
#endif
    if (!bReady) { bAdminScreen = false; bPasswordScreen = false; bDeleteScreen = false; bProfileScreen = false; NewPassword->SetText(FText::GetEmpty()); NewConfirmation->SetText(FText::GetEmpty()); }
    if (!bCanAdmin) bAdminScreen = false;
    AdminEntry->SetVisibility(bCanAdmin ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    ProfileUtilityAdminEntry->SetVisibility(bCanAdmin ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    UtilityGate->SetVisibility(bReady && (bAdminScreen || bPasswordScreen || bDeleteScreen || bProfileScreen) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    AdminPlaceholders->SetVisibility(bAdminScreen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    PasswordForm->SetVisibility(bPasswordScreen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    ProfileUtilityContent->SetVisibility(bProfileScreen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    PasswordForm->SetIsEnabled(!bBusy); PasswordSubmit->SetIsEnabled(bReady && !bBusy);
    RenameForm->SetVisibility(bReady && !bOfflineGuest ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    RenameForm->SetIsEnabled(!bBusy && Account && !Account->IsRefreshingProfileSilently());
    DeleteForm->SetVisibility(bDeleteScreen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    DeleteSubmit->SetIsEnabled(bReady && !bBusy);
    UtilityTitle->SetText(DominoText::Text(bAdminScreen ? TEXT("Admin") : bProfileScreen ? TEXT("Hesab") : bDeleteScreen ? TEXT("Hesabı sil") : TEXT("Parolu dəyiş")));
    UtilityMessage->SetText(DominoText::Text(bAdminScreen ? TEXT("Hər əməliyyat serverdə yenidən yoxlanır və audit jurnalına yazılır.")
        : Account ? Account->GetUserMessage() : FString()));
    Gate->SetVisibility(bReady || bOfflineGuest ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if(Gate->GetVisibility()==ESlateVisibility::Visible&&PreviousAuthVisibility!=ESlateVisibility::Visible)DominoUiMotion::EnterPanel(AuthDesignFrame);
    if(UtilityGate->GetVisibility()==ESlateVisibility::Visible&&(PreviousUtilityVisibility!=ESlateVisibility::Visible||PreviousUtilityTitle!=UtilityTitle->GetText().ToString()))DominoUiMotion::EnterPanel(UtilityDesignFrame);
    GuestExit->SetVisibility(bOfflineGuest ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    GuestFeedback->SetText(DominoText::Text(bGuestAttempted && Account && Account->GetAuthState() == EDominonlineAuthState::AuthError
        ? Account->GetUserMessage() : FString()));
    GuestFeedback->SetVisibility(bGuestAttempted && Account && Account->GetAuthState() == EDominonlineAuthState::AuthError
        ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    ProfileBar->SetVisibility(bReady && bMenuSummaryVisible && !IsBlockingModalActive() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    // Keep every account action in the existing account sheet, leaving the
    // live summary readable and clear of the main-menu navigation.
    ProfileActions->SetVisibility(ESlateVisibility::Collapsed);
    ProfileMenuEntry->SetVisibility(ESlateVisibility::Visible);
    ProfileLabel->SetVisibility(ESlateVisibility::Visible);
    if (XPBar->GetParent()) XPBar->GetParent()->SetVisibility(ESlateVisibility::Visible);
    Form->SetVisibility(bOtp ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    Tabs->SetVisibility(bOtp ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    Submit->SetVisibility(bOtp ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    GoogleSignIn->SetVisibility(!bOtp && !bRegister && !bRecoverScreen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    GoogleSeparator->SetVisibility(!bOtp && !bRegister && !bRecoverScreen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    GuestSignIn->SetVisibility(!bOtp ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    OtpForm->SetVisibility(bOtp ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    OtpCode->SetIsEnabled(!bBusy); OtpBack->SetIsEnabled(true);
    const FString ConfirmationEmail = Account ? Account->GetPendingConfirmationEmail() : FString();
    OtpInstructions->SetText(DominoText::Text(ConfirmationEmail.IsEmpty()
        ? TEXT("E-poçtunuza göndərilən altırəqəmli kodu daxil edin. Kodu yapışdırmaq da olar.")
        : DominoText::Format(TEXT("%s ünvanına göndərilən altırəqəmli kodu daxil edin. Kodu yapışdırmaq da olar."),*ConfirmationEmail)));
    OtpSubmit->SetIsEnabled(Account && !bBusy && DominonlineAccountProtocol::ValidSignupCode(OtpCode->GetText().ToString()));
    RefreshResendLabel();
    Form->SetIsEnabled(!bBusy); Tabs->SetIsEnabled(!bBusy); Submit->SetIsEnabled(Account && !bBusy);
    auto StyleAuthTab = [](UButton* Tab, bool bSelected)
    {
        if (!Tab) return;
        DominoPresentationStyle::Button(Tab, bSelected);
        auto Style = Tab->GetStyle();
        Style.SetNormalPadding(FMargin(12,18)).SetPressedPadding(FMargin(12,18));
        Tab->SetStyle(Style);
        StyleAuthChoice(Tab, bSelected);
    };
    StyleAuthTab(LoginTabButton, !bRegister);
    StyleAuthTab(RegisterTabButton, bRegister);
    GoogleSignIn->SetIsEnabled(Account && !bBusy);
    GuestSignIn->SetIsEnabled(Account != nullptr);
    UsernameRow->SetVisibility(bRegister ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    DisplayNameRow->SetVisibility(bRegister ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    PasswordRow->SetVisibility(bRecoverScreen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    ForgotPassword->SetVisibility(!bRegister && !bOtp && !bRecoverScreen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    ForgotPassword->SetIsEnabled(!bBusy);
    ConfirmationRow->SetVisibility(bRegister ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    SubmitLabel->SetText(DominoText::Text(bRecoverScreen ? TEXT("Send reset email") : bRegister ? TEXT("HESAB YARAT") : TEXT("DAXİL OL")));
    GoogleSignInLabel->SetText(DominoText::Text(Account && (Account->GetAuthState()==EDominonlineAuthState::StartingGoogleSignIn
        || Account->GetAuthState()==EDominonlineAuthState::ExchangingGoogleCode) ? TEXT("Google girişi tamamlanır…") : TEXT("Google ilə davam et")));
    Retry->SetVisibility(Account && Account->GetAuthState() == EDominonlineAuthState::AuthError && Account->HasSession() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    Cancel->SetVisibility(!bOtp && Account && (Account->HasSession() || bBusy) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    FString Message = Account ? Account->GetUserMessage() : TEXT("Hesab xidməti hazırlanır…");
    if (bBusy) Message = Account->GetAuthState() == EDominonlineAuthState::LoadingProfile ? TEXT("Profil yüklənir…")
        : Account->GetAuthState() == EDominonlineAuthState::RefreshingSession ? TEXT("Sessiya yoxlanılır…")
        : Account->GetAuthState() == EDominonlineAuthState::VerifyingEmail ? TEXT("Kod yoxlanılır…")
        : Account->GetAuthState() == EDominonlineAuthState::ResendingEmail ? TEXT("Yeni kod istənilir…")
        : Account->GetAuthState() == EDominonlineAuthState::StartingGoogleSignIn ? TEXT("Google hesabı açılır…")
        : Account->GetAuthState() == EDominonlineAuthState::ExchangingGoogleCode ? TEXT("Google girişi tamamlanır…")
        : Account->GetAuthState() == EDominonlineAuthState::SigningInAsGuest ? TEXT("Qonaq girişi yaradılır…") : TEXT("Bir qədər gözləyin…");
    Status->SetText(DominoText::Text(Message));
    Status->SetColorAndOpacity(Account && Account->GetAuthState() == EDominonlineAuthState::AuthError
        ? DominoPresentationStyle::DangerText : DominoPresentationStyle::Muted);
    Status->SetVisibility(Status->GetText().IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    for(UWidget* Action:{static_cast<UWidget*>(GuestSignIn.Get()),static_cast<UWidget*>(GuestFeedback.Get()),static_cast<UWidget*>(Submit.Get()),static_cast<UWidget*>(ForgotPassword.Get()),static_cast<UWidget*>(GoogleSeparator.Get()),static_cast<UWidget*>(GoogleSignIn.Get()),static_cast<UWidget*>(Status.Get()),static_cast<UWidget*>(Retry.Get()),static_cast<UWidget*>(Cancel.Get())})
        if(auto* Wrapper=Cast<USizeBox>(Action->GetParent()))Wrapper->SetVisibility(Action->GetVisibility());
    UtilityMessage->SetVisibility(UtilityMessage->GetText().IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    if (bReady)
    {
        const auto Profile = Account->GetProfile();
        const auto Progression = Account->GetProgression();
        DominonlineNameRenderer::Apply(ProfileDisplayName,Profile.DisplayName,Inventory?Inventory->GetEquippedNameStyle():FDominonlineNameStyle{});
        ProfileLevelCompact->SetText(DominoText::Text(DominoText::Format(TEXT("Səviyyə %d"), Profile.Level)));
        const FString SessionNote = Account->IsSessionPersisted() ? FString() : DominoText::String(TEXT("\nSessiya yalnız bu açılış üçün saxlanılıb."));
        if (Progression.bHasNextLevel)
        {
            const int64 RemainingXP = FMath::Max<int64>(0, Progression.NextLevelXP - Progression.TotalXP);
            ProfileLabel->SetText(DominoText::Text(DominoText::Format(
                TEXT("Səviyyə %d  ·  %lld / %lld XP\n%lld XP növbəti səviyyəyə"),
                Profile.Level, static_cast<long long>(Progression.TotalXP-Progression.LevelStartXP),
                static_cast<long long>(Progression.NextLevelXP-Progression.LevelStartXP), static_cast<long long>(RemainingXP))));
        }
        else
        {
            ProfileLabel->SetText(DominoText::Text(DominoText::Format(
                TEXT("Səviyyə %d  ·  %lld XP\nMaksimum səviyyə"),
                Profile.Level, static_cast<long long>(Progression.TotalXP))));
        }
        XPProgressTarget = FMath::Clamp(Progression.ProgressToNextLevel, 0.f, 1.f);
        ProfileBalance->SetText(DominoText::Text(DominoText::Format(TEXT("%lld Coins"), static_cast<long long>(Profile.Coins))));
        ProfileUtilityLabel->SetText(DominoText::Text(Profile.DisplayName+TEXT("\n@")+Profile.Username+TEXT("\n")+ProfileBalance->GetText().ToString()+SessionNote));
    }
}
void UDominonlineAccountWidget::HandleState(EDominonlineAuthState NewState)
{
    if (NewState == EDominonlineAuthState::OfflineGuest || NewState == EDominonlineAuthState::Unauthenticated) bGuestAttempted = false;
    if (NewState == EDominonlineAuthState::Unauthenticated)
        for (auto* Edit : {Username.Get(), DisplayName.Get(), Email.Get(), Password.Get(), Confirmation.Get(), OtpCode.Get()}) if (Edit) Edit->SetText(FText::GetEmpty());
    if (NewState == EDominonlineAuthState::AwaitingEmailConfirmation || NewState == EDominonlineAuthState::Authenticated) bRegister = false;
    if (NewState == EDominonlineAuthState::AwaitingEmailConfirmation || NewState == EDominonlineAuthState::Authenticated)
    { Password->SetText(FText::GetEmpty()); Confirmation->SetText(FText::GetEmpty()); ResetPasswordVisibility(); }
    if (NewState == EDominonlineAuthState::Authenticated) OtpCode->SetText(FText::GetEmpty());
    Refresh();
}
void UDominonlineAccountWidget::ShowLogin() { if (!Account || !Account->IsBusy()) { bGuestAttempted = false; if (Account) Account->CancelEmailConfirmation(); bRegister = false; bRecoverScreen = false; Password->SetText(FText::GetEmpty()); Confirmation->SetText(FText::GetEmpty()); ResetPasswordVisibility(); Refresh(); } }
void UDominonlineAccountWidget::ShowRegister() { if (!Account || !Account->IsBusy()) { bGuestAttempted = false; if (Account) Account->CancelEmailConfirmation(); bRegister = true; bRecoverScreen = false; Password->SetText(FText::GetEmpty()); Confirmation->SetText(FText::GetEmpty()); ResetPasswordVisibility(); Refresh(); } }
void UDominonlineAccountWidget::HandleSubmit()
{
    if (!Account || Account->IsBusy()) return;
    bGuestAttempted = false;
    FString Pass = Password->GetText().ToString(), Confirm = Confirmation->GetText().ToString();
    if (bRecoverScreen) Account->RecoverPassword(Email->GetText().ToString());
    else if (bRegister) Account->Register(Username->GetText().ToString(), DisplayName->GetText().ToString(), Email->GetText().ToString().TrimStartAndEnd(), Pass, Confirm);
    else Account->Login(Email->GetText().ToString().TrimStartAndEnd(), Pass);
    Password->SetText(FText::GetEmpty()); Confirmation->SetText(FText::GetEmpty()); ResetPasswordVisibility();
    if (!Pass.IsEmpty()) FMemory::Memzero(Pass.GetCharArray().GetData(),Pass.GetCharArray().Num()*sizeof(TCHAR));
    if (!Confirm.IsEmpty()) FMemory::Memzero(Confirm.GetCharArray().GetData(),Confirm.GetCharArray().Num()*sizeof(TCHAR));
}
void UDominonlineAccountWidget::HandleGoogleSignIn()
{
    bGuestAttempted = false;
    if (Account && !Account->IsBusy() && !bRegister) Account->StartGoogleSignIn();
}
void UDominonlineAccountWidget::HandleGuestSignIn()
{
#if UE_BUILD_DEVELOPMENT
    UE_LOG(LogTemp, Display, TEXT("DominonlineGuest: button clicked"));
#endif
    bGuestAttempted = true;
    if (Account) Account->SignInAsGuest();
    else
    {
#if UE_BUILD_DEVELOPMENT
        UE_LOG(LogTemp, Warning, TEXT("DominonlineGuest: button action rejected; account subsystem unavailable"));
#endif
        if (GuestFeedback)
        {
            GuestFeedback->SetText(DominoText::Text(TEXT("Qonaq rejimi hazır deyil. Yenidən cəhd edin.")));
            GuestFeedback->SetVisibility(ESlateVisibility::Visible);
        }
    }
}
void UDominonlineAccountWidget::HandleGuestPressed()
{
#if UE_BUILD_DEVELOPMENT
    UE_LOG(LogTemp, Display, TEXT("DominonlineGuest: button pressed"));
#endif
}
void UDominonlineAccountWidget::HandleGuestReleased()
{
#if UE_BUILD_DEVELOPMENT
    UE_LOG(LogTemp, Display, TEXT("DominonlineGuest: button released"));
#endif
}
void UDominonlineAccountWidget::HandleGuestExit()
{
    if (Account) Account->ExitOfflineGuest();
}
void UDominonlineAccountWidget::HandleLogout() { if (Account) Account->Logout(); bRegister = false; Refresh(); }
void UDominonlineAccountWidget::HandleRetry() { if (Account) Account->RetryConnection(); }
void UDominonlineAccountWidget::HandleInventoryChanged(){Refresh();}
void UDominonlineAccountWidget::HandleCosmetics(){if(Inventory)Inventory->ShowCosmetics();}
void UDominonlineAccountWidget::HandleTournaments(){if(Account&&Account->IsReady())GetGameInstance()->GetSubsystem<UDominonlineTournamentSubsystem>()->Show();}
void UDominonlineAccountWidget::OpenCosmeticsFromMenu(){if(Account && Account->IsReady()) HandleCosmetics();}
void UDominonlineAccountWidget::OpenTournamentsFromMenu(){HandleTournaments();}
void UDominonlineAccountWidget::OpenProfileFromMenu(){HandleProfileMenu();}
void UDominonlineAccountWidget::SetMenuSummaryVisible(bool bVisible)
{
    if (bMenuSummaryVisible==bVisible) return;
    bMenuSummaryVisible=bVisible; Refresh();
}
void UDominonlineAccountWidget::HandleAdminTournaments(){if(Account&&Account->CanOpenAdminPanel())GetGameInstance()->GetSubsystem<UDominonlineTournamentSubsystem>()->Show(true);}
void UDominonlineAccountWidget::OpenAdminSection(uint8 Section)
{
    if(!Account||!Account->CanOpenAdminPanel()||!GetGameInstance())return;
    if(auto* Admin=GetGameInstance()->GetSubsystem<UDominoAdminSubsystem>())Admin->Show(static_cast<UDominoAdminSubsystem::ESection>(Section));
}
void UDominonlineAccountWidget::HandleAdminDashboard(){OpenAdminSection(static_cast<uint8>(UDominoAdminSubsystem::ESection::Dashboard));}
void UDominonlineAccountWidget::HandleAdminPlayers(){OpenAdminSection(static_cast<uint8>(UDominoAdminSubsystem::ESection::Players));}
void UDominonlineAccountWidget::HandleAdminAnnouncements(){OpenAdminSection(static_cast<uint8>(UDominoAdminSubsystem::ESection::Announcements));}
void UDominonlineAccountWidget::HandleAdminReports(){OpenAdminSection(static_cast<uint8>(UDominoAdminSubsystem::ESection::Reports));}
void UDominonlineAccountWidget::HandleAdminSettings(){OpenAdminSection(static_cast<uint8>(UDominoAdminSubsystem::ESection::Settings));}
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
void UDominonlineAccountWidget::HandleDeleteSettings()
{
    if (!Account || !Account->IsReady() || Account->IsBusy()) return;
    HandleUtilityBack(); bDeleteScreen = true; Refresh();
}
void UDominonlineAccountWidget::HandleDeleteSubmit()
{
    if (!Account || !Account->IsReady() || Account->IsBusy()) return;
    Account->DeleteAccount(); Refresh();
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
    const bool bReturnToProfile = bDeleteScreen;
    bAdminScreen = false; bPasswordScreen = false; bDeleteScreen = false; bProfileScreen = bReturnToProfile;
    NewPassword->SetText(FText::GetEmpty()); NewConfirmation->SetText(FText::GetEmpty()); ResetPasswordVisibility(); Refresh();
    if (UtilityScroll) UtilityScroll->SetScrollOffset(0.f);
}
void UDominonlineAccountWidget::HandleProfileMenu()
{
    if (!Account || !Account->IsReady()) return;
    HandleUtilityBack(); bProfileScreen = true; RenameName->SetText(FText::FromString(Account->GetProfile().DisplayName)); Refresh();
    if (UtilityBackAction) UtilityBackAction->SetKeyboardFocus();
}
void UDominonlineAccountWidget::HandleProfileSettings()
{
    OnSettingsRequested.Broadcast();
}

FReply UDominonlineAccountWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if((Event.GetKey()==EKeys::Escape || Event.GetKey()==EKeys::Android_Back) && (bProfileScreen || bPasswordScreen || bDeleteScreen || bAdminScreen))
    { HandleUtilityBack(); if(bProfileScreen && UtilityBackAction)UtilityBackAction->SetKeyboardFocus(); else if(ProfileMenuEntry)ProfileMenuEntry->SetKeyboardFocus(); return FReply::Handled(); }
    return Super::NativeOnPreviewKeyDown(Geometry,Event);
}
void UDominonlineAccountWidget::HandleOtpSubmit()
{
    if (!Account || Account->IsBusy()) return;
    FString Code = OtpCode->GetText().ToString();
    OtpCode->SetText(FText::GetEmpty()); Account->VerifySignupCode(Code);
    if (!Code.IsEmpty()) FMemory::Memzero(Code.GetCharArray().GetData(),Code.GetCharArray().Num()*sizeof(TCHAR));
}
void UDominonlineAccountWidget::HandleOtpResend() { if (Account) { OtpCode->SetText(FText::GetEmpty()); Account->ResendSignupCode(); } }
void UDominonlineAccountWidget::HandleOtpBack()
{
    if (Account) Account->CancelEmailConfirmation();
#if WITH_DEV_AUTOMATION_TESTS
    bOtpPreviewForTest = false;
#endif
    OtpCode->SetText(FText::GetEmpty()); bRegister = false; Refresh();
}
void UDominonlineAccountWidget::HandleOtpChanged(const FText& Text)
{
    if (bUpdatingOtpText) return;
    const FString Pasted = Text.ToString();
    FString Digits; bool bDigitsAndWhitespace = Pasted.Len()<=32;
    if (bDigitsAndWhitespace)
        for (TCHAR Character : Pasted)
        {
            if (Character>='0' && Character<='9') Digits.AppendChar(Character);
            else if (!FChar::IsWhitespace(Character)) { bDigitsAndWhitespace = false; break; }
        }
    if (bDigitsAndWhitespace && Digits.Len()<=6 && Digits!=Pasted)
    { bUpdatingOtpText = true; OtpCode->SetText(FText::FromString(Digits)); bUpdatingOtpText = false; }
    OtpSubmit->SetIsEnabled(Account && !Account->IsBusy() && DominonlineAccountProtocol::ValidSignupCode(OtpCode->GetText().ToString()));
}
void UDominonlineAccountWidget::HandleOtpCommitted(const FText&, ETextCommit::Type Method)
{
    if (Method==ETextCommit::OnEnter && Account && DominonlineAccountProtocol::ValidSignupCode(OtpCode->GetText().ToString())) HandleOtpSubmit();
}
void UDominonlineAccountWidget::RefreshResendLabel()
{
    if (!OtpResendLabel) return;
    const int32 Remaining = Account ? Account->GetSignupResendSecondsRemaining() : 0;
    OtpResendLabel->SetText(DominoText::Text(Remaining>0 ? DominoText::Format(TEXT("YENİ KOD — %d san."),Remaining) : TEXT("YENİ KOD GÖNDƏR")));
    OtpResend->SetIsEnabled(Account && Account->HasPendingEmailConfirmation() && !Account->IsBusy() && Remaining==0);
    if (GetWorld())
    {
        auto& Timers = GetWorld()->GetTimerManager();
        if (Remaining>0 && OtpForm->GetVisibility()==ESlateVisibility::Visible && !Timers.IsTimerActive(ResendUiTimer))
            Timers.SetTimer(ResendUiTimer,this,&UDominonlineAccountWidget::RefreshResendLabel,1.f,true);
        else if (Remaining==0 || OtpForm->GetVisibility()!=ESlateVisibility::Visible) Timers.ClearTimer(ResendUiTimer);
    }
}
void UDominonlineAccountWidget::ResetPasswordVisibility()
{
    for (auto* Input : {Password.Get(),Confirmation.Get(),NewPassword.Get(),NewConfirmation.Get()}) if (Input) Input->SetIsPassword(true);
    for (auto* Caption : {PasswordVisibilityLabel.Get(),ConfirmationVisibilityLabel.Get(),NewPasswordVisibilityLabel.Get(),NewConfirmationVisibilityLabel.Get()})
        if (Caption) Caption->SetText(DominoText::Text(TEXT("GÖSTƏR")));
}
void UDominonlineAccountWidget::TogglePasswordVisibility()
{
    Password->SetIsPassword(!Password->GetIsPassword()); PasswordVisibilityLabel->SetText(DominoText::Text(Password->GetIsPassword() ? TEXT("GÖSTƏR") : TEXT("GİZLƏT")));
}
void UDominonlineAccountWidget::ToggleConfirmationVisibility()
{
    Confirmation->SetIsPassword(!Confirmation->GetIsPassword()); ConfirmationVisibilityLabel->SetText(DominoText::Text(Confirmation->GetIsPassword() ? TEXT("GÖSTƏR") : TEXT("GİZLƏT")));
}
void UDominonlineAccountWidget::ToggleNewPasswordVisibility()
{
    NewPassword->SetIsPassword(!NewPassword->GetIsPassword()); NewPasswordVisibilityLabel->SetText(DominoText::Text(NewPassword->GetIsPassword() ? TEXT("GÖSTƏR") : TEXT("GİZLƏT")));
}
void UDominonlineAccountWidget::ToggleNewConfirmationVisibility()
{
    NewConfirmation->SetIsPassword(!NewConfirmation->GetIsPassword()); NewConfirmationVisibilityLabel->SetText(DominoText::Text(NewConfirmation->GetIsPassword() ? TEXT("GÖSTƏR") : TEXT("GİZLƏT")));
}
void UDominonlineAccountWidget::HandleViewportResize(FViewport* Viewport,uint32)
{
    if (GetWorld() && GetWorld()->GetGameViewport() && GetWorld()->GetGameViewport()->Viewport!=Viewport) return;
    UpdateResponsiveLayout();
}
void UDominonlineAccountWidget::HandleKeyboardShown(FPlatformRect Rect)
{
    bKeyboardVisible = true; KeyboardLeft = Rect.Left; KeyboardTop = Rect.Top; KeyboardRight = Rect.Right; KeyboardBottom = Rect.Bottom;
    UpdateResponsiveLayout();
}
void UDominonlineAccountWidget::HandleKeyboardHidden()
{
    bKeyboardVisible = false; KeyboardInset = 0.f; UpdateResponsiveLayout();
}
void UDominonlineAccountWidget::UpdateResponsiveLayout(FVector2D LayoutSize)
{
    if (!AuthCardFrame || !UtilityCardFrame) return;
    const FVector2D ViewportPixels=UWidgetLayoutLibrary::GetViewportSize(this);
    const float ViewportScale=FMath::Max(0.1f,UWidgetLayoutLibrary::GetViewportScale(this));
    if (LayoutSize.X<1.f || LayoutSize.Y<1.f) LayoutSize=LayoutViewportSize;
    if (LayoutSize.X<1.f || LayoutSize.Y<1.f) LayoutSize=ViewportPixels/ViewportScale;
    if (LayoutSize.X<1.f || LayoutSize.Y<1.f) LayoutSize=FVector2D(1280.f,720.f);
    const FVector2D SafeGeometrySize=LayoutLayers ? LayoutLayers->GetCachedGeometry().GetLocalSize() : FVector2D::ZeroVector;
    const bool bHasSafeGeometry=SafeGeometrySize.X>0.f && SafeGeometrySize.Y>0.f
        && SafeGeometrySize.X<=LayoutSize.X+1.f && SafeGeometrySize.Y<=LayoutSize.Y+1.f;
    const FVector2D SafeSize=bHasSafeGeometry ? SafeGeometrySize : LayoutSize;
    LayoutViewportSize=LayoutSize; LayoutSafeSize=SafeGeometrySize;
    // Only convert to physical pixels when this geometry belongs to the live
    // viewport. Offscreen widgets can have a completely different target size.
    const bool bLiveViewport=ViewportPixels.X>0.f && ViewportPixels.Y>0.f
        && (ViewportPixels/ViewportScale).Equals(LayoutSize,2.f);
    const float PixelScale=bLiveViewport ? ViewportScale : 1.f;
    const FVector2D Pixels=LayoutSize*PixelScale;
    const float Width=static_cast<float>(SafeSize.X);
    const float Height=static_cast<float>(SafeSize.Y);
    // Some Android IMEs resize the viewport below its width. That reduced height
    // is not an orientation change; retain the screen layout until dismissal.
    if (!bKeyboardVisible) bPortraitLayout = LayoutSize.Y>LayoutSize.X;
    const float DesktopDesignScale=FMath::Min(Width/1280.f,Height/720.f);
    const float PortraitCardWidth=FMath::Max(200.f,Width-FMath::Max(32.f/PixelScale,static_cast<float>(LayoutSize.X)*0.08f));
    const FVector2D Design=DominoMobilePresentation::DesignSize(FIntPoint(FMath::RoundToInt(LayoutSize.X),FMath::RoundToInt(LayoutSize.Y)));
    const float DesignWidth=static_cast<float>(Design.X);
    const float DesignHeight=static_cast<float>(Design.Y);
    const float DesignScale=FMath::Min(Width/DesignWidth,Height/DesignHeight);
    const float CardDesignWidth=bPortraitLayout?624.f:980.f;
    AuthDesignFrame->SetWidthOverride(CardDesignWidth);
    const float ColumnWidth=bPortraitLayout?576.f:462.f;
    AuthColumns->SetWrapSize(CardDesignWidth-40.f);AuthFieldsColumn->SetWidthOverride(ColumnWidth);AuthActionsColumn->SetWidthOverride(ColumnWidth);
    UtilityColumns->SetWrapSize(CardDesignWidth-48.f);UtilitySummaryColumn->SetWidthOverride(ColumnWidth-8.f);UtilityActionsColumn->SetWidthOverride(ColumnWidth-8.f);
    // Match the menu canvas scale without changing the account card's
    // physical width or shrinking its action-button touch targets.
    UtilityDesignFrame->SetWidthOverride(CardDesignWidth);
    AuthCardFrame->SetWidthOverride(bPortraitLayout ? PortraitCardWidth : 980.f*DesktopDesignScale);
    UtilityCardFrame->SetWidthOverride(bPortraitLayout ? PortraitCardWidth : 980.f*DesktopDesignScale);
    const float WelcomeWidth=bPortraitLayout ? 672.f : 380.f;
    const float WelcomeTop=bPortraitLayout ? 130.f : 122.f;
    ProfileFrame->SetWidthOverride(WelcomeWidth*DesignScale); ProfileFrame->SetHeightOverride(200.f*DesignScale);
    ProfileDesignFrame->SetWidthOverride(WelcomeWidth); ProfileDesignFrame->SetHeightOverride(200.f);
    if (auto* WelcomeSlot=Cast<UOverlaySlot>(ProfileFrame->Slot))
    {
        const float Left=FMath::Max(0.f,(Width-DesignWidth*DesignScale)*0.5f)+24.f*DesignScale;
        const float Top=FMath::Max(0.f,(Height-DesignHeight*DesignScale)*0.5f)+WelcomeTop*DesignScale;
        WelcomeSlot->SetPadding(FMargin(Left,Top,0,0));
    }
    if (auto* IdentityCanvasSlot=Cast<UCanvasPanelSlot>(ProfileIdentityFrame->Slot))
    { IdentityCanvasSlot->SetPosition(FVector2D(18.f,12.f)); IdentityCanvasSlot->SetSize(FVector2D(bPortraitLayout ? 532.f : 344.f,110.f)); }
    if (auto* SettingsCanvasSlot=Cast<UCanvasPanelSlot>(ProfileSettingsFrame->Slot))
    { SettingsCanvasSlot->SetPosition(bPortraitLayout ? FVector2D(558.f,19.f) : FVector2D(294.f,124.f)); SettingsCanvasSlot->SetSize(bPortraitLayout ? FVector2D(96.f,96.f) : FVector2D(68.f,68.f)); }
    if (auto* BalanceCanvasSlot=Cast<UCanvasPanelSlot>(ProfileBalanceFrame->Slot))
    { BalanceCanvasSlot->SetPosition(FVector2D(18.f,132.f)); BalanceCanvasSlot->SetSize(FVector2D(bPortraitLayout ? 636.f : 268.f,52.f)); }
    ProfileWelcomeLabel->SetVisibility(ESlateVisibility::Visible);
    ProfileContextLabel->SetVisibility(bPortraitLayout ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    auto NameFont = ProfileDisplayName->GetFont();
    NameFont.Size = bPortraitLayout ? 29 : 23;
    ProfileDisplayName->SetFont(NameFont);
    auto LevelFont = ProfileLevelCompact->GetFont(); LevelFont.Size = bPortraitLayout ? 20 : 16;
    ProfileLevelCompact->SetFont(LevelFont);
    auto CoinFont = ProfileBalance->GetFont(); CoinFont.Size = bPortraitLayout ? 24 : 20;
    ProfileBalance->SetFont(CoinFont);
    ProfileLabel->SetWrapTextAt(ColumnWidth-90.f);
    KeyboardInset = 0.f;
    if (bKeyboardVisible && KeyboardRight>KeyboardLeft && KeyboardBottom>KeyboardTop && KeyboardTop>0)
    {
        // Android passes decor-view pixel coordinates. Map them to the render
        // viewport width, including mobile content scaling. If adjustResize has
        // already shortened the viewport, overlap becomes zero (no double inset).
        const float CoordinateScale = static_cast<float>(Pixels.X)/FMath::Max(1,KeyboardRight-KeyboardLeft);
        const float Overlap = FMath::Max(0.f,static_cast<float>(Pixels.Y)-KeyboardTop*CoordinateScale);
        KeyboardInset = FMath::Clamp(Overlap/PixelScale,0.f,FMath::Max(0.f,Height-160.f));
    }
    Gate->SetPadding(FMargin(0,0,0,KeyboardInset)); UtilityGate->SetPadding(FMargin(0,0,0,KeyboardInset));
    Refresh(); ForceLayoutPrepass();
    if (bKeyboardVisible) ScrollFocusedInputIntoView();
}
void UDominonlineAccountWidget::ScrollFocusedInputIntoView()
{
    for (auto* Input : {Username.Get(),DisplayName.Get(),Email.Get(),Password.Get(),Confirmation.Get(),OtpCode.Get(),NewPassword.Get(),NewConfirmation.Get(),RenameName.Get()})
        if (Input && (Input->HasKeyboardFocus() || Input->HasFocusedDescendants()))
        {
            auto* Scroll = (Input==NewPassword || Input==NewConfirmation || Input==RenameName) ? UtilityScroll.Get() : AuthScroll.Get();
            Scroll->ScrollWidgetIntoView(Input,false,EDescendantScrollDestination::Center,16.f); return;
        }
}
#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineAccountWidget::ClickGuestForTest() { if (GuestSignIn) GuestSignIn->OnClicked.Broadcast(); }
void UDominonlineAccountWidget::ExitGuestForTest() { if (GuestExit) GuestExit->OnClicked.Broadcast(); }
bool UDominonlineAccountWidget::IsGuestExitVisibleForTest() const { return GuestExit && GuestExit->GetVisibility() == ESlateVisibility::Visible; }
bool UDominonlineAccountWidget::IsGuestFeedbackVisibleForTest() const { return GuestFeedback && GuestFeedback->GetVisibility() == ESlateVisibility::Visible; }
FString UDominonlineAccountWidget::GetGuestFeedbackForTest() const { return GuestFeedback ? GuestFeedback->GetText().ToString() : FString(); }
void UDominonlineAccountWidget::ShowProfileForTest()
{
    HandleProfileMenu();
    // Product verification captures the same account sheet as a real user.
    // The older typography tour can still opt into its diagnostic specimen.
    if (!FParse::Param(FCommandLine::Get(),TEXT("Master100Visual")))
        ProfileUtilityLabel->SetText(FText::FromString(ProfileUtilityLabel->GetText().ToString()+TEXT("\n\nQA şrift sınağı:\nƏ ə   Ğ ğ   İ i   I ı\nÖ ö   Ş ş   Ü ü   Ç ç")));
}
void UDominonlineAccountWidget::FillLoginForTest(const FString& InEmail, const FString& InPassword) { Email->SetText(FText::FromString(InEmail)); Password->SetText(FText::FromString(InPassword)); }
bool UDominonlineAccountWidget::IsGoogleSignInVisibleForTest() const { return GoogleSignIn && GoogleSignIn->GetVisibility()==ESlateVisibility::Visible; }
bool UDominonlineAccountWidget::IsGoogleSignInEnabledForTest() const { return GoogleSignIn && GoogleSignIn->GetIsEnabled(); }
bool UDominonlineAccountWidget::IsAdminEntryVisibleForTest() const { return AdminEntry && AdminEntry->GetVisibility() == ESlateVisibility::Visible; }
bool UDominonlineAccountWidget::IsAdminScreenVisibleForTest() const { return UtilityGate && UtilityGate->GetVisibility() == ESlateVisibility::Visible && bAdminScreen; }
bool UDominonlineAccountWidget::IsProfileScreenVisibleForTest() const { return UtilityGate && UtilityGate->GetVisibility() == ESlateVisibility::Visible && bProfileScreen; }
FString UDominonlineAccountWidget::GetCompactProfileNameForTest() const { return ProfileDisplayName ? ProfileDisplayName->GetText().ToString() : FString(); }
FString UDominonlineAccountWidget::GetCompactLevelForTest() const { return ProfileLevelCompact ? ProfileLevelCompact->GetText().ToString() : FString(); }
FString UDominonlineAccountWidget::GetCompactCoinForTest() const { return ProfileBalance ? ProfileBalance->GetText().ToString() : FString(); }
bool UDominonlineAccountWidget::ArePasswordFieldsEmptyForTest() const { return NewPassword->GetText().IsEmpty() && NewConfirmation->GetText().IsEmpty(); }
void UDominonlineAccountWidget::ChangePasswordForTest(const FString& PasswordValue,const FString& ConfirmationValue)
{ NewPassword->SetText(FText::FromString(PasswordValue)); NewConfirmation->SetText(FText::FromString(ConfirmationValue)); HandlePasswordSubmit(); }
bool UDominonlineAccountWidget::IsOtpScreenVisibleForTest() const { return OtpForm && OtpForm->GetVisibility()==ESlateVisibility::Visible; }
void UDominonlineAccountWidget::FillOtpForTest(const FString& Code) { OtpCode->SetText(FText::FromString(Code)); }
void UDominonlineAccountWidget::ApplyKeyboardForTest(const FPlatformRect& Rect,bool bVisible) { if (bVisible) HandleKeyboardShown(Rect); else HandleKeyboardHidden(); }
#endif

void UDominonlineAccountWidget::HandleRenameSave()
{
    if (Account) Account->RenameDisplayName(RenameName->GetText().ToString());
}
void UDominonlineAccountWidget::HandleForgotPassword()
{
    if (!Account || Account->IsBusy()) return;
    bRegister = false; bRecoverScreen = true;
    Password->SetText(FText::GetEmpty()); Confirmation->SetText(FText::GetEmpty());
    ResetPasswordVisibility(); Refresh(); Email->SetKeyboardFocus();
}
