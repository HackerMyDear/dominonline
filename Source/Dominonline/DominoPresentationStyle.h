#pragma once

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SafeZone.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"

// Shared cafe palette and landscape safe-area layout. No gameplay state here.
namespace DominoPresentationStyle
{
inline FLinearColor Color(const TCHAR* Hex, float Opacity = 1.f)
{
    return FLinearColor::FromSRGBColor(FColor::FromHex(Hex)).CopyWithNewOpacity(Opacity);
}
inline const FLinearColor Charcoal = Color(TEXT("1A1A1A"), 0.97f);
inline const FLinearColor Ink = Charcoal;
inline const FLinearColor Walnut = Color(TEXT("3A2A1F"), 0.98f);
inline const FLinearColor AntiqueGold = Color(TEXT("D4AF6B"));
inline const FLinearColor Ivory = Color(TEXT("EBD8B7"));
inline const FLinearColor Muted = Color(TEXT("BFAF95"));
inline const FLinearColor TeaAmber = Color(TEXT("8B4F27"));
inline const FLinearColor AmberHighlight = Color(TEXT("D5A568"));
inline const FLinearColor Burgundy = Color(TEXT("8A2828"));
inline const FLinearColor DangerText = Color(TEXT("E7A093"));
inline const FLinearColor InputInk = Color(TEXT("261F19"));
// Retained for the approved domino selected-face accent; UI uses AntiqueGold.
inline const FLinearColor Brass(0.79f, 0.48f, 0.12f, 1.f);
// Retained only by the approved hand-tile hover surround.
inline const FLinearColor Green(0.008f, 0.046f, 0.027f, 0.96f);

inline void Panel(UBorder* Border, const FLinearColor& Color = Ink)
{
    Border->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 10.f, AntiqueGold.CopyWithNewOpacity(0.44f), 1.5f));
    Border->SetBrushColor(Color);
    Border->SetPadding(FMargin(12.f, 6.f));
}

inline void Button(UButton* Widget, bool bPrimary = false)
{
    FButtonStyle Style;
    Style.SetNormal(FSlateRoundedBoxBrush(bPrimary ? TeaAmber : Walnut, 8.f,
        AntiqueGold.CopyWithNewOpacity(bPrimary ? 0.85f : 0.38f), bPrimary ? 2.f : 1.5f));
    Style.SetHovered(FSlateRoundedBoxBrush(Color(TEXT("69452E")), 8.f, AntiqueGold, 2.f));
    Style.SetPressed(FSlateRoundedBoxBrush(InputInk, 8.f, AntiqueGold.CopyWithNewOpacity(0.8f), 1.5f));
    Style.SetDisabled(FSlateRoundedBoxBrush(Charcoal, 8.f, Muted.CopyWithNewOpacity(0.3f), 1.5f));
    Style.SetNormalForeground(FSlateColor(Ivory));
    Style.SetHoveredForeground(FSlateColor(Ivory));
    Style.SetPressedForeground(FSlateColor(Ivory));
    // Slate fades disabled child text to 45%; white keeps captions readable.
    Style.SetDisabledForeground(FSlateColor(FLinearColor::White));
    Style.SetNormalPadding(FMargin(12.f, 12.f));
    Style.SetPressedPadding(FMargin(12.f, 13.f, 12.f, 11.f));
    Widget->SetStyle(Style);
    Widget->SetBackgroundColor(FLinearColor::White);
}

inline void Text(UTextBlock* Widget, int32 Size, const FLinearColor& Color = Ivory)
{
    FSlateFontInfo Font = Widget->GetFont();
    Font.Size = Size;
    Font.TypefaceFontName = TEXT("Regular");
    Widget->SetFont(Font);
    Widget->SetColorAndOpacity(FSlateColor(Color));
}

inline void BrandText(UTextBlock* Widget, int32 Size)
{
    Text(Widget, Size, AntiqueGold);
    if (UFontFace* Face = LoadObject<UFontFace>(nullptr, TEXT("/Game/UI/V2/Fonts/FF_V2_Brand.FF_V2_Brand")))
    {
        UFont* BrandFont = NewObject<UFont>(Widget);
        BrandFont->FontCacheType = EFontCacheType::Runtime;
        FTypefaceEntry Entry(TEXT("Bold")); Entry.Font = FFontData(Face);
        BrandFont->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.Add(Entry);
        Widget->SetFont(FSlateFontInfo(BrandFont, Size, TEXT("Bold")));
    }
}

inline UCanvasPanel* LandscapeCanvas(UWidgetTree* Tree)
{
    UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>();
    Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Tree->RootWidget = Root;
    USafeZone* Safe = Tree->ConstructWidget<USafeZone>();
    UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Safe);
    Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    Slot->SetOffsets(FMargin(0.f));
    UScaleBox* Scale = Tree->ConstructWidget<UScaleBox>();
    Scale->SetStretch(EStretch::ScaleToFit);
    Safe->SetContent(Scale);
    USizeBox* Size = Tree->ConstructWidget<USizeBox>();
    Size->SetWidthOverride(1280.f);
    Size->SetHeightOverride(720.f);
    Scale->SetContent(Size);
    UCanvasPanel* Canvas = Tree->ConstructWidget<UCanvasPanel>();
    Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    Size->SetContent(Canvas);
    return Canvas;
}
}
