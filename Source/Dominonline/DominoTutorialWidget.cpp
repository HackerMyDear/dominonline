// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoTutorialWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "DominoTileFaceWidget.h"
#include "DominoUiKit.h"

void UDominoTutorialTileButton::InitializeIndex(int32 InIndex)
{
	TileIndex = InIndex;
	OnClicked.RemoveAll(this);
	OnClicked.AddDynamic(this, &UDominoTutorialTileButton::HandleClicked);
}

void UDominoTutorialTileButton::HandleClicked()
{
	OnTileTapped.ExecuteIfBound(TileIndex);
}

TSharedRef<SWidget> UDominoTutorialWidget::RebuildWidget()
{
	using namespace DominoPresentationStyle;

	if (!WidgetTree->RootWidget)
	{
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("TutorialRoot"));
		WidgetTree->RootWidget = Root;

		UBorder* Dimmer = DominoUi::MakeModalScrim(*WidgetTree, TEXT("TutorialDimmer"), 0.72f);
		UOverlaySlot* DimSlot = Root->AddChildToOverlay(Dimmer);
		DimSlot->SetHorizontalAlignment(HAlign_Fill);
		DimSlot->SetVerticalAlignment(VAlign_Fill);

		USizeBox* CardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TutorialCardSize"));
		CardSize->SetWidthOverride(760.f);
		UOverlaySlot* CardSlot = Root->AddChildToOverlay(CardSize);
		CardSlot->SetHorizontalAlignment(HAlign_Center);
		CardSlot->SetVerticalAlignment(VAlign_Center);
		CardSlot->SetPadding(FMargin(Space24));

		UDominoGlassBorder* Card = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Strong, TEXT("TutorialCard"));
		Card->SetPadding(FMargin(Space24, 20.f));
		CardSize->SetContent(Card);

		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TutorialCol"));
		Card->SetContent(Col);

		// Header: Step counter + Skip button
		UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TutorialHeader"));
		Col->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, Space8));

		StepCounterText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TutorialStepCounter"));
		DominoUi::Type(StepCounterText, ETypeRole::Caption, false, Mint, true);
		UHorizontalBoxSlot* CounterSlot = Header->AddChildToHorizontalBox(StepCounterText);
		CounterSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CounterSlot->SetVerticalAlignment(VAlign_Center);

		SkipButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("TutorialSkipButton"));
		DominoUi::StyleButton(SkipButton, DominoUi::EButtonKind::Secondary);
		DominoUiMotion::AttachPress(SkipButton);
		UTextBlock* SkipLabel = WidgetTree->ConstructWidget<UTextBlock>();
		Text(SkipLabel, 16, TextMain);
		SkipLabel->SetColorAndOpacity(FSlateColor::UseForeground());
		SkipLabel->SetText(DominoText::Text(TEXT("Skip")));
		SkipButton->SetContent(SkipLabel);
		SkipButton->OnClicked.AddDynamic(this, &UDominoTutorialWidget::HandleSkipClicked);
		Header->AddChildToHorizontalBox(SkipButton)->SetVerticalAlignment(VAlign_Center);

		// Title & Body
		TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TutorialTitle"));
		DominoUi::Type(TitleText, ETypeRole::H2, false, Gold, true);
		TitleText->SetAutoWrapText(true);
		Col->AddChildToVerticalBox(TitleText)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

		BodyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TutorialBody"));
		DominoUi::Type(BodyText, ETypeRole::Body, false, TextMain);
		BodyText->SetAutoWrapText(true);
		Col->AddChildToVerticalBox(BodyText)->SetPadding(FMargin(0.f, 0.f, 0.f, Space12));

		// Score / Practice notice
		ScoreBannerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TutorialScoreBanner"));
		DominoUi::Type(ScoreBannerText, ETypeRole::Caption, false, TextDim);
		ScoreBannerText->SetAutoWrapText(true);
		Col->AddChildToVerticalBox(ScoreBannerText)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));

		// Table area (Board tiles)
		UDominoGlassBorder* TableArea = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Panel, TEXT("TutorialTableArea"));
		TableArea->SetFillOverride(Felt.CopyWithNewOpacity(0.86f));
		TableArea->SetPadding(FMargin(Space16, 14.f));
		Col->AddChildToVerticalBox(TableArea)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));

		UVerticalBox* TableStack = WidgetTree->ConstructWidget<UVerticalBox>();
		TableArea->SetContent(TableStack);

		BoardRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TutorialBoardRow"));
		UVerticalBoxSlot* BoardSlot = TableStack->AddChildToVerticalBox(BoardRow);
		BoardSlot->SetHorizontalAlignment(HAlign_Center);

		ArrowHintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TutorialArrowHint"));
		Text(ArrowHintText, 18, Gold);
		ArrowHintText->SetJustification(ETextJustify::Center);
		UVerticalBoxSlot* ArrowSlot = TableStack->AddChildToVerticalBox(ArrowHintText);
		ArrowSlot->SetHorizontalAlignment(HAlign_Center);
		ArrowSlot->SetPadding(FMargin(0.f, Space8, 0.f, 0.f));

		// Player hand row
		HandRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TutorialHandRow"));
		UVerticalBoxSlot* HandSlot = Col->AddChildToVerticalBox(HandRow);
		HandSlot->SetHorizontalAlignment(HAlign_Center);
		HandSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 10.f));

		// Hint feedback
		HintFeedbackText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TutorialHintFeedback"));
		Text(HintFeedbackText, 15, Gold);
		HintFeedbackText->SetJustification(ETextJustify::Center);
		HintFeedbackText->SetVisibility(ESlateVisibility::Collapsed);
		Col->AddChildToVerticalBox(HintFeedbackText)->SetPadding(FMargin(0.f, 0.f, 0.f, Space8));

		// Action button (Pass / Continue / Finish)
		ActionButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("TutorialActionButton"));
		DominoUi::StyleButton(ActionButton, DominoUi::EButtonKind::Primary);
		DominoUiMotion::AttachPress(ActionButton);
		ActionButtonLabel = WidgetTree->ConstructWidget<UTextBlock>();
		Text(ActionButtonLabel, 18, OnGold);
		ActionButtonLabel->SetColorAndOpacity(FSlateColor::UseForeground());
		ActionButtonLabel->SetJustification(ETextJustify::Center);
		ActionButton->SetContent(ActionButtonLabel);
		ActionButton->OnClicked.AddDynamic(this, &UDominoTutorialWidget::HandleActionClicked);
		UVerticalBoxSlot* ActionSlot = Col->AddChildToVerticalBox(ActionButton);
		ActionSlot->SetHorizontalAlignment(HAlign_Center);
		ActionSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	}

	return Super::RebuildWidget();
}

