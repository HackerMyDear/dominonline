// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoMainMenuWidget.h"

#include "DominoPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/KismetSystemLibrary.h"

namespace DominoMenuVisuals
{
	const FLinearColor Backdrop(0.008f, 0.018f, 0.014f, 0.90f);
	const FLinearColor Panel(0.012f, 0.075f, 0.050f, 0.96f);
	const FLinearColor Button(0.018f, 0.16f, 0.095f, 1.f);
	const FLinearColor Gold(0.84f, 0.53f, 0.13f, 1.f);
	const FLinearColor Ivory(0.98f, 0.91f, 0.72f, 1.f);
	const FLinearColor Muted(0.70f, 0.76f, 0.68f, 1.f);
}

void UDominoMainMenuWidget::InitializeForPlayer(ADominoPlayerController* InController)
{
	OwningDominoController = InController;
}

TSharedRef<SWidget> UDominoMainMenuWidget::RebuildWidget()
{
	BuildWidgetTree();
	return Super::RebuildWidget();
}

void UDominoMainMenuWidget::BuildWidgetTree()
{
	const FLinearColor Backdrop = DominoMenuVisuals::Backdrop;
	const FLinearColor Panel = DominoMenuVisuals::Panel;
	const FLinearColor ButtonColor = DominoMenuVisuals::Button;
	const FLinearColor Gold = DominoMenuVisuals::Gold;
	const FLinearColor Ivory = DominoMenuVisuals::Ivory;
	const FLinearColor Muted = DominoMenuVisuals::Muted;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("MainMenuRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* BackdropBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("CafeBackdrop"));
	BackdropBorder->SetBrushColor(Backdrop);
	UCanvasPanelSlot* BackdropSlot = Root->AddChildToCanvas(BackdropBorder);
	BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	BackdropSlot->SetOffsets(FMargin(0.f));

	UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MenuCard"));
	Card->SetBrushColor(Panel);
	Card->SetPadding(FMargin(26.f, 20.f));
	UCanvasPanelSlot* CardSlot = Root->AddChildToCanvas(Card);
	CardSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	CardSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	CardSlot->SetPosition(FVector2D(0.f, 10.f));
	CardSlot->SetSize(FVector2D(620.f, 720.f));

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuContent"));
	Card->SetContent(Content);

	auto AddText = [this](UVerticalBox* Parent, const FName Name, const TCHAR* Text,
		int32 Size, const FLinearColor& Color, ETextJustify::Type Justification = ETextJustify::Center)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Label->SetText(FText::FromString(Text));
		Label->SetColorAndOpacity(FSlateColor(Color));
		Label->SetJustification(Justification);
		Label->SetAutoWrapText(true);
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Parent->AddChildToVerticalBox(Label)->SetPadding(FMargin(4.f, 3.f));
		return Label;
	};

	AddText(Content, TEXT("MenuBrand"), TEXT("DOMINONLINE"), 46, Ivory);
	AddText(Content, TEXT("MenuSubtitle"), TEXT("AZERBAIJANI TEA-HOUSE DOMINO"), 13, Gold);
	AddText(Content, TEXT("MenuHint"), TEXT("Choose your table"), 18, Muted);

	ActionList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ActionList"));
	Content->AddChildToVerticalBox(ActionList)->SetPadding(FMargin(34.f, 20.f, 34.f, 8.f));

	auto AddButton = [this, ButtonColor, Ivory](const FName Name, const TCHAR* Label)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		Button->SetBackgroundColor(ButtonColor);
		UTextBlock* ButtonLabel = WidgetTree->ConstructWidget<UTextBlock>();
		ButtonLabel->SetText(FText::FromString(Label));
		ButtonLabel->SetColorAndOpacity(FSlateColor(Ivory));
		ButtonLabel->SetJustification(ETextJustify::Center);
		FSlateFontInfo Font = ButtonLabel->GetFont();
		Font.Size = 24;
		ButtonLabel->SetFont(Font);
		Button->SetContent(ButtonLabel);
		this->ActionList->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 6.f));
		return Button;
	};

	UButton* PlayButton = AddButton(TEXT("PlayVsComputer"), TEXT("PLAY VS COMPUTER"));
	UButton* HostButton = AddButton(TEXT("HostGame"), TEXT("HOST GAME"));
	UButton* JoinButton = AddButton(TEXT("JoinGame"), TEXT("JOIN GAME"));
	UButton* HowToPlayButton = AddButton(TEXT("HowToPlay"), TEXT("HOW TO PLAY"));
	UButton* SettingsButton = AddButton(TEXT("Settings"), TEXT("SETTINGS"));
	UButton* ExitButton = AddButton(TEXT("Exit"), TEXT("EXIT"));
	// Make the only immediately playable route the visual primary action.
	PlayButton->SetBackgroundColor(FLinearColor(0.25f, 0.20f, 0.055f, 1.f));
	PlayButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePlayVsComputerClicked);
	HostButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHostClicked);
	JoinButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleJoinClicked);
	HowToPlayButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHowToPlayClicked);
	SettingsButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleSettingsClicked);
	ExitButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleExitClicked);

	PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InfoPanel"));
	PanelBorder->SetBrushColor(FLinearColor(0.005f, 0.025f, 0.018f, 0.98f));
	PanelBorder->SetPadding(FMargin(18.f));
	PanelBorder->SetVisibility(ESlateVisibility::Collapsed);
	Content->AddChildToVerticalBox(PanelBorder)->SetPadding(FMargin(34.f, 14.f));
	UVerticalBox* PanelContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("InfoPanelContent"));
	PanelBorder->SetContent(PanelContent);
	PanelTitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("InfoTitle"));
	PanelTitleText->SetColorAndOpacity(FSlateColor(Gold));
	PanelTitleText->SetJustification(ETextJustify::Center);
	PanelContent->AddChildToVerticalBox(PanelTitleText);
	UScrollBox* InfoScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("InfoScroll"));
	PanelContent->AddChildToVerticalBox(InfoScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	PanelBodyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("InfoBody"));
	PanelBodyText->SetColorAndOpacity(FSlateColor(Ivory));
	PanelBodyText->SetJustification(ETextJustify::Left);
	PanelBodyText->SetAutoWrapText(true);
	FSlateFontInfo BodyFont = PanelBodyText->GetFont();
	BodyFont.Size = 16;
	PanelBodyText->SetFont(BodyFont);
	InfoScroll->AddChild(PanelBodyText);
	UButton* BackButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Back"));
	BackButton->SetBackgroundColor(ButtonColor);
	UTextBlock* BackLabel = WidgetTree->ConstructWidget<UTextBlock>();
	BackLabel->SetText(FText::FromString(TEXT("BACK TO MENU")));
	BackLabel->SetColorAndOpacity(FSlateColor(Ivory));
	BackLabel->SetJustification(ETextJustify::Center);
	BackButton->SetContent(BackLabel);
	PanelContent->AddChildToVerticalBox(BackButton)->SetPadding(FMargin(0.f, 6.f));
	BackButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleBackClicked);
}

