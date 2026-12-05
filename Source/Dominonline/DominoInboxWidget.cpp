#include "DominoInboxWidget.h"

#include "DominoAdminProtocol.h"
#include "DominoNewsSubsystem.h"
#include "DominoGlass.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.h"
#include "DominoUiMotion.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"

TSharedRef<SWidget> UDominoInboxWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) Build();
    return Super::RebuildWidget();
}

void UDominoInboxWidget::NativeConstruct()
{
    Super::NativeConstruct();
    MenuLayerGuard.Acquire(this);
    News = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoNewsSubsystem>() : nullptr;
    if (News) NewsHandle = News->OnNewsChanged.AddUObject(this, &UDominoInboxWidget::Rebuild);
    SetIsFocusable(true); SetKeyboardFocus();
    Rebuild();
}

void UDominoInboxWidget::NativeDestruct()
{
    if (News) News->OnNewsChanged.Remove(NewsHandle);
    // Opening the inbox is reading it; the badge clears when the player leaves.
    if (News && !bAnnouncements) News->MarkAllRead();
    MenuLayerGuard.Release();
    Super::NativeDestruct();
}

UTextBlock* UDominoInboxWidget::Label(const FString& Text, int32 Size, const FLinearColor& Color, bool bServerText)
{
    auto* Result = WidgetTree->ConstructWidget<UTextBlock>();
    DominoPresentationStyle::Text(Result, Size, Color);
    // Server text is data: culture-invariant plain text, never looked up or formatted.
    Result->SetText(bServerText ? FText::AsCultureInvariant(Text) : DominoText::Text(Text));
    Result->SetAutoWrapText(true);
    Result->SetVisibility(ESlateVisibility::HitTestInvisible);
    return Result;
}

void UDominoInboxWidget::Build()
{
    SetIsFocusable(true);
    auto* Canvas = DominoPresentationStyle::LandscapeCanvas(WidgetTree);
    WidgetTree->RootWidget->SetVisibility(ESlateVisibility::Visible);
    DesignSize = Cast<USizeBox>(Canvas->GetParent());
    auto* Shade = DominoUi::MakeModalScrim(*WidgetTree, TEXT("InboxScrim"));
    auto* ShadeSlot = Canvas->AddChildToCanvas(Shade);
    ShadeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); ShadeSlot->SetOffsets(FMargin(0.f));
    LayoutPanel = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Strong, TEXT("InboxPanel"));
    DominoUiMotion::EnterPanel(LayoutPanel);
    LayoutPanel->SetPadding(FMargin(24.f));
    auto* PanelSlot = Canvas->AddChildToCanvas(LayoutPanel);
    PanelSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); PanelSlot->SetOffsets(FMargin(160.f, 40.f));
    auto* Content = WidgetTree->ConstructWidget<UVerticalBox>();
    LayoutPanel->SetContent(Content);

    UButton* Back = nullptr;
    Content->AddChildToVerticalBox(DominoUi::MakeScreenHeader(*WidgetTree, DominoText::Text(TEXT("Xəbərlər")), true, false, nullptr, &Back))
        ->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
    if (Back) Back->OnClicked.AddDynamic(this, &UDominoInboxWidget::Close);
    TArray<UButton*> Buttons;
    Tabs = DominoUi::MakeSegmentedTabs(*WidgetTree, {DominoText::Text(TEXT("Mesajlar")), DominoText::Text(TEXT("Elanlar"))}, false, &Buttons);
    for (UButton* B : Buttons) TabButtons.Add(B);
    if (Buttons.Num() == 2)
    {
        Buttons[0]->OnClicked.AddDynamic(this, &UDominoInboxWidget::ShowMessagesTab);
        Buttons[1]->OnClicked.AddDynamic(this, &UDominoInboxWidget::ShowAnnouncementsTab);
    }
    Content->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
    Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("InboxBody"));
    Content->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    UButton* Prev = nullptr; UButton* Next = nullptr; UTextBlock* PageText = nullptr;
    Pager = DominoUi::MakePager(*WidgetTree, TEXT("Inbox"), Prev, PageText, Next);
    PagePrev = Prev; PageNext = Next; PageLabel = PageText;
    Prev->OnClicked.AddDynamic(this, &UDominoInboxWidget::PreviousPage);
    Next->OnClicked.AddDynamic(this, &UDominoInboxWidget::NextPage);
    Content->AddChildToVerticalBox(Pager)->SetHorizontalAlignment(HAlign_Center);
    const FVector2D Viewport = GetWorld() ? UWidgetLayoutLibrary::GetViewportSize(this) : FVector2D::ZeroVector;
    LastViewport = FIntPoint(FMath::RoundToInt(Viewport.X), FMath::RoundToInt(Viewport.Y));
    bPortrait = LastViewport.Y > LastViewport.X;
    if (DesignSize) { DesignSize->SetWidthOverride(bPortrait ? 720.f : 1280.f); DesignSize->SetHeightOverride(bPortrait ? 1280.f : 720.f); }
    if (auto* S = Cast<UCanvasPanelSlot>(LayoutPanel->Slot)) S->SetOffsets(bPortrait ? FMargin(24.f, 80.f) : FMargin(160.f, 40.f));
}

void UDominoInboxWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    const FVector2D Size = Geometry.GetLocalSize();
    const FIntPoint Viewport(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y));
    if (!DesignSize || Viewport.X <= 0 || Viewport.Y <= 0 || Viewport == LastViewport) return;
    LastViewport = Viewport;
    const bool bNewPortrait = Viewport.Y > Viewport.X;
    if (bNewPortrait == bPortrait) return;
    bPortrait = bNewPortrait; PageIndex = 0;
    DesignSize->SetWidthOverride(bPortrait ? 720.f : 1280.f); DesignSize->SetHeightOverride(bPortrait ? 1280.f : 720.f);
    if (auto* S = Cast<UCanvasPanelSlot>(LayoutPanel->Slot)) S->SetOffsets(bPortrait ? FMargin(24.f, 80.f) : FMargin(160.f, 40.f));
    Rebuild();
}

void UDominoInboxWidget::RefreshFromNews() { Rebuild(); }

void UDominoInboxWidget::ShowAnnouncements(bool bInAnnouncements)
{
    if (bAnnouncements == bInAnnouncements) { Rebuild(); return; }
    // Leaving the messages tab counts as having read them.
    if (!bAnnouncements && bInAnnouncements && News) News->MarkAllRead();
    bAnnouncements = bInAnnouncements; PageIndex = 0; Rebuild();
}
void UDominoInboxWidget::ShowMessagesTab() { ShowAnnouncements(false); }
void UDominoInboxWidget::ShowAnnouncementsTab() { ShowAnnouncements(true); }
void UDominoInboxWidget::PreviousPage() { --PageIndex; Rebuild(); }
void UDominoInboxWidget::NextPage() { ++PageIndex; Rebuild(); }

void UDominoInboxWidget::Act(const FString& Action)
{
    if (Action == TEXT("close")) Close();
}

void UDominoInboxWidget::Close()
{
    if (News) News->HideInbox(); else RemoveFromParent();
}

