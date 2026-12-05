#include "DominoAdminPanelWidget.h"

#include "DominoAdminProtocol.h"
#include "DominoGlass.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.h"
#include "DominoUiMotion.h"
#include "DominonlineTournamentSubsystem.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"

using ESection = UDominoAdminSubsystem::ESection;

namespace DominoAdminUi
{
    struct FInputSpec { const TCHAR* Name; const TCHAR* Hint; bool bNumber; };
    const FInputSpec InputSpecs[] = {
        {TEXT("Search"), TEXT("Ad, istifadəçi adı və ya ID"), false},
        {TEXT("Amount"), TEXT("Miqdar (məs. 500)"), true},
        {TEXT("Reason"), TEXT("Səbəb (3–200 simvol)"), false},
        {TEXT("NewName"), TEXT("Yeni görünən ad"), false},
        {TEXT("MsgTitle"), TEXT("Mesaj başlığı"), false},
        {TEXT("MsgBody"), TEXT("Mesaj mətni"), false},
        {TEXT("BanDays"), TEXT("Gün (boş = daimi)"), true},
        {TEXT("AnnTitle"), TEXT("Elan başlığı (1–80)"), false},
        {TEXT("AnnBody"), TEXT("Elan mətni (0–500)"), false},
    };
    const TCHAR* Styles[] = { TEXT("info"), TEXT("event"), TEXT("warning"), TEXT("maintenance") };
    const int32 Durations[] = { 1, 24, 72, 168 };
    const TCHAR* DurationLabels[] = { TEXT("1 saat"), TEXT("1 gün"), TEXT("3 gün"), TEXT("7 gün") };
    void AddSlot(UHorizontalBox* Row, UWidget* Widget, bool bFill = false, float Left = 8.f)
    {
        UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Widget);
        S->SetVerticalAlignment(VAlign_Center);
        S->SetPadding(FMargin(Left, 0.f, 0.f, 0.f));
        if (bFill) S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    }
    FString PlayerName(const FDominoAdminPlayerRow& Row)
    {
        return Row.DisplayName.IsEmpty() ? Row.Username : Row.DisplayName;
    }
}

void UDominoAdminActionButton::Configure(UDominoAdminPanelWidget* InOwner, const FString& InAction)
{
    ActionOwner = InOwner; Action = InAction;
    OnClicked.AddUniqueDynamic(this, &UDominoAdminActionButton::Click);
}
void UDominoAdminActionButton::Click() { if (ActionOwner) ActionOwner->Act(Action); }

TSharedRef<SWidget> UDominoAdminPanelWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) Build();
    return Super::RebuildWidget();
}

void UDominoAdminPanelWidget::Configure(UDominoAdminSubsystem* InAdmin)
{
    if (Admin == InAdmin) return;
    if (Admin) Admin->OnAdminChanged.Remove(AdminHandle);
    Admin = InAdmin;
    if (Admin) AdminHandle = Admin->OnAdminChanged.AddUObject(this, &UDominoAdminPanelWidget::Rebuild);
    Rebuild();
}

void UDominoAdminPanelWidget::NativeConstruct()
{
    Super::NativeConstruct();
    MenuLayerGuard.Acquire(this);
    if (!Admin && GetGameInstance()) Configure(GetGameInstance()->GetSubsystem<UDominoAdminSubsystem>());
    SetIsFocusable(true); SetKeyboardFocus();
    if (GetOwningPlayer()) SetUserFocus(GetOwningPlayer());
}

void UDominoAdminPanelWidget::NativeDestruct()
{
    if (Admin) Admin->OnAdminChanged.Remove(AdminHandle);
    MenuLayerGuard.Release();
    Super::NativeDestruct();
}

UTextBlock* UDominoAdminPanelWidget::Label(const FString& Text, int32 Size, const FLinearColor& Color, bool bServerText)
{
    auto* Result = WidgetTree->ConstructWidget<UTextBlock>();
    DominoPresentationStyle::Text(Result, Size, Color);
    // Server text (names, reasons, announcement bodies) is plain culture-invariant data, never markup.
    Result->SetText(bServerText ? FText::AsCultureInvariant(Text) : DominoText::Text(Text));
    Result->SetAutoWrapText(true);
    Result->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Result;
}

UDominoAdminActionButton* UDominoAdminPanelWidget::MakeAction(const FString& Caption, const FString& Action, int32 Kind, bool bServerCaption)
{
    auto* Result = WidgetTree->ConstructWidget<UDominoAdminActionButton>();
    Result->Configure(this, Action);
    DominoUi::StyleButton(Result, static_cast<DominoUi::EButtonKind>(FMath::Clamp(Kind, 0, 3)));
    DominoUiMotion::AttachPress(Result);
    auto Style = Result->GetStyle();
    Style.SetNormalPadding(FMargin(12.f, 8.f)).SetPressedPadding(FMargin(12.f, 9.f, 12.f, 7.f));
    Result->SetStyle(Style);
    Result->SetTouchMethod(EButtonTouchMethod::PreciseTap);
    auto* Text = Label(Caption, 17, DominoPresentationStyle::TextMain, bServerCaption);
    Text->SetJustification(ETextJustify::Center);
    Text->SetColorAndOpacity(FSlateColor::UseForeground());
    Result->SetContent(Text);
    const bool bAlwaysOn = Action == TEXT("close") || Action == TEXT("cancel") || Action.StartsWith(TEXT("tab:"));
    Result->SetIsEnabled(bAlwaysOn || !(Admin && Admin->IsWriting()));
    return Result;
}

UWidget* UDominoAdminPanelWidget::Touch(UWidget* Content, float Width)
{
    auto* Box = DominoUi::TouchTarget(*WidgetTree, Content, 56.f);
    if (Width > 0.f) Box->SetWidthOverride(Width);
    return Box;
}

UWidget* UDominoAdminPanelWidget::Field(FName Name, float Width)
{
    UEditableTextBox* Input = Inputs.FindRef(Name);
    auto* Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetHeightOverride(56.f);
    if (Width > 0.f) Box->SetWidthOverride(Width);
    if (Input) { Input->RemoveFromParent(); Box->SetContent(Input); }
    return Box;
}

UDominoAdminActionButton* UDominoAdminPanelWidget::MakeRow(const FString& Title, const FString& Detail, const FString& Action, const FString& Chip, bool bChipGold)
{
    auto* Row = WidgetTree->ConstructWidget<UDominoAdminActionButton>();
    Row->Configure(this, Action);
    DominoUi::StyleTile(Row, false);
    DominoUiMotion::AttachPress(Row);
    auto Style = Row->GetStyle(); Style.SetNormalPadding(FMargin(14.f, 6.f)).SetPressedPadding(FMargin(14.f, 7.f, 14.f, 5.f)); Row->SetStyle(Style);
    Row->SetIsEnabled(!(Admin && Admin->IsWriting()));
    auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>(); Row->SetContent(Line);
    if (auto* S = Cast<UButtonSlot>(Line->Slot)) { S->SetHorizontalAlignment(HAlign_Fill); S->SetVerticalAlignment(VAlign_Center); }
    auto* Copy = WidgetTree->ConstructWidget<UVerticalBox>();
    auto* TitleText = Label(Title, 17, DominoPresentationStyle::Ivory, true);
    TitleText->SetAutoWrapText(false); TitleText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
    Copy->AddChildToVerticalBox(TitleText);
    if (!Detail.IsEmpty())
    {
        auto* DetailText = Label(Detail, 14, DominoPresentationStyle::TextDim, true);
        DetailText->SetAutoWrapText(false); DetailText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        Copy->AddChildToVerticalBox(DetailText);
    }
    DominoAdminUi::AddSlot(Line, Copy, true, 0.f);
    if (!Chip.IsEmpty())
        DominoAdminUi::AddSlot(Line, DominoUi::MakeChip(*WidgetTree, FText::AsCultureInvariant(Chip), bChipGold ? DominoUi::EChipTone::Gold : DominoUi::EChipTone::Danger, 13));
    return Row;
}