void UDominoMainMenuWidget::ShowPanel(const FString& Title, const FString& Body)
{
	bShowingSubPanel = true;
	LastPanelName = Title;
	if (ActionList) ActionList->SetVisibility(ESlateVisibility::Collapsed);
	if (PanelTitleText) PanelTitleText->SetText(FText::FromString(Title));
	if (PanelBodyText) PanelBodyText->SetText(FText::FromString(Body));
	if (PanelBorder) PanelBorder->SetVisibility(ESlateVisibility::Visible);
}

void UDominoMainMenuWidget::ReturnToMainPanel()
{
	bShowingSubPanel = false;
	LastPanelName.Reset();
	if (ActionList) ActionList->SetVisibility(ESlateVisibility::Visible);
	if (PanelBorder) PanelBorder->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoMainMenuWidget::HandlePlayVsComputerClicked()
{
	if (OwningDominoController) OwningDominoController->StartVsComputerFromMainMenu();
}

void UDominoMainMenuWidget::HandleHostClicked()
{
	ShowPanel(TEXT("HOST GAME"), TEXT("Online hosting is not connected yet.\n\nThis entry is reserved for the upcoming local/LAN session flow. No fake session is started."));
}

void UDominoMainMenuWidget::HandleJoinClicked()
{
	ShowPanel(TEXT("JOIN GAME"), TEXT("Session discovery is not connected yet.\n\nThe current playable path is PLAY VS COMPUTER. Online join will be added in the multiplayer stage."));
}

void UDominoMainMenuWidget::HandleHowToPlayClicked()
{
	ShowPanel(TEXT("HOW TO PLAY"), TEXT("4 PLAYERS\nTeams are Seat 0 + 2 versus Seat 1 + 3.\n\nGOAL\nReach 101 points first.\n\nTURN RULES\nPlay a legal tile whenever one exists. Pass only when no legal move is available.\n\nSCORING\nCompleted hands score from the exposed pip total and the active hand outcome rules. Doubles and the opening rule are enforced by the game.\n\nPLAY VS COMPUTER\nStart a complete local match against three bots from the main menu."));
}

void UDominoMainMenuWidget::HandleSettingsClicked()
{
	ShowPanel(TEXT("SETTINGS"), TEXT("AUDIO\nMaster volume     100%\nMusic volume      100%\nSFX volume        100%\n\nVIEW PREFERENCE\nClassic Table is the safe default. Immersive Seated remains available in a match with the existing view toggle.\n\nSettings are presentation-only for this prototype and are not persisted yet."));
}

void UDominoMainMenuWidget::HandleExitClicked()
{
	if (GIsEditor)
	{
		ShowPanel(TEXT("EXIT"), TEXT("Exit is disabled while running inside PIE.\n\nStop the PIE session from the editor toolbar. A packaged desktop build will close normally."));
		return;
	}
	UKismetSystemLibrary::QuitGame(this, OwningDominoController, EQuitPreference::Quit, false);
}

void UDominoMainMenuWidget::HandleBackClicked()
{
	ReturnToMainPanel();
}
