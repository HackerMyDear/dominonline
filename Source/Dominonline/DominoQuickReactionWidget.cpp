#include "DominoQuickReactionWidget.h"
#include "DominoPrototypeHUDWidget.h"

// Hook only. Codex builds the reaction bar, the bubbles and the gift menu (CODEX_SOCIAL_PROMPT.md, R1 and S2).
void UDominoQuickReactionWidget::ConfigureForHud(UDominoPrototypeHUDWidget* InHud)
{
	Hud = InHud;
}
