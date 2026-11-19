#pragma once

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/SafeZone.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "UObject/StrongObjectPtr.h"

// Stitch's walnut, gold and emerald system, shared by every native UI surface.
// Layout and presentation helpers here never change gameplay state.
namespace DominoPresentationStyle
{
inline constexpr float ControlHeight = 48.f;
// Portrait uses a 720-unit canvas: 96 units gives a 48dp target at 360dp wide.
inline constexpr float MobileControlHeight = 96.f;
inline constexpr float FooterHeight = 48.f;
inline constexpr float PanelInset = 20.f;
inline constexpr float RowGap = 6.f;
inline FLinearColor Color(const TCHAR* Hex, float Opacity = 1.f)
{
    return FLinearColor::FromSRGBColor(FColor::FromHex(Hex)).CopyWithNewOpacity(Opacity);
}
inline const FLinearColor Charcoal = Color(TEXT("1C110A"));
inline const FLinearColor Ink = Charcoal;
inline const FLinearColor Walnut = Color(TEXT("291D15"));
inline const FLinearColor SurfaceLow = Color(TEXT("251911"));
inline const FLinearColor SurfaceHigh = Color(TEXT("34271F"));
inline const FLinearColor SurfaceHighest = Color(TEXT("403229"));
inline const FLinearColor AntiqueGold = Color(TEXT("F2CA50"));
inline const FLinearColor GoldContainer = Color(TEXT("D4AF37"));
inline const FLinearColor OnGold = Color(TEXT("3C2F00"));
inline const FLinearColor Emerald = Color(TEXT("0D3B26"));
inline const FLinearColor EmeraldHighlight = Color(TEXT("145337"));
inline const FLinearColor Secondary = Color(TEXT("96D4AF"));
inline const FLinearColor Ivory = Color(TEXT("F5DED1"));
inline const FLinearColor Muted = Color(TEXT("D0C5AF"));
inline const FLinearColor Outline = Color(TEXT("4D4635"));
inline const FLinearColor TeaAmber = GoldContainer;
inline const FLinearColor AmberHighlight = AntiqueGold;
inline const FLinearColor Burgundy = Color(TEXT("640D00"));
inline const FLinearColor DangerText = Color(TEXT("FFB4AB"));
inline const FLinearColor InputInk = Color(TEXT("241A00"));
// Retained for the approved domino selected-face accent; UI uses AntiqueGold.
inline const FLinearColor Brass(0.79f, 0.48f, 0.12f, 1.f);
// Retained only by the approved hand-tile hover surround.
inline const FLinearColor Green(0.008f, 0.046f, 0.027f, 0.96f);

// Master 10.8: one compositing palette for every front-end surface.
inline const FLinearColor MenuTint(0.02f, 0.01f, 0.01f, 0.35f);
inline const FLinearColor GlassSheet(0.06f, 0.12f, 0.09f, 0.80f);
inline const FLinearColor GlassRim(0.85f, 0.68f, 0.28f, 0.55f);
inline void GlassPanel(UBorder* Border, bool bInset = false)
{
    Border->SetBrush(FSlateRoundedBoxBrush(bInset ? FLinearColor::Transparent : GlassSheet, 14.f, GlassRim, 1.5f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(20.f, 16.f));
}

inline UBackgroundBlur* FrostedGlass(UWidgetTree* Tree, FName Name)
{
    auto* Blur = Tree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass(), Name);
    Blur->SetBlurStrength(9.f);
    Blur->SetCornerRadius(FVector4(18.f, 18.f, 18.f, 18.f));
    Blur->SetLowQualityFallbackBrush(FSlateRoundedBoxBrush(Color(TEXT("142621"), .55f), 18.f));
    Blur->SetVisibility(ESlateVisibility::Collapsed);
    return Blur;
}

inline void FrostedPanel(UBorder* Border)
{
    Border->SetBrush(FSlateRoundedBoxBrush(Color(TEXT("152C27"), .63f), 18.f,
        Color(TEXT("C5D7C0"), .65f), 1.5f));
    Border->SetBrushColor(FLinearColor::White);
}

// Gameplay HUD glass: the menu's emerald sheet, denser so text stays readable over the lit table.
inline const FLinearColor HudSheet(0.025f, 0.06f, 0.045f, 0.88f);
inline void HudPanel(UBorder* Border)
{
    Border->SetBrush(FSlateRoundedBoxBrush(HudSheet, 14.f, GlassRim, 1.2f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(16.f, 12.f));
}

inline void Panel(UBorder* Border, const FLinearColor& Color = Ink)
{
    Border->SetBrush(FSlateRoundedBoxBrush(Color, 12.f, GoldContainer.CopyWithNewOpacity(0.32f), 1.f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(16.f, 12.f));
}

inline void RewardCard(UBorder* Border)
{
    Border->SetBrush(FSlateRoundedBoxBrush(Emerald, 12.f, GoldContainer.CopyWithNewOpacity(0.52f), 1.f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(20.f, 16.f));
}

inline void Button(UButton* Widget, bool bPrimary = false)
{
    FButtonStyle Style;
    Style.SetNormal(FSlateRoundedBoxBrush(bPrimary ? AntiqueGold : GlassSheet, 12.f,
        bPrimary ? GoldContainer : GlassRim, 1.f));
    Style.SetHovered(FSlateRoundedBoxBrush(bPrimary ? Color(TEXT("FFE088")) : FLinearColor(0.09f,0.18f,0.13f,0.85f),
        12.f, AntiqueGold.CopyWithNewOpacity(0.85f), 1.5f));
    Style.SetPressed(FSlateRoundedBoxBrush(bPrimary ? GoldContainer : GlassSheet,
        12.f, AntiqueGold.CopyWithNewOpacity(0.78f), 1.f));
    Style.SetDisabled(FSlateRoundedBoxBrush(GlassSheet, 12.f, Outline.CopyWithNewOpacity(0.55f), 1.f));
    Style.SetNormalForeground(FSlateColor(bPrimary ? OnGold : Ivory));
    Style.SetHoveredForeground(FSlateColor(bPrimary ? OnGold : Ivory));
    Style.SetPressedForeground(FSlateColor(bPrimary ? OnGold : Ivory));
    // Slate fades disabled child text to 45%; white keeps captions readable.
    Style.SetDisabledForeground(FSlateColor(FLinearColor::White));
    Style.SetNormalPadding(FMargin(18.f, 12.f));
    Style.SetPressedPadding(FMargin(18.f, 13.f, 18.f, 11.f));
    Widget->SetStyle(Style);
    Widget->SetBackgroundColor(FLinearColor::White);
}

inline void RaisedGlassButton(UButton* Widget, const FLinearColor& Accent = Secondary, bool bPrimary = false)
{
    Button(Widget, bPrimary);
    auto Style = Widget->GetStyle();
    if (!bPrimary)
    {
        Style.SetNormal(FSlateRoundedBoxBrush(Color(TEXT("304C42"), .75f), 12.f, Accent.CopyWithNewOpacity(.52f), 1.5f));
        Style.SetHovered(FSlateRoundedBoxBrush(Color(TEXT("486E60"), .86f), 12.f, Accent, 2.f));
        Style.SetPressed(FSlateRoundedBoxBrush(Color(TEXT("182F29"), .94f), 12.f, Accent.CopyWithNewOpacity(.85f), 1.f));
    }
    Style.SetNormalPadding(FMargin(14.f, 8.f, 14.f, 11.f));
    Style.SetPressedPadding(FMargin(14.f, 11.f, 14.f, 8.f));
    Widget->SetStyle(Style);
}

inline void DestructiveButton(UButton* Widget)
{
    FButtonStyle Style;
    Style.SetNormal(FSlateRoundedBoxBrush(Burgundy, 12.f,
        DangerText.CopyWithNewOpacity(0.42f), 1.f));
    Style.SetHovered(FSlateRoundedBoxBrush(Color(TEXT("861C06")), 12.f, DangerText, 1.5f));
    Style.SetPressed(FSlateRoundedBoxBrush(Color(TEXT("3E0500")), 12.f, DangerText.CopyWithNewOpacity(0.8f), 1.f));
    Style.SetDisabled(FSlateRoundedBoxBrush(GlassSheet, 12.f, Outline, 1.f));
    Style.SetNormalForeground(FSlateColor(Ivory));
    Style.SetHoveredForeground(FSlateColor(Ivory));
    Style.SetPressedForeground(FSlateColor(Ivory));
    Style.SetDisabledForeground(FSlateColor(FLinearColor::White));
    Style.SetNormalPadding(FMargin(12.f, 12.f));
    Style.SetPressedPadding(FMargin(12.f, 13.f, 12.f, 11.f));
    Widget->SetStyle(Style);
    Widget->SetBackgroundColor(FLinearColor::White);
}

inline UFont* SansFont(const FSlateFontInfo& Base, bool bHeading)
{
    static TStrongObjectPtr<UFont> BodyFont;
    static TStrongObjectPtr<UFont> HeadingFont;
    TStrongObjectPtr<UFont>& Result = bHeading ? HeadingFont : BodyFont;
    if (!Result.IsValid())
    {
        const TCHAR* Path = bHeading
            ? TEXT("/Game/UI/V2/Fonts/Stitch/FF_Stitch_Heading.FF_Stitch_Heading")
            : TEXT("/Game/UI/V2/Fonts/Stitch/FF_Stitch_Body.FF_Stitch_Body");
        if (UFontFace* Face = LoadObject<UFontFace>(nullptr, Path, nullptr, LOAD_NoWarn))
        {
            Result.Reset(NewObject<UFont>(GetTransientPackage()));
            Result->FontCacheType = EFontCacheType::Runtime;
            FCompositeFont& Composite = Result->GetMutableInternalCompositeFont();
            if (const FCompositeFont* Existing = Base.GetCompositeFont()) Composite = *Existing;
            Composite.DefaultTypeface.Fonts.Reset();
            FTypefaceEntry Entry(bHeading ? TEXT("Bold") : TEXT("Regular"));
            Entry.Font = FFontData(Face);
            Composite.DefaultTypeface.Fonts.Add(Entry);
            // Both OFL sans faces include Azerbaijani Ə/ə and Turkish glyphs.
            // Do not keep the former serif-only schwa override over these faces.
            Composite.SubTypefaces.Reset();
        }
    }
    return Result.Get();
}

inline void Text(UTextBlock* Widget, int32 Size, const FLinearColor& Color = Ivory)
{
    FSlateFontInfo Font = Widget->GetFont();
    if (UFont* Body = SansFont(Font, false)) Font.FontObject = Body;
    else
    {
        // Preserve readable Azerbaijani glyphs if an older installation has not
        // received the Stitch font assets yet. Packaged builds cook UI/V2.
        static TStrongObjectPtr<UFont> LanguageFont;
        if (!LanguageFont.IsValid())
        if (UFontFace* Face = LoadObject<UFontFace>(nullptr, TEXT("/Game/UI/V2/Fonts/FF_V2_Brand.FF_V2_Brand")))
        {
            LanguageFont.Reset(NewObject<UFont>(GetTransientPackage()));
            LanguageFont->FontCacheType = EFontCacheType::Runtime;
            FCompositeFont& Composite = LanguageFont->GetMutableInternalCompositeFont();
            if (const FCompositeFont* Existing = Font.GetCompositeFont()) Composite = *Existing;
            FCompositeSubFont& Azerbaijani = Composite.SubTypefaces.AddDefaulted_GetRef();
            Azerbaijani.CharacterRanges.Add(FInt32Range(0x018F,0x0190));
            Azerbaijani.CharacterRanges.Add(FInt32Range(0x0259,0x025A));
            FTypefaceEntry Glyphs(TEXT("Regular")); Glyphs.Font = FFontData(Face);
            Azerbaijani.Typeface.Fonts.Add(Glyphs);
        }
        if (LanguageFont.IsValid()) Font.FontObject = LanguageFont.Get();
    }
    Font.Size = Size;
    Font.TypefaceFontName = TEXT("Regular");
    Widget->SetFont(Font);
    Widget->SetColorAndOpacity(FSlateColor(Color));
}

inline void BrandText(UTextBlock* Widget, int32 Size)
{
    Text(Widget, Size, AntiqueGold);
    if (UFont* Heading = SansFont(Widget->GetFont(), true))
        Widget->SetFont(FSlateFontInfo(Heading, Size, TEXT("Bold")));
}

inline void Input(UEditableTextBox* Widget)
{
    FEditableTextBoxStyle Style = Widget->GetWidgetStyle();
    Style.SetBackgroundImageNormal(FSlateRoundedBoxBrush(SurfaceLow, 10.f, Outline, 1.f));
    Style.SetBackgroundImageHovered(FSlateRoundedBoxBrush(Walnut, 10.f, GoldContainer, 1.f));
    Style.SetBackgroundImageFocused(FSlateRoundedBoxBrush(Walnut, 10.f, AntiqueGold, 1.5f));
    Style.SetBackgroundImageReadOnly(FSlateRoundedBoxBrush(Charcoal, 10.f, Outline, 1.f));
    Style.SetForegroundColor(FSlateColor(Ivory)).SetFocusedForegroundColor(FSlateColor(Ivory));
    Style.TextStyle.SetColorAndOpacity(FSlateColor(Ivory));
    Style.SetPadding(FMargin(16.f, 12.f));
    Widget->SetWidgetStyle(Style);
}

inline void ScrollContent(UScrollBox* Scroll)
{
    Scroll->SetClipping(EWidgetClipping::ClipToBounds);
    Scroll->SetAllowOverscroll(false);
    Scroll->SetScrollBarVisibility(ESlateVisibility::Visible);
    Scroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll);
    Scroll->SetNavigationDestination(EDescendantScrollDestination::IntoView);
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
