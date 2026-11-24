#include "DominoGlass.h"

#include "DominoPresentationStyle.h"
#include "DominoUiMotion.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "HAL/IConsoleManager.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"

namespace
{
#if PLATFORM_ANDROID || PLATFORM_IOS
constexpr int32 DefaultGlassBlur = 0;
#else
constexpr int32 DefaultGlassBlur = 1;
#endif
TAutoConsoleVariable<int32> CVarUiGlassBlur(TEXT("dom.UiGlassBlur"), DefaultGlassBlur,
    TEXT("1 lets one modal per screen use a real BackgroundBlur behind its glass. 0 uses the tinted glass fallback (default on phones)."));

/** Rounded box drawn with its own colour; Slate rounded brushes need Brush.GetTint(Style) or they render white. */
void Box(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, FVector2f Size, FVector2f Offset,
    const FSlateBrush& Brush, const FWidgetStyle& Style)
{
    FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Offset)), &Brush,
        ESlateDrawEffect::None, Brush.GetTint(Style));
}
}

bool DominoPresentationStyle::IsGlassBlurEnabled()
{
    return CVarUiGlassBlur.GetValueOnGameThread() != 0;
}

FDominoGlassLook FDominoGlassLook::For(EDominoGlassKind Kind)
{
    using namespace DominoPresentationStyle;
    FDominoGlassLook Look;
    Look.Rim = Hairline;
    switch (Kind)
    {
    case EDominoGlassKind::Strong: Look.Fill = GlassFillStrong; Look.Radius = RadiusModal; break;
    case EDominoGlassKind::Raised: Look.Fill = GlassRaised; Look.Radius = RadiusButton; break;
    case EDominoGlassKind::Hero:
        Look.Fill = Gold; Look.Rim = GoldGlow.CopyWithNewOpacity(.85f); Look.Radius = RadiusCard;
        Look.RimWidth = 1.5f; Look.bGoldRamp = true; break;
    case EDominoGlassKind::Pill: Look.Fill = GlassFill; Look.Radius = RadiusChip; Look.bShadow = false; break;
    default: Look.Fill = GlassFill; Look.Radius = RadiusCard; break;
    }
    return Look;
}

class SDominoGlassSurface final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoGlassSurface) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) { SetCanTick(false); }
    void SetLook(const FDominoGlassLook& InLook) { Look = InLook; Invalidate(EInvalidateWidgetReason::Paint); }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        const FVector2f S = FVector2f(G.GetLocalSize());
        if (S.X <= 1.f || S.Y <= 1.f) return Layer;
        const float R = FMath::Min(Look.Radius, FMath::Min(S.X, S.Y) * .5f);
        int32 L = Layer;
        // Each piece gets its own layer: draw order within one layer is not guaranteed.
        if (Look.bShadow)
        {
            static const float Offsets[] = { 10.f, 5.f, 2.f };
            static const float Grow[] = { 4.f, 2.f, 0.f };
            static const float Alpha[] = { .06f, .14f, .24f };
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const FSlateRoundedBoxBrush Shade(DominoPresentationStyle::GlassShadow.CopyWithNewOpacity(Alpha[Index]), R + Grow[Index]);
                Box(Out, L++, G, S + FVector2f(Grow[Index] * 2.f), FVector2f(-Grow[Index], Offsets[Index] - Grow[Index]), Shade, Style);
            }
        }
        if (Look.bGoldRamp)
        {
            // Gold ribbon: rounded caps plus thin bands, the ES3.1-safe gradient used by DominoStitchBackdrop.
            const FLinearColor Top = DominoPresentationStyle::Color(TEXT("F6C95C"));
            const FLinearColor Bottom = DominoPresentationStyle::Color(TEXT("D9A136"));
            const FSlateRoundedBoxBrush BottomCap(Bottom, R);
            Box(Out, L++, G, S, FVector2f::ZeroVector, BottomCap, Style);
            const FSlateRoundedBoxBrush TopCap(Top, R);
            Box(Out, L++, G, FVector2f(S.X, 2.f * R), FVector2f::ZeroVector, TopCap, Style);
            const float Ramp = S.Y - 2.f * R;
            if (Ramp > 0.f)
            {
                constexpr int32 Bands = 24;
                const float Step = Ramp / Bands;
                for (int32 Index = 0; Index < Bands; ++Index)
                {
                    const FSlateColorBrush Band(FMath::Lerp(Top, Bottom, (Index + .5f) / Bands));
                    Box(Out, L, G, FVector2f(S.X, Step + 1.f), FVector2f(0.f, R + Index * Step), Band, Style);
                }
                ++L;
            }
        }
        else
        {
            const FSlateRoundedBoxBrush Fill(Look.Fill, R);
            Box(Out, L++, G, S, FVector2f::ZeroVector, Fill, Style);
        }
        if (Look.bSheen)
        {
            // Stepped sheen (14% / 26% / 38% of the height, fading out) instead of one hard band,
            // so no horizontal line cuts through single-line buttons. Only the top corners are rounded.
            static const float Heights[] = { .38f, .26f, .14f };
            static const float Alphas[] = { .008f, .022f, .045f };
            const float Boost = Look.bGoldRamp ? 4.f : 1.f;
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const float SheenHeight = FMath::Max(S.Y * Heights[Index], FMath::Min(R, S.Y * .5f));
                const FSlateRoundedBoxBrush Sheen(DominoPresentationStyle::GlassSheen.CopyWithNewOpacity(Alphas[Index] * Boost),
                    FVector4(R, R, 0.f, 0.f));
                Box(Out, L++, G, FVector2f(S.X, SheenHeight), FVector2f::ZeroVector, Sheen, Style);
            }
        }
        {
            FSlateRoundedBoxBrush Rim(FLinearColor::Transparent, R, Look.Rim, Look.RimWidth);
            Rim.OutlineSettings.bUseBrushTransparency = false;
            const FLinearColor Tint = Style.GetColorAndOpacityTint();
            Rim.OutlineSettings.Color = FSlateColor(Look.Rim * Tint);
            FSlateDrawElement::MakeBox(Out, L++, G.ToPaintGeometry(), &Rim, ESlateDrawEffect::None, FLinearColor::Transparent);
        }
        if (S.X > R * 2.f + 4.f)
        {
            // Top light: a 1 px line that stops short of the corners, like light caught on a glass edge.
            const FSlateColorBrush Line(DominoPresentationStyle::GlassHighlight * (Look.bGoldRamp ? 1.6f : 1.f));
            Box(Out, L++, G, FVector2f(S.X - R * 1.6f, 1.f), FVector2f(R * .8f, 1.f), Line, Style);
        }
        return L;
    }
