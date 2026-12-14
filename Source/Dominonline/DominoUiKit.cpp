#include "DominoUiKit.h"

#include "DominoText.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"

using namespace DominoPresentationStyle;

namespace DominoUi
{
void ReadableToolTip(UWidget* Target, const FText& Text)
{
    if(!Target)return;
    Target->SetToolTipText(Text);
    UWidgetTree* Tree=Cast<UWidgetTree>(Target->GetOuter());
    if(!Tree||Text.IsEmpty())return;
    auto* Box=Tree->ConstructWidget<UBorder>();
    Box->SetBrush(FSlateRoundedBoxBrush(Color(TEXT("0B1411"),.94f),8.f,HairlineStrong,1.f));
    Box->SetPadding(FMargin(10.f,6.f));
    auto* Label=Tree->ConstructWidget<UTextBlock>();
    DominoPresentationStyle::Text(Label,16,TextMain);
    Label->SetText(Text);Label->SetAutoWrapText(true);Label->SetWrapTextAt(420.f);
    Box->SetContent(Label);
    Target->SetToolTip(Box);
}

void SingleLine(UTextBlock* Text)
{
    if(!Text)return;
    const FText Full=Text->GetText();
    ReadableToolTip(Text,Full);
    Text->SetText(FText::AsCultureInvariant(Full.ToString().Replace(TEXT("\r"),TEXT(" ")).Replace(TEXT("\n"),TEXT(" "))));
    Text->SetAutoWrapText(false);Text->SetWrapTextAt(0.f);Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
}

USizeBox* TouchTarget(UWidgetTree& Tree, UWidget* Content, float Height)
{
    auto* Box=Tree.ConstructWidget<USizeBox>();Box->SetMinDesiredHeight(Height);Box->SetContent(Content);return Box;
}

int32 PageCount(int32 Items, int32 PageSize)
{
    return FMath::Max(1, FMath::DivideAndRoundUp(FMath::Max(0, Items), FMath::Max(1, PageSize)));
}

UHorizontalBox* MakePager(UWidgetTree& Tree, FName Prefix, UButton*& Prev, UTextBlock*& Label, UButton*& Next)
{
    auto Name = [Prefix](const TCHAR* Suffix) { return FName(*(Prefix.ToString() + Suffix)); };
    auto* Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), Name(TEXT("Pager")));
    Prev = MakeIconButton(Tree, EDominoPresentationGlyph::Back, 56.f, DominoText::Text(TEXT("Previous page")), Name(TEXT("Prev")));
    Next = MakeIconButton(Tree, EDominoPresentationGlyph::Chevron, 56.f, DominoText::Text(TEXT("Next page")), Name(TEXT("Next")));
    for (auto* Button : {Prev, Next})
    {
        auto* Box = Tree.ConstructWidget<USizeBox>(); Box->SetWidthOverride(56.f); Box->SetHeightOverride(56.f); Box->SetContent(Button);
        Row->AddChildToHorizontalBox(Box)->SetVerticalAlignment(VAlign_Center);
        if (Button == Prev)
        {
            Label = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name(TEXT("PageLabel")));
            DominoPresentationStyle::Text(Label, 18); Label->SetJustification(ETextJustify::Center);
            Label->SetAutoWrapText(false);Label->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
            auto* LabelSlot = Row->AddChildToHorizontalBox(Label); LabelSlot->SetPadding(FMargin(16,0)); LabelSlot->SetVerticalAlignment(VAlign_Center);
        }
    }
    return Row;
}

