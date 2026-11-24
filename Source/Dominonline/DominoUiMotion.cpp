#include "DominoUiMotion.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Containers/Ticker.h"
#include "HAL/IConsoleManager.h"

namespace
{
TAutoConsoleVariable<int32> CVarUiReduceMotion(TEXT("dom.UiReduceMotion"), 0,
    TEXT("1 snaps every UI tween to its end state (no panel transitions, pulses or sweeps)."));

struct FActiveTween
{
    TWeakObjectPtr<UWidget> Widget;
    DominoUiMotion::FTween Spec;
    float Elapsed = 0.f;
    bool bForward = true;
    TFunction<void()> OnDone;
};

struct FActiveCount
{
    TWeakObjectPtr<UTextBlock> Text;
    int32 From = 0, To = 0;
    FText Format;
    float Duration = .6f, Elapsed = 0.f;
};

TArray<FActiveTween> GTweens;
TArray<FActiveCount> GCounts;
FTSTicker::FDelegateHandle GTicker;
TArray<TWeakObjectPtr<UDominoPressFeedback>> GPressFeedback;

void Apply(UWidget* Widget, const DominoUiMotion::FTween& Spec, float Alpha)
{
    const float A = Alpha;
    Widget->SetRenderOpacity(FMath::Lerp(Spec.FromOpacity, Spec.ToOpacity, FMath::Clamp(A, 0.f, 1.f)));
    Widget->SetRenderTranslation(FMath::Lerp(Spec.FromOffset, Spec.ToOffset, A));
    Widget->SetRenderScale(FMath::Lerp(Spec.FromScale, Spec.ToScale, A));
}

void Finish(FActiveTween& Tween)
{
    if (UWidget* Widget = Tween.Widget.Get())
    {
        Apply(Widget, Tween.Spec, 1.f);
        if (Tween.Spec.bCollapseAtEnd)
        {
            Widget->SetVisibility(ESlateVisibility::Collapsed);
            // Leave a collapsed widget in its resting pose so the next show starts clean.
            Widget->SetRenderOpacity(1.f); Widget->SetRenderTranslation(FVector2D::ZeroVector); Widget->SetRenderScale(FVector2D::UnitVector);
        }
    }
    if (Tween.OnDone) { TFunction<void()> Done = MoveTemp(Tween.OnDone); Done(); }
}

void SetCount(const FActiveCount& Count, int32 Value)
{
    if (UTextBlock* Text = Count.Text.Get()) Text->SetText(FText::Format(Count.Format, FText::AsNumber(Value)));
}

bool Tick(float DeltaSeconds);

void EnsureTicker()
{
    if (!GTicker.IsValid()) GTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Tick));
}

bool Step(float DeltaSeconds)
{
    const bool bInstant = DominoUiMotion::IsReducedMotion();
    for (int32 Index = 0; Index < GTweens.Num();)
    {
        FActiveTween& Tween = GTweens[Index];
        UWidget* Widget = Tween.Widget.Get();
        if (!Widget) { GTweens.RemoveAtSwap(Index); continue; }
        if (bInstant && Tween.Spec.bLoop)
        {
            Apply(Widget, Tween.Spec, 0.f);
            GTweens.RemoveAtSwap(Index);
            continue;
        }
        Tween.Elapsed += DeltaSeconds;
        const float Local = Tween.Elapsed - Tween.Spec.Delay;
        if (!bInstant && Local < 0.f) { ++Index; continue; }
        const float Linear = bInstant ? 1.f : FMath::Clamp(Local / FMath::Max(Tween.Spec.Duration, KINDA_SMALL_NUMBER), 0.f, 1.f);
        if (Tween.Spec.bLoop)
        {
            const float Alpha = DominoUiMotion::Evaluate(Tween.Spec.Ease, Linear);
            Apply(Widget, Tween.Spec, Tween.bForward ? Alpha : 1.f - Alpha);
            if (Linear >= 1.f) { Tween.bForward = !Tween.bForward; Tween.Elapsed = Tween.Spec.Delay; }
            ++Index;
            continue;
        }
        if (Linear >= 1.f)
        {
            FActiveTween Done = MoveTemp(Tween);
            GTweens.RemoveAtSwap(Index);
            Finish(Done);
            continue;
        }
        Apply(Widget, Tween.Spec, DominoUiMotion::Evaluate(Tween.Spec.Ease, Linear));
        ++Index;
    }
    for (int32 Index = 0; Index < GCounts.Num();)
    {
        FActiveCount& Count = GCounts[Index];
        if (!Count.Text.IsValid()) { GCounts.RemoveAtSwap(Index); continue; }
        Count.Elapsed += DeltaSeconds;
        const float Alpha = bInstant ? 1.f : FMath::Clamp(Count.Elapsed / FMath::Max(Count.Duration, KINDA_SMALL_NUMBER), 0.f, 1.f);
        SetCount(Count, FMath::RoundToInt(FMath::Lerp(float(Count.From), float(Count.To),
            DominoUiMotion::Evaluate(DominoUiMotion::EEase::OutCubic, Alpha))));
        if (Alpha >= 1.f) { GCounts.RemoveAtSwap(Index); continue; }
        ++Index;
    }
    return GTweens.Num() + GCounts.Num() > 0;
}