UHorizontalBox* UDominoAdminPanelWidget::MiniPager(const TCHAR* Prefix, int32& Page, int32 Items, int32 PerPage)
{
    const int32 Pages = DominoUi::PageCount(Items, PerPage);
    Page = FMath::Clamp(Page, 0, Pages - 1);
    auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
    if (Pages <= 1) { Row->SetVisibility(ESlateVisibility::Collapsed); return Row; }
    auto* Prev = MakeAction(TEXT("‹"), FString(Prefix) + TEXT(":-1"), 1, true);
    auto* Next = MakeAction(TEXT("›"), FString(Prefix) + TEXT(":1"), 1, true);
    Prev->SetIsEnabled(Page > 0); Next->SetIsEnabled(Page + 1 < Pages);
    DominoAdminUi::AddSlot(Row, Touch(Prev, 72.f), false, 0.f);
    auto* Text = Label(FString::Printf(TEXT("%d / %d"), Page + 1, Pages), 16, DominoPresentationStyle::TextDim, true);
    Text->SetJustification(ETextJustify::Center);
    DominoAdminUi::AddSlot(Row, Text, true);
    DominoAdminUi::AddSlot(Row, Touch(Next, 72.f));
    return Row;
}

void UDominoAdminPanelWidget::Columns(UVerticalBox*& Left, UVerticalBox*& Right)
{
    auto* Wrap = WidgetTree->ConstructWidget<UWrapBox>();
    Wrap->SetExplicitWrapSize(true); Wrap->SetWrapSize(bPortrait ? 660.f : 1196.f);
    Body->AddChildToVerticalBox(Wrap);
    const float Width = bPortrait ? 640.f : 584.f;
    for (UVerticalBox** Column : {&Left, &Right})
    {
        *Column = WidgetTree->ConstructWidget<UVerticalBox>();
        auto* Box = WidgetTree->ConstructWidget<USizeBox>(); Box->SetWidthOverride(Width); Box->SetContent(*Column);
        Wrap->AddChildToWrapBox(Box)->SetPadding(FMargin(0.f, 0.f, bPortrait ? 0.f : 12.f, bPortrait ? 10.f : 0.f));
    }
}

UHorizontalBox* UDominoAdminPanelWidget::ButtonRow(const TArray<UWidget*>& Buttons)
{
    auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
    for (int32 I = 0; I < Buttons.Num(); ++I) DominoAdminUi::AddSlot(Row, Touch(Buttons[I]), true, I == 0 ? 0.f : 8.f);
    return Row;
}

void UDominoAdminPanelWidget::Build()
{
    using namespace DominoPresentationStyle;
    SetIsFocusable(true);
    auto* Canvas = LandscapeCanvas(WidgetTree);
    WidgetTree->RootWidget->SetVisibility(ESlateVisibility::Visible);
    DesignSize = Cast<USizeBox>(Canvas->GetParent());
    auto* Shade = DominoUi::MakeModalScrim(*WidgetTree, TEXT("AdminScrim"), .78f);
    auto* ShadeSlot = Canvas->AddChildToCanvas(Shade);
    ShadeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); ShadeSlot->SetOffsets(FMargin(0.f));
    LayoutPanel = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Strong, TEXT("AdminPanel"));
    DominoUiMotion::EnterPanel(LayoutPanel);
    LayoutPanel->SetPadding(FMargin(20.f));
    auto* PanelSlot = Canvas->AddChildToCanvas(LayoutPanel);
    PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); PanelSlot->SetOffsets(FMargin(24.f));
    auto* Content = WidgetTree->ConstructWidget<UVerticalBox>();
    LayoutPanel->SetContent(Content);

    // Header: close, title, live status (server errors in Azerbaijani).
    auto* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
    Content->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
    auto* Back = MakeAction(FString(), TEXT("close"), 1);
    auto* Arrow = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
    Arrow->Configure(EDominoPresentationGlyph::Back, 28.f, TextMain); Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
    Back->SetContent(Arrow); Back->SetToolTipText(DominoText::Text(TEXT("GERİ")));
    DominoAdminUi::AddSlot(Header, Touch(Back, 68.f), false, 0.f);
    auto* Title = Label(TEXT("Admin · GM"), 28, AntiqueGold);
    BrandText(Title, 28); Title->SetColorAndOpacity(AntiqueGold); Title->SetAutoWrapText(false);
    DominoAdminUi::AddSlot(Header, Title, false, 16.f);
    StatusText = Label(FString(), 16, Mint, true);
    StatusText->SetJustification(ETextJustify::Right);
    DominoAdminUi::AddSlot(Header, StatusText, true, 16.f);

    // Section tabs are routed buttons so each one carries its section.
    auto* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
    const TCHAR* TabNames[] = {TEXT("Panel"), TEXT("Oyunçular"), TEXT("Elanlar"), TEXT("Hesabatlar"), TEXT("Ayarlar")};
    for (int32 I = 0; I < 5; ++I)
    {
        auto* Tab = MakeAction(TabNames[I], FString::Printf(TEXT("tab:%d"), I), 1);
        TabButtons.Add(Tab);
        DominoAdminUi::AddSlot(Tabs, Touch(Tab), true, I == 0 ? 0.f : 4.f);
    }
    Content->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AdminBody"));
    Content->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    for (const auto& Spec : DominoAdminUi::InputSpecs)
    {
        auto* Edit = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), FName(*(FString(TEXT("AdminInput")) + Spec.Name)));
        DominoPresentationStyle::Input(Edit);
        Edit->SetHintText(DominoText::Text(Spec.Hint));
        Edit->SetClearKeyboardFocusOnCommit(false);
        if (Spec.bNumber) Edit->KeyboardType = EVirtualKeyboardType::Number;
        Inputs.Add(Spec.Name, Edit);
    }

    // Confirmation layer: every GM write stops here first.
    ConfirmLayer = DominoUi::MakeModalScrim(*WidgetTree, TEXT("AdminConfirm"), .7f);
    auto* ConfirmSlot = Canvas->AddChildToCanvas(ConfirmLayer);
    ConfirmSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); ConfirmSlot->SetOffsets(FMargin(0.f));
    ConfirmLayer->SetHorizontalAlignment(HAlign_Center); ConfirmLayer->SetVerticalAlignment(VAlign_Center);
    auto* ConfirmCard = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Strong);
    ConfirmCard->SetPadding(FMargin(24.f));
    auto* ConfirmSize = WidgetTree->ConstructWidget<USizeBox>(); ConfirmSize->SetWidthOverride(600.f); ConfirmSize->SetContent(ConfirmCard);
    ConfirmLayer->SetContent(ConfirmSize);
    auto* ConfirmStack = WidgetTree->ConstructWidget<UVerticalBox>(); ConfirmCard->SetContent(ConfirmStack);
    auto* ConfirmHeading = Label(TEXT("Təsdiqlə"), 24, AntiqueGold); BrandText(ConfirmHeading, 24); ConfirmHeading->SetColorAndOpacity(AntiqueGold);
    ConfirmStack->AddChildToVerticalBox(ConfirmHeading);
    ConfirmText = Label(FString(), 19, TextMain, true);
    ConfirmStack->AddChildToVerticalBox(ConfirmText)->SetPadding(FMargin(0.f, 12.f, 0.f, 18.f));
    auto* Yes = MakeAction(TEXT("TƏSDİQLƏ"), TEXT("confirm"), 3);
    auto* No = MakeAction(TEXT("LƏĞV ET"), TEXT("cancel"), 1);
    ConfirmStack->AddChildToVerticalBox(ButtonRow({No, Yes}));
    ConfirmLayer->SetVisibility(ESlateVisibility::Collapsed);

    const FVector2D Viewport = GetWorld() ? UWidgetLayoutLibrary::GetViewportSize(this) : FVector2D::ZeroVector;
    LastViewport = FIntPoint(FMath::RoundToInt(Viewport.X), FMath::RoundToInt(Viewport.Y));
    bPortrait = LastViewport.Y > LastViewport.X;
    DesignSize->SetWidthOverride(bPortrait ? 720.f : 1280.f); DesignSize->SetHeightOverride(bPortrait ? 1280.f : 720.f);
}

void UDominoAdminPanelWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    const FVector2D Size = Geometry.GetLocalSize();
    const FIntPoint Viewport(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y));
    if (!DesignSize || Viewport.X <= 0 || Viewport.Y <= 0 || Viewport == LastViewport) return;
    LastViewport = Viewport;
    const bool bNewPortrait = Viewport.Y > Viewport.X;
    if (bNewPortrait == bPortrait) return;
    bPortrait = bNewPortrait; PageA = PageB = 0;
    DesignSize->SetWidthOverride(bPortrait ? 720.f : 1280.f); DesignSize->SetHeightOverride(bPortrait ? 1280.f : 720.f);
    Rebuild();
}

FReply UDominoAdminPanelWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back)
    {
        if (ConfirmLayer && ConfirmLayer->GetVisibility() == ESlateVisibility::Visible) Act(TEXT("cancel"));
        else if (Section == ESection::Players && Admin && Admin->HasPlayer()) Act(TEXT("results"));
        else Close();
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UDominoAdminPanelWidget::Close()
{
    if (Admin) Admin->Hide(); else RemoveFromParent();
}

void UDominoAdminPanelWidget::ShowSection(ESection InSection)
{
    Section = InSection; PageA = PageB = 0; SelectedReport.Empty();
    LoadSection();
    Rebuild();
}

void UDominoAdminPanelWidget::LoadSection()
{
    if (!Admin) return;
    switch (Section)
    {
    case ESection::Dashboard: Admin->LoadDashboard(); break;
    case ESection::Announcements: case ESection::Settings: Admin->LoadConfig(); break;
    case ESection::Reports: Admin->LoadReports(); break;
    default: break;
    }
}

FString UDominoAdminPanelWidget::InputText(FName Name) const
{
    const UEditableTextBox* Input = Inputs.FindRef(Name);
    return Input ? Input->GetText().ToString().TrimStartAndEnd() : FString();
}

int64 UDominoAdminPanelWidget::InputNumber(FName Name) const
{
    const FString Text = InputText(Name).Replace(TEXT(" "), TEXT(""));
    if (Text.IsEmpty() || Text.Len() > 9) return 0;
    for (const TCHAR C : Text) if (!FChar::IsDigit(C)) return 0;
    return FCString::Atoi64(*Text);
}

void UDominoAdminPanelWidget::Ask(const FString& Question, TFunction<void()> OnConfirm)
{
    PendingConfirm = MoveTemp(OnConfirm);
    ConfirmText->SetText(FText::AsCultureInvariant(Question));
    ConfirmLayer->SetVisibility(ESlateVisibility::Visible);
}

void UDominoAdminPanelWidget::Act(const FString& Action)
{
    if (!Admin) { if (Action == TEXT("close")) Close(); return; }
    FString Verb = Action, Arg;
    Action.Split(TEXT(":"), &Verb, &Arg);
    UDominoAdminSubsystem* A = Admin;
    const FDominoAdminPlayerCard& P = A->GetPlayer();
    const FString Target = P.Row.Id;
    const FString TargetName = DominoAdminUi::PlayerName(P.Row);
    const FString Reason = InputText(TEXT("Reason"));

    if (Verb == TEXT("close")) { Close(); return; }
    if (Verb == TEXT("cancel")) { PendingConfirm = nullptr; ConfirmLayer->SetVisibility(ESlateVisibility::Collapsed); return; }
    if (Verb == TEXT("confirm"))
    {
        ConfirmLayer->SetVisibility(ESlateVisibility::Collapsed);
        TFunction<void()> Run = MoveTemp(PendingConfirm); PendingConfirm = nullptr;
        if (Run) Run();
        Rebuild();
        return;
    }
    if (Verb == TEXT("tab")) { ShowSection(static_cast<ESection>(FMath::Clamp(FCString::Atoi(*Arg), 0, 4))); return; }
    if (Verb == TEXT("refresh")) { LoadSection(); if (Section == ESection::Players && A->HasPlayer()) A->OpenPlayer(Target); return; }
    if (Verb == TEXT("pa")) { PageA += FCString::Atoi(*Arg); Rebuild(); return; }
    if (Verb == TEXT("pb")) { PageB += FCString::Atoi(*Arg); Rebuild(); return; }
    if (Verb == TEXT("tournaments"))
    {
        if (auto* GI = GetGameInstance()) if (auto* T = GI->GetSubsystem<UDominonlineTournamentSubsystem>()) T->Show(true);
        return;
    }
    if (Verb == TEXT("unlock_mine"))
    {
        Ask(DominoText::String(TEXT("Bütün kosmetik əşyalar sənin hesabında açılsın?")), [A]() { A->UnlockAllMine(); });
        return;
    }
    if (Verb == TEXT("search")) { PageA = 0; A->SearchPlayers(InputText(TEXT("Search"))); return; }
    if (Verb == TEXT("open")) { PlayerTab = 0; PageA = PageB = 0; A->OpenPlayer(Arg); return; }
    if (Verb == TEXT("self")) { PlayerTab = 0; PageA = PageB = 0; Section = ESection::Players; A->OpenPlayer(A->GetOwnUserId()); Rebuild(); return; }
    if (Verb == TEXT("results")) { A->ClosePlayer(); PageA = 0; return; }
    if (Verb == TEXT("ptab")) { PlayerTab = FMath::Clamp(FCString::Atoi(*Arg), 0, 4); PageA = PageB = 0; Rebuild(); return; }
    if (Verb == TEXT("amount")) { if (UEditableTextBox* In = Inputs.FindRef(TEXT("Amount"))) In->SetText(FText::AsCultureInvariant(Arg)); return; }
    if (Verb == TEXT("coins") || Verb == TEXT("xp"))
    {
        const int64 Amount = InputNumber(TEXT("Amount"));
        const bool bTake = Arg == TEXT("take");
        const int64 Delta = bTake ? -Amount : Amount;
        if (Amount <= 0 || Amount > 1000000) { A->AdjustCoins(Target, 0, Reason); return; } // shows the amount rule
        const FString Question = Verb == TEXT("xp")
            ? DominoText::Format(TEXT("%s oyunçusuna %s XP verilsin?"), *TargetName, *DominoAdminProtocol::FormatNumber(Amount))
            : bTake ? DominoText::Format(TEXT("%s oyunçusundan %s coin alınsın?"), *TargetName, *DominoAdminProtocol::FormatNumber(Amount))
                    : DominoText::Format(TEXT("%s oyunçusuna %s coin verilsin?"), *TargetName, *DominoAdminProtocol::FormatNumber(Amount));
        const bool bXp = Verb == TEXT("xp");
        Ask(Question, [A, Target, Delta, Reason, bXp]() { if (bXp) A->AdjustXp(Target, Delta, Reason); else A->AdjustCoins(Target, Delta, Reason); });
        return;
    }
    if (Verb == TEXT("grant") || Verb == TEXT("revoke"))
    {
        const bool bGrant = Verb == TEXT("grant");
        FString Name = Arg;
        for (const auto& C : A->GetCosmetics()) if (C.ItemKey == Arg && !C.DisplayName.IsEmpty()) Name = C.DisplayName;
        for (const auto& I : P.Inventory) if (I.ItemKey == Arg && !I.DisplayName.IsEmpty()) Name = I.DisplayName;
        Ask(bGrant ? DominoText::Format(TEXT("%s oyunçusuna \"%s\" verilsin?"), *TargetName, *Name)
                   : DominoText::Format(TEXT("%s oyunçusundan \"%s\" geri alınsın?"), *TargetName, *Name),
            [A, Target, Arg, Reason, bGrant]() { if (bGrant) A->GrantItem(Target, Arg, Reason); else A->RevokeItem(Target, Arg, Reason); });
        return;
    }
    if (Verb == TEXT("unlock_for"))
    {
        Ask(DominoText::Format(TEXT("%s oyunçusuna bütün kosmetik əşyalar açılsın?"), *TargetName), [A, Target]() { A->UnlockAllFor(Target); });
        return;
    }
    if (Verb == TEXT("rename"))
    {
        const FString NewName = InputText(TEXT("NewName"));
        Ask(DominoText::Format(TEXT("%s oyunçusunun adı \"%s\" olsun?"), *TargetName, *NewName), [A, Target, NewName, Reason]() { A->RenamePlayer(Target, NewName, Reason); });
        return;
    }
    if (Verb == TEXT("message"))
    {
        const FString Title = InputText(TEXT("MsgTitle")), Text = InputText(TEXT("MsgBody"));
        Ask(DominoText::Format(TEXT("%s oyunçusuna mesaj göndərilsin: \"%s\"?"), *TargetName, *Title), [this, A, Target, Title, Text]()
        {
            if (A->SendPlayerMessage(Target, Title, Text))
                for (const TCHAR* Name : {TEXT("MsgTitle"), TEXT("MsgBody")}) if (UEditableTextBox* In = Inputs.FindRef(Name)) In->SetText(FText::GetEmpty());
        });
        return;
    }
    if (Verb == TEXT("ban") || Verb == TEXT("unban"))
    {
        const bool bBan = Verb == TEXT("ban");
        const int32 Days = static_cast<int32>(InputNumber(TEXT("BanDays")));
        const FString Question = !bBan ? DominoText::Format(TEXT("%s oyunçusunun bloku açılsın?"), *TargetName)
            : Days > 0 ? DominoText::Format(TEXT("%s oyunçusu %d gün bloklansın?"), *TargetName, Days)
                       : DominoText::Format(TEXT("%s oyunçusu daimi bloklansın?"), *TargetName);
        Ask(Question, [A, Target, bBan, Reason, Days]() { A->SetBan(Target, bBan, Reason, Days); });
        return;
    }
    if (Verb == TEXT("style")) { AnnouncementStyle = Arg; Rebuild(); return; }
    if (Verb == TEXT("dur")) { AnnouncementHours = FMath::Clamp(FCString::Atoi(*Arg), 1, 60 * 24); Rebuild(); return; }
    if (Verb == TEXT("publish"))
    {
        const FString Title = InputText(TEXT("AnnTitle")), Text = InputText(TEXT("AnnBody"));
        const FString Style = AnnouncementStyle; const int32 Hours = AnnouncementHours;
        Ask(DominoText::Format(TEXT("Bütün oyunçulara elan yayımlansın: \"%s\"?"), *Title), [this, A, Title, Text, Style, Hours]()
        {
            if (A->PublishAnnouncement(Title, Text, Style, Hours))
                for (const TCHAR* Name : {TEXT("AnnTitle"), TEXT("AnnBody")}) if (UEditableTextBox* In = Inputs.FindRef(Name)) In->SetText(FText::GetEmpty());
        });
        return;
    }
    if (Verb == TEXT("end"))
    {
        FString Title = Arg;
        for (const auto& Ann : A->GetConfig().Announcements) if (Ann.Id == Arg) Title = Ann.Title;
        Ask(DominoText::Format(TEXT("\"%s\" elanı indi bitirilsin?"), *Title), [A, Arg]() { A->EndAnnouncement(Arg); });
        return;
    }
    if (Verb == TEXT("report")) { SelectedReport = Arg; Rebuild(); return; }
    if (Verb == TEXT("reports")) { SelectedReport.Empty(); Rebuild(); return; }
    if (Verb == TEXT("report_player")) { Section = ESection::Players; PlayerTab = 0; PageA = PageB = 0; A->OpenPlayer(Arg); Rebuild(); return; }
    if (Verb == TEXT("resolve"))
    {
        Ask(DominoText::String(TEXT("Hesabat baxılmış kimi bağlansın? Məzmunu audit jurnalında qalır.")), [this, A, Arg, Reason]()
        {
            if (A->ResolveReport(Arg, Reason)) SelectedReport.Empty();
        });
        return;
    }
    if (Verb == TEXT("cup"))
    {
        const bool bOn = Arg == TEXT("on");
        Ask(DominoText::String(bOn ? TEXT("Həftəlik Çay Kuboku açılsın?") : TEXT("Həftəlik Çay Kuboku bağlansın?")), [A, bOn]() { A->SetWeeklyCup(bOn); });
        return;
    }
}

void UDominoAdminPanelWidget::Rebuild()
{
    if (!Body) return;
    for (auto& Pair : Inputs) if (Pair.Value) Pair.Value->RemoveFromParent();
    Body->ClearChildren();
    const int32 Selected = static_cast<int32>(Section);
    for (int32 I = 0; I < TabButtons.Num(); ++I)
        if (TabButtons[I]) { if (I == Selected) DominoUi::StyleTile(TabButtons[I], true); else DominoUi::StyleButton(TabButtons[I], DominoUi::EButtonKind::Secondary); }
    const FString Status = Admin ? Admin->GetStatus() : FString();
    StatusText->SetText(FText::AsCultureInvariant(Admin && Admin->IsLoading() && Status.IsEmpty() ? DominoText::String(TEXT("Yüklənir…")) : Status));
    StatusText->SetColorAndOpacity(Admin && Admin->IsStatusError() ? DominoPresentationStyle::DangerText : DominoPresentationStyle::Mint);
    if (!Admin || !Admin->CanAdmin())
    {
        Body->AddChildToVerticalBox(Label(TEXT("Admin hüququ yoxdur."), 20, DominoPresentationStyle::DangerText));
        return;
    }
    switch (Section)
    {
    case ESection::Dashboard: BuildDashboard(); break;
    case ESection::Players: if (Admin->HasPlayer()) BuildPlayerCard(); else BuildPlayers(); break;
    case ESection::Announcements: BuildAnnouncements(); break;
    case ESection::Reports: BuildReports(); break;
    case ESection::Settings: BuildSettings(); break;
    }
}

void UDominoAdminPanelWidget::BuildDashboard()
{
    using namespace DominoPresentationStyle;
    UVerticalBox* Left = nullptr; UVerticalBox* Right = nullptr; Columns(Left, Right);
    Left->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("SERVER İNDİ")), bPortrait))->SetPadding(FMargin(0, 0, 0, 6));
    auto* Grid = WidgetTree->ConstructWidget<UWrapBox>(); Grid->SetExplicitWrapSize(true); Grid->SetWrapSize(bPortrait ? 640.f : 584.f);
    Left->AddChildToVerticalBox(Grid);
    const auto& Stats = Admin->GetDashboard();
    if (Stats.IsEmpty()) Left->AddChildToVerticalBox(Label(Admin->IsLoading() ? TEXT("Yüklənir…") : TEXT("Məlumat yoxdur. YENİLƏ düyməsinə toxun."), 17, TextDim));
    for (const auto& Stat : Stats)
    {
        auto* Tile = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel);
        Tile->SetPadding(FMargin(10.f, 6.f));
        auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(); Tile->SetContent(Stack);
        auto* Value = Label(Stat.Value, 22, AntiqueGold, true); BrandText(Value, 22); Value->SetColorAndOpacity(AntiqueGold); Value->SetAutoWrapText(false);
        Stack->AddChildToVerticalBox(Value);
        auto* Caption = Label(Stat.Label, 13, TextDim); Caption->SetAutoWrapText(false); Caption->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        Stack->AddChildToVerticalBox(Caption);
        auto* Box = WidgetTree->ConstructWidget<USizeBox>(); Box->SetWidthOverride(bPortrait ? 206.f : 186.f); Box->SetHeightOverride(70.f); Box->SetContent(Tile);
        Grid->AddChildToWrapBox(Box)->SetPadding(FMargin(0, 0, 6, 6));
    }
    Right->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("SON ADMİN ƏMƏLİYYATLARI")), bPortrait))->SetPadding(FMargin(0, 0, 0, 6));
    const auto& Log = Admin->GetAuditLog();
    const int32 Lines = FMath::Min(Log.Num(), bPortrait ? 6 : 4);
    for (int32 I = 0; I < Lines; ++I)
    {
        auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
        auto* Title = Label(Log[I].Title, 16, TextMain, true); Title->SetAutoWrapText(false); Title->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        DominoAdminUi::AddSlot(Line, Title, true, 0.f);
        DominoAdminUi::AddSlot(Line, Label(Log[I].Detail, 14, TextDim, true));
        Right->AddChildToVerticalBox(Line)->SetPadding(FMargin(0, 3));
    }
    if (Log.IsEmpty()) Right->AddChildToVerticalBox(Label(TEXT("Hələ qeyd yoxdur."), 16, TextDim));
    Right->AddChildToVerticalBox(ButtonRow({MakeAction(TEXT("MƏNİM KARTIM"), TEXT("self"), 1), MakeAction(TEXT("YENİLƏ"), TEXT("refresh"), 1)}))->SetPadding(FMargin(0, 12, 0, 0));
    Right->AddChildToVerticalBox(Touch(MakeAction(TEXT("BÜTÜN ƏŞYALARI MƏNƏ AÇ"), TEXT("unlock_mine"), 0)))->SetPadding(FMargin(0, 8, 0, 0));
    Right->AddChildToVerticalBox(Touch(MakeAction(TEXT("TURNİRLƏRİ İDARƏ ET"), TEXT("tournaments"), 1)))->SetPadding(FMargin(0, 8, 0, 0));
}

