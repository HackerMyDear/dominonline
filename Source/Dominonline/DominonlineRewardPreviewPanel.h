#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominonlineRewardPreviewPanel.generated.h"

class UDominonlineRewardSubsystem;
class USizeBox;

/** PIE-only QA controls for the real GAME-001 reward result widget. */
UCLASS()
class DOMINONLINE_API UDominonlineRewardPreviewPanel : public UUserWidget
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UDominonlineRewardSubsystem> Rewards;
    UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& Geometry,float DeltaSeconds) override;
private:
 friend struct FDominoNoScrollAccessor;
	void Build();
	UFUNCTION() void PreviewVictory();
	UFUNCTION() void PreviewDefeat();
	UFUNCTION() void PreviewLevelUp();
	UFUNCTION() void ResetPreview();
	UFUNCTION() void ClosePanel();
#endif
};
