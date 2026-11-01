#include "DominoReconnectStatusWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
TSharedRef<SWidget> UDominoReconnectStatusWidget::RebuildWidget()
{
    auto* Border=WidgetTree->ConstructWidget<UBorder>();
    Border->SetBrushColor(FLinearColor(.025f,.035f,.035f,.96f));Border->SetPadding(FMargin(24,12));
    Label=WidgetTree->ConstructWidget<UTextBlock>();Label->SetAutoWrapText(true);Label->SetJustification(ETextJustify::Center);
    Label->SetWrapTextAt(560.f);DominoPresentationStyle::Text(Label,18);
    Label->SetColorAndOpacity(FSlateColor(FLinearColor(.95f,.81f,.50f)));Border->SetContent(Label);
    WidgetTree->RootWidget=Border;return Super::RebuildWidget();
}
void UDominoReconnectStatusWidget::SetStatus(const FString& Message)
{
    TakeWidget();if(Label)Label->SetText(DominoText::Text(Message));
    SetVisibility(Message.IsEmpty()?ESlateVisibility::Collapsed:ESlateVisibility::HitTestInvisible);
}
