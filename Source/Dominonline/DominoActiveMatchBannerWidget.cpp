#include "DominoActiveMatchBannerWidget.h"

#include "DominoActiveMatchSubsystem.h"
#include "DominoGlass.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "DominoUiKit.h"
#include "DominoUiMotion.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SafeZone.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

void UDominoActiveMatchBannerWidget::Configure(UDominoActiveMatchSubsystem* InSubsystem)
{
	if (ActiveMatch)
	{
		ActiveMatch->OnChanged.RemoveDynamic(this, &ThisClass::Refresh);
	}
	ActiveMatch = InSubsystem;
	if (ActiveMatch)
	{
		ActiveMatch->OnChanged.AddUniqueDynamic(this, &ThisClass::Refresh);
	}
	Refresh();
}

TSharedRef<SWidget> UDominoActiveMatchBannerWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Build();
	}
	return Super::RebuildWidget();
}

void UDominoActiveMatchBannerWidget::Build()
{
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Root;

	auto* Safe = WidgetTree->ConstructWidget<USafeZone>();
	Safe->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	auto* SafeSlot = Root->AddChildToCanvas(Safe);
	SafeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	SafeSlot->SetOffsets(FMargin(16.f, 16.f, 16.f, 0.f));

	auto* Top = WidgetTree->ConstructWidget<UVerticalBox>();
	Top->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Safe->SetContent(Top);

	auto* GlassBanner = DominoUi::MakeGlass(*WidgetTree, EDominoGlassKind::Raised, TEXT("ActiveMatchBanner"));
	GlassBanner->SetAccentRim(DominoPresentationStyle::Gold);
	GlassBanner->SetPadding(FMargin(18.f, 12.f));
	Banner = GlassBanner;
	Top->AddChildToVerticalBox(Banner);

	auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Banner->SetContent(Row);

	Caption = WidgetTree->ConstructWidget<UTextBlock>();
	DominoPresentationStyle::Text(Caption, 22);
	Caption->SetAutoWrapText(true);
	Caption->SetVisibility(ESlateVisibility::HitTestInvisible);
	auto* CaptionSlot = Row->AddChildToHorizontalBox(Caption);
	CaptionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	CaptionSlot->SetVerticalAlignment(VAlign_Center);
	CaptionSlot->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));

	UTextBlock* DismissCaptionRaw = nullptr;
	DismissButton = DominoUi::MakeButton(
		*WidgetTree,
		DominoUi::EButtonKind::Secondary,
		DominoText::Text(TEXT("Dismiss")),
		false,
		TEXT("ActiveMatchDismiss"),
		&DismissCaptionRaw);
	DismissCaption = DismissCaptionRaw;
	DismissButton->OnClicked.AddDynamic(this, &ThisClass::HandleDismissClicked);
	auto* DismissBox = WidgetTree->ConstructWidget<USizeBox>();
	DismissBox->SetMinDesiredHeight(56.f);
	DismissBox->SetMinDesiredWidth(112.f);
	DismissBox->SetContent(DismissButton);
	auto* DismissSlot = Row->AddChildToHorizontalBox(DismissBox);
	DismissSlot->SetVerticalAlignment(VAlign_Center);
	DismissSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));

	UTextBlock* ReturnCaptionRaw = nullptr;
	ReturnButton = DominoUi::MakeButton(
		*WidgetTree,
		DominoUi::EButtonKind::Primary,
		DominoText::Text(TEXT("Return")),
		false,
		TEXT("ActiveMatchReturn"),
		&ReturnCaptionRaw);
	ReturnCaption = ReturnCaptionRaw;
	ReturnButton->OnClicked.AddDynamic(this, &ThisClass::HandleReturnClicked);
	auto* ReturnBox = WidgetTree->ConstructWidget<USizeBox>();
	ReturnBox->SetMinDesiredHeight(56.f);
	ReturnBox->SetMinDesiredWidth(112.f);
	ReturnBox->SetContent(ReturnButton);
	auto* ReturnSlot = Row->AddChildToHorizontalBox(ReturnBox);
	ReturnSlot->SetVerticalAlignment(VAlign_Center);

	Refresh();
}

void UDominoActiveMatchBannerWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!ActiveMatch && GetGameInstance())
	{
		Configure(GetGameInstance()->GetSubsystem<UDominoActiveMatchSubsystem>());
	}
	else
	{
		Configure(ActiveMatch);
	}
}

void UDominoActiveMatchBannerWidget::NativeDestruct()
{
	if (ActiveMatch)
	{
		ActiveMatch->OnChanged.RemoveDynamic(this, &ThisClass::Refresh);
	}
	Super::NativeDestruct();
}

void UDominoActiveMatchBannerWidget::Refresh()
{
	if (!Banner) return;
	const bool bHasMatch = ActiveMatch && ActiveMatch->HasActiveMatch();
	const FString Status = ActiveMatch ? ActiveMatch->GetStatusMessage() : FString();
	const bool bVisible = bHasMatch || !Status.IsEmpty();
	Banner->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	if (ReturnButton)
	{
		ReturnButton->SetVisibility(bHasMatch ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		ReturnButton->SetIsEnabled(bHasMatch && !ActiveMatch->IsBusy());
	}
	if (DismissButton)
	{
		DismissButton->SetVisibility(bHasMatch ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		DismissButton->SetIsEnabled(bHasMatch && !ActiveMatch->IsBusy());
	}
	if (ReturnCaption)
	{
		ReturnCaption->SetText(DominoText::Text(TEXT("Return")));
	}
	if (DismissCaption)
	{
		DismissCaption->SetText(DominoText::Text(TEXT("Dismiss")));
	}
	if (!bVisible)
	{
		AnimatedMatchId.Reset();
		return;
	}
	if (bHasMatch)
	{
		const FString& MatchId = ActiveMatch->GetActiveMatch().MatchId;
		if (AnimatedMatchId != MatchId)
		{
			DominoUiMotion::EnterPanel(Banner);
			AnimatedMatchId = MatchId;
		}
		const FText BaseText = DominoText::Text(TEXT("You have an active match"));
		if (Caption)
		{
			Caption->SetText(Status.IsEmpty()
				? BaseText
				: FText::Format(FText::FromString(TEXT("{0}\n{1}")), BaseText, FText::FromString(Status)));
		}
	}
	else if (Caption)
	{
		Caption->SetText(FText::FromString(Status));
	}
}

void UDominoActiveMatchBannerWidget::HandleReturnClicked()
{
	if (ActiveMatch && !ActiveMatch->IsBusy())
	{
		ActiveMatch->RejoinActiveMatch();
	}
}

void UDominoActiveMatchBannerWidget::HandleDismissClicked()
{
	if (ActiveMatch && !ActiveMatch->IsBusy())
	{
		ActiveMatch->DismissActiveMatch();
	}
}