void UpdatePager(UHorizontalBox* Pager, UButton* Prev, UTextBlock* Label, UButton* Next, int32& Page, int32 Items, int32 PageSize)
{
    const int32 Pages = PageCount(Items, PageSize);
    Page = FMath::Clamp(Page, 0, Pages - 1);
    if (Pager) Pager->SetVisibility(Pages > 1 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (Prev) Prev->SetIsEnabled(Page > 0);
    if (Next) Next->SetIsEnabled(Page + 1 < Pages);
    if (Label) Label->SetText(FText::AsCultureInvariant(FString::Printf(TEXT("%d / %d"), Page + 1, Pages)));
}

namespace
{
FLinearColor ToneFill(EChipTone Tone)
{
    switch (Tone)
    {
    case EChipTone::Gold: return Gold;
    case EChipTone::TeamA: return TeamAColor.CopyWithNewOpacity(.18f);
    case EChipTone::TeamB: return TeamBColor.CopyWithNewOpacity(.20f);
    case EChipTone::Danger: return Danger.CopyWithNewOpacity(.92f);
    case EChipTone::Felt: return Felt.CopyWithNewOpacity(.95f);
    default: return GlassFillStrong;
    }
}
FLinearColor ToneRim(EChipTone Tone)
{
    switch (Tone)
    {
    case EChipTone::Gold: return GoldGlow.CopyWithNewOpacity(.8f);
    case EChipTone::TeamA: return TeamAColor.CopyWithNewOpacity(.65f);
    case EChipTone::TeamB: return TeamBColor.CopyWithNewOpacity(.65f);
    case EChipTone::Danger: return DangerText.CopyWithNewOpacity(.55f);
    case EChipTone::Felt: return Color(TEXT("96D4AF"), .45f);
    default: return Hairline;
    }
}
FLinearColor ToneText(EChipTone Tone)
{
    switch (Tone)
    {
    case EChipTone::Gold: return OnGold;
    case EChipTone::TeamA: return TeamAColor;
    case EChipTone::TeamB: return TeamBColor;
    case EChipTone::Danger: return TextMain;
    case EChipTone::Felt: return Color(TEXT("CFF3DD"));
    default: return TextMain;
    }
}
}

void Type(UTextBlock* Text, ETypeRole Role, bool bPortrait, const FLinearColor& TextColor, bool bHeading)
{
    if (!Text) return;
    const int32 Size = TypeSize(Role, bPortrait);
    if (bHeading) { DominoPresentationStyle::Text(Text, Size, TextColor); BrandText(Text, Size); Text->SetColorAndOpacity(FSlateColor(TextColor)); }
    else DominoPresentationStyle::Text(Text, Size, TextColor);
}

FCard MakeCard(UWidgetTree& Tree, ECardVariant Variant, FName Name)
{
    // Pass 2: cards are glass sheets that paint their own soft shadow, sheen and rim.
    UDominoGlassBorder* Body = Tree.ConstructWidget<UDominoGlassBorder>(UDominoGlassBorder::StaticClass(), Name);
    Body->SetGlassKind(Variant == ECardVariant::Hero ? EDominoGlassKind::Hero
        : Variant == ECardVariant::Selected ? EDominoGlassKind::Raised : EDominoGlassKind::Panel);
    if (Variant == ECardVariant::Selected) { Body->SetCornerRadius(RadiusCard); Body->SetAccentRim(Mint.CopyWithNewOpacity(.85f), 2.f); }
    Body->SetPadding(FMargin(Space16, Space12));
    return { Body, Body };
}

UDominoGlassBorder* MakeGlass(UWidgetTree& Tree, EDominoGlassKind Kind, FName Name)
{
    UDominoGlassBorder* Glass = Tree.ConstructWidget<UDominoGlassBorder>(UDominoGlassBorder::StaticClass(), Name);
    Glass->SetGlassKind(Kind);
    Glass->SetPadding(Kind == EDominoGlassKind::Strong ? FMargin(Space24) : FMargin(Space16, Space12));
    return Glass;
}

UTextBlock* MakeSectionLabel(UWidgetTree& Tree, const FText& Label, bool bPortrait, FName Name)
{
    UTextBlock* Text = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
    Type(Text, ETypeRole::Caption, bPortrait, Mint, true);
    Text->SetText(FText::FromString(Label.ToString().ToUpper()));
    Text->SetAutoWrapText(true);
    return Text;
}

void StyleTile(UButton* Button, bool bSelected)
{
    if (!Button) return;
    DominoPresentationStyle::Button(Button, false);
    FButtonStyle Style = Button->GetStyle();
    const FLinearColor Rim = bSelected ? Mint.CopyWithNewOpacity(.85f) : FLinearColor(1.f, 1.f, 1.f, .14f);
    const FLinearColor Fill = bSelected ? FMath::Lerp(GlassRaised, Mint.CopyWithNewOpacity(.72f), .22f) : GlassFill;
    Style.SetNormal(FSlateRoundedBoxBrush(Fill, RadiusCard, Rim, bSelected ? 2.f : 1.f));
    Style.SetHovered(FSlateRoundedBoxBrush(GlassHover, RadiusCard, bSelected ? Mint : HairlineStrong, bSelected ? 2.f : 1.5f));
    Style.SetPressed(FSlateRoundedBoxBrush(GlassPressed, RadiusCard, Mint.CopyWithNewOpacity(.7f), 1.5f));
    Style.SetDisabled(FSlateRoundedBoxBrush(GlassFill.CopyWithNewOpacity(.40f), RadiusCard, Hairline, 1.f));
    Style.SetNormalPadding(FMargin(Space16, Space12)); Style.SetPressedPadding(FMargin(Space16, Space12 + 1.f, Space16, Space12 - 1.f));
    Button->SetStyle(Style);
}

namespace
{
UWidget* GlyphDisc(UWidgetTree& Tree, EDominoPresentationGlyph Glyph, float Diameter, bool bHero, UDominoPresentationGlyphWidget** OutGlyph)
{
    UBorder* Disc = Tree.ConstructWidget<UBorder>();
    Disc->SetBrush(FSlateRoundedBoxBrush(bHero ? OnGold.CopyWithNewOpacity(.12f) : FLinearColor(1.f, 1.f, 1.f, .07f), Diameter * .5f,
        bHero ? OnGold.CopyWithNewOpacity(.25f) : Hairline, 1.f));
    Disc->SetBrushColor(FLinearColor::White);
    Disc->SetPadding(FMargin(Diameter * .2f));
    Disc->SetHorizontalAlignment(HAlign_Center); Disc->SetVerticalAlignment(VAlign_Center);
    UDominoPresentationGlyphWidget* Symbol = Tree.ConstructWidget<UDominoPresentationGlyphWidget>();
    Symbol->Configure(Glyph, Diameter * .6f, bHero ? OnGold : TextMain);
    Symbol->SetVisibility(ESlateVisibility::HitTestInvisible);
    Disc->SetContent(Symbol);
    Disc->SetVisibility(ESlateVisibility::HitTestInvisible);
    USizeBox* Size = Tree.ConstructWidget<USizeBox>();
    Size->SetWidthOverride(Diameter); Size->SetHeightOverride(Diameter);
    Size->SetContent(Disc);
    if (OutGlyph) *OutGlyph = Symbol;
    return Size;
}
}

FListRow MakeListRow(UWidgetTree& Tree, EDominoPresentationGlyph Glyph, const FText& Title, const FText& Detail, bool bPortrait,
    bool bChevron, FName Name)
{
    FListRow Row;
    Row.Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), Name);
    StyleTile(Row.Button, false);
    UHorizontalBox* Line = Tree.ConstructWidget<UHorizontalBox>();
    Row.Button->SetContent(Line);
    if (UButtonSlot* Slot = Cast<UButtonSlot>(Line->Slot)) { Slot->SetHorizontalAlignment(HAlign_Fill); Slot->SetVerticalAlignment(VAlign_Center); }
    Line->AddChildToHorizontalBox(GlyphDisc(Tree, Glyph, bPortrait ? 64.f : 40.f, false, nullptr))->SetVerticalAlignment(VAlign_Center);
    UVerticalBox* Copy = Tree.ConstructWidget<UVerticalBox>();
    UHorizontalBoxSlot* CopySlot = Line->AddChildToHorizontalBox(Copy);
    CopySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); CopySlot->SetVerticalAlignment(VAlign_Center);
    CopySlot->SetPadding(FMargin(Space12, 0.f));
    Row.Title = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name.IsNone() ? NAME_None : FName(*(Name.ToString() + TEXT("_Title"))));
    Type(Row.Title, ETypeRole::Body, bPortrait, TextMain, true);
    Row.Title->SetColorAndOpacity(FSlateColor(TextMain));
    Row.Title->SetText(Title); Row.Title->SetAutoWrapText(true);
    Copy->AddChildToVerticalBox(Row.Title);
    Row.Detail = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name.IsNone() ? NAME_None : FName(*(Name.ToString() + TEXT("_Detail"))));
    Type(Row.Detail, ETypeRole::Caption, bPortrait, TextDim);
    Row.Detail->SetText(Detail); Row.Detail->SetAutoWrapText(true);
    if (Detail.IsEmpty()) Row.Detail->SetVisibility(ESlateVisibility::Collapsed);
    Copy->AddChildToVerticalBox(Row.Detail)->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
    Row.Trailing = Tree.ConstructWidget<UHorizontalBox>();
    Line->AddChildToHorizontalBox(Row.Trailing)->SetVerticalAlignment(VAlign_Center);
    if (bChevron)
    {
        UDominoPresentationGlyphWidget* Chevron = Tree.ConstructWidget<UDominoPresentationGlyphWidget>();
        Chevron->Configure(EDominoPresentationGlyph::Chevron, bPortrait ? 28.f : 18.f, TextDim);
        Chevron->SetVisibility(ESlateVisibility::HitTestInvisible);
        Line->AddChildToHorizontalBox(Chevron)->SetVerticalAlignment(VAlign_Center);
    }
    DominoUiMotion::AttachPress(Row.Button);
    return Row;
}