void UDominoAdminPanelWidget::BuildPlayers()
{
    using namespace DominoPresentationStyle;
    auto* SearchRow = WidgetTree->ConstructWidget<UHorizontalBox>();
    DominoAdminUi::AddSlot(SearchRow, Field(TEXT("Search")), true, 0.f);
    DominoAdminUi::AddSlot(SearchRow, Touch(MakeAction(TEXT("AXTAR"), TEXT("search"), 0), 180.f));
    Body->AddChildToVerticalBox(SearchRow)->SetPadding(FMargin(0, 0, 0, 10));
    const auto& Rows = Admin->GetSearchResults();
    const int32 PerPage = bPortrait ? 12 : 5;
    UHorizontalBox* Pager = MiniPager(TEXT("pa"), PageA, Rows.Num(), PerPage);
    for (int32 I = PageA * PerPage; I < FMath::Min(Rows.Num(), (PageA + 1) * PerPage); ++I)
    {
        const auto& R = Rows[I];
        FString Chip; bool bGold = false;
        if (!R.BannedUntil.IsEmpty()) Chip = DominoText::String(TEXT("BLOK"));
        else if (R.bAdmin) { Chip = DominoText::String(TEXT("ADMİN")); bGold = true; }
        const FString Title = DominoAdminUi::PlayerName(R) + (R.Username.IsEmpty() ? FString() : TEXT("  @") + R.Username);
        const FString Detail = DominoText::Format(TEXT("Səviyyə %d · %s coin"), static_cast<int32>(R.Level), *DominoAdminProtocol::FormatNumber(R.Coins));
        Body->AddChildToVerticalBox(MakeRow(Title, Detail, TEXT("open:") + R.Id, Chip, bGold))->SetPadding(FMargin(0, 0, 0, 6));
    }
    if (Rows.IsEmpty())
        Body->AddChildToVerticalBox(Label(TEXT("Oyunçunun adını, istifadəçi adını və ya ID-sini yaz, sonra AXTAR."), 17, TextDim))->SetPadding(FMargin(4, 8));
    Body->AddChildToVerticalBox(Pager)->SetPadding(FMargin(0, 4, 0, 0));
}

