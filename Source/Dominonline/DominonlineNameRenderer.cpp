#include "DominonlineNameRenderer.h"
#include "Components/TextBlock.h"
void DominonlineNameRenderer::Apply(UTextBlock* Label,const FString& Name,const FDominonlineNameStyle& Style)
{
 if(!Label)return;
 Label->SetText(FText::FromString(Name));Label->SetColorAndOpacity(Style.TextColor);
 auto Font=Label->GetFont();Font.OutlineSettings.OutlineSize=FMath::Clamp(Style.OutlineStrength,0,2);
 Font.OutlineSettings.OutlineColor=Style.OutlineColor;Font.OutlineSettings.OutlineMaterial=nullptr;
 Font.FontMaterial=nullptr;Label->SetFont(Font);
 // Glow, animation, badge/frame aliases are reserved metadata. Rendering here is static text only.
}
