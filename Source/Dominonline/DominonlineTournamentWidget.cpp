#include "DominonlineTournamentWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "DominoTileFaceWidget.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Dom/JsonObject.h"
#include "DominoGuestFeature.h"
#include "DominoMobilePresentation.h"
#include "DominoPresentationStyle.h"
#include "DominoStitchBackdrop.h"
#include "DominoText.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineMatchRoutingSubsystem.h"
#include "DominonlineTournamentMatchTypes.h"
#include "DominonlineTournamentOperationsSubsystem.h"
#include "DominonlineTournamentSubsystem.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"
#include "Internationalization/Internationalization.h"
namespace DominonlineTournamentUI
{
const FLinearColor Walnut = DominoPresentationStyle::GlassSheet, Gold = DominoPresentationStyle::AntiqueGold,
                   Ivory = DominoPresentationStyle::Ivory;
bool Portrait(UWidgetTree *Tree)
{
    const auto *Owner = Tree->GetTypedOuter<UDominonlineTournamentWidget>();
    return Owner && Owner->IsPortraitPresentation();
}
int32 FontSize(UWidgetTree *Tree, int32 Size)
{
    return Portrait(Tree) ? FMath::RoundToInt(Size * 1.5f) : Size;
}
FString StatusName(const FString &S)
{
    if (S == TEXT("draft"))
        return DominoText::String(TEXT("Qaralama"));
    if (S == TEXT("registration_open"))
        return DominoText::String(TEXT("Qeydiyyat açıqdır"));
    if (S == TEXT("registration_closed"))
        return DominoText::String(TEXT("Qeydiyyat bağlanıb"));
    if (S == TEXT("in_progress"))
        return DominoText::String(TEXT("Davam edir"));
    if (S == TEXT("completed"))
        return DominoText::String(TEXT("Tamamlanıb"));
    return DominoText::String(TEXT("Ləğv edilib"));
}
FString FormatName(const FString &F)
{
    return F == TEXT("league") ? DominoText::String(TEXT("Liqa · xal sistemi"))
                               : DominoText::String(TEXT("Tək eliminasiya"));
}
FString Coin(int64 N)
{
    return DominoText::Format(TEXT("%lld Coin"), static_cast<long long>(N));
}
FString OptionName(const FString &Key, const FString &V)
{
    if (Key == TEXT("format"))
        return FormatName(V);
    if (Key == TEXT("team_mode"))
        return DominoText::String(V == TEXT("team_2v2") ? TEXT("Komanda 2v2") : TEXT("Solo 1v1"));
    if (Key == TEXT("team_entry_fee_policy"))
        return V == TEXT("per_team") ? DominoText::String(TEXT("Yalnız kapitan ödəyir"))
                                     : DominoText::String(TEXT("Hər oyunçu ödəyir"));
    if (Key == TEXT("is_visible") || Key == TEXT("allow_withdrawal") || Key == TEXT("check_in_required"))
        return V == TEXT("true") ? DominoText::String(TEXT("Bəli")) : DominoText::String(TEXT("Xeyr"));
    if (Key == TEXT("refund_policy"))
    {
        if (V == TEXT("full_before_close"))
            return DominoText::String(TEXT("Qeydiyyat bağlanmadan tam geri ödəniş"));
        if (V == TEXT("admin_only"))
            return DominoText::String(TEXT("Yalnız Admin əməliyyatı"));
        return DominoText::String(TEXT("Geri ödəniş yoxdur"));
    }
    return V;
}
FString ParticipantStatus(const FString &S)
{
    if (S == TEXT("registered"))
        return DominoText::String(TEXT("Qeydiyyatlı"));
    if (S == TEXT("checked_in"))
        return DominoText::String(TEXT("İştirak təsdiqlənib"));
    if (S == TEXT("active"))
        return DominoText::String(TEXT("Aktiv"));
    if (S == TEXT("eliminated"))
        return DominoText::String(TEXT("Məğlub olub"));
    if (S == TEXT("disqualified"))
        return DominoText::String(TEXT("Diskvalifikasiya"));
    return DominoText::String(TEXT("Qeydiyyatdan çıxıb"));
}
bool UnsignedNumber(const FString &V)
{
    if (V.IsEmpty() || V.Len() > 19)
        return false;
    int64 N = 0;
    for (TCHAR C : V)
    {
        if (C < '0' || C > '9' || N > (MAX_int64 - (C - '0')) / 10)
            return false;
        N = N * 10 + C - '0';
    }
    return true;
}
UTextBlock *Label(UWidgetTree *Tree, const FString &S, int32 Size)
{
    auto *L = Tree->ConstructWidget<UTextBlock>();
    if (Size >= 24)
        DominoPresentationStyle::BrandText(L, FontSize(Tree, Size));
    else
        DominoPresentationStyle::Text(L, FontSize(Tree, Size));
    L->SetText(DominoText::Text(S));
    L->SetColorAndOpacity(Ivory);
    L->SetAutoWrapText(true);
    return L;
}
FString ParticipantName(const FDominonlineTournamentDetails &D, const FString &Id)
{
    for (const auto &P : D.Standings)
        if (P.Id == Id)
            return P.DisplayName;
    return Id.IsEmpty() ? DominoText::String(TEXT("Növbəti mərhələ / boş yer")) : DominoText::String(TEXT("İştirakçı"));
}
FString TeamName(const FDominonlineTournamentDetails &D, const FString &Id)
{
    if (const auto *Name = D.TeamNames.Find(Id))
        return *Name;
    return Id.IsEmpty() ? DominoText::String(TEXT("Növbəti mərhələ / boş yer")) : DominoText::String(TEXT("Komanda"));
}
} // namespace DominonlineTournamentUI
void UDominonlineTournamentActionButton::Configure(UDominonlineTournamentWidget *O, const FString &A, const FString &V)
{
    Owner = O;
    Action = A;
    Value = V;
    OnClicked.AddUniqueDynamic(this, &UDominonlineTournamentActionButton::Click);
}
void UDominonlineTournamentActionButton::Click()
{
    if (Owner)
        Owner->Act(Action, Value);
}
TSharedRef<SWidget> UDominonlineTournamentWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget)
        Build();
    return Super::RebuildWidget();
}
void UDominonlineTournamentWidget::NativeConstruct()
{
    Super::NativeConstruct();
    MenuLayerGuard.Acquire(this);
    AccountSession = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
    SetKeyboardFocus();
    FInternationalization::Get().OnCultureChanged().AddWeakLambda(this, [this]() {
        for (auto &Pair : Choices)
        {
            auto *Choice = Pair.Value.Get();
            if (!Choice)
                continue;
            const FString SelectedValue = Value(Pair.Key);
            TArray<FString> Raw;
            for (int32 I = 0; I < Choice->GetOptionCount(); ++I)
                if (const auto *V = ChoiceValues.Find(Pair.Key + TEXT("|") + Choice->GetOptionAtIndex(I)))
                    Raw.Add(*V);
            Choice->ClearOptions();
            for (const FString &V : Raw)
            {
                const FString Caption = DominonlineTournamentUI::OptionName(Pair.Key, V);
                Choice->AddOption(Caption);
                ChoiceValues.Add(Pair.Key + TEXT("|") + Caption, V);
            }
            Choice->SetSelectedOption(DominonlineTournamentUI::OptionName(Pair.Key, SelectedValue));
        }
        Refresh();
    });
    auto *GI = GetGameInstance();
    Routing = GI ? GI->GetSubsystem<UDominonlineMatchRoutingSubsystem>() : nullptr;
    if (Routing)
        Routing->OnRoutingChanged.AddUniqueDynamic(this, &UDominonlineTournamentWidget::Refresh);
    Tournaments = GI ? GI->GetSubsystem<UDominonlineTournamentSubsystem>() : nullptr;
    if (Tournaments)
        Tournaments->OnTournamentChanged.AddUniqueDynamic(this, &UDominonlineTournamentWidget::Refresh);
    Operations = GI ? GI->GetSubsystem<UDominonlineTournamentOperationsSubsystem>() : nullptr;
    if (Operations)
        Operations->OnOperationsChanged.AddUniqueDynamic(this, &UDominonlineTournamentWidget::Refresh);
    Refresh();
    if (AccountSession && AccountSession->IsReady() && Operations && !Operations->IsBusy())
        Operations->FetchNotifications();
}
void UDominonlineTournamentWidget::NativeDestruct()
{
    FInternationalization::Get().OnCultureChanged().RemoveAll(this);
    if (Routing)
        Routing->OnRoutingChanged.RemoveDynamic(this, &UDominonlineTournamentWidget::Refresh);
    if (Tournaments)
        Tournaments->OnTournamentChanged.RemoveDynamic(this, &UDominonlineTournamentWidget::Refresh);
    if (Operations)
        Operations->OnOperationsChanged.RemoveDynamic(this, &UDominonlineTournamentWidget::Refresh);
    Operations = nullptr;
    Tournaments = nullptr;
    MenuLayerGuard.Release();
    Super::NativeDestruct();
}
void UDominonlineTournamentWidget::Configure(bool Admin)
{
    bAdmin = Admin;
    View = TEXT("list");
    Selected.Empty();
    Filter.Empty();
    if (Rows && Tournaments)
        Refresh();
}
void UDominonlineTournamentWidget::Build()
{
    using namespace DominonlineTournamentUI;
    SetIsFocusable(true);
    const FVector2D InitialViewport = UWidgetLayoutLibrary::GetViewportSize(this);
    bPortraitLayout = InitialViewport.X > 0.f && InitialViewport.Y > InitialViewport.X;
    auto *Canvas = DominoPresentationStyle::LandscapeCanvas(WidgetTree);
    DesignSize = Cast<USizeBox>(Canvas->GetParent());
    auto *Background = WidgetTree->ConstructWidget<UBorder>();
    Background->SetBrushColor(DominoPresentationStyle::MenuTint);
    Background->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto *BackgroundSlot = Canvas->AddChildToCanvas(Background);
    BackgroundSlot->SetAnchors(FAnchors(0, 0, 1, 1));
    BackgroundSlot->SetOffsets(FMargin(0));
    auto *StitchBg = WidgetTree->ConstructWidget<UDominoStitchBackdrop>();
    StitchBg->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto *StitchSlot = Canvas->AddChildToCanvas(StitchBg);
    StitchSlot->SetAnchors(FAnchors(0, 0, 1, 1));
    StitchSlot->SetOffsets(FMargin(0));
    auto *Panel = WidgetTree->ConstructWidget<UBorder>();
    LayoutPanel = Panel;
    DominoPresentationStyle::GlassPanel(Panel);
    Panel->SetPadding(FMargin(24));
    auto *PanelSlot = Canvas->AddChildToCanvas(Panel);
    PanelSlot->SetAnchors(FAnchors(0, 0, 1, 1));
    PanelSlot->SetOffsets(FMargin(24));
    auto *Content = WidgetTree->ConstructWidget<UVerticalBox>();
    Panel->SetContent(Content);
    auto *Hero = WidgetTree->ConstructWidget<UBorder>();
    DominoPresentationStyle::GlassPanel(Hero, true);
    Hero->SetPadding(FMargin(20, 14));
    Content->AddChildToVerticalBox(Hero)->SetPadding(FMargin(0, 0, 0, 16));
    auto *HeroContent = WidgetTree->ConstructWidget<UVerticalBox>();
    Hero->SetContent(HeroContent);
    Heading = Label(WidgetTree, TEXT("Turnirlər"), 30);
    DominoPresentationStyle::BrandText(Heading, 30);
    Heading->SetColorAndOpacity(DominoPresentationStyle::TextMain);
    auto *PageHeader = WidgetTree->ConstructWidget<UHorizontalBox>();
    HeroContent->AddChildToVerticalBox(PageHeader);
    auto *HeadingSlot = PageHeader->AddChildToHorizontalBox(Heading);
    HeadingSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    HeadingSlot->SetVerticalAlignment(VAlign_Center);
    auto *Subtitle = Label(WidgetTree, TEXT("Çempionatlar · Qeydiyyat · Nəticələr"), 17);
    Subtitle->SetColorAndOpacity(DominoPresentationStyle::Color(TEXT("96D4AF")));
    HeroContent->AddChildToVerticalBox(Subtitle)->SetPadding(FMargin(0, 6, 0, 0));
    Scroll = WidgetTree->ConstructWidget<UScrollBox>();
    Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
    Scroll->SetAnimateWheelScrolling(false);
    DominoPresentationStyle::ScrollContent(Scroll);
    Content->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Rows = WidgetTree->ConstructWidget<UVerticalBox>();
    Scroll->AddChild(Rows);
    Status = Label(WidgetTree, FString(), 18);
    Content->AddChildToVerticalBox(Status)->SetPadding(FMargin(0, 12));
    auto *Footer = WidgetTree->ConstructWidget<UDominonlineTournamentActionButton>();
    Footer->Configure(this, TEXT("back"), FString());
    // Back is a round arrow at the left of the title, the same as every other screen.
    {
        auto *Arrow = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
        Arrow->Configure(EDominoPresentationGlyph::Back, 32.f, DominoPresentationStyle::TextMain);
        Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
        Footer->SetContent(Arrow);
        FButtonStyle Style;
        Style.SetNormal(FSlateRoundedBoxBrush(DominoPresentationStyle::BgDeep.CopyWithNewOpacity(.78f), 32.f, DominoPresentationStyle::HairlineStrong, 1.f));
        Style.SetHovered(FSlateRoundedBoxBrush(DominoPresentationStyle::SurfaceRaised, 32.f, DominoPresentationStyle::Gold.CopyWithNewOpacity(.6f), 1.5f));
        Style.SetPressed(FSlateRoundedBoxBrush(DominoPresentationStyle::SurfacePressed, 32.f, DominoPresentationStyle::Gold.CopyWithNewOpacity(.8f), 1.5f));
        Style.SetNormalPadding(FMargin(16)).SetPressedPadding(FMargin(16, 17, 16, 15));
        Footer->SetStyle(Style);
        Footer->SetToolTipText(DominoText::Text(TEXT("GERİ")));
        PageHeader->InsertChildAt(0, Footer);
        if (auto *BackSlot = Cast<UHorizontalBoxSlot>(Footer->Slot)) { BackSlot->SetVerticalAlignment(VAlign_Center); BackSlot->SetPadding(FMargin(0, 0, 14, 0)); }
    }
    BaseFontSizes.Reset();
    WidgetTree->ForEachWidget([this](UWidget *W) {
        if (auto *T = Cast<UTextBlock>(W))
            BaseFontSizes.Add(T, bPortraitLayout ? FMath::Max(10, FMath::RoundToInt(T->GetFont().Size / 1.5f))
                                                 : T->GetFont().Size);
    });
    const FVector2D Viewport = UWidgetLayoutLibrary::GetViewportSize(this);
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Viewport.X), FMath::RoundToInt(Viewport.Y)));
}
void UDominonlineTournamentWidget::UserText(const FString &S, int32 Size)
{
    auto *L = DominonlineTournamentUI::Label(WidgetTree, FString(), Size);
    L->SetText(FText::AsCultureInvariant(S));
    Rows->AddChildToVerticalBox(L)->SetPadding(FMargin(0, 5));
}
void UDominonlineTournamentWidget::Text(const FString &S, int32 Size)
{
    auto *L = DominonlineTournamentUI::Label(WidgetTree, S, Size);
    if (Size >= 24)
        L->SetColorAndOpacity(DominoPresentationStyle::AntiqueGold);
    Rows->AddChildToVerticalBox(L)->SetPadding(FMargin(0, 5));
}
void UDominonlineTournamentWidget::Button(const FString &Label, const FString &Action, const FString &Val, bool Enabled)
{
    auto *B = WidgetTree->ConstructWidget<UDominonlineTournamentActionButton>();
    B->Configure(this, Action, Val);
    DominoPresentationStyle::Button(B, Action == TEXT("confirm_join") || Action == TEXT("routing_join") ||
                                           Action == TEXT("op_ready"));
    auto S = B->GetStyle();
    const float Vertical = bPortraitLayout ? 30.f : 10.f;
    S.SetNormalPadding(FMargin(16, Vertical)).SetPressedPadding(FMargin(16, Vertical));
    B->SetStyle(S);
    auto *L = DominonlineTournamentUI::Label(WidgetTree, Label, 19);
    L->SetJustification(ETextJustify::Center);
    L->SetColorAndOpacity(FSlateColor::UseForeground());
    B->SetContent(L);
    const bool Busy = View == TEXT("routing") ? (!Routing || Routing->Busy())
                                              : (Tournaments->IsBusy() || (Operations && Operations->IsBusy()));
    B->SetIsEnabled(Enabled && !Busy);
    Rows->AddChildToVerticalBox(B)->SetPadding(FMargin(0, 6));
}
void UDominonlineTournamentWidget::Field(const FString &Key, const FString &Label, const FString &Initial)
{
    Text(Label, 17);
    auto *E = WidgetTree->ConstructWidget<UEditableTextBox>();
    DominoPresentationStyle::Input(E);
    auto Style = E->GetWidgetStyle();
    auto *Sample = DominonlineTournamentUI::Label(WidgetTree, FString(), 19);
    Style.SetFont(Sample->GetFont());
    const FSlateColor Ink(DominoPresentationStyle::Ivory);
    Style.SetForegroundColor(Ink).SetFocusedForegroundColor(Ink);
    Style.TextStyle.SetColorAndOpacity(Ink);
    E->SetWidgetStyle(Style);
    E->SetText(FText::FromString(Initial));
    auto *Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetHeightOverride(bPortraitLayout ? 96.f : 68.f);
    Box->AddChild(E);
    Rows->AddChildToVerticalBox(Box)->SetPadding(FMargin(0, 0, 0, 8));
    Inputs.Add(Key, E);
}
void UDominonlineTournamentWidget::Choice(const FString &Key, const FString &Label, const TArray<FString> &Options,
                                          const FString &Initial)
{
    Text(Label, 17);
    auto *C = WidgetTree->ConstructWidget<UDominonlineTournamentChoice>();
    auto *Sample = DominonlineTournamentUI::Label(WidgetTree, FString(), 19);
    C->ConfigureFont(Sample->GetFont());
    for (const auto &O : Options)
    {
        const FString Caption = DominonlineTournamentUI::OptionName(Key, O);
        C->AddOption(Caption);
        ChoiceValues.Add(Key + TEXT("|") + Caption, O);
    }
    C->SetSelectedOption(DominonlineTournamentUI::OptionName(
        Key, Options.Contains(Initial) ? Initial : (Options.IsEmpty() ? FString() : Options[0])));
    auto *Box = WidgetTree->ConstructWidget<USizeBox>();
    Box->SetHeightOverride(bPortraitLayout ? 96.f : 68.f);
    Box->AddChild(C);
    Rows->AddChildToVerticalBox(Box)->SetPadding(FMargin(0, 0, 0, 8));
    Choices.Add(Key, C);
}
FString UDominonlineTournamentWidget::Value(const FString &K) const
{
    if (const auto *E = Inputs.Find(K))
        return (*E)->GetText().ToString();
    if (const auto *C = Choices.Find(K))
    {
        const auto *V = ChoiceValues.Find(K + TEXT("|") + (*C)->GetSelectedOption());
        return V ? *V : FString();
    }
    return FString();
}
void UDominonlineTournamentWidget::Refresh()
{
    if (!Rows)
        return;
    if (!AccountSession || AccountSession->IsOfflineGuest() || !AccountSession->HasSession())
    {
        View = TEXT("list");
        Selected.Empty();
        RoutingMatch.Empty();
        Inputs.Empty();
        Choices.Empty();
        ChoiceValues.Empty();
        bSaving = false;
        RefreshSeconds = 0;
        Rows->ClearChildren();
        Rows->SetIsEnabled(true);
        Text(DominoGuestFeature::Message(), 24);
        Status->SetText(DominoText::Text(DominoGuestFeature::Message()));
        return;
    }
    // Revalidating an existing session must not erase draft fields or the current view.
    if (!AccountSession->IsReady())
    {
        Rows->SetIsEnabled(false);
        Status->SetText(DominoText::Text(TEXT("Məlumatlar yoxlanılır…")));
        return;
    }
    if (View == TEXT("routing") && Routing && Rows)
    {
        Rows->ClearChildren();
        auto *A = GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
        if (!A->IsReady() || (bAdmin && !A->CanOpenAdminPanel()))
        {
            Text(TEXT("Hesab və rol təsdiqlənməlidir."));
            return;
        }
        Status->SetText(FText::GetEmpty());
        Rows->SetIsEnabled(!Routing->Busy());
        Text(bAdmin ? TEXT("MATÇ SERVERİ") : TEXT("MATÇA QOŞULMA"), 26);
        Text(Routing->Label(), 24);
        Text(Routing->Summary(), 18);
        if (!bAdmin && Routing->CanJoin())
            Button(Routing->Label(), TEXT("routing_join"));
        Button(TEXT("YENİLƏ"), TEXT("routing_refresh"));
        Button(TEXT("TURNİRƏ QAYIT"), TEXT("routing_back"));
        return;
    }
    using namespace DominonlineTournamentUI;
    if (!Rows || !Tournaments)
        return;
    auto *Account = GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
    const bool Busy = Tournaments->IsBusy() || (Operations && Operations->IsBusy()) || !Account->IsReady();
    Status->SetText(DominoText::Text(
        Busy ? TEXT("Məlumatlar yoxlanılır…")
             : (Operations && !Operations->Message().IsEmpty() ? Operations->Message() : Tournaments->GetMessage())));
    if (bSaving && !Busy)
    {
        bSaving = false;
        if (Tournaments->GetMessage().IsEmpty())
        {
            Selected = Tournaments->GetDetails().Tournament.Id;
            View = Selected.IsEmpty() ? TEXT("list") : TEXT("details");
            Inputs.Empty();
            Choices.Empty();
        }
    }
    if (bAdmin && !Account->CanOpenAdminPanel())
    {
        Rows->ClearChildren();
        Text(TEXT("Admin rolu təsdiqlənməlidir."));
        return;
    }
    if ((View == TEXT("create") || View == TEXT("edit") || View == TEXT("reward") || View == TEXT("placement") ||
         View == TEXT("team") || View == TEXT("dispute") || View == TEXT("op_create") || View == TEXT("op_search") ||
         View == TEXT("op_schedule") || View == TEXT("op_config") || View == TEXT("op_check_open")) &&
        Inputs.Num() > 0)
    {
        Rows->SetIsEnabled(!Busy);
        return;
    }
    // Keep the verified current detail rows visible while polling; rebuild only when the reply arrives.
    if (Busy && Account->IsReady() && !bSaving &&
        (View == TEXT("bracket") || View == TEXT("details") || View == TEXT("op_operations") ||
         View == TEXT("op_admin_teams") || View == TEXT("op_notifications")) &&
        Rows->GetChildrenCount() > 0 && Tournaments->GetDetails().Tournament.Id == Selected)
    {
        Rows->SetIsEnabled(false);
        return;
    }
    Rows->ClearChildren();
    Inputs.Empty();
    Choices.Empty();
    ChoiceValues.Empty();
    Rows->SetIsEnabled(!Busy);
    Heading->SetText(DominoText::Text(bAdmin ? TEXT("ADMİN · TURNİRLƏR") : TEXT("Turnirlər")));
    if (View == TEXT("details") && Selected.IsEmpty() && !Busy)
        Selected = Tournaments->GetDetails().Tournament.Id;
    if (OperationsView())
        return;
    if (View == TEXT("list"))
    {
        if (Operations)
            Button(DominoText::Format(TEXT("BİLDİRİŞLƏR · %d YENİ"), Operations->UnreadCount()),
                   TEXT("op_notifications"));
        if (bAdmin)
            Button(TEXT("YENİ TURNİR YARAT"), TEXT("create"), FString(), !Tournaments->GetFormats().IsEmpty());
        const TArray<FString> Names = {TEXT("YAXINLAŞAN"), TEXT("QEYDİYYAT AÇIQ"), TEXT("DAVAM EDİR"),
                                       TEXT("TAMAMLANMIŞ")};
        const TArray<FString> Filters = {TEXT("upcoming"), TEXT("registration_open"), TEXT("in_progress"),
                                         TEXT("completed")};
        if (!bAdmin)
        {
            auto *TabGroup = WidgetTree->ConstructWidget<UVerticalBox>();
            Rows->AddChildToVerticalBox(TabGroup)->SetPadding(FMargin(0, 0, 0, 8));
            UHorizontalBox *Tabs = nullptr;
            const int32 Columns = bPortraitLayout ? 2 : 4;
            for (int32 I = 0; I < Names.Num(); ++I)
            {
                if (I % Columns == 0)
                {
                    Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
                    TabGroup->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0, 3));
                }
                auto *B = WidgetTree->ConstructWidget<UDominonlineTournamentActionButton>();
                B->Configure(this, TEXT("filter"), Filters[I]);
                DominoPresentationStyle::Button(B, Filter == Filters[I]);
                auto S = B->GetStyle();
                const float Vertical = bPortraitLayout ? 30.f : 10.f;
                S.SetNormalPadding(FMargin(10, Vertical)).SetPressedPadding(FMargin(10, Vertical));
                B->SetStyle(S);
                auto *TabLabel = Label(WidgetTree, Names[I], 17);
                TabLabel->SetJustification(ETextJustify::Center);
                TabLabel->SetColorAndOpacity(FSlateColor::UseForeground());
                B->SetContent(TabLabel);
                auto *TabSlot = Tabs->AddChildToHorizontalBox(B);
                TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                TabSlot->SetPadding(FMargin(3, 0));
            }
        }
        Button(TEXT("SİYAHINI YENİLƏ"), TEXT("reload"));
        if (Tournaments->HasPendingJoin())
            Button(TEXT("GÖZLƏYƏN QEYDİYYATI YOXLA"), TEXT("retry"));
        int32 VisibleTournaments = 0;
        for (const auto &T : Tournaments->GetList())
        {
            if (!Filter.IsEmpty() && !(Filter == TEXT("upcoming") ? (T.Status == TEXT("registration_closed") ||
                                                                     T.Status == TEXT("registration_open"))
                                                                  : T.Status == Filter))
                continue;
            ++VisibleTournaments;
            auto *Card = WidgetTree->ConstructWidget<UBorder>();
            DominoPresentationStyle::GlassPanel(Card, true);
            Card->SetPadding(FMargin(20, 16));
            Rows->AddChildToVerticalBox(Card)->SetPadding(FMargin(0, 10));
            auto *CardRows = WidgetTree->ConstructWidget<UVerticalBox>();
            Card->SetContent(CardRows);
            auto CardText = [&](const FString &Caption, int32 Size, const FLinearColor &Color, bool User = false) {
                auto *L = Label(WidgetTree, Caption, Size);
                if (User)
                    L->SetText(FText::AsCultureInvariant(Caption));
                L->SetColorAndOpacity(Color);
                CardRows->AddChildToVerticalBox(L)->SetPadding(FMargin(0, 5));
                return L;
            };
            const bool Active = T.Status == TEXT("in_progress") || T.Status == TEXT("registration_open");
            auto *Ribbon = WidgetTree->ConstructWidget<UBorder>();
            DominoPresentationStyle::Panel(Ribbon, Active ? DominoPresentationStyle::Color(TEXT("115135"))
                                                          : DominoPresentationStyle::Charcoal);
            Ribbon->SetPadding(FMargin(12, 8));
            auto *State = Label(WidgetTree, StatusName(T.Status), 16);
            State->SetColorAndOpacity(Active ? DominoPresentationStyle::Color(TEXT("96D4AF")) : Gold);
            Ribbon->SetContent(State);
            CardRows->AddChildToVerticalBox(Ribbon)->SetPadding(FMargin(0, 0, 0, 8));
            CardText(T.Name, 26, Ivory, true);
            CardText(FormatName(T.Format) + TEXT(" · ") +
                         DominoText::String(T.TeamMode == TEXT("team_2v2") ? TEXT("Komandalar 2v2") : TEXT("Solo 1v1")),
                     17, DominoPresentationStyle::Muted);
            for (const auto &R : T.Rewards)
                CardText(DominoText::Format(TEXT("%d–%d yer: %s"), R.From, R.To, *R.Summary()), 18, Gold);
            CardText(DominoText::Format(TEXT("%d / %d iştirakçı  ·  Səviyyə %d+"), T.ParticipantCount,
                                        T.MaxParticipants, T.MinimumLevel),
                     18, Ivory);
            auto *Meter = WidgetTree->ConstructWidget<UProgressBar>();
            Meter->SetFillColorAndOpacity(DominoPresentationStyle::Color(TEXT("96D4AF")));
            Meter->SetPercent(T.MaxParticipants > 0
                                  ? FMath::Clamp(static_cast<float>(T.ParticipantCount) / T.MaxParticipants, 0.f, 1.f)
                                  : 0.f);
            auto *MeterSize = WidgetTree->ConstructWidget<USizeBox>();
            MeterSize->SetHeightOverride(bPortraitLayout ? 12.f : 8.f);
            MeterSize->SetContent(Meter);
            CardRows->AddChildToVerticalBox(MeterSize)->SetPadding(FMargin(0, 4, 0, 8));
            CardText(DominoText::Format(TEXT("Giriş haqqı: %s"), *Coin(T.EntryCost)), 18, Gold);
            CardText(DominoText::String(TEXT("Son qeydiyyat: ")) +
                         DominonlineTournamentProtocol::Date(T.RegistrationEnd) +
                         DominoText::String(TEXT("\nBaşlama: ")) + DominonlineTournamentProtocol::Date(T.StartAt),
                     16, DominoPresentationStyle::Muted);
            auto *Details = WidgetTree->ConstructWidget<UDominonlineTournamentActionButton>();
            Details->Configure(this, TEXT("details"), T.Id);
            DominoPresentationStyle::Button(Details, T.Status == TEXT("registration_open"));
            auto Style = Details->GetStyle();
            const float Vertical = bPortraitLayout ? 30.f : 10.f;
            Style.SetNormalPadding(FMargin(18, Vertical)).SetPressedPadding(FMargin(18, Vertical));
            Details->SetStyle(Style);
            auto *Caption = Label(WidgetTree, TEXT("ƏTRAFLI BAX"), 19);
            Caption->SetJustification(ETextJustify::Center);
            Caption->SetColorAndOpacity(FSlateColor::UseForeground());
            Details->SetContent(Caption);
            Details->SetIsEnabled(!Busy);
            CardRows->AddChildToVerticalBox(Details)->SetPadding(FMargin(0, 10, 0, 0));
        }
        if (VisibleTournaments == 0)
            Text(TEXT("Hazırda göstəriləcək turnir yoxdur."));
        if (Tournaments->ListOffset() > 0)
            Button(TEXT("ƏVVƏLKİ TURNİRLƏR"), TEXT("listprev"));
        if (Tournaments->HasMore())
            Button(TEXT("NÖVBƏTİ TURNİRLƏR"), TEXT("listnext"));
        return;
    }
    if (View == TEXT("dispute"))
    {
        Text(TEXT("NƏTİCƏ MÜBAHİSƏSİ · AUDİT"), 26);
        Text(TEXT("Bu əməliyyat nəticəni və sonrakı matçları dəyişmir. Orijinal nəticə saxlanır."), 18);
        Field(TEXT("reason"), TEXT("Səbəb · ən azı 10 simvol"), FString());
        Button(TEXT("AUDİT QEYDİNİ SAXLA"), TEXT("save_dispute"));
        Button(TEXT("GERİ"), TEXT("bracket"));
        return;
    }
    if (View == TEXT("create") || View == TEXT("edit"))
    {
        Form();
        return;
    }
    if (View == TEXT("reward"))
    {
        RewardForm();
        return;
    }
    if (View == TEXT("placement") || View == TEXT("team"))
    {
        ParticipantForm();
        return;
    }
    if (View == TEXT("confirm"))
    {
        const int64 Balance = Account->GetProfile().Coins;
        int64 After = 0;
        Text(TEXT("TURNİRƏ QOŞULMAĞI TƏSDİQLƏ"), 27);
        UserText(Tournaments->GetDetails().Tournament.Name, 24);
        Text(DominoText::Format(TEXT("Giriş haqqı: %s"), *Coin(QuotedFee)));
        Text(DominoText::Format(TEXT("Cari balans: %s"), *Coin(Balance)));
        const bool Enough = DominonlineTournamentProtocol::BalanceAfter(Balance, QuotedFee, After);
        Text(DominoText::Format(TEXT("Qalan balans: %s"),
                                *(Enough ? Coin(After) : DominoText::String(TEXT("Kifayət etmir")))));
        Button(TEXT("QOŞUL"), TEXT("confirm_join"), FString(), Enough && Tournaments->CanJoin());
        Button(TEXT("LƏĞV ET"), TEXT("details_local"));
        return;
    }
    if (View == TEXT("admin_confirm"))
    {
        Text(TEXT("ƏMƏLİYYATI TƏSDİQLƏ"), 27);
        Text(ConfirmationAction == TEXT("cancel")
                 ? TEXT("Turnir ləğv ediləcək. Giriş haqqı avtomatik qaytarılmır.")
                 : TEXT("Yekun yerlərə uyğun mükafatlar veriləcək. Əməliyyat geri çevrilmir."));
        Button(TEXT("TƏSDİQLƏ"), TEXT("admin_confirmed"));
        Button(TEXT("GERİ"), TEXT("details_local"));
        return;
    }
    Details();
}
bool UDominonlineTournamentWidget::EnsureSessionReady()
{
    if (AccountSession && AccountSession->IsReady())
        return true;
    Refresh();
    return false;
}
void UDominonlineTournamentWidget::Details()
{
    using namespace DominonlineTournamentUI;
    const auto &D = Tournaments->GetDetails();
    const auto &T = D.Tournament;
    if (T.Id != Selected)
    {
        Text(TEXT("Turnir məlumatları yüklənir…"));
        return;
    }
    UserText(T.Name, 28);
    Text(StatusName(T.Status), 23);
    if (View != TEXT("bracket"))
    {
        UserText(T.Description);
        Text(FormatName(T.Format) + TEXT(" · ") +
             DominoText::String(T.TeamMode == TEXT("team_2v2") ? TEXT("Komandalar 2v2") : TEXT("Solo 1v1")));
        Text(DominoText::Format(TEXT("Səviyyə: %d+  ·  %s  ·  %d / %d iştirakçı"), T.MinimumLevel, *Coin(T.EntryCost),
                                T.ParticipantCount, T.MaxParticipants));
        if (T.MaximumLevel > 0)
            Text(DominoText::Format(TEXT("Maksimum səviyyə: %d"), T.MaximumLevel));
        Text(DominoText::String(TEXT("Qeydiyyat: ")) + DominonlineTournamentProtocol::Date(T.RegistrationStart) +
                 TEXT(" — ") + DominonlineTournamentProtocol::Date(T.RegistrationEnd),
             18);
        Text(DominoText::String(TEXT("Başlama: ")) + DominonlineTournamentProtocol::Date(T.StartAt), 18);
        Text(T.RefundPolicy == TEXT("full_before_close")
                 ? TEXT("Qayda: qeydiyyat bağlanmadan çıxışda giriş haqqı tam qaytarılır.")
                 : TEXT("Qayda: çıxışda avtomatik geri ödəniş yoxdur."),
             18);
    }
    if (View == TEXT("participants") || View == TEXT("standings"))
    {
        Text(bAdmin ? TEXT("İŞTİRAKÇILAR VƏ YEKUN YERLƏR") : TEXT("XAL CƏDVƏLİ"), 24);
        for (const auto &P : D.Standings)
        {
            Text(DominoText::Format(TEXT("%s · @%s\nYer %s · Xal %lld · Qələbə %d · Məğlubiyyət %d · %s"),
                                    *P.DisplayName, *P.Username,
                                    *(P.Rank > 0 ? FString::FromInt(P.Rank) : FString(TEXT("—"))),
                                    static_cast<long long>(P.Score), P.Wins, P.Losses, *ParticipantStatus(P.Status)),
                 20);
            if (bAdmin && T.Status == TEXT("in_progress") && T.BracketVersion != 2)
                Button(TEXT("YEKUN YERİ TƏYİN ET"), TEXT("placement"), P.Id);
        }
        if (D.Offset > 0)
            Button(TEXT("ƏVVƏLKİ İŞTİRAKÇILAR"), TEXT("participantprev"));
        if (D.bMoreParticipants)
            Button(TEXT("NÖVBƏTİ İŞTİRAKÇILAR"), TEXT("participantnext"));
        Button(TEXT("DETALLARA QAYIT"), TEXT("details_local"));
        return;
    }
    if (D.bRegistered && T.BracketVersion == 2)
    {
        const FString Own = DominonlineTournamentMatchProtocol::OwnState(D);
        Text(Own == TEXT("champion")      ? TEXT("ÇEMPİON · 1-Cİ YER")
             : Own == TEXT("eliminated")  ? TEXT("ELİMİNASİYA · TURNİRİ TAMAMLADINIZ")
             : Own == TEXT("in_progress") ? TEXT("OYUN GEDİR")
             : Own == TEXT("ready")       ? TEXT("NÖVBƏTİ MATÇ · HAZIR")
                                          : TEXT("NÖVBƏTİ MATÇ · RƏQİB GÖZLƏNİLİR"),
             25);
        if (const auto *M = DominonlineTournamentMatchProtocol::NextMatch(D))
        {
            const bool A = M->ParticipantA == D.OwnRegistration.Id ||
                           (!D.OwnRegistration.TeamId.IsEmpty() && M->TeamA == D.OwnRegistration.TeamId);
            Text(DominoText::Format(TEXT("Raund %d · Matç %d · %s\nRəqib: %s"), M->Round, M->Number,
                                    *DominonlineTournamentMatchProtocol::MatchState(*M),
                                    *DominonlineTournamentMatchProtocol::SideLabel(
                                        D, A ? M->ParticipantB : M->ParticipantA, A ? M->TeamB : M->TeamA)),
                 20);
            if (!bAdmin)
            {
                if (Tournaments->OnTournamentMatchLaunchRequested.IsBound())
                    Button(TEXT("MATÇA QOŞUL"), TEXT("launch"), FString(),
                           Tournaments->GetNextMatchContext().IsValid());
                else
                    Text(TEXT("Oyun serverinə qoşulma gözlənilir."), 18);
            }
        }
        if (D.OwnRegistration.PlacementFrom > 0)
            Text(DominoText::Format(TEXT("Yekun yer: %d–%d"), D.OwnRegistration.PlacementFrom,
                                    D.OwnRegistration.PlacementTo),
                 20);
    }
    if (View == TEXT("bracket"))
    {
        Text(bAdmin ? TEXT("MATÇ MONİTORİNQİ · CƏDVƏL") : TEXT("TURNİR CƏDVƏLİ · MƏRHƏLƏLƏR"), 24);
        const auto Rounds = DominonlineTournamentMatchProtocol::Rounds(D);
        const int32 Final = Rounds.IsEmpty() ? 0 : Rounds.Last();
        for (int32 Round : Rounds)
        {
            Text(Round == Final       ? TEXT("FİNAL")
                 : Round == Final - 1 ? TEXT("YARIMFİNAL")
                                      : DominoText::Format(TEXT("RAUND %d"), Round),
                 26);
            for (const auto &M : D.Matches)
            {
                if (M.Round != Round)
                    continue;
                const bool Own = D.bRegistered &&
                                 (M.ParticipantA == D.OwnRegistration.Id || M.ParticipantB == D.OwnRegistration.Id ||
                                  (!D.OwnRegistration.TeamId.IsEmpty() &&
                                   (M.TeamA == D.OwnRegistration.TeamId || M.TeamB == D.OwnRegistration.TeamId)));
                // Each match is a card: both sides on their own row, the winner in gold, the player's own match on a
                // gold rim.
                auto *Card = WidgetTree->ConstructWidget<UBorder>();
                DominoPresentationStyle::GlassPanel(Card, true);
                Card->SetPadding(FMargin(18, 12));
                if (Own)
                    Card->SetBrush(FSlateRoundedBoxBrush(DominoPresentationStyle::GlassSheet.CopyWithNewOpacity(.35f),
                                                         14.f, DominoPresentationStyle::AntiqueGold, 2.f));
                Rows->AddChildToVerticalBox(Card)->SetPadding(FMargin(0, 6));
                auto *CardRows = WidgetTree->ConstructWidget<UVerticalBox>();
                Card->SetContent(CardRows);
                auto CardLine = [&](const FString &Caption, int32 Size, const FLinearColor &Color, bool bUser) {
                    auto *L = DominonlineTournamentUI::Label(WidgetTree, bUser ? FString() : Caption, Size);
                    if (bUser)
                        L->SetText(FText::AsCultureInvariant(Caption));
                    L->SetColorAndOpacity(Color);
                    CardRows->AddChildToVerticalBox(L)->SetPadding(FMargin(0, 2));
                    return L;
                };
                CardLine(DominoText::Format(TEXT("Matç %d · %s"), M.Number,
                                            *DominonlineTournamentMatchProtocol::MatchState(M)) +
                             (Own ? TEXT("  ·  ") + DominoText::String(TEXT("▶ SİZİN MATÇINIZ")) : FString()),
                         17, Own ? DominoPresentationStyle::AntiqueGold : DominoPresentationStyle::Secondary, true);
                const bool bDecided = !M.WinnerParticipant.IsEmpty() || !M.WinnerTeam.IsEmpty();
                for (int32 Side = 0; Side < 2; ++Side)
                {
                    const FString &Participant = Side == 0 ? M.ParticipantA : M.ParticipantB;
                    const FString &Team = Side == 0 ? M.TeamA : M.TeamB;
                    const bool bWinner =
                        bDecided && ((!M.WinnerParticipant.IsEmpty() && M.WinnerParticipant == Participant) ||
                                     (!M.WinnerTeam.IsEmpty() && M.WinnerTeam == Team));
                    const FString Name = DominonlineTournamentMatchProtocol::SideLabel(D, Participant, Team);
                    CardLine((bWinner ? TEXT("✓  ") : TEXT("     ")) + Name, 22,
                             bWinner    ? DominoPresentationStyle::AntiqueGold
                             : bDecided ? DominoPresentationStyle::Muted
                                        : DominoPresentationStyle::Ivory,
                             true);
                }
                if (!M.Reason.IsEmpty())
                    CardLine(DominoText::Format(TEXT("Səbəb: %s"),
                                                *DominoText::String(M.bBye                       ? TEXT("Oyunsuz keçid")
                                                                    : M.Reason == TEXT("normal") ? TEXT("Normal nəticə")
                                                                    : M.Reason == TEXT("disconnect_forfeit")
                                                                        ? TEXT("Bağlantıdan sonra təslim")
                                                                    : M.Reason == TEXT("admin_resolution")
                                                                        ? TEXT("Admin qərarı")
                                                                        : TEXT("Təslim"))),
                             16, DominoPresentationStyle::Muted, true);
                if (!M.ScheduledAt.IsEmpty())
                    CardLine(DominonlineTournamentProtocol::Date(M.ScheduledAt), 16, DominoPresentationStyle::Muted,
                             true);
                if (bAdmin && (M.Status == TEXT("completed") || M.Status == TEXT("forfeit")))
                    Button(TEXT("MÜBAHİSƏ AUDİTİ ƏLAVƏ ET"), TEXT("dispute"), M.Id);
            }
        }
        if (D.Matches.IsEmpty())
            Text(TEXT("Turnir cədvəli hələ yaradılmayıb."));
        if (bAdmin)
        {
            Text(TEXT("NƏTİCƏ AUDİTİ · SON 100 QEYD"), 24);
            for (const auto &A : D.MatchAudit)
                Text(A, 18);
        }
        Button(TEXT("YENİLƏ"), TEXT("detailreload"));
        Button(TEXT("DETALLARA QAYIT"), TEXT("details_local"));
        return;
    }
    if (T.BracketVersion == 2 && T.Status == TEXT("completed"))
        Text(T.RewardStatus == TEXT("completed") ? TEXT("Mükafat çatdırılması tamamlanıb")
             : T.RewardStatus == TEXT("failed")
                 ? TEXT("Mükafat çatdırılması gözləyir · Admin təhlükəsiz təkrar edə bilər")
                 : TEXT("Mükafatlar hazırlanır"),
             19);
    Text(TEXT("MÜKAFATLAR"), 24);
    for (const auto &R : T.Rewards)
    {
        Text(DominoText::Format(TEXT("%d–%d yer · %s"), R.From, R.To, *R.Summary()), 20);
        if (bAdmin && T.Status != TEXT("in_progress") && T.Status != TEXT("completed") && T.Status != TEXT("cancelled"))
            Button(TEXT("MÜKAFATI DƏYİŞ"), TEXT("reward"), R.Id);
    }
    if (D.bRegistered)
    {
        const auto &P = D.OwnRegistration;
        Text(P.Status == TEXT("withdrawn") ? TEXT("QEYDİYYATDAN ÇIXMISINIZ") : TEXT("QEYDİYYAT TAMAMLANDI"), 25);
        Text(DominoText::String(TEXT("Status: ")) + ParticipantStatus(P.Status) +
                 DominoText::String(TEXT(" · Ödənilib: ")) + Coin(P.FeePaid),
             20);
    }
    for (const auto &R : D.OwnRewards)
        Text(DominoText::String(TEXT("VERİLƏN MÜKAFAT · ")) + R.Summary(), 24);
    if (!bAdmin)
    {
        if (T.TeamMode == TEXT("solo_1v1") && !D.bRegistered)
            Button(TEXT("TURNİRƏ QOŞUL"), TEXT("join"), FString(), Tournaments->CanJoin());
        else if (T.TeamMode == TEXT("solo_1v1") && T.bAllowWithdrawal && T.Status == TEXT("registration_open") &&
                 D.OwnRegistration.Status != TEXT("withdrawn"))
            Button(TEXT("QEYDİYYATDAN ÇIX"), TEXT("withdraw_confirm"));
    }
    if (bAdmin)
    {
        if (T.Status == TEXT("draft"))
        {
            Button(TEXT("QARALAMANI DƏYİŞ"), TEXT("edit"));
            Button(TEXT("QEYDİYYATI AÇ"), TEXT("admin"), TEXT("open"));
        }
        if (T.Status == TEXT("registration_open"))
            Button(TEXT("QEYDİYYATI BAĞLA"), TEXT("admin"), TEXT("close"));
        if (T.Status == TEXT("registration_closed"))
        {
            if (T.Format == TEXT("single_elimination"))
                Button(TEXT("CƏDVƏL YARAT"), TEXT("admin"), TEXT("bracket"));
            Button(TEXT("TURNİRİ BAŞLAT"), TEXT("admin"), TEXT("start"));
        }
        if (T.Status == TEXT("in_progress") && T.BracketVersion != 2)
            Button(TEXT("TURNİRİ TAMAMLA"), TEXT("admin"), TEXT("complete"));
        if (T.Status == TEXT("completed"))
            Button(T.RewardStatus == TEXT("failed") ? TEXT("MÜKAFAT ÇATDIRILMASINI TƏKRARLA")
                                                    : TEXT("MÜKAFATLARI YOXLAMAQ"),
                   TEXT("finalize_confirm"));
        if (T.Status == TEXT("draft") || T.Status == TEXT("registration_open") ||
            T.Status == TEXT("registration_closed"))
            Button(TEXT("MÜKAFAT ƏLAVƏ ET"), TEXT("reward"));
        if (T.Status != TEXT("completed") && T.Status != TEXT("cancelled"))
            Button(TEXT("TURNİRİ LƏĞV ET"), TEXT("cancel_confirm"));
        Button(TEXT("İŞTİRAKÇILARA BAX"), TEXT("participants"));
    }
    if (Operations)
    {
        Button(T.TeamMode == TEXT("team_2v2") ? TEXT("KOMANDA · İŞTİRAK · MATÇ VAXTI") : TEXT("İŞTİRAK · MATÇ VAXTI"),
               TEXT("op_operations"));
        if (Operations->Data().TournamentId == T.Id && Operations->Data().Enabled)
            Text(DominonlineTournamentOperationsProtocol::StateLabel(Operations->Data().CheckInState), 20);
    }
    Button(T.Format == TEXT("league") ? TEXT("XAL CƏDVƏLİ") : TEXT("CƏDVƏLƏ BAX"),
           T.Format == TEXT("league") ? TEXT("standings") : TEXT("bracket"));
    Button(TEXT("MƏLUMATLARI YENİLƏ"), TEXT("detailreload"));
}
void UDominonlineTournamentWidget::Form()
{
    const bool Edit = View == TEXT("edit");
    const auto &T = Tournaments->GetDetails().Tournament;
    Text(Edit ? TEXT("QARALAMANI DƏYİŞ") : TEXT("YENİ TURNİR"), 26);
    const auto Now = FDateTime::UtcNow();
    Field(TEXT("name"), TEXT("Turnirin adı"), Edit ? T.Name : FString());
    Field(TEXT("description"), TEXT("Təsvir və qaydalar"), Edit ? T.Description : FString());
    Choice(TEXT("format"), TEXT("Format"), Tournaments->GetFormats(), Edit ? T.Format : FString());
    Choice(TEXT("team_mode"), TEXT("Komanda rejimi"), Tournaments->GetModes(), Edit ? T.TeamMode : FString());
    Field(TEXT("registration_start"), TEXT("Qeydiyyat başlanğıcı · UTC ISO 8601"),
          Edit ? T.RegistrationStart : Now.ToIso8601());
    Field(TEXT("registration_end"), TEXT("Qeydiyyat sonu · UTC ISO 8601"),
          Edit ? T.RegistrationEnd : (Now + FTimespan::FromDays(1)).ToIso8601());
    Field(TEXT("start_at"), TEXT("Başlama vaxtı · UTC ISO 8601"),
          Edit ? T.StartAt : (Now + FTimespan::FromDays(1)).ToIso8601());
    Field(TEXT("minimum_level"), TEXT("Minimum səviyyə"), Edit ? FString::FromInt(T.MinimumLevel) : TEXT("1"));
    Field(TEXT("maximum_level"), TEXT("Maksimum səviyyə · boş = məhdudiyyət yoxdur"),
          Edit && T.MaximumLevel > 0 ? FString::FromInt(T.MaximumLevel) : FString());
    Field(TEXT("max_participants"), TEXT("Maksimum iştirakçı sayı"),
          Edit ? FString::FromInt(T.MaxParticipants) : FString());
    Field(TEXT("entry_coin_cost"), TEXT("Giriş haqqı · Coin"),
          Edit ? FString::Printf(TEXT("%lld"), static_cast<long long>(T.EntryCost)) : TEXT("0"));
    Choice(TEXT("is_visible"), TEXT("Oyunçulara görünür"), {TEXT("true"), TEXT("false")},
           Edit && !T.bVisible ? TEXT("false") : TEXT("true"));
    Choice(TEXT("allow_withdrawal"), TEXT("Qeydiyyat bağlanmadan çıxış"), {TEXT("true"), TEXT("false")},
           Edit && !T.bAllowWithdrawal ? TEXT("false") : TEXT("true"));
    Choice(TEXT("refund_policy"), TEXT("Geri ödəniş qaydası"), Tournaments->GetRefunds(),
           Edit ? T.RefundPolicy : TEXT("none"));
    Text(TEXT("Mükafatlar saxladıqdan sonra turnirin MÜKAFATLAR bölməsində təyin olunur."), 18);
    Button(TEXT("SAXLA"), TEXT("save"));
}
void UDominonlineTournamentWidget::RewardForm()
{
    Text(TEXT("MÜKAFAT KONFİQURASİYASI"), 26);
    const auto &T = Tournaments->GetDetails().Tournament;
    const auto *R = T.Rewards.FindByPredicate([&](const auto &Row) { return Row.Id == RewardId; });
    Field(TEXT("placement_from"), TEXT("Başlanğıc yer"), R ? FString::FromInt(R->From) : TEXT("1"));
    Field(TEXT("placement_to"), TEXT("Son yer"), R ? FString::FromInt(R->To) : TEXT("1"));
    Field(TEXT("coin_reward"), TEXT("Coin mükafatı"),
          R ? FString::Printf(TEXT("%lld"), static_cast<long long>(R->Coins)) : TEXT("0"));
    Field(TEXT("xp_reward"), TEXT("XP mükafatı"),
          R ? FString::Printf(TEXT("%lld"), static_cast<long long>(R->XP)) : TEXT("0"));
    auto *Inventory = GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>();
    TArray<FString> Keys{TEXT("—")}, Badges{TEXT("—")}, Titles{TEXT("—")};
    for (const auto &I : Inventory->GetSnapshot().Catalog)
    {
        Keys.Add(I.ItemKey);
        if (I.Category == TEXT("badge"))
            Badges.Add(I.ItemKey);
        if (I.Category == TEXT("title"))
            Titles.Add(I.ItemKey);
    }
    Choice(TEXT("cosmetic_key"), TEXT("Kosmetik əşya"), Keys, R ? R->CosmeticKey : FString());
    Choice(TEXT("badge_key"), TEXT("Nişan"), Badges, R ? R->BadgeKey : FString());
    Choice(TEXT("title_reward"), TEXT("Titul"), Titles, R ? R->TitleKey : FString());
    Text(TEXT("Əşyalar mövcud inventara verilir; eksklüziv əşyalar da seçilə bilər."), 18);
    Button(TEXT("MÜKAFATI SAXLA"), TEXT("save"));
    if (R)
        Button(TEXT("MÜKAFATI SİL"), TEXT("remove_reward"), R->Id);
}
void UDominonlineTournamentWidget::ParticipantForm()
{
    const auto &D = Tournaments->GetDetails();
    if (View == TEXT("team"))
    {
        Text(TEXT("İKİ ÜZVLÜ KOMANDA"), 26);
        Field(TEXT("name"), TEXT("Komanda adı"), FString());
        TArray<FString> Options;
        for (const auto &P : D.Standings)
            if (P.TeamId.IsEmpty() && P.Status != TEXT("withdrawn"))
                Options.Add(P.Username);
        Choice(TEXT("member_a"), TEXT("Birinci iştirakçı"), Options, FString());
        Choice(TEXT("member_b"), TEXT("İkinci iştirakçı"), Options, Options.Num() > 1 ? Options[1] : FString());
    }
    else
    {
        const auto *P = D.Standings.FindByPredicate([&](const auto &Row) { return Row.Id == PlacementId; });
        Text(TEXT("ETİBARLI YEKUN YER TƏYİNİ"), 26);
        if (P)
            UserText(P->DisplayName, 24);
        Field(TEXT("rank"), TEXT("Yekun yer"), P && P->Rank > 0 ? FString::FromInt(P->Rank) : FString());
        Field(TEXT("score"), TEXT("Xal"),
              P ? FString::Printf(TEXT("%lld"), static_cast<long long>(P->Score)) : TEXT("0"));
        Field(TEXT("wins"), TEXT("Qələbələr"), P ? FString::FromInt(P->Wins) : TEXT("0"));
        Field(TEXT("losses"), TEXT("Məğlubiyyətlər"), P ? FString::FromInt(P->Losses) : TEXT("0"));
        Text(TEXT("Bu əməliyyat yalnız backenddə təsdiqlənmiş Admin tərəfindən edilir. Canlı matç nəticələri hələ "
                  "inteqrasiya olunmayıb."),
             18);
    }
    Button(TEXT("SAXLA"), TEXT("save"));
}
void UDominonlineTournamentWidget::Submit()
{
    if (!EnsureSessionReady())
        return;
    for (const auto *Key : {TEXT("minimum_level"), TEXT("maximum_level"), TEXT("max_participants"),
                            TEXT("entry_coin_cost"), TEXT("placement_from"), TEXT("placement_to"), TEXT("coin_reward"),
                            TEXT("xp_reward"), TEXT("rank"), TEXT("score"), TEXT("wins"), TEXT("losses")})
        if (Inputs.Contains(Key) && !(FString(Key) == TEXT("maximum_level") && Value(Key).IsEmpty()) &&
            !DominonlineTournamentUI::UnsignedNumber(Value(Key)))
        {
            Status->SetText(DominoText::Text(TEXT("Rəqəm sahələrinə tam, mənfi olmayan ədəd daxil edin.")));
            return;
        }
    for (const auto *Key : {TEXT("registration_start"), TEXT("registration_end"), TEXT("start_at")})
        if (Inputs.Contains(Key))
        {
            FDateTime Parsed;
            if (!FDateTime::ParseIso8601(*Value(Key), Parsed))
            {
                Status->SetText(DominoText::Text(TEXT("Tarixi UTC ISO 8601 formatında daxil edin.")));
                return;
            }
        }
    auto O = MakeShared<FJsonObject>();
    for (const auto &Pair : Inputs)
        O->SetStringField(Pair.Key, Value(Pair.Key));
    for (const auto &Pair : Choices)
    {
        const auto V = Value(Pair.Key);
        if (V != TEXT("—") && !V.IsEmpty())
            O->SetStringField(Pair.Key, V);
    }
    FString Action = View;
    if (View == TEXT("create"))
        O->SetStringField(TEXT("tournament_key"),
                          TEXT("t_") + FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower());
#if WITH_DEV_AUTOMATION_TESTS
    if (View == TEXT("create") && !TestCreateKey.IsEmpty())
        O->SetStringField(TEXT("tournament_key"), TestCreateKey);
#endif
    if (View == TEXT("reward"))
    {
        Action = TEXT("reward");
        O->SetStringField(TEXT("id"),
                          RewardId.IsEmpty() ? FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens) : RewardId);
        O->RemoveField(TEXT("cosmetic_key"));
        const auto *Inventory = GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>();
        for (const auto &I : Inventory->GetSnapshot().Catalog)
            if (I.ItemKey == Value(TEXT("cosmetic_key")))
                O->SetStringField(TEXT("cosmetic_item_id"), I.ItemId);
    }
    if (View == TEXT("placement"))
        O->SetStringField(TEXT("participant_id"), PlacementId);
    if (View == TEXT("team"))
    {
        TArray<TSharedPtr<FJsonValue>> Members;
        for (const auto *Key : {TEXT("member_a"), TEXT("member_b")})
            for (const auto &P : Tournaments->GetDetails().Standings)
                if (P.Username == Value(Key))
                    Members.Add(MakeShared<FJsonValueString>(P.Id));
        O->SetArrayField(TEXT("participant_ids"), Members);
        O->RemoveField(TEXT("member_a"));
        O->RemoveField(TEXT("member_b"));
    }
    const FString Payload = DominonlineTournamentProtocol::Write(O);
    bSaving = true;
    Tournaments->AdminAction(Action, Payload);
    Refresh();
}
void UDominonlineTournamentWidget::Act(const FString &Action, const FString &Val)
{
    if (!AccountSession || !AccountSession->IsReady())
    {
        if (Action == TEXT("back"))
        {
            if (Tournaments)
                Tournaments->Hide();
            RemoveFromParent();
            return;
        }
        EnsureSessionReady();
        return;
    }
    if (Action == TEXT("routing"))
    {
        RoutingMatch = Val;
        View = TEXT("routing");
        Routing->Fetch(Val);
        Refresh();
        return;
    }
    if (Action == TEXT("routing_back"))
    {
        View = Selected.IsEmpty() ? TEXT("list") : TEXT("op_operations");
        Refresh();
        return;
    }
    if (Action == TEXT("routing_refresh"))
    {
        Routing->Fetch(RoutingMatch);
        return;
    }
    if (Action == TEXT("routing_join"))
    {
        Routing->JoinMatch();
        return;
    }

    if (!Tournaments)
        return;
    if (Action == TEXT("back"))
    {
        if (View == TEXT("list"))
        {
            Tournaments->Hide();
            return;
        }
        View = TEXT("list");
        Inputs.Empty();
        Choices.Empty();
        if (!Tournaments->IsBusy())
            Tournaments->FetchList(bAdmin);
        Refresh();
        return;
    }
    if (Tournaments->IsBusy() || (Operations && Operations->IsBusy()))
        return;
    RefreshSeconds = 0;
    if (View == TEXT("routing") && Routing)
    {
        Routing->Fetch(RoutingMatch);
        return;
    }
    if (OperationsAction(Action, Val))
    {
        Refresh();
        return;
    }
    if (Action == TEXT("filter"))
    {
        Filter = Val;
        View = TEXT("list");
    }
    else if (Action == TEXT("details"))
    {
        Selected = Val;
        View = TEXT("details");
        Tournaments->FetchDetails(Val);
        if (Operations && !Operations->IsBusy())
            Operations->Fetch(Val);
    }
    else if (Action == TEXT("details_local"))
    {
        View = TEXT("details");
    }
    else if (Action == TEXT("reload"))
    {
        Tournaments->FetchList(bAdmin, Tournaments->ListOffset());
    }
    else if (Action == TEXT("detailreload"))
    {
        Tournaments->FetchDetails(Selected);
    }
    else if (Action == TEXT("join") && Tournaments->CanJoin())
    {
        QuotedFee = Tournaments->GetDetails().Tournament.EntryCost;
        View = TEXT("confirm");
    }
    else if (Action == TEXT("confirm_join"))
    {
        if (QuotedFee != Tournaments->GetDetails().Tournament.EntryCost)
            return;
        View = TEXT("details");
        Tournaments->Join();
    }
    else if (Action == TEXT("retry"))
    {
        Tournaments->RetryJoin();
    }
    else if (Action == TEXT("withdraw_confirm"))
    {
        View = TEXT("withdraw");
        Rows->ClearChildren();
        Text(TEXT("QEYDİYYATDAN ÇIXIŞ"), 26);
        Text(Tournaments->GetDetails().Tournament.RefundPolicy == TEXT("full_before_close")
                 ? TEXT("Qeydiyyat vaxtı bitməyibsə ödənilən haqq qaytarılacaq.")
                 : TEXT("Ödənilən giriş haqqı qaytarılmayacaq."));
        Button(TEXT("ÇIXIŞI TƏSDİQLƏ"), TEXT("withdraw"));
        Button(TEXT("GERİ"), TEXT("details_local"));
        return;
    }
    else if (Action == TEXT("withdraw"))
    {
        View = TEXT("details");
        Tournaments->Withdraw();
    }
    else if (Action == TEXT("admin"))
    {
        if (Val == TEXT("bracket"))
            Tournaments->GenerateBracket();
        else
            Tournaments->AdminAction(Val);
    }
    else if (Action == TEXT("launch"))
    {
        Tournaments->RequestAssignedMatchLaunch();
    }
    else if (Action == TEXT("dispute"))
    {
        if (!Tournaments->CanAdmin())
            return;
        View = TEXT("dispute");
        PlacementId = Val;
        Inputs.Empty();
    }
    else if (Action == TEXT("save_dispute"))
    {
        if (Value(TEXT("reason")).TrimStartAndEnd().Len() < 10)
        {
            Status->SetText(DominoText::Text(TEXT("Ən azı 10 simvolluq səbəb yazın.")));
            return;
        }
        bSaving = true;
        Tournaments->ReportDispute(PlacementId, Value(TEXT("reason")));
        return;
    }
    else if (Action == TEXT("cancel_confirm") || Action == TEXT("finalize_confirm"))
    {
        View = TEXT("admin_confirm");
        ConfirmationAction = Action == TEXT("cancel_confirm") ? TEXT("cancel") : TEXT("finalize");
    }
    else if (Action == TEXT("admin_confirmed"))
    {
        View = TEXT("details");
        if (ConfirmationAction == TEXT("finalize"))
            Tournaments->FinalizeRewards();
        else
            Tournaments->AdminAction(TEXT("cancel"));
    }
    else if (Action == TEXT("listnext") || Action == TEXT("listprev"))
    {
        Tournaments->FetchList(bAdmin, Tournaments->ListOffset() + (Action == TEXT("listnext") ? 50 : -50));
    }
    else if (Action == TEXT("participantnext") || Action == TEXT("participantprev"))
    {
        Tournaments->FetchDetails(Selected,
                                  Tournaments->GetDetails().Offset + (Action == TEXT("participantnext") ? 100 : -100));
    }
    else if (Action == TEXT("save"))
    {
        Submit();
        return;
    }
    else if (Action == TEXT("remove_reward"))
    {
        auto O = MakeShared<FJsonObject>();
        O->SetStringField(TEXT("id"), Val);
        View = TEXT("details");
        Inputs.Empty();
        Tournaments->AdminAction(TEXT("remove_reward"), DominonlineTournamentProtocol::Write(O));
    }
    else if (Action == TEXT("create") || Action == TEXT("edit") || Action == TEXT("reward") ||
             Action == TEXT("placement") || Action == TEXT("team"))
    {
        if (!Tournaments->CanAdmin())
            return;
        View = Action;
        Inputs.Empty();
        Choices.Empty();
        RewardId = Action == TEXT("reward") ? Val : FString();
        PlacementId = Action == TEXT("placement") ? Val : FString();
    }
    else if (Action == TEXT("participants") || Action == TEXT("standings") || Action == TEXT("bracket"))
    {
        View = Action;
        Selected = Tournaments->GetDetails().Tournament.Id;
    }
    if (View == TEXT("details") && Selected.IsEmpty())
        Selected = Tournaments->GetDetails().Tournament.Id;
    Refresh();
}
#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineTournamentWidget::FillForTest(const FString &Key, const FString &S)
{
    if (auto *E = Inputs.Find(Key))
        (*E)->SetText(FText::AsCultureInvariant(S));
    else if (auto *C = Choices.Find(Key))
        (*C)->SetSelectedOption(DominonlineTournamentUI::OptionName(Key, S));
}
int32 UDominonlineTournamentWidget::RowCountForTest() const
{
    if (!Rows)
        return 0;
    int32 Count = Rows->GetChildrenCount();
    for (int32 I = 0; I < Rows->GetChildrenCount(); ++I)
        if (auto *Card = Cast<UBorder>(Rows->GetChildAt(I)))
            if (auto *Content = Cast<UVerticalBox>(Card->GetContent()))
                Count += Content->GetChildrenCount();
    return Count;
}
void UDominonlineTournamentWidget::ScrollForTest(float Offset)
{
    RefreshSeconds = 0;
    if (Scroll)
        Scroll->SetScrollOffset(Offset);
    ForceLayoutPrepass();
}
#endif

