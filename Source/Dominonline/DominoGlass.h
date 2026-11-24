#pragma once

#include "CoreMinimal.h"
#include "Components/Border.h"
#include "Components/Widget.h"
#include "DominoGlass.generated.h"

class SDominoGlassSurface;
class SDominoAmbientGlow;
class SDominoGlassShine;

/**
 * Glass looks for UI redesign pass 2 ("Şüşə çayxana").
 * Panel: standard translucent sheet. Strong: denser, for text-heavy panels, modals and the HUD.
 * Raised: buttons, chips and selected cards. Hero: the gold primary call to action.
 * Pill: fully rounded, for header bars and counters.
 */
UENUM()
enum class EDominoGlassKind : uint8 { Panel, Strong, Raised, Hero, Pill };

/** Paint recipe shared by the UMG border and any Slate code that wants the same look. */
struct DOMINONLINE_API FDominoGlassLook
{
    FLinearColor Fill = FLinearColor::Transparent;
    FLinearColor Rim = FLinearColor::Transparent;
    float Radius = 18.f;
    float RimWidth = 1.f;
    bool bShadow = true;
    bool bSheen = true;
    bool bGoldRamp = false;

    static FDominoGlassLook For(EDominoGlassKind Kind);
};

/**
 * A UBorder that paints glass behind its content: soft layered shadow, translucent fill,
 * a faint sheen on the upper half, a light rim and a 1 px top highlight. Everything is
 * drawn with rounded boxes (no MakeGradient, which renders flat or white under ES3.1).
 * Use it exactly like a UBorder; SetBrush is ignored in favour of the glass look.
 */
UCLASS()
class DOMINONLINE_API UDominoGlassBorder : public UBorder
{
    GENERATED_BODY()
public:
    UDominoGlassBorder(const FObjectInitializer& Initializer);

    void SetGlassKind(EDominoGlassKind InKind);
    EDominoGlassKind GetGlassKind() const { return Kind; }
    /** Overrides the rim, e.g. mint for a selected card or gold for a victory panel. Alpha 0 restores the default. */
    void SetAccentRim(const FLinearColor& InRim, float InWidth = 1.5f);
    void SetCornerRadius(float InRadius);
    /** Replaces the fill colour (keeps sheen, rim and shadow); alpha 0 restores the default. */
    void SetFillOverride(const FLinearColor& InFill);

    const FDominoGlassLook& GetLookForTest() const { return Look; }

    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void SynchronizeProperties() override;
private:
    void RefreshLook();
    EDominoGlassKind Kind = EDominoGlassKind::Panel;
    FLinearColor AccentRim = FLinearColor::Transparent;
    float AccentWidth = 1.5f;
    float RadiusOverride = -1.f;
    FLinearColor FillOverride = FLinearColor::Transparent;
    FDominoGlassLook Look;
    TSharedPtr<SDominoGlassSurface> Surface;
};

/**
 * Slow drifting light behind the menus: two soft gold/mint glows built from concentric
 * low-alpha circles (about a dozen draw elements). Stops repainting while hidden.
 */
UCLASS()
class DOMINONLINE_API UDominoAmbientGlow : public UWidget
{
    GENERATED_BODY()
public:
    UDominoAmbientGlow(const FObjectInitializer& Initializer);
    /** 0 disables the drift (reduce-motion) but keeps the static glow. */
    void SetSpeed(float InSpeed);
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    float Speed = 1.f;
    TSharedPtr<SDominoAmbientGlow> Slate;
};

/** A light band that sweeps across its parent every few seconds (place it over the hero button). */
UCLASS()
class DOMINONLINE_API UDominoGlassShine : public UWidget
{
    GENERATED_BODY()
public:
    UDominoGlassShine(const FObjectInitializer& Initializer);
    void SetInterval(float InSeconds) { Interval = FMath::Max(1.f, InSeconds); }
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    float Interval = 7.5f;
    TSharedPtr<SDominoGlassShine> Slate;
};
