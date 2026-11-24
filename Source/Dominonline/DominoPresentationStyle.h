#pragma once

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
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
inline const FLinearColor Charcoal = Color(TEXT("0D110F"));
inline const FLinearColor Ink = Charcoal;
inline const FLinearColor Walnut = Color(TEXT("16231E"));
inline const FLinearColor SurfaceLow = Color(TEXT("101A16"));
inline const FLinearColor SurfaceHigh = Color(TEXT("1F3029"));
inline const FLinearColor SurfaceHighest = Color(TEXT("29403A"));
inline const FLinearColor AntiqueGold = Color(TEXT("F4C25A"));
inline const FLinearColor GoldContainer = Color(TEXT("C9952A"));
inline const FLinearColor OnGold = Color(TEXT("241700"));
inline const FLinearColor Emerald = Color(TEXT("0D3B26"));
inline const FLinearColor EmeraldHighlight = Color(TEXT("145337"));
inline const FLinearColor Secondary = Color(TEXT("52C7B4"));
inline const FLinearColor Ivory = Color(TEXT("FAF3E8"));
inline const FLinearColor Muted = Color(TEXT("CFC3B2"));
inline const FLinearColor Outline = Color(TEXT("FFF3DC"), 0.14f);
inline const FLinearColor TeaAmber = GoldContainer;
inline const FLinearColor AmberHighlight = AntiqueGold;
inline const FLinearColor Burgundy = Color(TEXT("640D00"));
inline const FLinearColor DangerText = Color(TEXT("FFB4AB"));
inline const FLinearColor InputInk = Color(TEXT("241A00"));
// Retained for the approved domino selected-face accent; UI uses AntiqueGold.
inline const FLinearColor Brass(0.79f, 0.48f, 0.12f, 1.f);
// Retained only by the approved hand-tile hover surround.
inline const FLinearColor Green(0.008f, 0.046f, 0.027f, 0.96f);

// UI redesign pass 2, 2026-11-24 ("Şüşə çayxana", glassmorphism): role tokens.
// Panels are smoky ink-green glass over the live 3D cafe: translucent fill, a faint
// sheen on the upper half, a light rim and a soft shadow. Gold stays reserved for the
// primary action, coins, victory and the active turn; mint marks selection and focus.
inline const FLinearColor BgDeep = Color(TEXT("0D110F"));
inline const FLinearColor Surface = Color(TEXT("13201B"));
inline const FLinearColor SurfaceRaised = Color(TEXT("1F3029"));
inline const FLinearColor SurfacePressed = Color(TEXT("0C1512"));
inline const FLinearColor Felt = Color(TEXT("0F3A27"));
// Rims and highlights are warm cream, not pure white, so the glass belongs to the lit tea house.
inline const FLinearColor Hairline = Color(TEXT("FFF3DC"), 0.14f);
inline const FLinearColor HairlineStrong = Color(TEXT("FFE8BA"), 0.32f);
inline const FLinearColor Gold = Color(TEXT("F4C25A"));
inline const FLinearColor GoldDeep = Color(TEXT("C9952A"));
inline const FLinearColor GoldGlow = Color(TEXT("FFE3A0"));
inline const FLinearColor Mint = Color(TEXT("52C7B4"));
inline const FLinearColor TeamAColor = Gold;
inline const FLinearColor TeamBColor = Mint;
inline const FLinearColor Danger = Color(TEXT("D2513A"));
inline const FLinearColor TextMain = Color(TEXT("FAF3E8"));
inline const FLinearColor TextDim = Color(TEXT("CFC3B2"));
inline const FLinearColor TextOff = Color(TEXT("9C9082"));
// "Ready" / success: separate from Mint, which is also the opposing team colour.
inline const FLinearColor Success = Color(TEXT("5EDB9C"));
inline const FLinearColor SuccessFill = Color(TEXT("143B2A"), 0.90f);