FTileCard MakeTileCard(UWidgetTree& Tree, EDominoPresentationGlyph Glyph, const FText& Title, const FText& Hint, bool bHero,
    bool bPortrait, FName Name)
{
    FTileCard Card;
    Card.Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), Name);
    if (bHero) DominoPresentationStyle::Button(Card.Button, true); else StyleTile(Card.Button, false);
    UHorizontalBox* Line = Tree.ConstructWidget<UHorizontalBox>();
    Card.Button->SetContent(Line);
    if (UButtonSlot* Slot = Cast<UButtonSlot>(Line->Slot)) { Slot->SetHorizontalAlignment(HAlign_Fill); Slot->SetVerticalAlignment(VAlign_Center); }
    Line->AddChildToHorizontalBox(GlyphDisc(Tree, Glyph, bPortrait ? 72.f : 48.f, bHero, &Card.Glyph))->SetVerticalAlignment(VAlign_Center);
    UVerticalBox* Copy = Tree.ConstructWidget<UVerticalBox>();
    UHorizontalBoxSlot* CopySlot = Line->AddChildToHorizontalBox(Copy);
    CopySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); CopySlot->SetVerticalAlignment(VAlign_Center);
    CopySlot->SetPadding(FMargin(Space12, 0.f, 0.f, 0.f));
    Card.Title = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name.IsNone() ? NAME_None : FName(*(Name.ToString() + TEXT("_Title"))));
    Type(Card.Title, ETypeRole::H2, bPortrait, bHero ? OnGold : TextMain, true);
    Card.Title->SetColorAndOpacity(FSlateColor(bHero ? OnGold : TextMain));
    Card.Title->SetText(Title); Card.Title->SetAutoWrapText(true);
    Copy->AddChildToVerticalBox(Card.Title);
    Card.Hint = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name.IsNone() ? NAME_None : FName(*(Name.ToString() + TEXT("_Hint"))));
    Type(Card.Hint, ETypeRole::Caption, bPortrait, bHero ? OnGold.CopyWithNewOpacity(.78f) : TextDim);
    Card.Hint->SetText(Hint); Card.Hint->SetAutoWrapText(true);
    if (Hint.IsEmpty()) Card.Hint->SetVisibility(ESlateVisibility::Collapsed);
    Copy->AddChildToVerticalBox(Card.Hint)->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
    DominoUiMotion::AttachPress(Card.Button);
    return Card;
}