private:
    FDominoGlassLook Look;
};

UDominoGlassBorder::UDominoGlassBorder(const FObjectInitializer& Initializer) : Super(Initializer)
{
    SetBrush(FSlateNoResource());
    SetBrushColor(FLinearColor::White);
    SetPadding(FMargin(DominoPresentationStyle::Space16, DominoPresentationStyle::Space12));
    RefreshLook();
}

void UDominoGlassBorder::RefreshLook()
{
    Look = FDominoGlassLook::For(Kind);
    if (RadiusOverride >= 0.f) Look.Radius = RadiusOverride;
    if (FillOverride.A > 0.f) Look.Fill = FillOverride;
    if (AccentRim.A > 0.f) { Look.Rim = AccentRim; Look.RimWidth = AccentWidth; }
    if (Surface.IsValid()) Surface->SetLook(Look);
}

void UDominoGlassBorder::SetGlassKind(EDominoGlassKind InKind) { Kind = InKind; RefreshLook(); }
void UDominoGlassBorder::SetAccentRim(const FLinearColor& InRim, float InWidth) { AccentRim = InRim; AccentWidth = InWidth; RefreshLook(); }
void UDominoGlassBorder::SetCornerRadius(float InRadius) { RadiusOverride = InRadius; RefreshLook(); }
void UDominoGlassBorder::SetFillOverride(const FLinearColor& InFill) { FillOverride = InFill; RefreshLook(); }

TSharedRef<SWidget> UDominoGlassBorder::RebuildWidget()
{
    TSharedRef<SWidget> Content = Super::RebuildWidget();
    return SNew(SOverlay)
        + SOverlay::Slot()[SAssignNew(Surface, SDominoGlassSurface).Visibility(EVisibility::HitTestInvisible)]
        + SOverlay::Slot()[Content];
}

void UDominoGlassBorder::SynchronizeProperties()
{
    Super::SynchronizeProperties();
    if (MyBorder.IsValid()) MyBorder->SetBorderImage(FCoreStyle::Get().GetBrush("NoBorder"));
    if (Surface.IsValid()) Surface->SetLook(Look);
}

void UDominoGlassBorder::ReleaseSlateResources(bool bReleaseChildren)
{
    Super::ReleaseSlateResources(bReleaseChildren);
    Surface.Reset();
}

// ---------------------------------------------------------------------------
// Ambient glow
// ---------------------------------------------------------------------------

