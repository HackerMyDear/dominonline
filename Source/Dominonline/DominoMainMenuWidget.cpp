// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoMainMenuWidget.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountWidget.h"
#include "Engine/GameInstance.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"

#include "DominoPlayerController.h"
#include "DominoPresentationAudio.h"
#include "DominoPresentationStyle.h"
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
	const FLinearColor Backdrop = DominoPresentationStyle::Charcoal.CopyWithNewOpacity(0.90f);
	const FLinearColor Panel = DominoPresentationStyle::Walnut;
	const FLinearColor Gold = DominoPresentationStyle::AntiqueGold;
	const FLinearColor Ivory = DominoPresentationStyle::Ivory;
	const FLinearColor Muted = DominoPresentationStyle::Muted;
}

void UDominoMainMenuWidget::InitializeForPlayer(ADominoPlayerController* InController)
{
	OwningDominoController = InController;
}

TSharedRef<SWidget> UDominoMainMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		if (GetWorld() && GetWorld()->GetMapName().Contains(TEXT("V2"))) BuildCafeWidgetTree();
		else BuildWidgetTree();
		MainMenuSurface = WidgetTree->RootWidget;
		MainMenuSurface->SetVisibility(ESlateVisibility::Collapsed);
		UOverlay* GateRoot = WidgetTree->ConstructWidget<UOverlay>();
		WidgetTree->RootWidget = GateRoot;
		auto* MenuSlot = GateRoot->AddChildToOverlay(MainMenuSurface);
		MenuSlot->SetHorizontalAlignment(HAlign_Fill); MenuSlot->SetVerticalAlignment(VAlign_Fill);
		AccountWidget = CreateWidget<UDominonlineAccountWidget>(GetOwningPlayer(), UDominonlineAccountWidget::StaticClass());
		if (AccountWidget)
		{
			auto* AccountSlot = GateRoot->AddChildToOverlay(AccountWidget);
			AccountSlot->SetHorizontalAlignment(HAlign_Fill); AccountSlot->SetVerticalAlignment(VAlign_Fill);
		}
	}
	return Super::RebuildWidget();
}

void UDominoMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	AccountSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
	if (AccountSubsystem) AccountSubsystem->OnAuthStateChanged.AddUniqueDynamic(this, &UDominoMainMenuWidget::HandleAccountState);
	HandleAccountState(AccountSubsystem ? AccountSubsystem->GetAuthState() : EDominonlineAuthState::Unauthenticated);
}
void UDominoMainMenuWidget::NativeDestruct()
{
	if (AccountSubsystem) AccountSubsystem->OnAuthStateChanged.RemoveDynamic(this, &UDominoMainMenuWidget::HandleAccountState);
	AccountSubsystem = nullptr;
	Super::NativeDestruct();
}
void UDominoMainMenuWidget::HandleAccountState(EDominonlineAuthState NewState)
{
	if (MainMenuSurface) MainMenuSurface->SetVisibility(AccountSubsystem && AccountSubsystem->IsReady() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}
#if WITH_DEV_AUTOMATION_TESTS
bool UDominoMainMenuWidget::IsMenuSurfaceVisibleForTest() const
{
	return MainMenuSurface && MainMenuSurface->GetVisibility() == ESlateVisibility::Visible;
}
#endif

void UDominoMainMenuWidget::BuildWidgetTree()
{
	const FLinearColor Backdrop = DominoMenuVisuals::Backdrop;
	const FLinearColor Panel = DominoMenuVisuals::Panel;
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
	DominoPresentationStyle::Panel(Card, Panel);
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

	auto AddButton = [this, Ivory](const FName Name, const TCHAR* Label)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		DominoPresentationStyle::Button(Button);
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
	DominoPresentationStyle::Button(PlayButton, true);
	PlayButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePlayVsComputerClicked);
	HostButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHostClicked);
	JoinButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleJoinClicked);
	HowToPlayButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHowToPlayClicked);
	SettingsButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleSettingsClicked);
	ExitButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleExitClicked);

	PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InfoPanel"));
	DominoPresentationStyle::Panel(PanelBorder, DominoPresentationStyle::Charcoal.CopyWithNewOpacity(0.98f));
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
	DominoPresentationStyle::Button(BackButton);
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
	if (SoundControls) SoundControls->SetVisibility(Title == TEXT("SETTINGS") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	RefreshAudioControls();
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
	if (!AccountSubsystem || !AccountSubsystem->IsReady()) return;
	PlayClick();
	if (OwningDominoController) OwningDominoController->StartVsComputerFromMainMenu();
}