void StyleButton(UButton* Button, EButtonKind Kind)
{
    if (!Button) return;
    switch (Kind)
    {
    case EButtonKind::Primary: DominoPresentationStyle::Button(Button, true); break;
    case EButtonKind::Danger: DestructiveButton(Button); break;
    case EButtonKind::Ghost:
    {
        DominoPresentationStyle::Button(Button, false);
        FButtonStyle Style = Button->GetStyle();
        Style.SetNormal(FSlateRoundedBoxBrush(FLinearColor::Transparent, RadiusButton, FLinearColor::Transparent, 0.f));
        Style.SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, .06f), RadiusButton, Hairline, 1.f));
        Style.SetPressed(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, .10f), RadiusButton, Hairline, 1.f));
        Style.SetDisabled(FSlateRoundedBoxBrush(FLinearColor::Transparent, RadiusButton, FLinearColor::Transparent, 0.f));
        Style.SetNormalForeground(FSlateColor(TextDim)); Style.SetHoveredForeground(FSlateColor(TextMain));
        Style.SetPressedForeground(FSlateColor(TextMain));
        Button->SetStyle(Style);
        break;
    }
    default: DominoPresentationStyle::Button(Button, false); break;
    }
}

UButton* MakeButton(UWidgetTree& Tree, EButtonKind Kind, const FText& Caption, bool bPortrait, FName Name, UTextBlock** OutCaption)
{
    UButton* Control = Tree.ConstructWidget<UButton>(UButton::StaticClass(), Name);
    StyleButton(Control, Kind);
    UTextBlock* Label = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),
        Name.IsNone() ? NAME_None : FName(*(Name.ToString() + TEXT("_Caption"))));
    Type(Label, ETypeRole::Button, bPortrait, Kind == EButtonKind::Primary ? OnGold : TextMain, true);
    Label->SetColorAndOpacity(FSlateColor::UseForeground());
    Label->SetJustification(ETextJustify::Center);
    Label->SetAutoWrapText(true);
    Label->SetText(Caption);
    Control->SetContent(Label);
    if (UButtonSlot* Slot = Cast<UButtonSlot>(Label->Slot))
    {
        Slot->SetHorizontalAlignment(HAlign_Center); Slot->SetVerticalAlignment(VAlign_Center);
    }
    if (OutCaption) *OutCaption = Label;
    DominoUiMotion::AttachPress(Control);
    return Control;
}