void UDominoAdminPanelWidget::BuildPlayerCard()
{
    using namespace DominoPresentationStyle;
    const auto& P = Admin->GetPlayer();
    const bool bSelf = P.Row.Id == Admin->GetOwnUserId();
    // Top bar: back to results, name, sub-sections.
    auto* Top = WidgetTree->ConstructWidget<UHorizontalBox>();
    DominoAdminUi::AddSlot(Top, Touch(MakeAction(TEXT("‹ NƏTİCƏLƏR"), TEXT("results"), 1), bPortrait ? 150.f : 170.f), false, 0.f);
    auto* Name = Label(DominoAdminUi::PlayerName(P.Row) + (bSelf ? DominoText::String(TEXT(" (sən)")) : FString()), 22, AntiqueGold, true);
    BrandText(Name, 22); Name->SetColorAndOpacity(AntiqueGold); Name->SetAutoWrapText(false); Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
    DominoAdminUi::AddSlot(Top, Name, true, 12.f);
    Body->AddChildToVerticalBox(Top)->SetPadding(FMargin(0, 0, 0, 8));
    const TCHAR* SubTabs[] = {TEXT("Məlumat"), TEXT("Coin / XP"), TEXT("Əşyalar"), TEXT("Ad / Mesaj"), TEXT("Blok")};
    auto* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
    for (int32 I = 0; I < 5; ++I)
    {
        auto* Tab = MakeAction(SubTabs[I], FString::Printf(TEXT("ptab:%d"), I), 1);
        if (I == PlayerTab) DominoUi::StyleTile(Tab, true);
        DominoAdminUi::AddSlot(Tabs, Touch(Tab), true, I == 0 ? 0.f : 4.f);
    }
    Body->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0, 0, 0, 10));
    UVerticalBox* Left = nullptr; UVerticalBox* Right = nullptr;
    auto Fact = [&](UVerticalBox* Column, const TCHAR* Caption, const FString& Value)
    {
        auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
        auto* CaptionText = Label(Caption, 15, TextDim); CaptionText->SetAutoWrapText(false);
        auto* CaptionBox = WidgetTree->ConstructWidget<USizeBox>(); CaptionBox->SetWidthOverride(170.f); CaptionBox->SetContent(CaptionText);
        DominoAdminUi::AddSlot(Line, CaptionBox, false, 0.f);
        auto* ValueText = Label(Value.IsEmpty() ? FString(TEXT("—")) : Value, 16, TextMain, true);
        ValueText->SetAutoWrapText(false); ValueText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        DominoAdminUi::AddSlot(Line, ValueText, true);
        Column->AddChildToVerticalBox(Line)->SetPadding(FMargin(0, bPortrait ? 2.f : 0.f));
    };
    auto Lines = [&](UVerticalBox* Column, const TCHAR* Heading, const TArray<FDominoAdminLine>& Items, int32 Max)
    {
        Column->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(Heading), bPortrait))->SetPadding(FMargin(0, 6, 0, 2));
        for (int32 I = 0; I < FMath::Min(Max, Items.Num()); ++I)
        {
            auto* Text = Label(Items[I].Title + TEXT("  ·  ") + Items[I].Detail, 14, TextMain, true);
            Text->SetAutoWrapText(false); Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
            Column->AddChildToVerticalBox(Text)->SetPadding(FMargin(0, 1));
        }
        if (Items.IsEmpty()) Column->AddChildToVerticalBox(Label(TEXT("Yoxdur."), 14, TextDim));
    };
    switch (PlayerTab)
    {
    case 0:
    {
        Columns(Left, Right);
        Fact(Left, TEXT("İstifadəçi adı"), TEXT("@") + P.Row.Username);
        Fact(Left, TEXT("ID"), P.Row.Id);
        Fact(Left, TEXT("Səviyyə / XP"), FString::Printf(TEXT("%lld · %s XP"), P.Row.Level, *DominoAdminProtocol::FormatNumber(P.Xp)));
        Fact(Left, TEXT("Coin"), DominoAdminProtocol::FormatNumber(P.Row.Coins));
        Fact(Left, TEXT("Reytinq"), P.Rating);
        Fact(Left, TEXT("Klub"), P.Club);
        Fact(Left, TEXT("Qeydiyyat"), DominoAdminProtocol::ShortTime(P.CreatedAt));
        Fact(Left, TEXT("Son görülmə"), DominoAdminProtocol::ShortTime(P.LastSeenAt));
        Fact(Left, TEXT("Rol"), DominoText::String(P.Row.bAdmin ? TEXT("Admin") : TEXT("Oyunçu")));
        Fact(Left, TEXT("Blok"), P.Row.BannedUntil.IsEmpty() ? DominoText::String(TEXT("Yoxdur"))
            : DominoAdminProtocol::ShortTime(P.Row.BannedUntil) + TEXT(" · ") + P.Row.BanReason);
        Fact(Left, TEXT("Şikayətlər"), DominoText::Format(TEXT("ona qarşı %d · onun yazdığı %d"), P.ReportsAgainst.Num(), static_cast<int32>(P.ReportsMadeCount)));
        Fact(Left, TEXT("Fair play"), DominoText::Format(TEXT("%d bayraq"), P.FairPlayFlagCount));
        Lines(Right, TEXT("SON COİN"), P.CoinTx, bPortrait ? 5 : 3);
        Lines(Right, TEXT("SON MATÇLAR"), P.Matches, bPortrait ? 4 : 2);
        Lines(Right, TEXT("ŞİKAYƏTLƏR"), P.ReportsAgainst, bPortrait ? 4 : 2);
        break;
    }
    case 1:
    {
        Columns(Left, Right);
        Left->AddChildToVerticalBox(Label(DominoText::Format(TEXT("İndi: %s coin · %s XP · səviyyə %d"), *DominoAdminProtocol::FormatNumber(P.Row.Coins),
            *DominoAdminProtocol::FormatNumber(P.Xp), static_cast<int32>(P.Row.Level)), 17, TextMain, true))->SetPadding(FMargin(0, 0, 0, 8));
        Left->AddChildToVerticalBox(Field(TEXT("Amount")))->SetPadding(FMargin(0, 0, 0, 6));
        Left->AddChildToVerticalBox(ButtonRow({MakeAction(TEXT("100"), TEXT("amount:100"), 1, true), MakeAction(TEXT("500"), TEXT("amount:500"), 1, true),
            MakeAction(TEXT("1000"), TEXT("amount:1000"), 1, true), MakeAction(TEXT("5000"), TEXT("amount:5000"), 1, true)}))->SetPadding(FMargin(0, 0, 0, 6));
        Left->AddChildToVerticalBox(Field(TEXT("Reason")));
        Right->AddChildToVerticalBox(Touch(MakeAction(TEXT("+ COİN VER"), TEXT("coins:give"), 0)))->SetPadding(FMargin(0, 0, 0, 8));
        auto* Take = MakeAction(TEXT("− COİN AL"), TEXT("coins:take"), 3);
        if (bSelf) Take->SetIsEnabled(false);
        Right->AddChildToVerticalBox(Touch(Take))->SetPadding(FMargin(0, 0, 0, 8));
        Right->AddChildToVerticalBox(Touch(MakeAction(TEXT("+ XP VER"), TEXT("xp:give"), 0)))->SetPadding(FMargin(0, 0, 0, 8));
        Right->AddChildToVerticalBox(Label(TEXT("Hər dəyişiklik audit jurnalına yazılır və oyunçu mesaj alır."), 14, TextDim));
        break;
    }
    case 2:
    {
        auto* Top2 = WidgetTree->ConstructWidget<UHorizontalBox>();
        DominoAdminUi::AddSlot(Top2, Field(TEXT("Reason")), true, 0.f);
        DominoAdminUi::AddSlot(Top2, Touch(MakeAction(TEXT("HAMISINI AÇ"), TEXT("unlock_for"), 0), 220.f));
        Body->AddChildToVerticalBox(Top2)->SetPadding(FMargin(0, 0, 0, 8));
        Columns(Left, Right);
        const int32 PerPage = bPortrait ? 5 : 3;
        Left->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("ONDA OLANLAR · TOXUN = GERİ AL")), bPortrait))->SetPadding(FMargin(0, 0, 0, 4));
        UHorizontalBox* PagerA = MiniPager(TEXT("pa"), PageA, P.Inventory.Num(), PerPage);
        for (int32 I = PageA * PerPage; I < FMath::Min(P.Inventory.Num(), (PageA + 1) * PerPage); ++I)
        {
            const auto& Item = P.Inventory[I];
            const bool bProtected = Item.ItemKey == TEXT("name_standard");
            auto* Row = MakeRow(Item.DisplayName.IsEmpty() ? Item.ItemKey : Item.DisplayName, Item.Category + TEXT(" · ") + Item.Source,
                TEXT("revoke:") + Item.ItemKey, Item.Quantity > 1 ? FString::Printf(TEXT("×%lld"), Item.Quantity) : FString(), true);
            if (bProtected) Row->SetIsEnabled(false);
            Left->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 0, 0, 5));
        }
        if (P.Inventory.IsEmpty()) Left->AddChildToVerticalBox(Label(TEXT("Əşya yoxdur."), 15, TextDim));
        Left->AddChildToVerticalBox(PagerA);
        Right->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("KATALOQ · TOXUN = VER")), bPortrait))->SetPadding(FMargin(0, 0, 0, 4));
        const auto& Catalog = Admin->GetCosmetics();
        UHorizontalBox* PagerB = MiniPager(TEXT("pb"), PageB, Catalog.Num(), PerPage);
        for (int32 I = PageB * PerPage; I < FMath::Min(Catalog.Num(), (PageB + 1) * PerPage); ++I)
        {
            const auto& C = Catalog[I];
            const bool bOwned = P.Inventory.ContainsByPredicate([&C](const FDominoAdminItem& It) { return It.ItemKey == C.ItemKey; });
            Right->AddChildToVerticalBox(MakeRow(C.DisplayName.IsEmpty() ? C.ItemKey : C.DisplayName,
                C.Category + TEXT(" · ") + C.Rarity + TEXT(" · ") + DominoAdminProtocol::FormatNumber(C.CoinPrice) + TEXT(" coin"),
                TEXT("grant:") + C.ItemKey, bOwned ? DominoText::String(TEXT("VAR")) : FString(), true))->SetPadding(FMargin(0, 0, 0, 5));
        }
        if (Catalog.IsEmpty()) Right->AddChildToVerticalBox(Label(Admin->IsLoading() ? TEXT("Yüklənir…") : TEXT("Kataloq boşdur."), 15, TextDim));
        Right->AddChildToVerticalBox(PagerB);
        break;
    }
    case 3:
    {
        Columns(Left, Right);
        Left->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("ADI DƏYİŞ")), bPortrait))->SetPadding(FMargin(0, 0, 0, 4));
        Left->AddChildToVerticalBox(Field(TEXT("NewName")))->SetPadding(FMargin(0, 0, 0, 6));
        Left->AddChildToVerticalBox(Field(TEXT("Reason")))->SetPadding(FMargin(0, 0, 0, 6));
        Left->AddChildToVerticalBox(Touch(MakeAction(TEXT("ADI DƏYİŞ"), TEXT("rename"), 0)));
        Right->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("ŞƏXSİ MESAJ")), bPortrait))->SetPadding(FMargin(0, 0, 0, 4));
        Right->AddChildToVerticalBox(Field(TEXT("MsgTitle")))->SetPadding(FMargin(0, 0, 0, 6));
        Right->AddChildToVerticalBox(Field(TEXT("MsgBody")))->SetPadding(FMargin(0, 0, 0, 6));
        Right->AddChildToVerticalBox(Touch(MakeAction(TEXT("MESAJ GÖNDƏR"), TEXT("message"), 0)));
        break;
    }
    default:
    {
        Columns(Left, Right);
        const bool bBanned = !P.Row.BannedUntil.IsEmpty();
        Left->AddChildToVerticalBox(Label(bBanned
            ? DominoText::Format(TEXT("Bloklanıb: %s tarixinədək. Səbəb: %s"), *DominoAdminProtocol::ShortTime(P.Row.BannedUntil), *P.Row.BanReason)
            : DominoText::String(TEXT("Oyunçu bloklanmayıb.")), 18, bBanned ? DangerText : TextMain, true))->SetPadding(FMargin(0, 0, 0, 10));
        Left->AddChildToVerticalBox(Label(TEXT("Blok oyunçunu bütün cihazlardan çıxarır. Adminləri və özünü bloklamaq olmaz."), 15, TextDim));
        Right->AddChildToVerticalBox(Field(TEXT("Reason")))->SetPadding(FMargin(0, 0, 0, 6));
        Right->AddChildToVerticalBox(Field(TEXT("BanDays")))->SetPadding(FMargin(0, 0, 0, 6));
        auto* Ban = MakeAction(TEXT("BLOKLA"), TEXT("ban"), 3);
        if (bSelf || P.Row.bAdmin) Ban->SetIsEnabled(false);
        auto* Unban = MakeAction(TEXT("BLOKU AÇ"), TEXT("unban"), 1);
        Unban->SetIsEnabled(bBanned && !(Admin->IsWriting()));
        Right->AddChildToVerticalBox(ButtonRow({Ban, Unban}));
        break;
    }
    }
}

