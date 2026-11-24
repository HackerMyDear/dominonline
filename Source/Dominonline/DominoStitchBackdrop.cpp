#include "DominoStitchBackdrop.h"
#include "DominoPresentationStyle.h"
#include "Rendering/DrawElements.h"
#include "Brushes/SlateColorBrush.h"
#include "Widgets/SLeafWidget.h"

class SDominoStitchBackdrop final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoStitchBackdrop) : _Gold(false) {} SLATE_ARGUMENT(bool, Gold) SLATE_END_ARGS()
    void Construct(const FArguments& Args) { bGold = Args._Gold; }
    bool bGold = false;
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(720, 1280); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        const FVector2D S = G.GetLocalSize();
        const FLinearColor Tint = Style.GetColorAndOpacityTint();
        if (bGold)
        {
            // MakeGradient renders flat or white under ES3.1, so the amber ramp is
            // built from thin solid bands between rounded top and bottom caps.
            // Each piece gets its own layer: draw order within one layer is not guaranteed.
            const float R = FMath::Min(12.f, S.Y * .5f);
            const FLinearColor Top = DominoPresentationStyle::Color(TEXT("F6C95C")) * Tint;
            const FLinearColor Bottom = DominoPresentationStyle::Color(TEXT("D9A136")) * Tint;
            const FSlateRoundedBoxBrush CapBrush(FLinearColor::White, R);
            FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(), &CapBrush, ESlateDrawEffect::None, Bottom);
            FSlateDrawElement::MakeBox(Out, Layer+1, G.ToPaintGeometry(FVector2f(S.X, 2.f * R), FSlateLayoutTransform()),
                &CapBrush, ESlateDrawEffect::None, Top);
            const float RampHeight = S.Y - 2.f * R;
            if (RampHeight > 0.f)
            {
                const FSlateColorBrush Band(FLinearColor::White);
                constexpr int32 Bands = 32;
                const float Step = RampHeight / Bands;
                for (int32 Index = 0; Index < Bands; ++Index)
                {
                    const FLinearColor Shade = FMath::Lerp(Top, Bottom, (Index + .5f) / Bands);
                    // Overlap by one unit so no seam shows between bands.
                    FSlateDrawElement::MakeBox(Out, Layer+2,
                        G.ToPaintGeometry(FVector2f(S.X, Step + 1.f), FSlateLayoutTransform(FVector2f(0.f, R + Index * Step))),
                        &Band, ESlateDrawEffect::None, Shade);
                }
            }
            FSlateRoundedBoxBrush Bevel(FLinearColor::Transparent,12.f,FLinearColor(1.f,.86f,.48f,.70f) * Tint,1.5f);
            Bevel.OutlineSettings.bUseBrushTransparency = false;
            FSlateDrawElement::MakeBox(Out, Layer+3, G.ToPaintGeometry(), &Bevel, ESlateDrawEffect::None, FLinearColor::Transparent);
            return Layer+3;
        }
        // Pass 2 scrim: the lit windows sit high in the cafe, so the shade falls from the top
        // (30%) and only lightly rises from the bottom (18%). Built from solid bands because
        // MakeGradient renders flat or white under ES3.1.
        const FLinearColor Ink = DominoPresentationStyle::Color(TEXT("0B0E0C"));
        const FSlateColorBrush Band(FLinearColor::White);
        constexpr int32 Bands = 24;
        auto Ramp = [&](float Y0, float Height, float AlphaStart, float AlphaEnd)
        {
            const float Step = Height / Bands;
            for (int32 Index = 0; Index < Bands; ++Index)
            {
                const float Alpha = FMath::Lerp(AlphaStart, AlphaEnd, (Index + .5f) / Bands);
                FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2f(S.X, Step + 1.f),
                    FSlateLayoutTransform(FVector2f(0.f, Y0 + Index * Step))), &Band, ESlateDrawEffect::None,
                    Ink.CopyWithNewOpacity(Alpha) * Tint);
            }
        };
        Ramp(0.f, S.Y * .30f, .55f, 0.f);
        Ramp(S.Y * .82f, S.Y * .18f, 0.f, .20f);
        return Layer;
    }
};
TSharedRef<SWidget> UDominoStitchBackdrop::RebuildWidget() { return SNew(SDominoStitchBackdrop).Gold(bGoldGradient); }