// Glass layers. Phones draw no real blur, so the alphas are high enough that TextMain
// stays >= 7:1 and TextDim >= 4.5:1 over the brightest lit window in the cafe (#F0B860);
// see Dominonline.UI.Glass.Contrast. The sheen, rim and shadow carry the glass look.
inline const FLinearColor GlassFill = Color(TEXT("0F1A16"), 0.76f);
inline const FLinearColor GlassFillStrong = Color(TEXT("0B1411"), 0.88f);
inline const FLinearColor GlassRaised = Color(TEXT("182822"), 0.80f);
inline const FLinearColor GlassHover = Color(TEXT("22362E"), 0.84f);
inline const FLinearColor GlassPressed = Color(TEXT("08100D"), 0.92f);
inline const FLinearColor GlassSheen = Color(TEXT("FFF5E0"), 0.045f);
inline const FLinearColor GlassHighlight = Color(TEXT("FFF5E0"), 0.24f);
inline const FLinearColor GlassShadow = Color(TEXT("080604"));
inline const FLinearColor ScrimInk = Color(TEXT("080C0A"), 0.62f);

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
    default: return bPortrait ? 20 : 14;
    }
}
inline constexpr float Space8 = 8.f, Space12 = 12.f, Space16 = 16.f, Space24 = 24.f, Space32 = 32.f, Space48 = 48.f;
inline constexpr float RadiusButton = 14.f, RadiusCard = 18.f, RadiusModal = 24.f, RadiusChip = 999.f;
inline constexpr float LandscapeTouch = 56.f;

/** A pill (half-height corners). A rounded box with RadiusChip (999) draws nothing, so pills use this. */
inline FSlateBrush PillBrush(const FLinearColor& Fill, const FLinearColor& Rim = FLinearColor::Transparent, float RimWidth = 0.f)
{
    FSlateRoundedBoxBrush Brush(Fill, 0.f, Rim, RimWidth);
    Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
    return Brush;
}

// Master 10.8: one compositing palette for every front-end surface.
// Pass 2: every legacy helper below now draws glass, so screens that still call them
// change look with the tokens. New code should prefer DominoUi::MakeGlass (sheen + shadow).
inline const FLinearColor MenuTint(0.f, 0.02f, 0.015f, 0.30f);
inline const FLinearColor GlassSheet = GlassFill;
inline const FLinearColor GlassRim = Hairline;

/** dom.UiGlassBlur: 1 lets at most one modal per screen use a real BackgroundBlur. Off by default on phones. */
DOMINONLINE_API bool IsGlassBlurEnabled();