class SDominoAmbientGlow final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoAmbientGlow) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&)
    {
        RegisterActiveTimer(1.f / 15.f, FWidgetActiveTimerDelegate::CreateSP(this, &SDominoAmbientGlow::Advance));
    }
    float Speed = 1.f;
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        const FVector2f S = FVector2f(G.GetLocalSize());
        const float Base = FMath::Max(S.X, S.Y);
        struct FOrb { FVector2f Center; float Radius; FLinearColor Tint; };
        const FOrb Orbs[] = {
            { FVector2f(S.X * (.22f + .06f * FMath::Sin(Time * .21f)), S.Y * (.30f + .05f * FMath::Cos(Time * .17f))),
              Base * .34f, DominoPresentationStyle::Gold },
            { FVector2f(S.X * (.80f + .05f * FMath::Cos(Time * .15f)), S.Y * (.74f + .06f * FMath::Sin(Time * .19f))),
              Base * .30f, DominoPresentationStyle::Color(TEXT("E08A3C")) },
        };
        int32 L = Layer;
        for (const FOrb& Orb : Orbs)
        {
            // Concentric low-alpha discs read as a soft radial glow without textures or gradients.
            constexpr int32 Rings = 6;
            for (int32 Index = 0; Index < Rings; ++Index)
            {
                const float Radius = Orb.Radius * (1.f - Index / float(Rings + 1));
                const FSlateRoundedBoxBrush Disc(Orb.Tint.CopyWithNewOpacity(.008f), Radius);
                Box(Out, L, G, FVector2f(Radius * 2.f), Orb.Center - FVector2f(Radius), Disc, Style);
            }
            ++L;
        }
        return L;
    }
private:
    EActiveTimerReturnType Advance(double, float DeltaTime)
    {
        if (Speed > 0.f && !DominoUiMotion::IsReducedMotion())
        {
            Time += DeltaTime * Speed;
            Invalidate(EInvalidateWidgetReason::Paint);
        }
        return EActiveTimerReturnType::Continue;
    }
    float Time = 0.f;
};

UDominoAmbientGlow::UDominoAmbientGlow(const FObjectInitializer& Initializer) : Super(Initializer)
{
    SetVisibility(ESlateVisibility::HitTestInvisible);
}
void UDominoAmbientGlow::SetSpeed(float InSpeed) { Speed = InSpeed; if (Slate.IsValid()) Slate->Speed = Speed; }
TSharedRef<SWidget> UDominoAmbientGlow::RebuildWidget()
{
    Slate = SNew(SDominoAmbientGlow);
    Slate->Speed = Speed;
    return Slate.ToSharedRef();
}
void UDominoAmbientGlow::ReleaseSlateResources(bool bReleaseChildren) { Super::ReleaseSlateResources(bReleaseChildren); Slate.Reset(); }

// ---------------------------------------------------------------------------
// Shine sweep
// ---------------------------------------------------------------------------

class SDominoGlassShine final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoGlassShine) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&)
    {
        RegisterActiveTimer(1.f / 30.f, FWidgetActiveTimerDelegate::CreateSP(this, &SDominoGlassShine::Advance));
    }
    float Interval = 7.5f;
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect& Culling, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        constexpr float Sweep = .55f;
        const float Phase = FMath::Fmod(Time, Interval);
        if (Phase > Sweep) return Layer;
        const FVector2f S = FVector2f(G.GetLocalSize());
        const float T = Phase / Sweep;
        const float BandWidth = FMath::Max(24.f, S.X * .12f);
        const float X = FMath::Lerp(-BandWidth * 2.f, S.X + BandWidth, T);
        Out.PushClip(FSlateClippingZone(G));
        static const float Widths[] = { 1.f, .55f, .2f };
        static const float Alphas[] = { .06f, .08f, .10f };
        for (int32 Index = 0; Index < 3; ++Index)
        {
            const float W = BandWidth * Widths[Index];
            const FSlateColorBrush Band(FLinearColor(1.f, 1.f, 1.f, Alphas[Index]));
            const FSlateRenderTransform Skew(FShear2D(-.35f, 0.f));
            FSlateDrawElement::MakeBox(Out, Layer + Index,
                G.ToPaintGeometry(FVector2f(W, S.Y), FSlateLayoutTransform(FVector2f(X + (BandWidth - W) * .5f, 0.f)), Skew, FVector2f(.5f, .5f)),
                &Band, ESlateDrawEffect::None, Band.GetTint(Style));
        }
        Out.PopClip();
        return Layer + 3;
    }
private:
    EActiveTimerReturnType Advance(double, float DeltaTime)
    {
        if (DominoUiMotion::IsReducedMotion()) return EActiveTimerReturnType::Continue;
        const float Before = FMath::Fmod(Time, Interval);
        Time += DeltaTime;
        const float After = FMath::Fmod(Time, Interval);
        if (Before < .6f || After < .6f) Invalidate(EInvalidateWidgetReason::Paint);
        return EActiveTimerReturnType::Continue;
    }
    float Time = 1.5f;
};

UDominoGlassShine::UDominoGlassShine(const FObjectInitializer& Initializer) : Super(Initializer)
{
    SetVisibility(ESlateVisibility::HitTestInvisible);
}
TSharedRef<SWidget> UDominoGlassShine::RebuildWidget()
{
    Slate = SNew(SDominoGlassShine);
    Slate->Interval = Interval;
    return Slate.ToSharedRef();
}
void UDominoGlassShine::ReleaseSlateResources(bool bReleaseChildren) { Super::ReleaseSlateResources(bReleaseChildren); Slate.Reset(); }