void UDominoTutorialWidget::OpenTutorial(const FString& InConfigPath)
{
	Session.Start(InConfigPath);
	bIsOpen = true;
	SetVisibility(ESlateVisibility::Visible);
	RefreshStepUI();
}

void UDominoTutorialWidget::RefreshStepUI()
{
	using namespace DominoPresentationStyle;
	if (!WidgetTree || !TitleText || !BodyText || !BoardRow || !HandRow)
	{
		return;
	}

	const FDominoTutorialStepView View = Session.GetCurrentStepView();
	StepCounterText->SetText(FText::FromString(DominoText::Format(TEXT("Step %d / %d"), View.StepNumber, View.TotalSteps)));
	TitleText->SetText(DominoText::Text(View.TitleKey));
	BodyText->SetText(DominoText::Text(View.BodyKey));

	const FString ScoreStr = FString::Printf(
		TEXT("%s  |  %d : %d"),
		*DominoText::String(TEXT("Practice match — no coins are awarded.")),
		View.TeamAScore,
		View.TeamBScore);
	ScoreBannerText->SetText(FText::FromString(ScoreStr));

	// Render board tiles
	BoardRow->ClearChildren();
	if (View.BoardTiles.IsEmpty())
	{
		UTextBlock* EmptySpot = WidgetTree->ConstructWidget<UTextBlock>();
		Text(EmptySpot, 18, AntiqueGold);
		EmptySpot->SetText(FText::FromString(TEXT("[  ↓  1|1  ]")));
		BoardRow->AddChildToHorizontalBox(EmptySpot)->SetPadding(FMargin(8.f));
	}
	else
	{
		if (View.ArrowTarget == EDominoTutorialArrowTarget::BoardLeftEnd)
		{
			UTextBlock* LeftArrow = WidgetTree->ConstructWidget<UTextBlock>();
			Text(LeftArrow, 22, AntiqueGold);
			LeftArrow->SetText(FText::FromString(TEXT("→")));
			BoardRow->AddChildToHorizontalBox(LeftArrow)->SetVerticalAlignment(VAlign_Center);
		}
		for (const FDominoTile& Tile : View.BoardTiles)
		{
			USizeBox* TileBox = WidgetTree->ConstructWidget<USizeBox>();
			TileBox->SetWidthOverride(44.f);
			TileBox->SetHeightOverride(84.f);
			UDominoTileFaceWidget* Face = WidgetTree->ConstructWidget<UDominoTileFaceWidget>();
			Face->Configure(Tile.Left, Tile.Right, false);
			TileBox->SetContent(Face);
			BoardRow->AddChildToHorizontalBox(TileBox)->SetPadding(FMargin(4.f, 0.f));
		}
	}

	// Arrow cue text
	switch (View.ArrowTarget)
	{
	case EDominoTutorialArrowTarget::BoardCenter:
		ArrowHintText->SetText(FText::FromString(TEXT("↑  1|1")));
		break;
	case EDominoTutorialArrowTarget::BoardLeftEnd:
		ArrowHintText->SetText(FText::FromString(TEXT("↖  Sol uc")));
		break;
	case EDominoTutorialArrowTarget::PassButton:
		ArrowHintText->SetText(FText::FromString(TEXT("↓  Pas et")));
		break;
	case EDominoTutorialArrowTarget::ContinueButton:
		ArrowHintText->SetText(FText::FromString(TEXT("↓  Davam et")));
		break;
	case EDominoTutorialArrowTarget::FinishButton:
		ArrowHintText->SetText(FText::FromString(TEXT("★  101")));
		break;
	default:
		ArrowHintText->SetText(FText::GetEmpty());
		break;
	}

	// Render player hand
	HandRow->ClearChildren();
	HandButtons.Reset();
	for (int32 Index = 0; Index < View.PlayerHand.Num(); ++Index)
	{
		const FDominoTile& Tile = View.PlayerHand[Index];
		const bool bHighlighted = (Index == View.HighlightedHandIndex);

		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>();
		Frame->SetBrushColor(bHighlighted ? Gold : Hairline);
		Frame->SetPadding(FMargin(bHighlighted ? 3.f : 1.f));

		UDominoTutorialTileButton* Btn = WidgetTree->ConstructWidget<UDominoTutorialTileButton>();
		Btn->InitializeIndex(Index);
		Btn->OnTileTapped.BindUObject(this, &UDominoTutorialWidget::HandleTileTapped);
		DominoUiMotion::AttachPress(Btn);

		USizeBox* TileBox = WidgetTree->ConstructWidget<USizeBox>();
		TileBox->SetWidthOverride(52.f);
		TileBox->SetHeightOverride(96.f);
		UDominoTileFaceWidget* Face = WidgetTree->ConstructWidget<UDominoTileFaceWidget>();
		Face->Configure(Tile.Left, Tile.Right, bHighlighted);
		TileBox->SetContent(Face);
		Btn->SetContent(TileBox);

		Frame->SetContent(Btn);
		HandRow->AddChildToHorizontalBox(Frame)->SetPadding(FMargin(6.f, 0.f));
		HandButtons.Add(Btn);
	}

	// Action button visibility
	if (View.bRequiresPass || View.bRequiresContinue)
	{
		ActionButton->SetVisibility(ESlateVisibility::Visible);
		ActionButtonLabel->SetText(DominoText::Text(View.ActionLabelKey));
	}
	else
	{
		ActionButton->SetVisibility(ESlateVisibility::Collapsed);
	}

	HintFeedbackText->SetVisibility(ESlateVisibility::Collapsed);

	if (UWidget* Card = WidgetTree->FindWidget(TEXT("TutorialCard")))
	{
		DominoUiMotion::EnterPanel(Card);
	}
}