void UDominonlineTournamentWidget::NativeTick(const FGeometry &Geometry, float Delta)
{
    Super::NativeTick(Geometry, Delta);
    if (Status)
        Status->SetVisibility(Status->GetText().IsEmpty() ? ESlateVisibility::Collapsed
                                                          : ESlateVisibility::HitTestInvisible);
    const FVector2D Size = Geometry.GetLocalSize();
    UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y)));
    if (!AccountSession || !AccountSession->IsReady())
    {
        RefreshSeconds = 0;
        return;
    }
    RefreshSeconds += Delta;
    if (RefreshSeconds < 5)
        return;
    RefreshSeconds = 0;
    if (View == TEXT("routing") && Routing)
    {
        Routing->Fetch(RoutingMatch);
        return;
    }
    if (Operations && !Operations->IsBusy())
    {
        if (View == TEXT("op_notifications"))
            Operations->FetchNotifications(Operations->NotificationOffset());
        else if (!Selected.IsEmpty() &&
                 (View == TEXT("op_operations") || View == TEXT("op_admin_teams") || View == TEXT("details")))
            Operations->Fetch(Selected);
    }
    if (Tournaments && !Tournaments->IsBusy() && !Selected.IsEmpty() &&
        (View == TEXT("bracket") || View == TEXT("details") || View == TEXT("op_operations") ||
         View == TEXT("op_admin_teams") || View == TEXT("op_notifications")) &&
        Tournaments->GetDetails().Tournament.BracketVersion == 2)
        Tournaments->FetchDetails(Selected);
}

