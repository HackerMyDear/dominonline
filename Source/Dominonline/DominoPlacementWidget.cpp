#include "DominoPlacementWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoPresentationAudio.h"
#include "Rendering/DrawElements.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SLeafWidget.h"

class SDominoPlacement final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDominoPlacement) {} SLATE_ARGUMENT(UDominoPlacementWidget*, Owner) SLATE_END_ARGS()
    void Construct(const FArguments& Args) { Owner = Args._Owner; }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1280,720); }
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
    {
        return Event.GetEffectingButton() == EKeys::LeftMouseButton ? Activate(Geometry,Event) : FReply::Unhandled();
    }
    virtual FReply OnTouchStarted(const FGeometry& Geometry, const FPointerEvent& Event) override
    { return Activate(Geometry,Event); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        if (!Owner.IsValid()) return Layer;
        const auto Resource = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"));
        for (const auto& Target : Owner->GetTargets())
        {
            if (Target.Corners.Num()!=4) continue;
            const FLinearColor Green(.23f, .95f, .61f, .95f);
            TArray<FSlateVertex> Vertices;
            for (FVector2D P : Target.Corners)
                Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
                    Geometry.GetAccumulatedRenderTransform(), FVector2f(P), FVector2f(.5f,.5f),
                    (FLinearColor(.58f,.85f,.65f,.65f) * Style.GetColorAndOpacityTint()).ToFColor(true)));
            TArray<SlateIndex> Indices{0,1,2,0,2,3};
            FSlateDrawElement::MakeCustomVerts(Elements,Layer,Resource,Vertices,Indices,nullptr,0,0);
            TArray<FVector2D> Outline=Target.Corners; Outline.Add(Target.Corners[0]);
            FSlateDrawElement::MakeLines(Elements,Layer+1,Geometry.ToPaintGeometry(),Outline,
                ESlateDrawEffect::None,Green,true,2.2f);
            // Bilinear coordinates preserve perspective, orientation and the selected tile's pips.
            auto Point=[&](float U,float V)
            { return FMath::Lerp(FMath::Lerp(Target.Corners[0],Target.Corners[1],U),
                FMath::Lerp(Target.Corners[3],Target.Corners[2],U),V); };
            TArray<FVector2D> Divider{Point(.5f,.08f),Point(.5f,.92f)};
            FSlateDrawElement::MakeLines(Elements,Layer+2,Geometry.ToPaintGeometry(),Divider,
                ESlateDrawEffect::None,FLinearColor(.06f,.22f,.12f,.85f),true,1.2f);
            static const FSlateRoundedBoxBrush Dot(FLinearColor(.015f,.08f,.03f),2.f);
            for (int32 Half=0;Half<2;++Half)
                for (int32 Row=0;Row<3;++Row) for (int32 Col=0;Col<3;++Col)
                {
                    const int32 Count=Half==0?Target.NegativePip:Target.PositivePip;
                    const bool Corner=Row!=1&&Col!=1, Diagonal=(Row==0&&Col==0)||(Row==2&&Col==2), Center=Row==1&&Col==1;
                    if (!((Count==1&&Center)||(Count==2&&Diagonal)||(Count==3&&(Diagonal||Center))||
                        (Count==4&&Corner)||(Count==5&&(Corner||Center))||(Count==6&&Col!=1))) continue;
                    const FVector2D P=Point(.125f+Half*.5f+Row*.125f,.2f+Col*.3f);
                    FSlateDrawElement::MakeBox(Elements,Layer+3,
                        Geometry.ToPaintGeometry(FVector2D(2.6f,2.6f),FSlateLayoutTransform(P-FVector2D(1.3f))),
                        &Dot,ESlateDrawEffect::None,Dot.GetTint(Style));
                }
        }
        return Layer+3;
    }
private:
    TWeakObjectPtr<UDominoPlacementWidget> Owner;
    FReply Activate(const FGeometry& Geometry,const FPointerEvent& Event)
    {
        return Owner.IsValid() && Owner->TapAtLocalPosition(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()))
            ? FReply::Handled() : FReply::Unhandled();
    }
};

void UDominoPlacementWidget::Configure(UDominoPrototypeHUDWidget* InOwner) { OwnerHUD=InOwner; }
void UDominoPlacementWidget::SetTargets(TArray<FDominoPlacementTarget> InTargets)
{
    Targets=MoveTemp(InTargets);
    SetVisibility(Targets.IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    if (auto Cached=GetCachedWidget()) Cached->Invalidate(EInvalidateWidgetReason::Paint);
}
int32 UDominoPlacementWidget::FindNearestSide(const TArray<FDominoPlacementTarget>& InTargets,
    FVector2D Position,float Radius)
{
    float Best=Radius*Radius; int32 Side=INDEX_NONE;
    for (const auto& Target:InTargets)
    {
        const float Distance=FVector2D::DistSquared(Position,Target.Center);
        if (Distance<=Best) { Best=Distance; Side=Target.Side; }
    }
    return Side;
}
bool UDominoPlacementWidget::TapAtLocalPosition(FVector2D Position)
{
    const int32 Side=FindNearestSide(Targets,Position);
    if (!OwnerHUD || Side==INDEX_NONE) return false;
    const uint32 Revision=Targets.FindByPredicate([&](const auto& T){ return T.Side==Side; })->InputRevision;
    // Refresh legality at activation: a bot/timer may have changed the public board since painting.
    OwnerHUD->RefreshFromReplicatedState();
    if (FindNearestSide(Targets,Position)!=Side) return false;
    const auto* Current=Targets.FindByPredicate([&](const auto& T){ return T.Side==Side; });
    if (!Current || Current->InputRevision!=Revision) return false;
    if (!OwnerHUD->IsGameplayInputEnabled() || (Side==0 ? !OwnerHUD->IsPlayLeftLegal() : !OwnerHUD->IsPlayRightLegal())) return false;
    UDominoPresentationAudio::PlayCue(this,EDominoPresentationCue::UIClick);
    return Side==0 ? OwnerHUD->RequestPlayLeft() : OwnerHUD->RequestPlayRight();
}
TSharedRef<SWidget> UDominoPlacementWidget::RebuildWidget() { return SNew(SDominoPlacement).Owner(this); }

TArray<int32> UDominoPlacementWidget::GetAvailableSides() const
{
    TArray<int32> Sides;
    for (const auto& Target:Targets) Sides.Add(Target.Side);
    return Sides;
}
bool UDominoPlacementWidget::GetDestinationCenter(int32 Side,FVector2D& OutPosition) const
{
    if (const auto* Target=Targets.FindByPredicate([&](const auto& T){return T.Side==Side;}))
    { OutPosition=Target->Center; return true; }
    return false;
}
