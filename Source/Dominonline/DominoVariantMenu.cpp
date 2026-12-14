#include "DominoMainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DominoPlayerController.h"
#include "DominoPresentationStyle.h"
#include "DominoTileFaceWidget.h"
#include "DominoVariantWidget.h"

namespace
{
	UTextBlock* MakeVariantMenuLabel(UWidgetTree& Tree, const TCHAR* Copy, int32 FontSize, FLinearColor Color)
	{
		auto* Text = Tree.ConstructWidget<UTextBlock>();
		DominoPresentationStyle::Text(Text, FontSize, Color);
		Text->SetText(FText::FromString(Copy));
		Text->SetAutoWrapText(true);
		return Text;
	}

	UButton* MakeVariantMenuButton(UWidgetTree& Tree, FName Name, const TCHAR* Copy, bool bPrimary)
	{
		auto* Control = Tree.ConstructWidget<UButton>(UButton::StaticClass(), Name);
		DominoPresentationStyle::RaisedGlassButton(Control, DominoPresentationStyle::AntiqueGold, bPrimary);
		Control->SetContent(MakeVariantMenuLabel(Tree, Copy, 20, bPrimary ? DominoPresentationStyle::OnGold : DominoPresentationStyle::Ivory));
		return Control;
	}
}

void UDominoMainMenuWidget::AddVariantModeEntry(UVerticalBox* Parent)
{
	auto* Entry = MakeVariantMenuButton(*WidgetTree, TEXT("VariantModes"), TEXT("Yeni oyun növləri"), false);
	// An icon and a chevron make the entry read as a button rather than a section heading.
	if (UWidget* Caption = Entry->GetContent())
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		auto* Lead = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
		Lead->Configure(EDominoPresentationGlyph::Domino, 28.f, DominoPresentationStyle::AntiqueGold);
		Lead->SetVisibility(ESlateVisibility::HitTestInvisible);
		auto* Arrow = WidgetTree->ConstructWidget<UDominoPresentationGlyphWidget>();
		Arrow->Configure(EDominoPresentationGlyph::Chevron, 22.f, DominoPresentationStyle::Ivory);
		Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
		Entry->SetContent(Row);
		Row->AddChildToHorizontalBox(Lead)->SetVerticalAlignment(VAlign_Center);
		auto* CaptionSlot = Row->AddChildToHorizontalBox(Caption);
		CaptionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CaptionSlot->SetVerticalAlignment(VAlign_Center);
		CaptionSlot->SetPadding(FMargin(12.f, 0.f));
		Row->AddChildToHorizontalBox(Arrow)->SetVerticalAlignment(VAlign_Center);
		if (auto* RowSlot = Cast<UButtonSlot>(Row->Slot)) RowSlot->SetHorizontalAlignment(HAlign_Fill);
	}
	Entry->OnClicked.AddDynamic(this, &ThisClass::HandleVariantModesClicked);
	// Keep the entry above the existing cards so it is visible on the shorter viewport.
	Parent->AddChildToVerticalBox(Entry)->SetPadding(FMargin(5.f, 6.f));
}

