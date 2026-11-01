#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "DominoHandGestureWidget.generated.h"

class UDominoPrototypeHUDWidget;

/** Transparent input surface over the visible hand rack. Slate pointer events
 *  reach this surface even when game input is consumed by UMG on Android. */
UCLASS()
class DOMINONLINE_API UDominoHandGestureWidget : public UWidget
{
    GENERATED_BODY()
public:
    void Configure(UDominoPrototypeHUDWidget* InOwner) { OwnerHUD = InOwner; }
    UDominoPrototypeHUDWidget* GetOwnerHUD() const { return OwnerHUD; }
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) TObjectPtr<UDominoPrototypeHUDWidget> OwnerHUD;
};