UButton* MakeIconButton(UWidgetTree& Tree, EDominoPresentationGlyph Glyph, float Diameter, const FText& AccessibleName, FName Name)
{
    UButton* Control = Tree.ConstructWidget<UButton>(UButton::StaticClass(), Name);
    FButtonStyle Style;
    const float Radius = Diameter * .5f;
    Style.SetNormal(FSlateRoundedBoxBrush(GlassRaised, Radius, HairlineStrong, 1.f));
    Style.SetHovered(FSlateRoundedBoxBrush(GlassHover, Radius, Mint.CopyWithNewOpacity(.6f), 1.5f));
    Style.SetPressed(FSlateRoundedBoxBrush(GlassPressed, Radius, Mint.CopyWithNewOpacity(.8f), 1.5f));
    Style.SetDisabled(FSlateRoundedBoxBrush(GlassFill.CopyWithNewOpacity(.45f), Radius, Hairline, 1.f));
    const float Inset = Diameter * .22f;
    Style.SetNormalPadding(FMargin(Inset)); Style.SetPressedPadding(FMargin(Inset, Inset + 1.f, Inset, Inset - 1.f));
    Control->SetStyle(Style);
    Control->SetBackgroundColor(FLinearColor::White);
    UDominoPresentationGlyphWidget* Symbol = Tree.ConstructWidget<UDominoPresentationGlyphWidget>();
    Symbol->Configure(Glyph, Diameter - Inset * 2.f, TextMain);
    Symbol->SetVisibility(ESlateVisibility::HitTestInvisible);
    Control->SetContent(Symbol);
    if (UButtonSlot* Slot = Cast<UButtonSlot>(Symbol->Slot))
    {
        Slot->SetHorizontalAlignment(HAlign_Center); Slot->SetVerticalAlignment(VAlign_Center);
    }
    Control->SetToolTipText(AccessibleName);
    DominoUiMotion::AttachPress(Control);
    return Control;
}

UBorder* MakeChip(UWidgetTree& Tree, const FText& Label, EChipTone Tone, int32 FontSize, FName Name, UTextBlock** OutText)
{
    UBorder* Chip = Tree.ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
    Chip->SetPadding(FMargin(FontSize * .9f, FontSize * .35f));
    Chip->SetHorizontalAlignment(HAlign_Center); Chip->SetVerticalAlignment(VAlign_Center);
    UTextBlock* Text = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),
        Name.IsNone() ? NAME_None : FName(*(Name.ToString() + TEXT("_Text"))));
    DominoPresentationStyle::Text(Text, FontSize, ToneText(Tone));
    Text->SetJustification(ETextJustify::Center);
    Text->SetAutoWrapText(true);
    Text->SetText(Label);
    Chip->SetContent(Text);
    SetChipTone(Chip, Text, Tone);
    if (OutText) *OutText = Text;
    return Chip;
}

void SetChipTone(UBorder* Chip, UTextBlock* Text, EChipTone Tone)
{
    if (Chip)
    {
        Chip->SetBrush(DominoPresentationStyle::PillBrush(ToneFill(Tone), ToneRim(Tone), 1.f));
        Chip->SetBrushColor(FLinearColor::White);
    }
    if (Text) Text->SetColorAndOpacity(FSlateColor(ToneText(Tone)));
}

UWidget* MakeScreenHeader(UWidgetTree& Tree, const FText& Title, bool bShowBack, bool bPortrait, UWidget* Right,
    UButton** OutBack, UTextBlock** OutTitle)
{
    const float Touch = bPortrait ? MobileControlHeight : LandscapeTouch;
    UOverlay* Root = Tree.ConstructWidget<UOverlay>();
    UTextBlock* TitleText = Tree.ConstructWidget<UTextBlock>();
    Type(TitleText, ETypeRole::H1, bPortrait, TextMain, true);
    TitleText->SetText(Title);
    TitleText->SetJustification(ETextJustify::Center);
    TitleText->SetAutoWrapText(true);
    if (UOverlaySlot* Slot = Root->AddChildToOverlay(TitleText))
    {
        Slot->SetHorizontalAlignment(HAlign_Center); Slot->SetVerticalAlignment(VAlign_Center);
        Slot->SetPadding(FMargin(Touch + Space12, 0.f));
    }
    UButton* Back = nullptr;
    if (bShowBack)
    {
        Back = MakeIconButton(Tree, EDominoPresentationGlyph::Back, Touch, DominoText::Text(TEXT("Back")));
        UOverlaySlot* Slot = Root->AddChildToOverlay(Back);
        Slot->SetHorizontalAlignment(HAlign_Left); Slot->SetVerticalAlignment(VAlign_Center);
    }
    if (Right)
    {
        UOverlaySlot* Slot = Root->AddChildToOverlay(Right);
        Slot->SetHorizontalAlignment(HAlign_Right); Slot->SetVerticalAlignment(VAlign_Center);
    }
    USizeBox* Height = Tree.ConstructWidget<USizeBox>();
    Height->SetMinDesiredHeight(Touch);
    Height->SetContent(Root);
    if (OutBack) *OutBack = Back;
    if (OutTitle) *OutTitle = TitleText;
    return Height;
}