void UDominoMainMenuWidget::BuildVariantModeCards(UVerticalBox* Parent)
{
	using namespace DominoPresentationStyle;
	VariantModeControls = WidgetTree->ConstructWidget<UVerticalBox>();
	VariantModeControls->SetVisibility(ESlateVisibility::Collapsed);
	Parent->AddChildToVerticalBox(VariantModeControls);

	auto AddCard = [this](EDominoVariant Mode, FName RulesName, FName StartName)
	{
		const auto& Copy = GetDominoVariantText(Mode);
		auto* Card = WidgetTree->ConstructWidget<UBorder>();
		FrostedPanel(Card);
		Card->SetPadding(FMargin(14.f, 10.f));
		VariantModeControls->AddChildToVerticalBox(Card)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		Card->SetContent(Column);
		Column->AddChildToVerticalBox(MakeVariantMenuLabel(*WidgetTree, Copy.Name, 24, AntiqueGold));
		Column->AddChildToVerticalBox(MakeVariantMenuLabel(*WidgetTree, Copy.Summary, 18, Ivory))->SetPadding(FMargin(0.f, 4.f));
		auto* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
		Column->AddChildToVerticalBox(Actions);
		auto* Rules = MakeVariantMenuButton(*WidgetTree, RulesName, TEXT("Qaydalar"), false);
		auto* Start = MakeVariantMenuButton(*WidgetTree, StartName, TEXT("Başla"), true);
		Actions->AddChildToHorizontalBox(Rules)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		Actions->AddChildToHorizontalBox(Start);
		return TPair<UButton*, UButton*>(Rules, Start);
	};

	const auto Draw = AddCard(EDominoVariant::Draw, TEXT("DrawRules"), TEXT("DrawStart"));
	Draw.Key->OnClicked.AddDynamic(this, &ThisClass::HandleDrawRulesClicked);
	Draw.Value->OnClicked.AddDynamic(this, &ThisClass::HandleDrawStartClicked);
	const auto Block = AddCard(EDominoVariant::Block, TEXT("BlockRules"), TEXT("BlockStart"));
	Block.Key->OnClicked.AddDynamic(this, &ThisClass::HandleBlockRulesClicked);
	Block.Value->OnClicked.AddDynamic(this, &ThisClass::HandleBlockStartClicked);
	const auto Fives = AddCard(EDominoVariant::AllFives, TEXT("AllFivesRules"), TEXT("AllFivesStart"));
	Fives.Key->OnClicked.AddDynamic(this, &ThisClass::HandleFivesRulesClicked);
	Fives.Value->OnClicked.AddDynamic(this, &ThisClass::HandleFivesStartClicked);
	const auto Chaos = AddCard(EDominoVariant::Chaos, TEXT("ChaosRules"), TEXT("ChaosStart"));
	Chaos.Key->OnClicked.AddDynamic(this, &ThisClass::HandleChaosRulesClicked);
	Chaos.Value->OnClicked.AddDynamic(this, &ThisClass::HandleChaosStartClicked);
}

void UDominoMainMenuWidget::HandleVariantModesClicked()
{
	PlayClick();
	bOpenedFromPlayModes = LastPanelName == TEXT("PLAY MODES");
	ShowPanel(TEXT("Yeni oyun növləri"), FString());
}

void UDominoMainMenuWidget::ShowVariantRules(EDominoVariant Mode)
{
	PlayClick();
	const auto& Copy = GetDominoVariantText(Mode);
	ShowPanel(TEXT("Oyun növünün qaydaları"), Copy.Rules);
	LastPanelTitleSource = Copy.Name;
	if (PanelTitleText) PanelTitleText->SetText(FText::FromString(Copy.Name));
}

void UDominoMainMenuWidget::StartVariant(EDominoVariant Mode)
{
	PlayClick();
	if (OwningDominoController && !OwningDominoController->StartVariantFromMainMenu(Mode))
		SetNetworkPanelMessage(TEXT("Oyunu başlatmaq mümkün olmadı. İnternetsiz rejimdə yenidən cəhd et."));
}

void UDominoMainMenuWidget::HandleDrawRulesClicked() { ShowVariantRules(EDominoVariant::Draw); }
void UDominoMainMenuWidget::HandleBlockRulesClicked() { ShowVariantRules(EDominoVariant::Block); }
void UDominoMainMenuWidget::HandleFivesRulesClicked() { ShowVariantRules(EDominoVariant::AllFives); }
void UDominoMainMenuWidget::HandleDrawStartClicked() { StartVariant(EDominoVariant::Draw); }
void UDominoMainMenuWidget::HandleBlockStartClicked() { StartVariant(EDominoVariant::Block); }
void UDominoMainMenuWidget::HandleFivesStartClicked() { StartVariant(EDominoVariant::AllFives); }
void UDominoMainMenuWidget::HandleChaosRulesClicked() { ShowVariantRules(EDominoVariant::Chaos); }
void UDominoMainMenuWidget::HandleChaosStartClicked() { StartVariant(EDominoVariant::Chaos); }
