// Ustanın stolu entry from the club/daily hub; the button is built in DominoClubMenu.cpp.
#include "DominoMainMenuWidget.h"
#include "DominoUstaWidget.h"

void UDominoMainMenuWidget::HandleUstaClicked()
{
	PlayClick();
	UDominoUstaWidget::Show(GetOwningPlayer());
}
