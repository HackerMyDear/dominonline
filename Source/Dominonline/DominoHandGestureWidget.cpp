#include "DominoHandGestureWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "InputCoreTypes.h"
#include "Widgets/SLeafWidget.h"

class SDominoHandGesture final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoHandGesture) {} SLATE_ARGUMENT(UDominoHandGestureWidget*, Owner) SLATE_END_ARGS()
    void Construct(const FArguments& Args) { Owner = Args._Owner; }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.f, 1.f); }
    virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event) override
    {
        if (bTracking) return FReply::Handled();
        if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !Begin(Event)) return FReply::Unhandled();
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    virtual FReply OnMouseMove(const FGeometry&, const FPointerEvent& Event) override
    {
        if (!bTracking) return FReply::Unhandled();
        if (UDominoPrototypeHUDWidget* HUD = GetHUD()) HUD->MoveHandPointer(Event.GetScreenSpacePosition());
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent& Event) override
    {
        return End(Event);
    }
    virtual FReply OnTouchStarted(const FGeometry&, const FPointerEvent& Event) override
    {
        if (bTracking) return FReply::Handled();
        if (Event.GetPointerIndex() != 0 || !Begin(Event)) return FReply::Unhandled();
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    virtual FReply OnTouchMoved(const FGeometry&, const FPointerEvent& Event) override
    {
        if (!bTracking || Event.GetPointerIndex() != 0) return FReply::Unhandled();
        if (UDominoPrototypeHUDWidget* HUD = GetHUD()) HUD->MoveHandPointer(Event.GetScreenSpacePosition());
        return FReply::Handled();
    }
    virtual FReply OnTouchEnded(const FGeometry&, const FPointerEvent& Event) override
    {
        return Event.GetPointerIndex() == 0 ? End(Event) : FReply::Unhandled();
    }
    virtual void OnMouseCaptureLost(const FCaptureLostEvent&) override
    {
        if (bTracking) if (UDominoPrototypeHUDWidget* HUD = GetHUD()) HUD->CancelHandPointer();
        bTracking = false;
    }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&,
        FSlateWindowElementList&, int32 Layer, const FWidgetStyle&, bool) const override { return Layer; }
private:
    TWeakObjectPtr<UDominoHandGestureWidget> Owner;
    bool bTracking = false;
    bool bEndedPointer = false;
    UDominoPrototypeHUDWidget* GetHUD() const { return Owner.IsValid() ? Owner->GetOwnerHUD() : nullptr; }
    bool Begin(const FPointerEvent& Event)
    {
        UDominoPrototypeHUDWidget* HUD = GetHUD();
        bTracking = HUD && HUD->BeginHandPointer(Event.GetScreenSpacePosition());
        if (bTracking) bEndedPointer = false;
        return bTracking;
    }
    FReply End(const FPointerEvent& Event)
    {
        if (!bTracking) return bEndedPointer ? FReply::Handled() : FReply::Unhandled();
        bTracking = false;
        bEndedPointer = true;
        if (UDominoPrototypeHUDWidget* HUD = GetHUD()) HUD->EndHandPointer(Event.GetScreenSpacePosition());
        return FReply::Handled().ReleaseMouseCapture();
    }
};

TSharedRef<SWidget> UDominoHandGestureWidget::RebuildWidget()
{
    return SNew(SDominoHandGesture).Owner(this);
}
