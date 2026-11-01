#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "DominoTile.h"
#include "DominoPlacementWidget.generated.h"

class UDominoPrototypeHUDWidget;
class ADominoTileActor;

struct FDominoPlacementTarget
{
    int32 Side = INDEX_NONE;
    int32 NegativePip = 0, PositivePip = 0;
    uint32 InputRevision = 0;
    FDominoTile SelectedTile;
    FTransform WorldTransform = FTransform::Identity;
    TArray<FVector2D> Corners;
    FVector2D Center = FVector2D::ZeroVector;
};

/** Projected domino-shaped destinations. The same nearest-target handler serves mouse and touch. */
UCLASS()
class DOMINONLINE_API UDominoPlacementWidget : public UWidget
{
    GENERATED_BODY()
public:
    void Configure(UDominoPrototypeHUDWidget* InOwner);
    void SetTargets(TArray<FDominoPlacementTarget> InTargets);
    const TArray<FDominoPlacementTarget>& GetTargets() const { return Targets; }
    static int32 FindNearestSide(const TArray<FDominoPlacementTarget>& InTargets,
        FVector2D Position, float Radius = 44.f);
    UFUNCTION(BlueprintCallable, Category="Domino|Input")
    bool TapAtLocalPosition(FVector2D Position);
    UFUNCTION(BlueprintPure, Category="Domino|Input")
    TArray<int32> GetAvailableSides() const;
    UFUNCTION(BlueprintPure, Category="Domino|Input")
    bool GetDestinationCenter(int32 Side, FVector2D& OutPosition) const;
    ADominoTileActor* GetPreviewActor(int32 Side) const;
    // The held tile uses the same authored face and world-space pose as a board tile.
    void SetDragPreview(const FDominoTile& Tile, const FVector2D& AbsolutePosition);
    void ClearDragPreview();
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) TObjectPtr<UDominoPrototypeHUDWidget> OwnerHUD;
    TArray<FDominoPlacementTarget> Targets;
    UPROPERTY(Transient) TArray<TObjectPtr<ADominoTileActor>> PreviewActors;
    UPROPERTY(Transient) TObjectPtr<ADominoTileActor> DragPreviewActor;
    FDominoTile DraggedTile;
    FVector2D DragAbsolutePosition = FVector2D::ZeroVector;
    bool bDragging = false;
    ADominoTileActor* SpawnPreviewActor();
    void RefreshDragPreview();
};