void UDominoTutorialWidget::HandleTileTapped(int32 HandIndex)
{
	const FDominoTutorialStepView View = Session.GetCurrentStepView();
	if (!View.bRequiresTilePlay)
	{
		return;
	}

	if (Session.TryPlayTile(HandIndex, View.ExpectedSide))
	{
		if (Session.IsFinished())
		{
			CloseOverlay();
		}
		else
		{
			RefreshStepUI();
		}
	}
	else if (HintFeedbackText)
	{
		HintFeedbackText->SetText(DominoText::Text(TEXT("Tap the highlighted tile to continue.")));
		HintFeedbackText->SetVisibility(ESlateVisibility::Visible);
	}
}

void UDominoTutorialWidget::HandleActionClicked()
{
	const FDominoTutorialStepView View = Session.GetCurrentStepView();
	bool bAdvanced = false;
	if (View.bRequiresPass)
	{
		bAdvanced = Session.TryPass();
	}
	else if (View.bRequiresContinue)
	{
		bAdvanced = Session.TryContinue();
	}

	if (bAdvanced)
	{
		if (Session.IsFinished())
		{
			CloseOverlay();
		}
		else
		{
			RefreshStepUI();
		}
	}
}

void UDominoTutorialWidget::HandleSkipClicked()
{
	Session.Skip();
	CloseOverlay();
}

void UDominoTutorialWidget::CloseOverlay()
{
	bIsOpen = false;
	SetVisibility(ESlateVisibility::Collapsed);
	OnTutorialClosed.ExecuteIfBound();
}
