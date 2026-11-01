#include "DominoPlacementWidget.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoPlayerController.h"
#include "Domino3DPrototype.h"
#include "DominoBoardLayout.h"
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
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
    {
        if(Event.GetPointerIndex()!=0 || !Owner.IsValid()) {bTouchPending=false;return FReply::Unhandled();}
        const FVector2D Point=Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
        if(UDominoPlacementWidget::FindNearestSide(Owner->GetTargets(),Point)==INDEX_NONE) return FReply::Unhandled();
        TouchStart=Event.GetScreenSpacePosition(); bTouchPending=true;
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    virtual FReply OnTouchMoved(const FGeometry&, const FPointerEvent& Event) override
    {
        if(FVector2D::Distance(TouchStart,Event.GetScreenSpacePosition())>12.f) bTouchPending=false;
        return FReply::Handled();
    }
    virtual FReply OnTouchEnded(const FGeometry& Geometry,const FPointerEvent& Event) override
    {
        if(Owner.IsValid())
        {
            const auto* PC=Cast<ADominoPlayerController>(Owner->GetWorld()?Owner->GetWorld()->GetFirstPlayerController():nullptr);
            if(bTouchPending && (!PC || !PC->IsCameraGestureActive())) Activate(Geometry,Event);
        }
        bTouchPending=false; return FReply::Handled().ReleaseMouseCapture();
    }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
    {
        if (!Owner.IsValid()) return Layer;
        for (const auto& Target : Owner->GetTargets())
        {
            if (Target.Corners.Num()!=4) continue;
            const FLinearColor Green(.23f, .95f, .61f, .95f);
            TArray<FVector2D> Outline=Target.Corners; Outline.Add(Target.Corners[0]);
            FSlateDrawElement::MakeLines(Elements,Layer+1,Geometry.ToPaintGeometry(),Outline,
                ESlateDrawEffect::None,Green,true,2.2f);
            // The ivory face, pips and divider are rendered by the same actor
            // as a confirmed board tile. Slate supplies only the legal outline.
        }
        return Layer+1;
    }
private:
    TWeakObjectPtr<UDominoPlacementWidget> Owner;
    FVector2D TouchStart=FVector2D::ZeroVector;
    bool bTouchPending=false;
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
    PreviewActors.SetNum(2);
    for (ADominoTileActor* Actor : PreviewActors) if (IsValid(Actor)) Actor->SetActorHiddenInGame(true);
    for (const auto& Target : Targets)
    {
        if (!GetWorld() || !PreviewActors.IsValidIndex(Target.Side) || Target.Corners.Num()!=4
            || !Target.SelectedTile.IsValid() || !FDominoTile::IsValidPip(Target.NegativePip)
            || !FDominoTile::IsValidPip(Target.PositivePip)
            || !(Target.SelectedTile==FDominoTile(Target.NegativePip,Target.PositivePip))
            || Target.WorldTransform.ContainsNaN()) continue;
        ADominoTileActor* Actor=PreviewActors[Target.Side];
        if (!IsValid(Actor))
        {
            Actor=SpawnPreviewActor();
            PreviewActors[Target.Side]=Actor;
            if (!Actor) continue;
        }
        Actor->SetSelected(false);
        Actor->SetPips(Target.NegativePip,Target.PositivePip);
        Actor->SetActorTransform(Target.WorldTransform);
        Actor->SetActorHiddenInGame(false);
    }
    SetVisibility(Targets.IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::Visible);
    if (bDragging) RefreshDragPreview();
    if (auto Cached=GetCachedWidget()) Cached->Invalidate(EInvalidateWidgetReason::Paint);
}
ADominoTileActor* UDominoPlacementWidget::SpawnPreviewActor()
{
    if (!GetWorld()) return nullptr;
    FActorSpawnParameters Spawn; Spawn.ObjectFlags |= RF_Transient;
    auto* Actor=GetWorld()->SpawnActor<ADominoTileActor>(Spawn);
    if (Actor)
    {
        Actor->SetReplicates(false);
        Actor->SetActorEnableCollision(false);
        Actor->TileMesh->SetCastShadow(false);
        Actor->PackFaceMesh->SetCastShadow(false);
    }
    return Actor;
}
void UDominoPlacementWidget::SetDragPreview(const FDominoTile& Tile, const FVector2D& AbsolutePosition)
{
    if (!Tile.IsValid() || !FMath::IsFinite(AbsolutePosition.X) || !FMath::IsFinite(AbsolutePosition.Y))
    { ClearDragPreview(); return; }
    bDragging=true; DraggedTile=Tile; DragAbsolutePosition=AbsolutePosition;
    RefreshDragPreview();
}
void UDominoPlacementWidget::ClearDragPreview()
{
    if (IsValid(DragPreviewActor)) DragPreviewActor->SetActorHiddenInGame(true);
    if (!bDragging) return;
    bDragging=false;
    SetTargets(Targets); // Restore stationary end faces after the held tile is cleared.
}
void UDominoPlacementWidget::RefreshDragPreview()
{
    for (ADominoTileActor* Actor : PreviewActors) if (IsValid(Actor)) Actor->SetActorHiddenInGame(true);
    if (IsValid(DragPreviewActor)) DragPreviewActor->SetActorHiddenInGame(true);
    auto* PC=Cast<ADominoPlayerController>(OwnerHUD ? OwnerHUD->GetOwningPlayer() : nullptr);
    if (!PC && GetWorld()) PC=Cast<ADominoPlayerController>(GetWorld()->GetFirstPlayerController());
    const auto* Board=PC ? PC->GetBoardVisualizer() : nullptr;
    if (!bDragging || !Board) return;

    FTransform Pose; int32 Negative=DraggedTile.Left, Positive=DraggedTile.Right;
    const int32 Side=FindNearestSide(Targets,GetCachedGeometry().AbsoluteToLocal(DragAbsolutePosition));
    const auto* Target=Targets.FindByPredicate([&](const auto& T){return T.Side==Side && T.SelectedTile==DraggedTile;});
    if (Target)
    {
        Pose=Target->WorldTransform; Negative=Target->NegativePip; Positive=Target->PositivePip;
    }
    else
    {
        // Use the board's opening pose to obtain the exact felt plane, scale and
        // double orientation. Only its location follows the cursor's world ray.
        if (!Board->GetPlacementPreview({},DraggedTile,0,Pose,Negative,Positive)) return;
        FVector2D Pixels,ViewportPosition;
        USlateBlueprintLibrary::AbsoluteToViewport(this,DragAbsolutePosition,Pixels,ViewportPosition);
        FVector Origin,Direction;
        if (!PC->DeprojectScreenPositionToWorld(Pixels.X,Pixels.Y,Origin,Direction)) return;
        const FVector Normal=Board->GetActorUpVector();
        const double Denominator=FVector::DotProduct(Direction,Normal);
        if (FMath::Abs(Denominator)<UE_SMALL_NUMBER) return;
        const double Distance=FVector::DotProduct(Pose.GetLocation()-Origin,Normal)/Denominator;
        if (Distance<0) return;
        const FTransform BoardTransform=Board->GetActorTransform();
        FVector Local=BoardTransform.InverseTransformPosition(Origin+Direction*Distance);
        const auto Settings=ADominoBoardVisualizer::GetV2ReadabilitySettings();
        Local.X=FMath::Clamp(Local.X,-Settings.SafeXExtent,Settings.SafeXExtent);
        Local.Y=FMath::Clamp(Local.Y,-Settings.SafeYExtent,Settings.SafeYExtent);
        Pose.SetLocation(BoardTransform.TransformPosition(Local));
    }
    if (!IsValid(DragPreviewActor))
    {
        DragPreviewActor=SpawnPreviewActor();
        if (DragPreviewActor) DragPreviewActor->Tags.Add(FName(TEXT("DominoDragPreview")));
    }
    if (!DragPreviewActor) return;
    DragPreviewActor->SetSelected(false);
    DragPreviewActor->SetPips(Negative,Positive);
    DragPreviewActor->SetActorTransform(Pose);
    DragPreviewActor->SetActorHiddenInGame(false);
}
ADominoTileActor* UDominoPlacementWidget::GetPreviewActor(int32 Side) const
{
    return PreviewActors.IsValidIndex(Side) ? PreviewActors[Side].Get() : nullptr;
}
void UDominoPlacementWidget::ReleaseSlateResources(bool bReleaseChildren)
{
    bDragging=false;
    if (IsValid(DragPreviewActor)) DragPreviewActor->Destroy();
    DragPreviewActor=nullptr;
    for (ADominoTileActor* Actor : PreviewActors) if (IsValid(Actor)) Actor->Destroy();
    PreviewActors.Reset();
    Super::ReleaseSlateResources(bReleaseChildren);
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
