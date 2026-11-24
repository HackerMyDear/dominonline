#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "DominoUiMotion.generated.h"

class UButton;
class UTextBlock;
class UWidget;

/**
 * Code-driven UI motion for redesign pass 2. One core ticker tweens render opacity,
 * translation and scale only (never layout), so it is cheap on phones. Tweens hold weak
 * widget pointers and drop themselves when a widget dies. dom.UiReduceMotion 1 snaps
 * every tween to its end state.
 */
namespace DominoUiMotion
{
enum class EEase : uint8 { Linear, OutCubic, OutBack, InCubic, InOutSine };

struct FTween
{
    float Duration = .22f;
    float Delay = 0.f;
    EEase Ease = EEase::OutCubic;
    FVector2D FromOffset = FVector2D::ZeroVector, ToOffset = FVector2D::ZeroVector;
    FVector2D FromScale = FVector2D::UnitVector, ToScale = FVector2D::UnitVector;
    float FromOpacity = 1.f, ToOpacity = 1.f;
    /** Ping-pongs forever (Breathe). */
    bool bLoop = false;
    /** Collapses the widget when the tween ends (ExitPanel). */
    bool bCollapseAtEnd = false;
};

DOMINONLINE_API bool IsReducedMotion();
DOMINONLINE_API float Evaluate(EEase Ease, float Alpha);

/** Starts a tween; a running tween on the same widget is cancelled (no OnDone, no collapse). */
DOMINONLINE_API void Play(UWidget* Widget, const FTween& Tween, TFunction<void()> OnDone = nullptr);
/** Fade + rise + slight grow in, 220 ms. Makes the widget visible first if it was collapsed. */
DOMINONLINE_API void EnterPanel(UWidget* Widget, float Delay = 0.f, float Rise = 16.f);
/** Fade + sink out, 140 ms, then Collapsed. */
DOMINONLINE_API void ExitPanel(UWidget* Widget, TFunction<void()> OnDone = nullptr);
/** EnterPanel on each widget, Step seconds apart. */
DOMINONLINE_API void Stagger(const TArray<UWidget*>& Widgets, float Step = .025f, float FirstDelay = 0.f, float Rise = 12.f);
/** Press 0.96 / release 110 ms / hover 1.02 (desktop only). Safe to call more than once per button. */
DOMINONLINE_API void AttachPress(UButton* Button);
/** Very gentle endless scale pulse for the one primary call to action. */
DOMINONLINE_API void Breathe(UWidget* Widget, float Amplitude = .015f, float Period = 2.8f);
/** Counts a number up in a text block. Format must contain {0}. */
DOMINONLINE_API void CountUp(UTextBlock* Text, int32 From, int32 To, const FText& Format, float Duration = .6f);
/** Stops any tween on the widget; snaps to the end state when bSnapToEnd, otherwise resets the transform. */
DOMINONLINE_API void Stop(UWidget* Widget, bool bSnapToEnd = true);

DOMINONLINE_API bool IsAnimating(const UWidget* Widget);
DOMINONLINE_API int32 ActiveCountForTest();
/** Advances every tween deterministically (automation tests). */
DOMINONLINE_API void AdvanceForTest(float DeltaSeconds);
/** Automation runs snap tweens to their end state; a motion test sets this to see real tweens. */
DOMINONLINE_API void SetForceMotionForTest(bool bForce);
}

/** Bridges UButton's dynamic delegates to the press/hover tweens. Kept alive by the motion module. */
UCLASS()
class DOMINONLINE_API UDominoPressFeedback : public UObject
{
    GENERATED_BODY()
public:
    TWeakObjectPtr<UButton> Button;
    UFUNCTION() void HandlePressed();
    UFUNCTION() void HandleReleased();
    UFUNCTION() void HandleHovered();
    UFUNCTION() void HandleUnhovered();
};