void UDominoMainMenuWidget::HandleHostClicked()
{
	PlayClick();
	ShowPanel(TEXT("PRIVATE ROOM"), TEXT("Private tables are coming soon.\n\nFor now, take a seat with three computer players."));
}

void UDominoMainMenuWidget::HandleJoinClicked()
{
	PlayClick();
	ShowPanel(TEXT("ONLINE MATCH"), TEXT("Online tables are coming soon.\n\nPlay vs Computer is available now."));
}

void UDominoMainMenuWidget::HandleHowToPlayClicked()
{
	PlayClick();
	ShowPanel(TEXT("HOW TO PLAY"), TEXT("YOUR TABLE\nFour players in two teams. The player across the table is your partner.\n\nYOUR TURN\nTap a tile in your hand, then tap a highlighted place on the table. Match an open pip. You must play when a legal move exists; otherwise your turn passes automatically. The required opening double is shown above the table.\n\nWINNING\nEmpty your hand, or win a blocked hand. Your team scores the opponents' remaining pips. Reach 101 points to win a set; win the target number of sets to win the match.\n\nVIEWS\nUse Table view for a clear board. Seated view lets you look around with the on-screen arrows."));
}

void UDominoMainMenuWidget::HandleSettingsClicked()
{
	PlayClick();
	ShowPanel(TEXT("SETTINGS"), bCafeLayout
		? TEXT("SOUND\nSwitch sound on or off and adjust the overall volume below. Your choice stays with you when you return to the menu.\n\nVIEWS & CONTROLS\nTap a domino, then tap its highlighted place on the table. Table view keeps the board in focus; Seated view lets you look around. On desktop, V changes views, A / D look around and R returns to center.")
		: TEXT("TABLE VIEW\nThe match opens in Classic Table view. Tap Seated view at the table for an eye-level view; use the arrows to look left, center and right.\n\nCONTROLS\nTap a domino, then tap Play left or Play right. On desktop, V switches views, A / D look around and R recenters.\n\nSOUND\nThe cafe soundscape and volume controls are coming soon."));
}

void UDominoMainMenuWidget::HandleExitClicked()
{
	PlayClick();
	if (GIsEditor)
	{
		ShowPanel(TEXT("EXIT"), TEXT("Exit is disabled while running inside PIE.\n\nStop the PIE session from the editor toolbar. A packaged desktop build will close normally."));
		return;
	}
	UKismetSystemLibrary::QuitGame(this, OwningDominoController, EQuitPreference::Quit, false);
}

void UDominoMainMenuWidget::HandleBackClicked()
{
	PlayClick();
	ReturnToMainPanel();
}

void UDominoMainMenuWidget::PlayClick()
{
	if (bCafeLayout) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
}

void UDominoMainMenuWidget::RefreshAudioControls()
{
	if (!bCafeLayout) return;
	if (SoundToggleLabel) SoundToggleLabel->SetText(FText::FromString(UDominoPresentationAudio::IsSoundEnabled(this) ? TEXT("Sound on") : TEXT("Sound off")));
	if (MasterVolumeLabel) MasterVolumeLabel->SetText(FText::FromString(FString::Printf(TEXT("Volume  %d%%"), FMath::RoundToInt(UDominoPresentationAudio::GetMasterVolume(this) * 100.f))));
}

void UDominoMainMenuWidget::HandleSoundToggleClicked()
{
	const bool bWasEnabled = UDominoPresentationAudio::IsSoundEnabled(this);
	if (bWasEnabled) PlayClick();
	UDominoPresentationAudio::SetSoundEnabled(this, !bWasEnabled);
	if (!bWasEnabled) PlayClick();
	RefreshAudioControls();
}

void UDominoMainMenuWidget::HandleVolumeDownClicked()
{
	UDominoPresentationAudio::SetMasterVolume(this, UDominoPresentationAudio::GetMasterVolume(this) - 0.1f);
	PlayClick(); RefreshAudioControls();
}

void UDominoMainMenuWidget::HandleVolumeUpClicked()
{
	UDominoPresentationAudio::SetMasterVolume(this, UDominoPresentationAudio::GetMasterVolume(this) + 0.1f);
	PlayClick(); RefreshAudioControls();
}

void UDominoMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bCafeLayout || EntranceTime >= 0.24f) return;
	EntranceTime = FMath::Min(0.24f, EntranceTime + InDeltaTime);
	const float Alpha = FMath::SmoothStep(0.f, 1.f, EntranceTime / 0.24f);
	for (UBorder* Border : { CafeLogoBorder.Get(), CafeActionsBorder.Get() })
	{
		if (!Border) continue;
		Border->SetRenderOpacity(Alpha);
		Border->SetRenderTranslation(FVector2D(0.f, 6.f * (1.f - Alpha)));
	}
}