bool Tick(float DeltaSeconds)
{
    // Large hitches (loading a level) should not skip a transition entirely.
    const bool bKeep = Step(FMath::Min(DeltaSeconds, 1.f / 20.f));
    if (!bKeep) GTicker.Reset();
    return bKeep;
}

FActiveTween* Find(const UWidget* Widget)
{
    return GTweens.FindByPredicate([Widget](const FActiveTween& Tween) { return Tween.Widget.Get() == Widget; });
}
}

namespace DominoUiMotion
{
bool GForceMotionForTest = false;
// Automation runs (layout checks, screenshots) see final states unless a motion test opts in.
bool IsReducedMotion() { return CVarUiReduceMotion.GetValueOnAnyThread() != 0 || (GIsAutomationTesting && !GForceMotionForTest); }
void SetForceMotionForTest(bool bForce) { GForceMotionForTest = bForce; }

float Evaluate(EEase Ease, float A)
{
    A = FMath::Clamp(A, 0.f, 1.f);
    switch (Ease)
    {
    case EEase::OutCubic: return 1.f - FMath::Pow(1.f - A, 3.f);
    case EEase::InCubic: return A * A * A;
    case EEase::InOutSine: return .5f - .5f * FMath::Cos(A * PI);
    case EEase::OutBack:
    {
        constexpr float C1 = 1.70158f, C3 = C1 + 1.f;
        return 1.f + C3 * FMath::Pow(A - 1.f, 3.f) + C1 * FMath::Pow(A - 1.f, 2.f);
    }
    default: return A;
    }
}

void Stop(UWidget* Widget, bool bSnapToEnd)
{
    if (!Widget) return;
    const int32 Index = GTweens.IndexOfByPredicate([Widget](const FActiveTween& Tween) { return Tween.Widget.Get() == Widget; });
    if (Index == INDEX_NONE) return;
    FActiveTween Tween = MoveTemp(GTweens[Index]);
    GTweens.RemoveAtSwap(Index);
    if (bSnapToEnd && !Tween.Spec.bLoop) Finish(Tween);
    else
    {
        Widget->SetRenderOpacity(1.f); Widget->SetRenderTranslation(FVector2D::ZeroVector); Widget->SetRenderScale(FVector2D::UnitVector);
    }
}

void Play(UWidget* Widget, const FTween& Spec, TFunction<void()> OnDone)
{
    if (!Widget) return;
    // An interrupted tween is cancelled, not finished: a running ExitPanel must not collapse
    // a panel that is being reopened, and its OnDone must not fire.
    GTweens.RemoveAll([Widget](const FActiveTween& Tween) { return Tween.Widget.Get() == Widget; });
    Widget->SetRenderTransformPivot(FVector2D(.5f, .5f));
    FActiveTween& Tween = GTweens.AddDefaulted_GetRef();
    Tween.Widget = Widget;
    Tween.Spec = Spec;
    Tween.OnDone = MoveTemp(OnDone);
    if (IsReducedMotion() && !Spec.bLoop)
    {
        FActiveTween Done = MoveTemp(Tween);
        GTweens.Pop();
        Finish(Done);
        return;
    }
    // The first frame shows the start pose, not the resting pose.
    if (Spec.Delay <= 0.f || !Spec.bLoop) Apply(Widget, Spec, 0.f);
    EnsureTicker();
}

void EnterPanel(UWidget* Widget, float Delay, float Rise)
{
    if (!Widget) return;
    if (Widget->GetVisibility() == ESlateVisibility::Collapsed || Widget->GetVisibility() == ESlateVisibility::Hidden)
        Widget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    FTween Spec;
    Spec.Duration = .22f; Spec.Delay = Delay; Spec.Ease = EEase::OutCubic;
    Spec.FromOpacity = 0.f; Spec.FromOffset = FVector2D(0.f, Rise); Spec.FromScale = FVector2D(.97f, .97f);
    Play(Widget, Spec);
}

void ExitPanel(UWidget* Widget, TFunction<void()> OnDone)
{
    if (!Widget) { if (OnDone) OnDone(); return; }
    FTween Spec;
    Spec.Duration = .14f; Spec.Ease = EEase::InCubic;
    Spec.ToOpacity = 0.f; Spec.ToOffset = FVector2D(0.f, 10.f); Spec.ToScale = FVector2D(.98f, .98f);
    Spec.bCollapseAtEnd = true;
    Play(Widget, Spec, MoveTemp(OnDone));
}

void Stagger(const TArray<UWidget*>& Widgets, float StepSeconds, float FirstDelay, float Rise)
{
    // At most six steps: later items arrive with the sixth so long lists never feel slow.
    float Delay = FirstDelay;
    int32 Steps = 0;
    for (UWidget* Widget : Widgets)
    {
        if (!Widget || Widget->GetVisibility() == ESlateVisibility::Collapsed) continue;
        EnterPanel(Widget, Delay, Rise);
        if (++Steps < 6) Delay += StepSeconds;
    }
}

void Breathe(UWidget* Widget, float Amplitude, float Period)
{
    FTween Spec;
    Spec.Duration = FMath::Max(.2f, Period * .5f); Spec.Ease = EEase::InOutSine; Spec.bLoop = true;
    Spec.ToScale = FVector2D(1.f + Amplitude, 1.f + Amplitude);
    Play(Widget, Spec);
}

void CountUp(UTextBlock* Text, int32 From, int32 To, const FText& Format, float Duration)
{
    if (!Text) return;
    GCounts.RemoveAll([Text](const FActiveCount& Count) { return Count.Text.Get() == Text; });
    FActiveCount& Count = GCounts.AddDefaulted_GetRef();
    Count.Text = Text; Count.From = From; Count.To = To; Count.Format = Format; Count.Duration = Duration;
    if (IsReducedMotion() || From == To) { SetCount(Count, To); GCounts.Pop(); return; }
    SetCount(Count, From);
    EnsureTicker();
}

bool IsAnimating(const UWidget* Widget) { return Find(Widget) != nullptr; }
int32 ActiveCountForTest() { return GTweens.Num() + GCounts.Num(); }
void AdvanceForTest(float DeltaSeconds) { Step(DeltaSeconds); }

void AttachPress(UButton* Button)
{
    if (!Button) return;
    for (int32 Index = GPressFeedback.Num() - 1; Index >= 0; --Index)
    {
        UDominoPressFeedback* Feedback = GPressFeedback[Index].Get();
        if (!Feedback || !Feedback->Button.IsValid())
        {
            if (Feedback) Feedback->RemoveFromRoot();
            GPressFeedback.RemoveAtSwap(Index);
        }
        else if (Feedback->Button.Get() == Button) return;
    }
    UDominoPressFeedback* Feedback = NewObject<UDominoPressFeedback>(GetTransientPackage());
    Feedback->AddToRoot();
    Feedback->Button = Button;
    Button->OnPressed.AddDynamic(Feedback, &UDominoPressFeedback::HandlePressed);
    Button->OnReleased.AddDynamic(Feedback, &UDominoPressFeedback::HandleReleased);
    Button->OnHovered.AddDynamic(Feedback, &UDominoPressFeedback::HandleHovered);
    Button->OnUnhovered.AddDynamic(Feedback, &UDominoPressFeedback::HandleUnhovered);
    GPressFeedback.Add(Feedback);
}
}

namespace
{
void ScaleTo(UButton* Button, float Target, float Duration, DominoUiMotion::EEase Ease)
{
    if (!Button) return;
    DominoUiMotion::FTween Spec;
    const FVector2D Current = Button->GetRenderTransform().Scale;
    Spec.FromScale = Current; Spec.ToScale = FVector2D(Target, Target);
    Spec.Duration = Duration; Spec.Ease = Ease;
    DominoUiMotion::Play(Button, Spec);
}
}

void UDominoPressFeedback::HandlePressed() { ScaleTo(Button.Get(), .96f, .08f, DominoUiMotion::EEase::OutCubic); }
void UDominoPressFeedback::HandleReleased() { ScaleTo(Button.Get(), 1.f, .11f, DominoUiMotion::EEase::OutCubic); }
void UDominoPressFeedback::HandleHovered()
{
#if !(PLATFORM_ANDROID || PLATFORM_IOS)
    ScaleTo(Button.Get(), 1.02f, .12f, DominoUiMotion::EEase::OutCubic);
#endif
}
void UDominoPressFeedback::HandleUnhovered() { ScaleTo(Button.Get(), 1.f, .12f, DominoUiMotion::EEase::OutCubic); }
