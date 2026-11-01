#pragma once
#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "DominoStitchBackdrop.generated.h"

/** Resolution-independent walnut and brass artwork for Android menus. */
UCLASS()
class DOMINONLINE_API UDominoStitchBackdrop : public UWidget
{
    GENERATED_BODY()
public:
    void UseGoldGradient() { bGoldGradient = true; }
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    bool bGoldGradient = false;
};
