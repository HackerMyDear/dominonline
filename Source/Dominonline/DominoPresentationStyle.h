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
#include "UObject/UObjectGlobals.h"
#include "UObject/Package.h"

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

// UI redesign 2026-11-23 ("Gecə çayxanası"): role tokens. Surfaces are dark and
// nearly opaque so the lit 3D cafe frames the UI instead of being washed out by it.
// Gold is reserved for the primary action, coins, victory and the active turn.
inline const FLinearColor BgDeep = Color(TEXT("120C08"));
inline const FLinearColor Surface = Color(TEXT("1D2A23"));
inline const FLinearColor SurfaceRaised = Color(TEXT("26372E"));
inline const FLinearColor SurfacePressed = Color(TEXT("15201B"));
inline const FLinearColor Felt = Color(TEXT("0F3A27"));
inline const FLinearColor Hairline = FLinearColor(1.f, 1.f, 1.f, 0.10f);
inline const FLinearColor HairlineStrong = FLinearColor(1.f, 1.f, 1.f, 0.18f);
inline const FLinearColor Gold = Color(TEXT("F2C14E"));
inline const FLinearColor GoldDeep = Color(TEXT("C99524"));
inline const FLinearColor GoldGlow = Color(TEXT("FFE79E"));
inline const FLinearColor TeamAColor = Gold;
inline const FLinearColor TeamBColor = Color(TEXT("4FB3A3"));
inline const FLinearColor Danger = Color(TEXT("C8452D"));
inline const FLinearColor TextMain = Color(TEXT("F7EBDD"));
inline const FLinearColor TextDim = Color(TEXT("B9A994"));
inline const FLinearColor TextOff = Color(TEXT("7D6F60"));

// Type scale. Landscape is the 1280x720 table/menu canvas, portrait the 720-wide canvas.
enum class ETypeRole : uint8 { Display, H1, H2, Button, Body, Caption };
inline int32 TypeSize(ETypeRole Role, bool bPortrait = false)
{
    switch (Role)
    {
    case ETypeRole::Display: return 64;
    case ETypeRole::H1: return bPortrait ? 40 : 32;
    case ETypeRole::H2: return bPortrait ? 30 : 22;
    case ETypeRole::Button: return bPortrait ? 28 : 20;
    case ETypeRole::Body: return bPortrait ? 24 : 16;
    default: return bPortrait ? 20 : 13;
    }
}
inline constexpr float Space8 = 8.f, Space12 = 12.f, Space16 = 16.f, Space24 = 24.f, Space32 = 32.f, Space48 = 48.f;
inline constexpr float RadiusButton = 12.f, RadiusCard = 16.f, RadiusModal = 20.f, RadiusChip = 999.f;
inline constexpr float LandscapeTouch = 56.f;

// Master 10.8: one compositing palette for every front-end surface.
inline const FLinearColor MenuTint(0.02f, 0.01f, 0.01f, 0.35f);
inline const FLinearColor GlassSheet = Surface.CopyWithNewOpacity(0.94f);
inline const FLinearColor GlassRim = Hairline;
inline void GlassPanel(UBorder* Border, bool bInset = false)
{
    Border->SetBrush(FSlateRoundedBoxBrush(bInset ? FLinearColor::Transparent : GlassSheet, RadiusCard, Hairline, 1.f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(20.f, 16.f));
}

inline UBackgroundBlur* FrostedGlass(UWidgetTree* Tree, FName Name)
{
    auto* Blur = Tree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass(), Name);
    Blur->SetBlurStrength(9.f);
    Blur->SetCornerRadius(FVector4(18.f, 18.f, 18.f, 18.f));
    Blur->SetLowQualityFallbackBrush(FSlateRoundedBoxBrush(Surface.CopyWithNewOpacity(.90f), 18.f));
    Blur->SetVisibility(ESlateVisibility::Collapsed);
    return Blur;
}

inline void FrostedPanel(UBorder* Border)
{
    Border->SetBrush(FSlateRoundedBoxBrush(Surface.CopyWithNewOpacity(.90f), RadiusModal, Hairline, 1.f));
    Border->SetBrushColor(FLinearColor::White);
}

// Gameplay HUD glass: the menu's emerald sheet, denser so text stays readable over the lit table.
inline const FLinearColor HudSheet = Surface.CopyWithNewOpacity(0.90f);
inline void HudPanel(UBorder* Border)
{
    Border->SetBrush(FSlateRoundedBoxBrush(HudSheet, RadiusCard, Hairline, 1.f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(16.f, 12.f));
}

inline void Panel(UBorder* Border, const FLinearColor& Color = Ink)
{
    Border->SetBrush(FSlateRoundedBoxBrush(Color, RadiusButton, Hairline, 1.f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(16.f, 12.f));
}

inline void RewardCard(UBorder* Border)
{
    Border->SetBrush(FSlateRoundedBoxBrush(Felt, RadiusCard, Gold.CopyWithNewOpacity(0.35f), 1.f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(20.f, 16.f));
}

inline void Button(UButton* Widget, bool bPrimary = false)
{
    FButtonStyle Style;
    // Primary: a solid gold face with a bright upper rim reads as the one action to take.
    Style.SetNormal(FSlateRoundedBoxBrush(bPrimary ? Gold : SurfaceRaised.CopyWithNewOpacity(.96f), RadiusButton,
        bPrimary ? GoldGlow.CopyWithNewOpacity(.85f) : Hairline, bPrimary ? 1.5f : 1.f));
    Style.SetHovered(FSlateRoundedBoxBrush(bPrimary ? GoldGlow : Color(TEXT("31463B")),
        RadiusButton, bPrimary ? GoldGlow : HairlineStrong, 1.5f));
    Style.SetPressed(FSlateRoundedBoxBrush(bPrimary ? GoldDeep : SurfacePressed,
        RadiusButton, bPrimary ? GoldDeep : Hairline, 1.f));
    Style.SetDisabled(FSlateRoundedBoxBrush(Surface.CopyWithNewOpacity(.80f), RadiusButton, Hairline, 1.f));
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
        // Over the live cafe the card stays slightly translucent; the accent is a quiet rim, not a fill.
        Style.SetNormal(FSlateRoundedBoxBrush(SurfaceRaised.CopyWithNewOpacity(.78f), RadiusCard, Accent.CopyWithNewOpacity(.28f), 1.f));
        Style.SetHovered(FSlateRoundedBoxBrush(Color(TEXT("31463B"), .90f), RadiusCard, Accent.CopyWithNewOpacity(.70f), 1.5f));
        Style.SetPressed(FSlateRoundedBoxBrush(SurfacePressed.CopyWithNewOpacity(.96f), RadiusCard, Accent.CopyWithNewOpacity(.60f), 1.f));
    }
    Style.SetNormalPadding(FMargin(14.f, 8.f, 14.f, 11.f));
    Style.SetPressedPadding(FMargin(14.f, 11.f, 14.f, 8.f));
    Widget->SetStyle(Style);
}

inline void DestructiveButton(UButton* Widget)
{
    FButtonStyle Style;
    Style.SetNormal(FSlateRoundedBoxBrush(Color(TEXT("5A1A10")), RadiusButton,
        Danger.CopyWithNewOpacity(0.70f), 1.f));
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