void UDominoAdminPanelWidget::BuildAnnouncements()
{
    using namespace DominoPresentationStyle;
    UVerticalBox* Left = nullptr; UVerticalBox* Right = nullptr; Columns(Left, Right);
    Left->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("YENİ ELAN · HAMI GÖRÜR")), bPortrait))->SetPadding(FMargin(0, 0, 0, 4));
    Left->AddChildToVerticalBox(Field(TEXT("AnnTitle")))->SetPadding(FMargin(0, 0, 0, 6));
    Left->AddChildToVerticalBox(Field(TEXT("AnnBody")))->SetPadding(FMargin(0, 0, 0, 6));
    TArray<UWidget*> StyleButtons, DurationButtons;
    for (const TCHAR* Style : DominoAdminUi::Styles)
    {
        auto* B = MakeAction(DominoAdminProtocol::StyleLabel(Style), FString(TEXT("style:")) + Style, 1, true);
        if (AnnouncementStyle == Style) DominoUi::StyleTile(B, true);
        StyleButtons.Add(B);
    }
    for (int32 I = 0; I < 4; ++I)
    {
        auto* B = MakeAction(DominoAdminUi::DurationLabels[I], FString::Printf(TEXT("dur:%d"), DominoAdminUi::Durations[I]), 1);
        if (AnnouncementHours == DominoAdminUi::Durations[I]) DominoUi::StyleTile(B, true);
        DurationButtons.Add(B);
    }
    Left->AddChildToVerticalBox(ButtonRow(StyleButtons))->SetPadding(FMargin(0, 0, 0, 6));
    Left->AddChildToVerticalBox(ButtonRow(DurationButtons))->SetPadding(FMargin(0, 0, 0, 8));
    Left->AddChildToVerticalBox(Touch(MakeAction(TEXT("ELANI YAYIMLA"), TEXT("publish"), 0)));
    Right->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("AKTİV VƏ PLANLI · TOXUN = BİTİR")), bPortrait))->SetPadding(FMargin(0, 0, 0, 4));
    const auto& Items = Admin->GetConfig().Announcements;
    const int32 PerPage = bPortrait ? 6 : 4;
    UHorizontalBox* Pager = MiniPager(TEXT("pa"), PageA, Items.Num(), PerPage);
    for (int32 I = PageA * PerPage; I < FMath::Min(Items.Num(), (PageA + 1) * PerPage); ++I)
    {
        const auto& A = Items[I];
        Right->AddChildToVerticalBox(MakeRow(A.Title, DominoAdminProtocol::StyleLabel(A.Style) + TEXT(" · ") + DominoAdminProtocol::ShortTime(A.StartsAt)
            + TEXT(" – ") + DominoAdminProtocol::ShortTime(A.EndsAt), TEXT("end:") + A.Id))->SetPadding(FMargin(0, 0, 0, 5));
    }
    if (Items.IsEmpty()) Right->AddChildToVerticalBox(Label(Admin->IsLoading() ? TEXT("Yüklənir…") : TEXT("Hazırda elan yoxdur."), 16, TextDim));
    Right->AddChildToVerticalBox(Pager);
}