UHorizontalBox* MakeSegmentedTabs(UWidgetTree& Tree, const TArray<FText>& Labels, bool bPortrait, TArray<UButton*>* OutButtons)
{
    UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
    TArray<UButton*> Buttons;
    for (const FText& Label : Labels)
    {
        UButton* Segment = MakeButton(Tree, EButtonKind::Secondary, Label, bPortrait);
        UHorizontalBoxSlot* Slot = Row->AddChildToHorizontalBox(Segment);
        Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Slot->SetPadding(FMargin(Buttons.IsEmpty() ? 0.f : Space8 * .5f, 0.f, 0.f, 0.f));
        Buttons.Add(Segment);
    }
    SetSegmentedSelection(Buttons, 0);
    if (OutButtons) *OutButtons = Buttons;
    return Row;
}

void SetSegmentedSelection(const TArray<UButton*>& Buttons, int32 Selected)
{
    // Pass 2: the selected segment is mint-rimmed glass; gold stays for the primary action.
    for (int32 Index = 0; Index < Buttons.Num(); ++Index)
    {
        if (!Buttons[Index]) continue;
        if (Index == Selected) StyleTile(Buttons[Index], true); else StyleButton(Buttons[Index], EButtonKind::Secondary);
        FButtonStyle Style = Buttons[Index]->GetStyle();
        Style.SetNormalPadding(FMargin(Space12, Space8)); Style.SetPressedPadding(FMargin(Space12, Space8 + 1.f, Space12, Space8 - 1.f));
        Buttons[Index]->SetStyle(Style);
    }
}

UBorder* MakeModalScrim(UWidgetTree& Tree, FName Name, float Opacity)
{
    UBorder* Scrim = Tree.ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
    Scrim->SetBrush(FSlateColorBrush(FLinearColor::White));
    Scrim->SetBrushColor(BgDeep.CopyWithNewOpacity(Opacity));
    Scrim->SetPadding(FMargin(0.f));
    Scrim->SetVisibility(ESlateVisibility::Visible);
    return Scrim;
}
}

// ---------------------------------------------------------------------------
// Player badge
// ---------------------------------------------------------------------------

