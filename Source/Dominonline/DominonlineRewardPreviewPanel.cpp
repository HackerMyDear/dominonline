#include "DominonlineRewardPreviewPanel.h"

#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominonlineRewardSubsystem.h"
#include "DominoText.h"
#include "DominoPresentationStyle.h"
#include "DominoMobilePresentation.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "DominoUiKit.h"
#include "DominoGlass.h"
#include "DominoUiMotion.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

TSharedRef<SWidget> UDominonlineRewardPreviewPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) Build();
	return Super::RebuildWidget();
}

void UDominonlineRewardPreviewPanel::NativeConstruct()
{
	Super::NativeConstruct();
    if(WidgetTree&&WidgetTree->RootWidget)DominoUiMotion::EnterPanel(WidgetTree->RootWidget);
	Rewards = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>() : nullptr;
}

void UDominonlineRewardPreviewPanel::Build()
{
	using namespace DominoPresentationStyle;
	auto* Canvas = DominoPresentationStyle::LandscapeCanvas(WidgetTree);
    DesignSize=Cast<USizeBox>(Canvas->GetParent());
	UBorder* Shade = WidgetTree->ConstructWidget<UBorder>();
	Shade->SetBrushColor(Walnut.CopyWithNewOpacity(.84f));
	Canvas->AddChildToCanvas(Shade)->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	Cast<UCanvasPanelSlot>(Shade->Slot)->SetOffsets(FMargin(0.f));

	auto* Card=DominoUi::MakeGlass(*WidgetTree,EDominoGlassKind::Strong);
    Card->SetAccentRim(GoldGlow,1.5f);
	Card->SetPadding(FMargin(24.f, 16.f));
	UCanvasPanelSlot* CardSlot = Canvas->AddChildToCanvas(Card);
	CardSlot->SetAnchors(FAnchors(.5f));
	CardSlot->SetAlignment(FVector2D(.5f));
	CardSlot->SetSize(FVector2D(672.f, 620.f));

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
    auto* Scroll=WidgetTree->ConstructWidget<UScrollBox>();DominoPresentationStyle::ScrollContent(Scroll);Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);Scroll->SetAllowOverscroll(false);
    Card->SetContent(Scroll);Cast<UScrollBoxSlot>(Scroll->AddChild(Content))->SetPadding(FMargin(8));
	auto Label = [this, Content](const TCHAR* TextValue, int32 Size, FLinearColor Color)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
		BrandText(Text, Size);
		Text->SetColorAndOpacity(Color);
		Text->SetJustification(ETextJustify::Center);Text->SetAutoWrapText(true);
		Text->SetAutoWrapText(true);
		Content->AddChildToVerticalBox(Text)->SetPadding(FMargin(0.f, 6.f));
		Text->SetText(DominoText::Text(TextValue));
		return Text;
	};
	Label(TEXT("GAME-001 · DEVELOPER QA"), 17, AntiqueGold);
    Content->AddChildToVerticalBox(DominoUi::MakeScreenHeader(*WidgetTree,DominoText::Text(TEXT("Match result preview")),false,false));
	Label(TEXT("Test data only. No profile, SaveGame or server balance is changed."), 16, Muted);

	auto Button = [this, Content](const TCHAR* Caption, bool bPrimary)
	{
		UButton* Widget = WidgetTree->ConstructWidget<UButton>();
		DominoUi::StyleButton(Widget,bPrimary?DominoUi::EButtonKind::Primary:DominoUi::EButtonKind::Secondary);DominoUiMotion::AttachPress(Widget);
		FButtonStyle Style = Widget->GetStyle();
		Style.SetNormalPadding(FMargin(12.f,16.f)).SetPressedPadding(FMargin(12.f,16.f));
		Widget->SetStyle(Style);
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
		BrandText(Text, 19);
		Text->SetColorAndOpacity(FSlateColor::UseForeground());
		Text->SetText(DominoText::Text(Caption));
		Text->SetJustification(ETextJustify::Center);Text->SetAutoWrapText(true);
		Widget->SetContent(Text);
		Content->AddChildToVerticalBox(DominoUi::TouchTarget(*WidgetTree,Widget))->SetPadding(FMargin(0.f, 3.f));
		return Widget;
	};
	UButton* Victory = Button(TEXT("PREVIEW VICTORY"), true);
	Victory->OnClicked.AddDynamic(this, &UDominonlineRewardPreviewPanel::PreviewVictory);
	UButton* Defeat = Button(TEXT("PREVIEW DEFEAT"), false);
	Defeat->OnClicked.AddDynamic(this, &UDominonlineRewardPreviewPanel::PreviewDefeat);
	UButton* LevelUp = Button(TEXT("PREVIEW LEVEL UP"), false);
	LevelUp->OnClicked.AddDynamic(this, &UDominonlineRewardPreviewPanel::PreviewLevelUp);
	UButton* Reset = Button(TEXT("RESET PREVIEW"), false);
	Reset->OnClicked.AddDynamic(this, &UDominonlineRewardPreviewPanel::ResetPreview);
	UButton* Close = Button(TEXT("CLOSE QA PANEL"), false);
	Close->OnClicked.AddDynamic(this, &UDominonlineRewardPreviewPanel::ClosePanel);
}

void UDominonlineRewardPreviewPanel::PreviewVictory()
{
	if (Rewards) Rewards->ShowDeveloperPreview(EDominonlineRewardPreviewKind::Victory);
}

void UDominonlineRewardPreviewPanel::PreviewDefeat()
{
	if (Rewards) Rewards->ShowDeveloperPreview(EDominonlineRewardPreviewKind::Defeat);
}

void UDominonlineRewardPreviewPanel::PreviewLevelUp()
{
	if (Rewards) Rewards->ShowDeveloperPreview(EDominonlineRewardPreviewKind::LevelUp);
}

void UDominonlineRewardPreviewPanel::ResetPreview()
{
	if (Rewards) Rewards->ResetDeveloperPreview();
	else RemoveFromParent();
}

void UDominonlineRewardPreviewPanel::ClosePanel()
{
	RemoveFromParent();
}
#endif

#if WITH_EDITOR && !UE_BUILD_SHIPPING
void UDominonlineRewardPreviewPanel::NativeTick(const FGeometry& Geometry,float DeltaSeconds)
{
 Super::NativeTick(Geometry,DeltaSeconds);
 const FVector2D Size=Geometry.GetLocalSize();if(DesignSize&&Size.X>0.f&&Size.Y>0.f){const FVector2D Design=DominoMobilePresentation::DesignSize(FIntPoint(FMath::RoundToInt(Size.X),FMath::RoundToInt(Size.Y)));DesignSize->SetWidthOverride(Design.X);DesignSize->SetHeightOverride(Design.Y);}
}
#endif