void UDominoAdminPanelWidget::BuildReports()
{
    using namespace DominoPresentationStyle;
    const auto& Reports = Admin->GetReports();
    if (const FDominoAdminReport* R = SelectedReport.IsEmpty() ? nullptr : Reports.FindByPredicate([this](const FDominoAdminReport& It) { return It.Id == SelectedReport; }))
    {
        Body->AddChildToVerticalBox(Touch(MakeAction(TEXT("‹ SİYAHI"), TEXT("reports"), 1), 170.f))->SetPadding(FMargin(0, 0, 0, 10));
        auto* Card = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel); Card->SetPadding(FMargin(16.f, 12.f));
        Body->AddChildToVerticalBox(Card)->SetPadding(FMargin(0, 0, 0, 10));
        auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Stack);
        Stack->AddChildToVerticalBox(Label(DominoText::Format(TEXT("Şikayət olunan: %s (cəmi %d şikayət)"), *R->TargetName, static_cast<int32>(R->TargetReportCount)), 19, AntiqueGold, true));
        Stack->AddChildToVerticalBox(Label(DominoText::Format(TEXT("Şikayət edən: %s · %s"), *R->ReporterName, *DominoAdminProtocol::ShortTime(R->CreatedAt)), 16, TextDim, true));
        Stack->AddChildToVerticalBox(Label(R->Reason, 18, TextMain, true))->SetPadding(FMargin(0, 8, 0, 0));
        if (!R->Details.IsEmpty()) Stack->AddChildToVerticalBox(Label(R->Details, 16, TextMain, true))->SetPadding(FMargin(0, 4, 0, 0));
        Body->AddChildToVerticalBox(Field(TEXT("Reason")))->SetPadding(FMargin(0, 0, 0, 8));
        Body->AddChildToVerticalBox(ButtonRow({MakeAction(TEXT("OYUNÇUNU AÇ"), TEXT("report_player:") + R->Target, 1),
            MakeAction(TEXT("HESABATI BAĞLA"), TEXT("resolve:") + R->Id, 3)}));
        return;
    }
    const int32 PerPage = bPortrait ? 12 : 6;
    UHorizontalBox* Pager = MiniPager(TEXT("pa"), PageA, Reports.Num(), PerPage);
    for (int32 I = PageA * PerPage; I < FMath::Min(Reports.Num(), (PageA + 1) * PerPage); ++I)
    {
        const auto& R = Reports[I];
        FString Detail = R.Reason + TEXT(" · ") + DominoAdminProtocol::ShortTime(R.CreatedAt);
        if (!R.Details.IsEmpty()) Detail += TEXT(" · ") + R.Details;
        Body->AddChildToVerticalBox(MakeRow(R.TargetName + TEXT("  ←  ") + R.ReporterName, Detail, TEXT("report:") + R.Id,
            R.TargetReportCount > 1 ? FString::Printf(TEXT("×%lld"), R.TargetReportCount) : FString()))->SetPadding(FMargin(0, 0, 0, 5));
    }
    if (Reports.IsEmpty()) Body->AddChildToVerticalBox(Label(Admin->IsLoading() ? TEXT("Yüklənir…") : TEXT("Açıq şikayət yoxdur."), 17, TextDim));
    Body->AddChildToVerticalBox(Pager);
}

