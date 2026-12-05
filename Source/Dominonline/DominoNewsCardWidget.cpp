#include "DominoNewsCardWidget.h"

#include "DominoAdminProtocol.h"
#include "DominoNewsSubsystem.h"
#include "DominoGlass.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.h"
#include "DominoUiMotion.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

namespace
{
    constexpr float RotateSeconds = 8.f;
    DominoUi::EChipTone ToneFor(const FString& Style)
    {
        if (Style == TEXT("event")) return DominoUi::EChipTone::Gold;
        if (Style == TEXT("warning")) return DominoUi::EChipTone::Danger;
        if (Style == TEXT("maintenance")) return DominoUi::EChipTone::Neutral;
        return DominoUi::EChipTone::Felt;
    }
    FString Clip(const FString& Text, int32 Max)
    {
        FString Flat = Text.Replace(TEXT("\n"), TEXT(" "));
        return Flat.Len() <= Max ? Flat : Flat.Left(Max - 1).TrimEnd() + TEXT("…");
    }
}

TSharedRef<SWidget> UDominoNewsCardWidget::RebuildWidget()
{
    if (WidgetTree && !WidgetTree->RootWidget) Build();
    return Super::RebuildWidget();
}

void UDominoNewsCardWidget::NativeConstruct()
{
    Super::NativeConstruct();
    News = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoNewsSubsystem>() : nullptr;
    if (News) NewsHandle = News->OnNewsChanged.AddUObject(this, &UDominoNewsCardWidget::Refresh);
    Refresh();
}

void UDominoNewsCardWidget::NativeDestruct()
{
    if (News) News->OnNewsChanged.Remove(NewsHandle);
    News = nullptr;
    Super::NativeDestruct();
}

void UDominoNewsCardWidget::Build()
{
    using namespace DominoPresentationStyle;
    Card = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, TEXT("NewsCard"));
    Card->SetPadding(FMargin(14.f, 10.f));
    WidgetTree->RootWidget = Card;
    auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(); Card->SetContent(Stack);

    // The whole announcement area is one touch target: it opens the full text.
    AnnouncementButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("NewsAnnouncement"));
    FButtonStyle Plain;
    Plain.SetNormal(FSlateNoResource());
    Plain.SetHovered(FSlateRoundedBoxBrush(GlassHover.CopyWithNewOpacity(.35f), 10.f));
    Plain.SetPressed(FSlateRoundedBoxBrush(GlassPressed.CopyWithNewOpacity(.45f), 10.f));
    Plain.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0, 1, 0, 0));
    AnnouncementButton->SetStyle(Plain);
    DominoUiMotion::AttachPress(AnnouncementButton);
    AnnouncementButton->OnClicked.AddDynamic(this, &UDominoNewsCardWidget::HandleAnnouncementClicked);
    Stack->AddChildToVerticalBox(AnnouncementButton);
    auto* Copy = WidgetTree->ConstructWidget<UVerticalBox>(); AnnouncementButton->SetContent(Copy);
    if (auto* S = Cast<UButtonSlot>(Copy->Slot)) { S->SetHorizontalAlignment(HAlign_Fill); S->SetPadding(FMargin(0)); }
    auto* Head = WidgetTree->ConstructWidget<UHorizontalBox>(); Copy->AddChildToVerticalBox(Head);
    UTextBlock* ChipText = nullptr;
    StyleChip = DominoUi::MakeChip(*WidgetTree, DominoText::Text(TEXT("Məlumat")), DominoUi::EChipTone::Felt, 13, TEXT("NewsStyleChip"), &ChipText);
    StyleChipText = ChipText;
    auto* ChipSlot = Head->AddChildToHorizontalBox(StyleChip); ChipSlot->SetVerticalAlignment(VAlign_Center);
    TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("NewsTitle"));
    BrandText(TitleText, 18); TitleText->SetColorAndOpacity(AntiqueGold);
    TitleText->SetAutoWrapText(false); TitleText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
    auto* TitleSlot = Head->AddChildToHorizontalBox(TitleText);
    TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); TitleSlot->SetVerticalAlignment(VAlign_Center); TitleSlot->SetPadding(FMargin(10, 0, 6, 0));
    CounterText = WidgetTree->ConstructWidget<UTextBlock>();
    Text(CounterText, 13, TextDim);
    Head->AddChildToHorizontalBox(CounterText)->SetVerticalAlignment(VAlign_Center);
    BodyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("NewsBody"));
    Text(BodyText, 15, TextMain); BodyText->SetAutoWrapText(true);
    Copy->AddChildToVerticalBox(BodyText)->SetPadding(FMargin(0, 6, 0, 0));
    for (UWidget* W : {static_cast<UWidget*>(StyleChip.Get()), static_cast<UWidget*>(TitleText.Get()), static_cast<UWidget*>(CounterText.Get()), static_cast<UWidget*>(BodyText.Get())})
        W->SetVisibility(ESlateVisibility::HitTestInvisible);

    // Inbox: a compact row with an unread badge.
    InboxButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("NewsInbox"));
    DominoUi::StyleTile(InboxButton, false);
    DominoUiMotion::AttachPress(InboxButton);
    auto InboxStyle = InboxButton->GetStyle(); InboxStyle.SetNormalPadding(FMargin(12, 6)).SetPressedPadding(FMargin(12, 7, 12, 5)); InboxButton->SetStyle(InboxStyle);
    InboxButton->OnClicked.AddDynamic(this, &UDominoNewsCardWidget::HandleInboxClicked);
    auto* InboxRow = WidgetTree->ConstructWidget<UHorizontalBox>(); InboxButton->SetContent(InboxRow);
    auto* Glyph = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
    Glyph->Configure(EDominoPresentationGlyph::Bag, 24.f, Ivory); Glyph->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* GlyphBox = WidgetTree->ConstructWidget<USizeBox>(); GlyphBox->SetWidthOverride(28); GlyphBox->SetHeightOverride(28); GlyphBox->SetContent(Glyph);
    InboxRow->AddChildToHorizontalBox(GlyphBox)->SetVerticalAlignment(VAlign_Center);
    InboxLabel = WidgetTree->ConstructWidget<UTextBlock>();
    Text(InboxLabel, 17, Ivory); InboxLabel->SetText(DominoText::Text(TEXT("Mesajlar"))); InboxLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* LabelSlot = InboxRow->AddChildToHorizontalBox(InboxLabel);
    LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); LabelSlot->SetVerticalAlignment(VAlign_Center); LabelSlot->SetPadding(FMargin(10, 0));
    UTextBlock* Badge = nullptr;
    BadgeChip = DominoUi::MakeChip(*WidgetTree, FText::GetEmpty(), DominoUi::EChipTone::Gold, 13, TEXT("NewsBadge"), &Badge);
    BadgeText = Badge;
    BadgeChip->SetVisibility(ESlateVisibility::HitTestInvisible);
    InboxRow->AddChildToHorizontalBox(BadgeChip)->SetVerticalAlignment(VAlign_Center);
    Stack->AddChildToVerticalBox(DominoUi::TouchTarget(*WidgetTree, InboxButton, 48.f))->SetPadding(FMargin(0, 8, 0, 0));
    Refresh();
}