class SDominoBadgeRing final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoBadgeRing) {}
        SLATE_ATTRIBUTE(float, Size)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args) { Size = Args._Size.Get(56.f); }
    void SetState(const FSlateBrush* InAvatar, FLinearColor InTeam, float InProgress, bool bInUrgent, bool bInEmpty,
        bool bInHighlighted, bool bInReady)
    {
        Avatar = InAvatar; TeamTint = InTeam; Progress = InProgress; bUrgent = bInUrgent; bEmpty = bInEmpty;
        bHighlighted = bInHighlighted; bReady = bInReady; Invalidate(EInvalidateWidgetReason::Paint);
    }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Size, Size); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
        int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        const FVector2D Local = Geometry.GetLocalSize();
        const float D = FMath::Min(Local.X, Local.Y);
        const FVector2D Origin = (Local - FVector2D(D, D)) * .5f;
        const float RingWidth = FMath::Max(3.f, D * .07f);
        const float Inner = D - RingWidth * 4.f;
        const FVector2D InnerPos = Origin + FVector2D(RingWidth * 2.f, RingWidth * 2.f);
        // Backing disc and team ring.
        const FSlateRoundedBoxBrush Disc(DominoPresentationStyle::BgDeep.CopyWithNewOpacity(.92f), D * .5f,
            bEmpty ? DominoPresentationStyle::HairlineStrong : TeamTint.CopyWithNewOpacity(bHighlighted ? 1.f : .75f), RingWidth);
        FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(FVector2D(D, D), FSlateLayoutTransform(Origin)), &Disc, ESlateDrawEffect::None, Disc.GetTint(Style));
        if (Avatar && !bEmpty)
        {
            FSlateBrush Round = *Avatar;
            Round.DrawAs = ESlateBrushDrawType::RoundedBox;
            Round.OutlineSettings = FSlateBrushOutlineSettings(Inner * .5f);
            Round.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
            FSlateDrawElement::MakeBox(Elements, Layer + 1, Geometry.ToPaintGeometry(FVector2D(Inner, Inner), FSlateLayoutTransform(InnerPos)),
                &Round, ESlateDrawEffect::None, Style.GetColorAndOpacityTint());
        }
        // Seat marks: "+" on an empty seat, a check on a ready player.
        if (bEmpty || bReady)
        {
            const FVector2D C = Origin + FVector2D(D, D) * .5f;
            const float S = D * .18f;
            TArray<FVector2D> A, B;
            if (bEmpty) { A = { C + FVector2D(-S, 0), C + FVector2D(S, 0) }; B = { C + FVector2D(0, -S), C + FVector2D(0, S) }; }
            else
            {
                const FVector2D M = Origin + FVector2D(D * .78f, D * .78f);
                const FSlateRoundedBoxBrush Dot(DominoPresentationStyle::Felt, D * .16f, DominoPresentationStyle::Color(TEXT("96D4AF")), 1.5f);
                FSlateDrawElement::MakeBox(Elements, Layer + 3, Geometry.ToPaintGeometry(FVector2D(D * .32f, D * .32f),
                    FSlateLayoutTransform(M - FVector2D(D * .16f, D * .16f))), &Dot, ESlateDrawEffect::None, Dot.GetTint(Style));
                const float T = D * .08f;
                A = { M + FVector2D(-T, 0), M + FVector2D(-T * .3f, T * .8f), M + FVector2D(T * 1.1f, -T * .8f) };
            }
            const FLinearColor MarkColor = bEmpty ? DominoPresentationStyle::TextDim : DominoPresentationStyle::Color(TEXT("CFF3DD"));
            FSlateDrawElement::MakeLines(Elements, Layer + 4, Geometry.ToPaintGeometry(), A, ESlateDrawEffect::None, MarkColor, true, FMath::Max(2.f, D * .05f));
            if (B.Num()) FSlateDrawElement::MakeLines(Elements, Layer + 4, Geometry.ToPaintGeometry(), B, ESlateDrawEffect::None, MarkColor, true, FMath::Max(2.f, D * .05f));
        }
        // Countdown arc: clockwise from 12 o'clock, drawn over the team ring.
        if (Progress >= 0.f && !bEmpty)
        {
            const FLinearColor ArcColor = bUrgent ? DominoPresentationStyle::Danger : DominoPresentationStyle::Gold;
            const int32 Segments = FMath::Max(2, FMath::CeilToInt(64.f * FMath::Clamp(Progress, 0.f, 1.f)));
            const float Radius = D * .5f - RingWidth * .5f;
            const FVector2D Centre = Origin + FVector2D(D, D) * .5f;
            TArray<FVector2D> Points;
            for (int32 Step = 0; Step <= Segments; ++Step)
            {
                const float Angle = -HALF_PI + TWO_PI * FMath::Clamp(Progress, 0.f, 1.f) * Step / Segments;
                Points.Add(Centre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
            }
            FSlateDrawElement::MakeLines(Elements, Layer + 2, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
                ArcColor, true, RingWidth * 1.4f);
        }
        return Layer + 4;
    }
private:
    const FSlateBrush* Avatar = nullptr;
    FLinearColor TeamTint = DominoPresentationStyle::HairlineStrong;
    float Size = 56.f;
    float Progress = -1.f;
    bool bUrgent = false, bEmpty = false, bHighlighted = false, bReady = false;
};

class SDominoPlayerBadge final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoPlayerBadge) {}
        SLATE_ARGUMENT(float, AvatarSize)
        SLATE_ARGUMENT(bool, bVertical)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        using namespace DominoPresentationStyle;
        const float Avatar = Args._AvatarSize;
        const FSlateFontInfo Base = FCoreStyle::GetDefaultFontStyle("Regular", 12);
        FSlateFontInfo NameFont = Base, DetailFont = Base;
        if (UFont* Heading = SansFont(Base, true)) NameFont = FSlateFontInfo(Heading, FMath::RoundToInt(Avatar * .30f), TEXT("Bold"));
        else NameFont.Size = FMath::RoundToInt(Avatar * .30f);
        if (UFont* Body = SansFont(Base, false)) DetailFont = FSlateFontInfo(Body, FMath::RoundToInt(Avatar * .24f), TEXT("Regular"));
        else DetailFont.Size = FMath::RoundToInt(Avatar * .24f);
        const TSharedRef<SWidget> Ring = SNew(SBox).WidthOverride(Avatar).HeightOverride(Avatar)
            [ SNew(SOverlay)
                + SOverlay::Slot()[ SAssignNew(RingWidget, SDominoBadgeRing).Size(Avatar) ]
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                [ SAssignNew(Mark, STextBlock).Font(NameFont).ColorAndOpacity(TextMain).Visibility(EVisibility::Collapsed) ] ];
        const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[ SAssignNew(NameText, STextBlock).Font(NameFont).ColorAndOpacity(TextMain)
                .Justification(Args._bVertical ? ETextJustify::Center : ETextJustify::Left) ]
            + SVerticalBox::Slot().AutoHeight()[ SAssignNew(DetailText, STextBlock).Font(DetailFont).ColorAndOpacity(TextDim)
                .Justification(Args._bVertical ? ETextJustify::Center : ETextJustify::Left) ];
        const FSlateBrush* Plate = &PlateBrush;
        PlateBrush = FSlateRoundedBoxBrush(BgDeep.CopyWithNewOpacity(.74f), Args._bVertical ? 10.f : Avatar * .5f + 4.f, Hairline, 1.f);
        if (Args._bVertical)
        {
            ChildSlot[ SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Ring ]
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 0.f)
                [ SNew(SBorder).BorderImage(Plate).Padding(FMargin(10.f, 3.f))[ Lines ] ] ];
        }
        else
        {
            ChildSlot[ SNew(SBorder).BorderImage(Plate).Padding(FMargin(4.f, 4.f, 14.f, 4.f))
                [ SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Ring ]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)[ Lines ] ] ];
        }
    }
    TSharedPtr<SDominoBadgeRing> RingWidget;
    TSharedPtr<STextBlock> NameText, DetailText, Mark;
    FSlateRoundedBoxBrush PlateBrush{ FLinearColor::Transparent, 4.f };
};

