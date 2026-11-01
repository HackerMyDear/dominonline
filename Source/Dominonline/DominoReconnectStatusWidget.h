#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominoReconnectStatusWidget.generated.h"
/** Small, noninteractive connection banner; owned by the current controller/world. */
UCLASS()
class DOMINONLINE_API UDominoReconnectStatusWidget:public UUserWidget
{
    GENERATED_BODY()
public:
    void SetStatus(const FString& Message);
protected:
    TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient) TObjectPtr<class UTextBlock> Label;
};
