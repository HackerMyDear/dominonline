#pragma once
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "DominoMainMenuWidget.h"

// Each independently mounted sheet owns a lease. Nested sheets restore the
// underlay only after the final lease closes, including auth-driven teardown.
struct FDominoMenuLayerGuard
{
    TArray<TWeakObjectPtr<UDominoMainMenuWidget>> Menus;
    void Acquire(UUserWidget* Sheet)
    {
        if (!Menus.IsEmpty()) return;
        TArray<UUserWidget*> Found;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Sheet, Found, UDominoMainMenuWidget::StaticClass(), true);
        for (UUserWidget* Widget : Found)
            if (auto* Menu = Cast<UDominoMainMenuWidget>(Widget))
            {
                Menu->SuspendForExternalSheet();
                Menus.Add(Menu);
            }
    }
    void Release()
    {
        for (auto& Menu : Menus) if (Menu.IsValid()) Menu->ResumeFromExternalSheet();
        Menus.Reset();
    }
};
