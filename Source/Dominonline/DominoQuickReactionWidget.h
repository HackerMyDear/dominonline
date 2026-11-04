#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DominoQuickReactionWidget.generated.h"

class UDominoPrototypeHUDWidget;
class UDominoQuickReactionWidget;

UCLASS()
class DOMINONLINE_API UDominoQuickReactionButton : public UButton
{
	GENERATED_BODY()
public:
	void Configure(UDominoQuickReactionWidget* Owner, int32 InAction, int32 InValue = 0);
private:
	UPROPERTY(Transient) TObjectPtr<UDominoQuickReactionWidget> ReactionOwner;
	int32 Action = 0, Value = 0;
	double PressedAt = 0;
	UFUNCTION() void Clicked();
	UFUNCTION() void Pressed();
	UFUNCTION() void Released();
};

/**
 * Quick reactions and table gifts over the cafe HUD. Codex owns this file (CODEX_SOCIAL_PROMPT.md).
 * The HUD stretches it over the whole canvas, above the table and seat panels and below the game menu,
 * as SelfHitTestInvisible: only the children this widget makes hit-testable take touches.
 */
UCLASS()
class DOMINONLINE_API UDominoQuickReactionWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Called once while the cafe HUD builds its tree. Seat panels are read through InHud->GetSeatPanelForSocial. */
	void ConfigureForHud(UDominoPrototypeHUDWidget* InHud);
	void Act(int32 Action, int32 Value);
	void Hold(int32 Action, int32 Value, double Seconds);

protected:
	TSharedRef<SWidget> RebuildWidget() override;
	void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
	UPROPERTY(Transient) TObjectPtr<UDominoPrototypeHUDWidget> Hud;
	UPROPERTY(Transient) TObjectPtr<class UCanvasPanel> Root;
	UPROPERTY(Transient) TObjectPtr<UButton> Entry;
	UPROPERTY(Transient) TObjectPtr<class UBorder> Panel;
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> HideLabel;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> BubbleButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<class UTextBlock>> BubbleLabels;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> Choices;
	UPROPERTY(Transient) TObjectPtr<class UBorder> GiftPanel;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> GiftTargets;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> GiftChoices;
	int32 GiftSeat = INDEX_NONE;
	UDominoQuickReactionButton* MakeButton(const FString& Caption, int32 Action, int32 Value, int32 FontSize = 20);
	void Build();
};