FReply UDominonlineTournamentWidget::NativeOnPreviewKeyDown(const FGeometry &Geometry, const FKeyEvent &Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back)
    {
        Act(TEXT("back"));
        return FReply::Handled();
    }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
void UDominonlineTournamentWidget::UpdateResponsiveLayout(FIntPoint Viewport)
{
    if (!DesignSize || Viewport.X <= 0 || Viewport.Y <= 0 || Viewport == LastLayoutViewport)
        return;
    const bool Portrait = DominoMobilePresentation::IsPortrait(Viewport);
    const bool Changed = Portrait != bPortraitLayout;
    LastLayoutViewport = Viewport;
    bPortraitLayout = Portrait;
    const FVector2D Design = DominoMobilePresentation::DesignSize(Viewport);
    DesignSize->SetWidthOverride(Design.X);
    DesignSize->SetHeightOverride(Design.Y);
    if (Changed)
    {
        WidgetTree->ForEachWidget([this, Portrait](UWidget *W) {
            if (auto *T = Cast<UTextBlock>(W))
            {
                auto Font = T->GetFont();
                int32 Base = Font.Size;
                if (const int32 *Found = BaseFontSizes.Find(T))
                    Base = *Found;
                else
                {
                    Base = Portrait ? Font.Size : FMath::Max(10, FMath::RoundToInt(Font.Size / 1.5f));
                    BaseFontSizes.Add(T, Base);
                }
                Font.Size = Portrait ? FMath::RoundToInt(Base * 1.5f) : Base;
                T->SetFont(Font);
            }
            if (auto *B = Cast<UButton>(W))
            {
                auto Style = B->GetStyle();
                const float Vertical = Portrait ? 30.f : 10.f;
                Style.SetNormalPadding(FMargin(14, Vertical)).SetPressedPadding(FMargin(14, Vertical));
                B->SetStyle(Style);
            }
            if (auto *E = Cast<UEditableTextBox>(W))
            {
                auto Style = E->GetWidgetStyle();
                auto Font = Style.TextStyle.Font;
                int32 Base = Font.Size;
                if (const int32 *Found = BaseFontSizes.Find(E))
                    Base = *Found;
                else
                {
                    Base = Portrait ? Font.Size : FMath::Max(10, FMath::RoundToInt(Font.Size / 1.5f));
                    BaseFontSizes.Add(E, Base);
                }
                Font.Size = Portrait ? FMath::RoundToInt(Base * 1.5f) : Base;
                Style.SetFont(Font);
                E->SetWidgetStyle(Style);
            }
            if (auto *Size = Cast<USizeBox>(W))
                if (Size->GetHeightOverride() == 68.f || Size->GetHeightOverride() == 96.f)
                    Size->SetHeightOverride(Portrait ? 96.f : 68.f);
        });
        if (Tournaments)
            Refresh();
    }
}

#if WITH_DEV_AUTOMATION_TESTS
bool UDominonlineTournamentWidget::RoutingInputsEnabledForTest() const
{
    if (!Rows || !Rows->GetIsEnabled())
        return false;
    for (int32 I = 0; I < Rows->GetChildrenCount(); ++I)
        if (auto *B = Cast<UButton>(Rows->GetChildAt(I)))
            if (!B->GetIsEnabled())
                return false;
    return true;
}
#endif
