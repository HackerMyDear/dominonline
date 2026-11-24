#include "DominoReconnectStatusWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "DominoUiKit.h"
TSharedRef<SWidget> UDominoReconnectStatusWidget::RebuildWidget()
{
    using namespace DominoPresentationStyle;
    UDominoGlassBorder* Border = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Pill);
    Border->SetFillOverride(GlassFillStrong);
    Border->SetPadding(FMargin(Space24, Space12));
    Label = WidgetTree->ConstructWidget<UTextBlock>();
    Label->SetAutoWrapText(true);
    Label->SetJustification(ETextJustify::Center);
    Label->SetWrapTextAt(560.f);
    DominoPresentationStyle::Text(Label, 18, Gold);
    Border->SetContent(Label);
    WidgetTree->RootWidget = Border;
    return Super::RebuildWidget();
}
void UDominoReconnectStatusWidget::SetStatus(const FString& Message)
{
    TakeWidget();
    if (Label) Label->SetText(DominoText::Text(Message));
    const bool bWasCollapsed = GetVisibility() == ESlateVisibility::Collapsed;
    if (Message.IsEmpty())
    {
        SetVisibility(ESlateVisibility::Collapsed);
    }
    else
    {
        SetVisibility(ESlateVisibility::HitTestInvisible);
        if (bWasCollapsed && WidgetTree && WidgetTree->RootWidget)
        {
            DominoUiMotion::EnterPanel(WidgetTree->RootWidget);
        }
    }
}
