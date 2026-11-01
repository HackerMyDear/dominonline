#pragma once
// UHT understands the leading !CPP branch (the Engine uses the same facade).
// Native compilation sees CPP=1, so the *entire* reflected class is !SHIPPING.
// The owning module is additionally absent from Shipping target graphs/UHT.
#if !CPP || !UE_BUILD_SHIPPING
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Interfaces/IHttpRequest.h"
#include "DominoDevPanelWidget.generated.h"
class UButton;
class UBorder;
class UCanvasPanel;
class UTextBlock;
class UVerticalBox;
UCLASS(Transient,NotBlueprintable)
class UDominoDevPanelWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetExpanded(bool Expanded);
    bool IsExpanded() const { return bExpanded; }
protected:
    TSharedRef<SWidget> RebuildWidget() override;
    void NativeTick(const FGeometry& Geometry,float Delta) override;
    void NativeDestruct() override;
private:
    UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Canvas;
    UPROPERTY(Transient) TObjectPtr<UBorder> Panel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Title;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Info;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Feedback;
    UPROPERTY(Transient) TArray<TObjectPtr<UButton>> Actions;
    UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> Captions;
    TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Probe;
    int8 FeedbackState=0;
    double NextRefresh=0,NextProbe=0,ProbeStarted=0,LatencyMs=-1;
    bool bExpanded=false,bReachable=false;
    void Build();
    void Refresh();
    void ProbeStaging();
    void Run(uint8 Action);
    UFUNCTION() void Toggle();
    UFUNCTION() void EndRound();
    UFUNCTION() void NextTurn();
    UFUNCTION() void AutoBots();
    UFUNCTION() void AddTile();
};
#endif