void UDominoPlayerBadge::Configure(int32 InPortraitSeat, float InAvatarSize, bool bInVertical)
{
    PortraitSeat = InPortraitSeat; AvatarSize = InAvatarSize; bVertical = bInVertical;
    const FString Path = FString::Printf(TEXT("/Game/UI/V2/Portraits/T_V2_Seat%d.T_V2_Seat%d"), PortraitSeat, PortraitSeat);
    Portrait = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
}

void UDominoPlayerBadge::SetIdentity(const FText& InName, const FText& InDetail) { Name = InName; Detail = InDetail; SynchronizeProperties(); }
void UDominoPlayerBadge::SetTeam(EDominoBadgeTeam InTeam) { Team = InTeam; SynchronizeProperties(); }
void UDominoPlayerBadge::SetTurnProgress(float InProgress, bool bInUrgent) { TurnProgress = InProgress; bUrgent = bInUrgent; SynchronizeProperties(); }
void UDominoPlayerBadge::SetReady(bool bInReady) { bReady = bInReady; SynchronizeProperties(); }
void UDominoPlayerBadge::SetEmpty(bool bInEmpty) { bEmpty = bInEmpty; SynchronizeProperties(); }
void UDominoPlayerBadge::SetHighlighted(bool bInHighlighted) { bHighlighted = bInHighlighted; SynchronizeProperties(); }

TSharedRef<SWidget> UDominoPlayerBadge::RebuildWidget()
{
    Slate = SNew(SDominoPlayerBadge).AvatarSize(AvatarSize).bVertical(bVertical);
    SynchronizeProperties();
    return Slate.ToSharedRef();
}

void UDominoPlayerBadge::SynchronizeProperties()
{
    Super::SynchronizeProperties();
    if (!Slate.IsValid()) return;
    static FSlateBrush PortraitBrushes[4];
    const FSlateBrush* AvatarBrush = nullptr;
    if (Portrait && PortraitSeat >= 0 && PortraitSeat < 4)
    {
        PortraitBrushes[PortraitSeat].SetResourceObject(Portrait);
        PortraitBrushes[PortraitSeat].ImageSize = FVector2D(AvatarSize, AvatarSize);
        AvatarBrush = &PortraitBrushes[PortraitSeat];
    }
    const FLinearColor TeamTint = Team == EDominoBadgeTeam::TeamA ? DominoPresentationStyle::TeamAColor
        : Team == EDominoBadgeTeam::TeamB ? DominoPresentationStyle::TeamBColor : DominoPresentationStyle::HairlineStrong;
    Slate->RingWidget->SetState(AvatarBrush, TeamTint, TurnProgress, bUrgent, bEmpty, bHighlighted || TurnProgress >= 0.f,
        bReady);
    Slate->NameText->SetText(Name);
    Slate->DetailText->SetText(Detail);
    Slate->DetailText->SetVisibility(Detail.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
    // Without a portrait the avatar shows the player's initial; seat marks are painted by the ring.
    const bool bInitial = !bEmpty && !AvatarBrush && !Name.IsEmpty();
    Slate->Mark->SetVisibility(bInitial ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
    Slate->Mark->SetText(FText::FromString(Name.ToString().Left(1).ToUpper()));
}

void UDominoPlayerBadge::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Slate.Reset();
}