inline void GlassPanel(UBorder* Border, bool bInset = false)
{
    Border->SetBrush(FSlateRoundedBoxBrush(bInset ? FLinearColor::Transparent : GlassFill, RadiusCard, Hairline, 1.f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(20.f, 16.f));
}

inline UBackgroundBlur* FrostedGlass(UWidgetTree* Tree, FName Name)
{
    auto* Blur = Tree->ConstructWidget<UBackgroundBlur>(UBackgroundBlur::StaticClass(), Name);
    Blur->SetBlurStrength(10.f);
    Blur->SetCornerRadius(FVector4(RadiusModal, RadiusModal, RadiusModal, RadiusModal));
    Blur->SetLowQualityFallbackBrush(FSlateRoundedBoxBrush(GlassFillStrong, RadiusModal));
    // Only shown by callers when IsGlassBlurEnabled(); the panel above it carries the glass fill.
    Blur->SetVisibility(ESlateVisibility::Collapsed);
    return Blur;
}

inline void FrostedPanel(UBorder* Border)
{
    Border->SetBrush(FSlateRoundedBoxBrush(GlassFillStrong, RadiusModal, Hairline, 1.f));
    Border->SetBrushColor(FLinearColor::White);
}

// Gameplay HUD glass: denser so text stays readable over the lit table.
inline const FLinearColor HudSheet = GlassFillStrong;
inline void HudPanel(UBorder* Border)
{
    Border->SetBrush(FSlateRoundedBoxBrush(HudSheet, RadiusCard, Hairline, 1.f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(16.f, 12.f));
}

inline void Panel(UBorder* Border, const FLinearColor& Fill = GlassFillStrong)
{
    // Legacy callers pass opaque walnut/charcoal fills; keep their hue but make them glass.
    const FLinearColor GlassTint = Fill.A > .9f ? Fill.CopyWithNewOpacity(.84f) : Fill;
    Border->SetBrush(FSlateRoundedBoxBrush(GlassTint, RadiusButton, Hairline, 1.f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(16.f, 12.f));
}

inline void RewardCard(UBorder* Border)
{
    Border->SetBrush(FSlateRoundedBoxBrush(Felt.CopyWithNewOpacity(.78f), RadiusCard, Gold.CopyWithNewOpacity(0.40f), 1.f));
    Border->SetBrushColor(FLinearColor::White);
    Border->SetPadding(FMargin(20.f, 16.f));
}

inline void Button(UButton* Widget, bool bPrimary = false)
{
    FButtonStyle Style;
    // Primary: a solid gold face with a bright rim reads as the one action to take.
    // Secondary: raised glass with a light rim that brightens on hover.
    Style.SetNormal(FSlateRoundedBoxBrush(bPrimary ? Gold : GlassRaised, RadiusButton,
        bPrimary ? GoldGlow.CopyWithNewOpacity(.85f) : Hairline, bPrimary ? 1.5f : 1.f));
    Style.SetHovered(FSlateRoundedBoxBrush(bPrimary ? GoldGlow : GlassHover,
        RadiusButton, bPrimary ? GoldGlow : HairlineStrong, 1.5f));
    Style.SetPressed(FSlateRoundedBoxBrush(bPrimary ? GoldDeep : GlassPressed,
        RadiusButton, bPrimary ? GoldDeep : Mint.CopyWithNewOpacity(.55f), 1.f));
    Style.SetDisabled(FSlateRoundedBoxBrush(GlassFill.CopyWithNewOpacity(.45f), RadiusButton, Hairline, 1.f));
    Style.SetNormalForeground(FSlateColor(bPrimary ? OnGold : TextMain));
    Style.SetHoveredForeground(FSlateColor(bPrimary ? OnGold : TextMain));
    Style.SetPressedForeground(FSlateColor(bPrimary ? OnGold : TextMain));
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
        // Over the live cafe the card is translucent glass; the accent is a quiet rim, not a fill.
        Style.SetNormal(FSlateRoundedBoxBrush(GlassFill, RadiusCard, FLinearColor(1.f, 1.f, 1.f, .14f), 1.f));
        Style.SetHovered(FSlateRoundedBoxBrush(GlassHover, RadiusCard, Accent.CopyWithNewOpacity(.70f), 1.5f));
        Style.SetPressed(FSlateRoundedBoxBrush(GlassPressed, RadiusCard, Accent.CopyWithNewOpacity(.60f), 1.f));
    }
    Style.SetNormalPadding(FMargin(14.f, 8.f, 14.f, 11.f));
    Style.SetPressedPadding(FMargin(14.f, 11.f, 14.f, 8.f));
    Widget->SetStyle(Style);
}

inline void DestructiveButton(UButton* Widget)
{
    FButtonStyle Style;
    Style.SetNormal(FSlateRoundedBoxBrush(Color(TEXT("5A1A10"), .82f), RadiusButton,
        Danger.CopyWithNewOpacity(0.70f), 1.f));
    Style.SetHovered(FSlateRoundedBoxBrush(Color(TEXT("861C06"), .90f), RadiusButton, DangerText, 1.5f));
    Style.SetPressed(FSlateRoundedBoxBrush(Color(TEXT("3E0500"), .92f), RadiusButton, DangerText.CopyWithNewOpacity(0.8f), 1.f));
    Style.SetDisabled(FSlateRoundedBoxBrush(GlassFill.CopyWithNewOpacity(.45f), RadiusButton, Hairline, 1.f));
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
    // Inset glass: darker than the panel it sits on, mint rim when focused.
    Style.SetBackgroundImageNormal(FSlateRoundedBoxBrush(Color(TEXT("0B1411"), .88f), 12.f, Color(TEXT("FFF3DC"), .18f), 1.f));
    Style.SetBackgroundImageHovered(FSlateRoundedBoxBrush(Color(TEXT("0B1411"), .90f), 12.f, HairlineStrong, 1.f));
    Style.SetBackgroundImageFocused(FSlateRoundedBoxBrush(Color(TEXT("0B1411"), .92f), 12.f, Mint.CopyWithNewOpacity(.85f), 1.5f));
    Style.SetBackgroundImageReadOnly(FSlateRoundedBoxBrush(BgDeep.CopyWithNewOpacity(.45f), 12.f, Hairline, 1.f));
    Style.SetForegroundColor(FSlateColor(TextMain)).SetFocusedForegroundColor(FSlateColor(TextMain));
    Style.TextStyle.SetColorAndOpacity(FSlateColor(TextMain));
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
