#include "DominoUiKit.h"

#include "DominoText.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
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
    default: return BgDeep.CopyWithNewOpacity(.78f);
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
    // Shadow: a dark rounded plate under the card, offset down by 4 units through padding.
    UBorder* Shadow = Tree.ConstructWidget<UBorder>(UBorder::StaticClass(),
        Name.IsNone() ? NAME_None : FName(*(Name.ToString() + TEXT("_Shadow"))));
    Shadow->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, .40f), RadiusCard + 2.f));
    Shadow->SetBrushColor(FLinearColor::White);
    Shadow->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
    UBorder* Body = Tree.ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
    const FLinearColor Fill = Variant == ECardVariant::Hero ? Gold : Variant == ECardVariant::Selected ? SurfaceRaised : Surface;
    const FLinearColor Rim = Variant == ECardVariant::Hero ? GoldGlow.CopyWithNewOpacity(.85f)
        : Variant == ECardVariant::Selected ? Gold.CopyWithNewOpacity(.75f) : HairlineStrong;
    Body->SetBrush(FSlateRoundedBoxBrush(Fill.CopyWithNewOpacity(Variant == ECardVariant::Hero ? 1.f : .96f), RadiusCard, Rim,
        Variant == ECardVariant::Selected ? 2.f : 1.f));
    Body->SetBrushColor(FLinearColor::White);
    Body->SetPadding(FMargin(Space16, Space12));
    Shadow->SetContent(Body);
    return { Shadow, Body };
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
    return Control;
}

UButton* MakeIconButton(UWidgetTree& Tree, EDominoPresentationGlyph Glyph, float Diameter, const FText& AccessibleName, FName Name)
{
    UButton* Control = Tree.ConstructWidget<UButton>(UButton::StaticClass(), Name);
    FButtonStyle Style;
    const float Radius = Diameter * .5f;
    Style.SetNormal(FSlateRoundedBoxBrush(BgDeep.CopyWithNewOpacity(.78f), Radius, HairlineStrong, 1.f));
    Style.SetHovered(FSlateRoundedBoxBrush(SurfaceRaised, Radius, Gold.CopyWithNewOpacity(.6f), 1.5f));
    Style.SetPressed(FSlateRoundedBoxBrush(SurfacePressed, Radius, Gold.CopyWithNewOpacity(.8f), 1.5f));
    Style.SetDisabled(FSlateRoundedBoxBrush(BgDeep.CopyWithNewOpacity(.5f), Radius, Hairline, 1.f));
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
        Chip->SetBrush(FSlateRoundedBoxBrush(ToneFill(Tone), RadiusChip, ToneRim(Tone), 1.f));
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
    for (int32 Index = 0; Index < Buttons.Num(); ++Index)
        StyleButton(Buttons[Index], Index == Selected ? EButtonKind::Primary : EButtonKind::Secondary);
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