void UDominoInboxWidget::Rebuild()
{
    if (!Body) return;
    const bool bInbox = News && News->CanUseInbox();
    if (!bInbox) bAnnouncements = true;
    DominoUi::SetSegmentedSelection(TabButtons, bAnnouncements ? 1 : 0);
    if (TabButtons.Num() == 2) TabButtons[0]->SetIsEnabled(bInbox);
    Body->ClearChildren();
    const int32 PerPage = bPortrait ? 5 : 3;
    auto AddCard = [&](const FString& Title, const FString& Text, const FString& Meta, bool bHighlight, const FString& Chip)
    {
        auto* Card = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel);
        Card->SetPadding(FMargin(16.f, 12.f));
        if (bHighlight) Card->SetAccentRim(DominoPresentationStyle::AntiqueGold, 1.5f);
        Body->AddChildToVerticalBox(Card)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
        auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Stack);
        auto* Head = WidgetTree->ConstructWidget<UHorizontalBox>(); Stack->AddChildToVerticalBox(Head);
        if (!Chip.IsEmpty())
        {
            auto* ChipWidget = DominoUi::MakeChip(*WidgetTree, FText::AsCultureInvariant(Chip), bHighlight ? DominoUi::EChipTone::Gold : DominoUi::EChipTone::Felt, 13);
            auto* ChipSlot = Head->AddChildToHorizontalBox(ChipWidget); ChipSlot->SetVerticalAlignment(VAlign_Center); ChipSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
        }
        auto* TitleText = Label(Title, 20, bHighlight ? DominoPresentationStyle::AntiqueGold : DominoPresentationStyle::Ivory, true);
        DominoPresentationStyle::BrandText(TitleText, 20);
        TitleText->SetColorAndOpacity(bHighlight ? DominoPresentationStyle::AntiqueGold : DominoPresentationStyle::Ivory);
        auto* TitleSlot = Head->AddChildToHorizontalBox(TitleText); TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); TitleSlot->SetVerticalAlignment(VAlign_Center);
        if (!Text.IsEmpty()) Stack->AddChildToVerticalBox(Label(Text, 16, DominoPresentationStyle::TextMain, true))->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
        if (!Meta.IsEmpty()) Stack->AddChildToVerticalBox(Label(Meta, 13, DominoPresentationStyle::TextDim, true))->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
    };
    int32 Total = 0;
    if (bAnnouncements)
    {
        const auto& Items = News ? News->GetAnnouncements() : TArray<FDominoAnnouncement>();
        Total = Items.Num();
        DominoUi::UpdatePager(Pager, PagePrev, PageLabel, PageNext, PageIndex, Total, PerPage);
        for (int32 I = PageIndex * PerPage; I < FMath::Min(Total, (PageIndex + 1) * PerPage); ++I)
        {
            const auto& A = Items[I];
            const FString Until = A.EndsAt.IsEmpty() ? FString() : DominoText::Format(TEXT("%s tarixinədək"), *DominoAdminProtocol::ShortTime(A.EndsAt));
            AddCard(A.Title, A.Body, Until, A.Style == TEXT("event") || A.Style == TEXT("warning"), DominoAdminProtocol::StyleLabel(A.Style));
        }
        if (Total == 0) Body->AddChildToVerticalBox(Label(TEXT("Hazırda elan yoxdur."), 18, DominoPresentationStyle::TextDim, false))->SetPadding(FMargin(4.f, 12.f));
    }
    else
    {
        const auto& Items = News->GetMessages();
        Total = Items.Num();
        DominoUi::UpdatePager(Pager, PagePrev, PageLabel, PageNext, PageIndex, Total, PerPage);
        for (int32 I = PageIndex * PerPage; I < FMath::Min(Total, (PageIndex + 1) * PerPage); ++I)
        {
            const auto& M = Items[I];
            AddCard(M.Title.IsEmpty() ? DominoText::String(TEXT("Mesaj")) : M.Title, M.Body, DominoAdminProtocol::ShortTime(M.CreatedAt), !M.bRead,
                M.bRead ? FString() : DominoText::String(TEXT("Yeni")));
        }
        if (Total == 0) Body->AddChildToVerticalBox(Label(TEXT("Hələ mesaj yoxdur."), 18, DominoPresentationStyle::TextDim, false))->SetPadding(FMargin(4.f, 12.f));
    }
}

FReply UDominoInboxWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back) { Close(); return FReply::Handled(); }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

#if WITH_DEV_AUTOMATION_TESTS
int32 UDominoInboxWidget::GetVisibleRowCountForTest() const
{
    int32 Count = 0;
    if (Body) for (UWidget* Child : Body->GetAllChildren()) if (Cast<UDominoGlassBorder>(Child)) ++Count;
    return Count;
}
FString UDominoInboxWidget::GetBodyTextForTest() const
{
    FString Out;
    if (!WidgetTree) return Out;
    WidgetTree->ForEachWidget([&Out](UWidget* W) { if (auto* T = Cast<UTextBlock>(W)) Out += T->GetText().ToString() + TEXT("\n"); });
    return Out;
}
#endif
