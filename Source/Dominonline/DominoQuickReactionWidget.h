#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominoQuickReactionWidget.generated.h"

class UDominoPrototypeHUDWidget;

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

protected:
	UPROPERTY(Transient) TObjectPtr<UDominoPrototypeHUDWidget> Hud;
};