void UDominoAdminPanelWidget::BuildSettings()
{
    using namespace DominoPresentationStyle;
    UVerticalBox* Left = nullptr; UVerticalBox* Right = nullptr; Columns(Left, Right);
    const auto& C = Admin->GetConfig();
    Left->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("HƏFTƏLİK ÇAY KUBOKU")), bPortrait))->SetPadding(FMargin(0, 0, 0, 4));
    if (Admin->HasConfig() && C.bHasWeeklyCup)
    {
        Left->AddChildToVerticalBox(Label(C.bWeeklyCupEnabled ? TEXT("İndi açıqdır.") : TEXT("İndi bağlıdır."), 18, C.bWeeklyCupEnabled ? Success : DangerText))->SetPadding(FMargin(0, 0, 0, 6));
        Left->AddChildToVerticalBox(Touch(MakeAction(C.bWeeklyCupEnabled ? TEXT("KUBOKU BAĞLA") : TEXT("KUBOKU AÇ"),
            C.bWeeklyCupEnabled ? TEXT("cup:off") : TEXT("cup:on"), C.bWeeklyCupEnabled ? 3 : 0)));
    }
    else Left->AddChildToVerticalBox(Label(Admin->IsLoading() ? TEXT("Yüklənir…") : TEXT("Məlumat yoxdur."), 16, TextDim));
    Left->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("FAIR PLAY")), bPortrait))->SetPadding(FMargin(0, 14, 0, 4));
    Left->AddChildToVerticalBox(Label(!C.bHasFairPlay ? TEXT("—") : C.bFairPlayEnforce ? TEXT("Cəzalar tətbiq olunur.") : TEXT("Yalnız müşahidə rejimi."), 17, TextMain));
    Left->AddChildToVerticalBox(Touch(MakeAction(TEXT("TURNİRLƏRİ İDARƏ ET"), TEXT("tournaments"), 1)))->SetPadding(FMargin(0, 14, 0, 0));
    Right->AddChildToVerticalBox(DominoUi::MakeSectionLabel(*WidgetTree, DominoText::Text(TEXT("MÖVSÜMLƏR")), bPortrait))->SetPadding(FMargin(0, 0, 0, 4));
    for (int32 I = 0; I < FMath::Min(C.Seasons.Num(), bPortrait ? 8 : 5); ++I)
    {
        Right->AddChildToVerticalBox(Label(C.Seasons[I].Title, 17, TextMain, true));
        Right->AddChildToVerticalBox(Label(C.Seasons[I].Detail, 14, TextDim, true))->SetPadding(FMargin(0, 0, 0, 6));
    }
    if (C.Seasons.IsEmpty()) Right->AddChildToVerticalBox(Label(TEXT("Yoxdur."), 15, TextDim));
    Right->AddChildToVerticalBox(Touch(MakeAction(TEXT("YENİLƏ"), TEXT("refresh"), 1)))->SetPadding(FMargin(0, 10, 0, 0));
}

#if WITH_DEV_AUTOMATION_TESTS
bool UDominoAdminPanelWidget::HasActionForTest(const FString& Action) const
{
    bool bFound = false;
    if (WidgetTree) WidgetTree->ForEachWidget([&](UWidget* W)
    {
        if (auto* B = Cast<UDominoAdminActionButton>(W); B && B->GetAction() == Action && B->GetIsEnabled()) bFound = true;
    });
    return bFound;
}
bool UDominoAdminPanelWidget::ClickActionForTest(const FString& Action)
{
    if (!HasActionForTest(Action)) return false;
    Act(Action); return true;
}
void UDominoAdminPanelWidget::SetInputForTest(FName Name, const FString& Value)
{
    if (UEditableTextBox* In = Inputs.FindRef(Name)) In->SetText(FText::FromString(Value));
}
bool UDominoAdminPanelWidget::IsConfirmOpenForTest() const { return ConfirmLayer && ConfirmLayer->GetVisibility() == ESlateVisibility::Visible; }
FString UDominoAdminPanelWidget::GetConfirmTextForTest() const { return ConfirmText ? ConfirmText->GetText().ToString() : FString(); }
FString UDominoAdminPanelWidget::GetStatusForTest() const { return StatusText ? StatusText->GetText().ToString() : FString(); }
void UDominoAdminPanelWidget::SetPortraitForTest(bool bInPortrait)
{
    LastViewport = bInPortrait ? FIntPoint(720, 1280) : FIntPoint(1280, 720);
    if (bPortrait == bInPortrait) return;
    bPortrait = bInPortrait; PageA = PageB = 0;
    if (DesignSize) { DesignSize->SetWidthOverride(bPortrait ? 720.f : 1280.f); DesignSize->SetHeightOverride(bPortrait ? 1280.f : 720.f); }
    Rebuild();
}
void UDominoAdminPanelWidget::GetFitForTest(float& Desired, float& Available) const
{
    Desired = LayoutPanel && LayoutPanel->GetContent() ? LayoutPanel->GetContent()->GetDesiredSize().Y : 0.f;
    Available = (bPortrait ? 1280.f : 720.f) - 48.f - 40.f;
}
FString UDominoAdminPanelWidget::GetAllTextForTest() const
{
    FString Out;
    if (WidgetTree) WidgetTree->ForEachWidget([&Out](UWidget* W) { if (auto* T = Cast<UTextBlock>(W)) Out += T->GetText().ToString() + TEXT("\n"); });
    return Out;
}
#endif