bool UDominoNewsCardWidget::HasContent(bool bPortrait) const
{
    if (!News) return false;
    if (!News->GetAnnouncements().IsEmpty() || News->GetUnreadCount() > 0) return true;
    // Landscape has a free column under the profile card; portrait keeps its height for the menu.
    return !bPortrait && News->CanUseInbox() && !News->GetMessages().IsEmpty();
}

void UDominoNewsCardWidget::SetCompact(bool bInCompact)
{
    if (bCompact == bInCompact) return;
    bCompact = bInCompact; Refresh();
}

void UDominoNewsCardWidget::Refresh()
{
    if (!Card) return;
    const TArray<FDominoAnnouncement> Empty;
    const auto& Items = News ? News->GetAnnouncements() : Empty;
    if (Items.IsEmpty()) Current = 0; else Current = (Current % Items.Num() + Items.Num()) % Items.Num();
    AnnouncementButton->SetVisibility(Items.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (!Items.IsEmpty())
    {
        const auto& A = Items[Current];
        DominoUi::SetChipTone(StyleChip, StyleChipText, ToneFor(A.Style));
        StyleChipText->SetText(FText::AsCultureInvariant(DominoAdminProtocol::StyleLabel(A.Style)));
        // Server text: plain, culture-invariant, clipped for the card; the full text opens on tap.
        TitleText->SetText(FText::AsCultureInvariant(A.Title));
        BodyText->SetText(FText::AsCultureInvariant(Clip(A.Body, bCompact ? 90 : 150)));
        BodyText->SetVisibility(A.Body.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
        CounterText->SetText(FText::AsCultureInvariant(Items.Num() > 1 ? FString::Printf(TEXT("%d/%d"), Current + 1, Items.Num()) : FString()));
        AnnouncementButton->SetToolTipText(FText::AsCultureInvariant(A.Title));
    }
    const bool bInbox = News && News->CanUseInbox();
    const int32 Unread = News ? News->GetUnreadCount() : 0;
    InboxButton->GetParent()->SetVisibility(bInbox ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    BadgeText->SetText(Unread > 0 ? FText::AsCultureInvariant(DominoText::Format(TEXT("%d yeni"), Unread)) : FText::GetEmpty());
    BadgeChip->SetVisibility(Unread > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (Items.IsEmpty() && bInbox) Card->SetPadding(FMargin(10.f, 4.f, 10.f, 10.f)); else Card->SetPadding(FMargin(14.f, 10.f));
}

void UDominoNewsCardWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    if (!News || News->GetAnnouncements().Num() < 2) { RotateTimer = 0.f; return; }
    RotateTimer += DeltaSeconds;
    if (RotateTimer >= RotateSeconds) { RotateTimer = 0.f; ++Current; Refresh(); }
}

void UDominoNewsCardWidget::HandleAnnouncementClicked()
{
    if (News) News->ShowInbox(true);
}

void UDominoNewsCardWidget::HandleInboxClicked()
{
    if (News) News->ShowInbox(false);
}

#if WITH_DEV_AUTOMATION_TESTS
FString UDominoNewsCardWidget::GetTitleForTest() const { return TitleText ? TitleText->GetText().ToString() : FString(); }
FString UDominoNewsCardWidget::GetBadgeForTest() const
{
    return BadgeChip && BadgeChip->GetVisibility() != ESlateVisibility::Collapsed && BadgeText ? BadgeText->GetText().ToString() : FString();
}
bool UDominoNewsCardWidget::IsInboxButtonVisibleForTest() const
{
    return InboxButton && InboxButton->GetParent() && InboxButton->GetParent()->GetVisibility() == ESlateVisibility::Visible;
}
#endif
