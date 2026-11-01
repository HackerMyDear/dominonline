#include "DominonlineQAControlCenter.h"

#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominonlineQASafety.h"
#include "DominoPlayerController.h"
#include "DominoViewRig.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoCharacterPresentation.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoMainMenuWidget.h"
#include "DominoPlayerState.h"
#include "DominoGameMode.h"
#include "DominoGameState.h"
#include "DominoMatchState.h"
#include "DominoPresentationStyle.h"
#include "DominoText.h"
#include "DominoMobilePresentation.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardSubsystem.h"
#include "DominoTransportSubsystem.h"
#include "DominonlineSecureGameInstance.h"
#include "DominonlineFriendRoomSubsystem.h"
#include "DominonlineMatchRoutingSubsystem.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/AutomationTest.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/UObjectIterator.h"

namespace
{
	const TCHAR* const ModuleNames[] = {
		TEXT("MATCH CONTROL"), TEXT("DOMINO RULES"), TEXT("BOT AI"), TEXT("REWARDS & LEVELS"),
		TEXT("PROFILE & SAVEGAME"), TEXT("UI & ANIMATIONS"), TEXT("CAMERA & PRESENTATION"),
		TEXT("LOCAL MULTIPLAYER"), TEXT("NETWORK FAULTS"), TEXT("PERFORMANCE"),
		TEXT("AUTOMATED TEST RUNNER"), TEXT("LOGS & REPORTS"), TEXT("13 XAL / XƏYALİ XALLAR"), TEXT("MASTER FIX / MOBİL UX"),
		TEXT("PREMIUM TABLE / GAMEPLAY VISUALS"),TEXT("MASTER 6.0 / MULTIPLAYER")
	};

	const TCHAR* const ModuleDescriptions[] = {
		TEXT("Inspect the live local match. Start a real offline bot match only from an idle main menu with no authenticated account. Fast result fixtures are visual simulations."),
		TEXT("Run the existing Domino 101 hand rules and authoritative GameMode flow tests. The inspector reads public board, score, turn and hand-count state."),
		TEXT("Run deterministic bot decision rules and seeded complete-match simulation. Simulation results do not touch the current match or profile."),
		TEXT("Open the actual GAME-001 result widget with test-only Victory, Defeat and Level Up data. Preview and test fixtures perform no profile or server writes."),
		TEXT("Read only whether an authenticated session exists. There is no isolated QA SaveGame profile; normal profile values and credentials are not displayed here."),
		TEXT("Open the actual result preview and run responsive layout assertions. Rendered screenshot acceptance must be checked on D3D11 separately."),
		TEXT("Switch the existing local camera mode, fit the table or reset its orbit. These actions affect only this standalone local presentation."),
		TEXT("Exercise the existing in-process LocalMock protocol state and legal move/pass/round operations. This is not a four-client network test."),
		TEXT("The LocalMock disconnect and recovery controls are safe and isolated. Packet loss, reorder and duplicate-message injection are not implemented."),
		TEXT("Capture a one-shot local FPS/memory/widget snapshot or toggle Unreal stat overlays. No continuous profiler is left running by the dashboard."),
		TEXT("Dispatch selected, known-safe local automation groups. The dashboard records requests as QUEUED; final results remain in Unreal Automation/Output Log."),
		TEXT("Review the recent dashboard action history and export a sanitized local JSON and Markdown report under Saved/QA001."),
		TEXT("Canlı göstəricilər yalnız oxunur. Ssenarilər ayrıca yaddaş modelində rəsmi oyunla eyni saf xal keçidini işlədir. Aktiv hesab olduqda simulyasiya bağlıdır."),
		TEXT("Yerli kamera, fokus, jest və buraxma göstəricilərini oxu. PREMIUM MENU 2.1 vəziyyəti də yalnız oxunur. Düymələr yalnız ayrılmış Unreal avtomat testlərini işlədir; aktiv matça və hesaba toxunmur."),
		TEXT("Read-only live furniture, material, alignment, input collision, camera and lighting diagnostics. This category does not alter match, account or presentation settings."),
        TEXT("Bağlantı, otaq, növbə və sorğu vəziyyəti yalnız oxunur. Şəbəkə sessiyası bərpa edilmir və hesaba mükafat yazılmır. Tam UDP və Worker sınaqları ayrıca lokal skriptlərlə başladılır.")
	};

	const TCHAR* const ModuleStatuses[] = {
		TEXT("PARTIALLY TESTABLE"), TEXT("PARTIALLY TESTABLE"), TEXT("PARTIALLY TESTABLE"), TEXT("PARTIALLY TESTABLE"),
		TEXT("NOT IMPLEMENTED"), TEXT("PARTIALLY TESTABLE"), TEXT("PARTIALLY TESTABLE"),
		TEXT("PARTIALLY TESTABLE"), TEXT("PARTIALLY TESTABLE"), TEXT("PARTIALLY TESTABLE"),
		TEXT("PARTIALLY TESTABLE"), TEXT("PARTIALLY TESTABLE"), TEXT("LOKAL SSENARİLƏR VƏ AVTOMAT TESTLƏR"), TEXT("OXU VƏ LOKAL AVTOMAT TESTLƏR"),
		TEXT("READ ONLY"),TEXT("YALNIZ OXU / LOKAL TESTLƏR")
	};

	FString SafeModeName(const EDominoTransportMode Mode)
	{
		switch (Mode)
		{
		case EDominoTransportMode::Udp: return TEXT("UDP / REPLICATION");
		case EDominoTransportMode::CloudflareWebSocket: return TEXT("WEBSOCKET · READ ONLY");
		case EDominoTransportMode::LocalMock: return TEXT("LOCAL MOCK");
		default: return TEXT("UNKNOWN");
		}
	}
}

TSharedRef<SWidget> UDominonlineQAControlCenter::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) Build();
	return Super::RebuildWidget();
}

void UDominonlineQAControlCenter::InitializeForController(ADominoPlayerController* InController)
{
	Controller = InController;
}

void UDominonlineQAControlCenter::NativeConstruct()
{
	Super::NativeConstruct();
	LastTestStatus=DominoText::String(TEXT("NOT RUN"));
	if (!bBuilt) Build();
	bPreviousCursorVisible = Controller && Controller->bShowMouseCursor;
	if (Controller)
	{
		Controller->bShowMouseCursor = true;
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetWidgetToFocus(TakeWidget());
		Controller->SetInputMode(InputMode);
		if (NavigationItems && NavigationItems->GetChildrenCount() > 0)
			NavigationItems->GetChildAt(0)->SetKeyboardFocus();
	}
	RefreshSnapshot();
	RenderModule();
}

void UDominonlineQAControlCenter::NativeDestruct()
{
	if (Controller)
	{
		if (Controller->IsShowingMainMenu())
		{
			Controller->bShowMouseCursor = true;
			FInputModeUIOnly MenuInputMode;
			if (UDominoMainMenuWidget* Menu = Controller->GetMainMenuWidget())
				MenuInputMode.SetWidgetToFocus(Menu->TakeWidget());
			Controller->SetInputMode(MenuInputMode);
		}
		else if (bPreviousCursorVisible)
		{
			Controller->bShowMouseCursor = true;
			FInputModeGameAndUI InputMode;
			InputMode.SetHideCursorDuringCapture(false);
			Controller->SetInputMode(InputMode);
		}
		else
		{
			Controller->bShowMouseCursor = false;
			Controller->SetInputMode(FInputModeGameOnly());
		}
	}
	Controller = nullptr;
	Super::NativeDestruct();
}

void UDominonlineQAControlCenter::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FVector2D Viewport = UWidgetLayoutLibrary::GetViewportSize(this);
	UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Viewport.X), FMath::RoundToInt(Viewport.Y)));
	DiagnosticRefreshSeconds += InDeltaTime;
	if (DiagnosticRefreshSeconds >= .25f)
	{
		DiagnosticRefreshSeconds = 0.f;
		RefreshSnapshot();
		if (ActiveModule == 12 && Initial13LiveText) Initial13LiveText->SetText(FText::FromString(GetInitial13Diagnostic()));
		if (ActiveModule == 13 && UXLiveText) UXLiveText->SetText(FText::FromString(GetUXDiagnostic()));
		if (ActiveModule == 14 && PremiumVisualLiveText) PremiumVisualLiveText->SetText(FText::FromString(GetPremiumGameplayDiagnostic()));
		if (ActiveModule == 15 && Master6LiveText) Master6LiveText->SetText(FText::FromString(GetMaster6Diagnostic()));
	}
}

FReply UDominonlineQAControlCenter::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape) { CloseControlCenter(); return FReply::Handled(); }
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UDominonlineQAControlCenter::Build()
{
	if (!WidgetTree) return;
	using namespace DominoPresentationStyle;
	UCanvasPanel* Canvas = LandscapeCanvas(WidgetTree);
	DesignSize = Cast<USizeBox>(Canvas->GetParent());
	UBorder* Shade = WidgetTree->ConstructWidget<UBorder>();
	Shade->SetBrushColor(Charcoal.CopyWithNewOpacity(.88f));
	Shade->SetVisibility(ESlateVisibility::Visible);
	UCanvasPanelSlot* ShadeSlot = Canvas->AddChildToCanvas(Shade);
	ShadeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	ShadeSlot->SetOffsets(FMargin(0.f));
	ShadeSlot->SetZOrder(0);

	MainFrame = WidgetTree->ConstructWidget<UBorder>();
	Panel(MainFrame, Charcoal);
	MainFrame->SetPadding(FMargin(18.f));
	UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(MainFrame);
	FrameSlot->SetPosition(FVector2D(28.f, 22.f));
	FrameSlot->SetSize(FVector2D(1224.f, 676.f));
	FrameSlot->SetZOrder(5);

	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>();
	MainFrame->SetContent(Root);
	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>();
	BrandText(Title, 26);
	Title->SetJustification(ETextJustify::Left);
	Title->SetText(DominoText::Text(TEXT("DOMINONLINE QA CONTROL CENTER")));
	Root->AddChildToVerticalBox(Title)->SetPadding(FMargin(2.f, 0.f, 0.f, 5.f));

	EnvironmentStatus = WidgetTree->ConstructWidget<UTextBlock>();
	Text(EnvironmentStatus, 14, Muted);
	Root->AddChildToVerticalBox(EnvironmentStatus)->SetPadding(FMargin(2.f, 1.f));
	ProfileStatus = WidgetTree->ConstructWidget<UTextBlock>();
	Text(ProfileStatus, 14, AntiqueGold);
	Root->AddChildToVerticalBox(ProfileStatus)->SetPadding(FMargin(2.f, 1.f));
	MatchStatus = WidgetTree->ConstructWidget<UTextBlock>();
	Text(MatchStatus, 12, DominoPresentationStyle::Ivory); MatchStatus->SetAutoWrapText(true);
	Root->AddChildToVerticalBox(MatchStatus)->SetPadding(FMargin(2.f, 1.f, 2.f, 7.f));

	UOverlay* LayoutOverlay = WidgetTree->ConstructWidget<UOverlay>();
	Root->AddChildToVerticalBox(LayoutOverlay)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LandscapeLayout = WidgetTree->ConstructWidget<UHorizontalBox>();
	LandscapeLayout->SetVisibility(ESlateVisibility::Visible);
	LayoutOverlay->AddChildToOverlay(LandscapeLayout);
	PortraitLayout = WidgetTree->ConstructWidget<UVerticalBox>();
	PortraitLayout->SetVisibility(ESlateVisibility::Collapsed);
	LayoutOverlay->AddChildToOverlay(PortraitLayout);

	NavigationSize = WidgetTree->ConstructWidget<USizeBox>();
	NavigationSize->SetWidthOverride(220.f);
	NavigationScroll = WidgetTree->ConstructWidget<UScrollBox>();
	NavigationScroll->SetAllowOverscroll(false);
	NavigationScroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	NavigationItems = WidgetTree->ConstructWidget<UVerticalBox>();
	NavigationScroll->AddChild(NavigationItems);
	NavigationSize->SetContent(NavigationScroll);
	LandscapeLayout->AddChildToHorizontalBox(NavigationSize)->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	MobileNavigationSize = WidgetTree->ConstructWidget<USizeBox>();
	MobileNavigationSize->SetWidthOverride(684.f);
	MobileNavigationSize->SetHeightOverride(88.f);
	MobileNavigation = WidgetTree->ConstructWidget<UScrollBox>();
	MobileNavigation->SetOrientation(Orient_Horizontal);
	MobileNavigation->SetAllowOverscroll(false);
	MobileNavigation->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	MobileNavigationItems = WidgetTree->ConstructWidget<UHorizontalBox>();
	MobileNavigation->AddChild(MobileNavigationItems);
	MobileNavigationSize->SetContent(MobileNavigation);
	PortraitLayout->AddChildToVerticalBox(MobileNavigationSize)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	WorkspaceScroll = WidgetTree->ConstructWidget<UScrollBox>();
	WorkspaceScroll->SetAllowOverscroll(false);
	WorkspaceScroll->SetScrollBarVisibility(ESlateVisibility::Visible);
	USizeBox* WorkspaceSize = WidgetTree->ConstructWidget<USizeBox>();
	WorkspaceSize->SetMinDesiredHeight(480.f);
	Workspace = WidgetTree->ConstructWidget<UVerticalBox>();
	WorkspaceSize->SetContent(Workspace);
	WorkspaceScroll->AddChild(WorkspaceSize);
	LandscapeLayout->AddChildToHorizontalBox(WorkspaceScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	const FName NavHandlers[] = {TEXT("SelectMatchControl"), TEXT("SelectDominoRules"), TEXT("SelectBotAI"),
		TEXT("SelectRewards"), TEXT("SelectProfile"), TEXT("SelectUI"), TEXT("SelectCamera"),
		TEXT("SelectLocalMultiplayer"), TEXT("SelectNetworkFaults"), TEXT("SelectPerformance"),
		TEXT("SelectTestRunner"), TEXT("SelectLogs"), TEXT("SelectInitial13"), TEXT("SelectMobileUX"), TEXT("SelectPremiumVisuals"),TEXT("SelectMaster6Multiplayer")};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(ModuleNames); ++Index)
	{
		AddNavigationButton(ModuleNames[Index], NavHandlers[Index]);
	}

	UHorizontalBox* Footer = WidgetTree->ConstructWidget<UHorizontalBox>();
	Root->AddChildToVerticalBox(Footer)->SetPadding(FMargin(0.f, 7.f, 0.f, 0.f));
	auto AddFooterButton = [this, Footer](const TCHAR* Caption, FName Handler, bool bPrimary)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>();
		DominoPresentationStyle::Button(Button, bPrimary);
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::Text(Label, 15);
		if (bPrimary) Label->SetColorAndOpacity(FSlateColor::UseForeground());
		Label->SetText(DominoText::Text(Caption));
		Label->SetJustification(ETextJustify::Center);
		Button->SetContent(Label);
		FScriptDelegate Callback;
		Callback.BindUFunction(this, Handler);
		Button->OnClicked.Add(Callback);
		auto* FooterButtonSlot = Footer->AddChildToHorizontalBox(Button);
		FooterButtonSlot->SetPadding(FMargin(4.f, 0.f)); FooterButtonSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		return Button;
	};
	AddFooterButton(TEXT("RESET PREVIEW"), TEXT("HandleResetRewardPreview"), false);
	AddFooterButton(TEXT("EXPORT REPORT"), TEXT("HandleExportSanitizedReport"), false);
	AddFooterButton(TEXT("CLEAR HISTORY"), TEXT("HandleClearActivityLog"), false);
	AddFooterButton(TEXT("CLOSE QA"), TEXT("HandleClose"), true);

	TestStatus = WidgetTree->ConstructWidget<UTextBlock>();
	Text(TestStatus, 13, AntiqueGold);
	TestStatus->SetAutoWrapText(true);
	Root->AddChildToVerticalBox(TestStatus)->SetPadding(FMargin(2.f, 4.f));
	ActivityLogText = WidgetTree->ConstructWidget<UTextBlock>();
	Text(ActivityLogText, 12, Muted);
	ActivityLogText->SetAutoWrapText(true);
	auto* LogHeight = WidgetTree->ConstructWidget<USizeBox>(); LogHeight->SetHeightOverride(62.f);
	auto* LogScroll = WidgetTree->ConstructWidget<UScrollBox>(); ScrollContent(LogScroll);
	LogScroll->AddChild(ActivityLogText); LogHeight->SetContent(LogScroll);
	Root->AddChildToVerticalBox(LogHeight)->SetPadding(FMargin(2.f, 1.f));

	bBuilt = true;
	UpdateResponsiveLayout(FIntPoint(1280, 720));
}

void UDominonlineQAControlCenter::UpdateResponsiveLayout(FIntPoint Viewport)
{
	if (!DesignSize || !MainFrame || Viewport.X <= 0 || Viewport.Y <= 0 || Viewport == LastViewport) return;
	LastViewport = Viewport;
	const bool bWasPortrait = bPortrait;
	bPortrait = DominoMobilePresentation::IsPortrait(Viewport);
	const FVector2D Design = DominoMobilePresentation::DesignSize(Viewport);
	DesignSize->SetWidthOverride(Design.X);
	DesignSize->SetHeightOverride(Design.Y);
	if (UCanvasPanelSlot* FrameSlot = Cast<UCanvasPanelSlot>(MainFrame->Slot))
	{
		FrameSlot->SetPosition(bPortrait ? FVector2D(8.f, 10.f) : FVector2D(28.f, 22.f));
		FrameSlot->SetSize(bPortrait ? FVector2D(704.f, Design.Y - 20.f) : FVector2D(1224.f, 676.f));
	}
	if (NavigationSize)
	{
		NavigationSize->SetWidthOverride(220.f);
	}
	if (NavigationScroll) NavigationScroll->SetOrientation(Orient_Vertical);
	if (bPortrait != bWasPortrait && WorkspaceScroll)
	{
		WorkspaceScroll->RemoveFromParent();
		if (bPortrait && PortraitLayout)
			PortraitLayout->AddChildToVerticalBox(WorkspaceScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		else if (!bPortrait && LandscapeLayout)
			LandscapeLayout->AddChildToHorizontalBox(WorkspaceScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	if (LandscapeLayout) LandscapeLayout->SetVisibility(bPortrait ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	if (PortraitLayout) PortraitLayout->SetVisibility(bPortrait ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UDominonlineQAControlCenter::AddNavigationButton(const TCHAR* Caption, FName Handler)
{
	if (!NavigationItems || !WidgetTree) return;
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	DominoPresentationStyle::Button(Button, false);
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
	DominoPresentationStyle::Text(Label, 14);
	Label->SetColorAndOpacity(FSlateColor::UseForeground());
	Label->SetText(DominoText::Text(Caption));
	Label->SetJustification(ETextJustify::Center);
	Label->SetAutoWrapText(true);
	Button->SetContent(Label);
	ModuleButtons.Add(Button);
	FScriptDelegate Callback;
	Callback.BindUFunction(this, Handler);
	Button->OnClicked.Add(Callback);
	UVerticalBoxSlot* NavigationButtonSlot = NavigationItems->AddChildToVerticalBox(Button);
	NavigationButtonSlot->SetPadding(FMargin(2.f, 2.f));
	NavigationButtonSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	if (MobileNavigationItems)
	{
		UButton* MobileButton = WidgetTree->ConstructWidget<UButton>();
		DominoPresentationStyle::Button(MobileButton, false);
		UTextBlock* MobileLabel = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::BrandText(MobileLabel, 12);
		MobileLabel->SetColorAndOpacity(FSlateColor::UseForeground());
		MobileLabel->SetText(DominoText::Text(Caption));
		MobileLabel->SetJustification(ETextJustify::Center);
		MobileLabel->SetAutoWrapText(true);
		MobileButton->SetContent(MobileLabel);
		ModuleButtons.Add(MobileButton);
		FScriptDelegate MobileCallback;
		MobileCallback.BindUFunction(this, Handler);
		MobileButton->OnClicked.Add(MobileCallback);
		USizeBox* ButtonSize = WidgetTree->ConstructWidget<USizeBox>();
		ButtonSize->SetWidthOverride(166.f);
		ButtonSize->SetHeightOverride(66.f);
		ButtonSize->SetContent(MobileButton);
		MobileNavigationItems->AddChildToHorizontalBox(ButtonSize)->SetPadding(FMargin(2.f));
	}
}

void UDominonlineQAControlCenter::AddActionButton(UVerticalBox* Parent, const TCHAR* Caption, FName Handler, bool bPrimary)
{
	if (!Parent || !WidgetTree) return;
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	DominoPresentationStyle::Button(Button, bPrimary);
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
	DominoPresentationStyle::Text(Label, 15);
	if (bPrimary) Label->SetColorAndOpacity(FSlateColor::UseForeground());
	Label->SetText(DominoText::Text(Caption));
	Label->SetJustification(ETextJustify::Center);
	Label->SetAutoWrapText(true);
	Button->SetContent(Label);
	FScriptDelegate Callback;
	Callback.BindUFunction(this, Handler);
	Button->OnClicked.Add(Callback);
	Parent->AddChildToVerticalBox(Button)->SetPadding(FMargin(2.f, 4.f));
}

void UDominonlineQAControlCenter::AddText(UVerticalBox* Parent, const FString& Value, int32 Size, const FLinearColor& Color, float BottomPadding)
{
	if (!Parent || !WidgetTree) return;
	UTextBlock* TextWidget = WidgetTree->ConstructWidget<UTextBlock>();
	DominoPresentationStyle::Text(TextWidget, Size, Color);
	TextWidget->SetText(DominoText::Text(Value));
	TextWidget->SetAutoWrapText(true);
	Parent->AddChildToVerticalBox(TextWidget)->SetPadding(FMargin(4.f, 3.f, 4.f, BottomPadding));
}

void UDominonlineQAControlCenter::RenderModule()
{
	if (!Workspace) return;
	Workspace->ClearChildren();
	Initial13LiveText = nullptr; UXLiveText = nullptr; PremiumVisualLiveText = nullptr; Master6LiveText=nullptr; Initial13SimulationButtons.Reset();
	const int32 Index = FMath::Clamp(ActiveModule, 0, UE_ARRAY_COUNT(ModuleNames) - 1);
	for (int32 ButtonIndex = 0; ButtonIndex < ModuleButtons.Num(); ++ButtonIndex)
		DominoPresentationStyle::Button(ModuleButtons[ButtonIndex], ButtonIndex / 2 == Index);
	AddText(Workspace, ModuleNames[Index], 21, DominoPresentationStyle::AntiqueGold, 3.f);
	AddText(Workspace, DominoText::Format(TEXT("STATUS: %s"), *DominoText::String(ModuleStatuses[Index])), 13,
		Index == 4 || Index == 8 ? DominoPresentationStyle::DangerText : DominoPresentationStyle::Muted, 4.f);
	AddText(Workspace, ModuleDescriptions[Index], 15, DominoPresentationStyle::Ivory, 10.f);

	UVerticalBox* Actions = WidgetTree->ConstructWidget<UVerticalBox>();
	Workspace->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0.f, 4.f));
	if (Index == 0)
	{
		AddText(Workspace, GetMatchSnapshot(), 14, DominoPresentationStyle::Muted, 5.f);
		AddActionButton(Actions, TEXT("REFRESH MATCH SNAPSHOT"), TEXT("HandleRefresh"));
		AddActionButton(Actions, TEXT("START OFFLINE BOT MATCH"), TEXT("HandleStartOfflineBotMatch"), true);
		AddActionButton(Actions, TEXT("RUN SEEDED 10-MATCH SIMULATION"), TEXT("HandleRunCurrentMatchSimulation"));
		AddActionButton(Actions, TEXT("RUN ISOLATED FAST MATCH COMPLETION TEST"), TEXT("HandleRunFastMatchCompletionTest"));
		AddText(Workspace, TEXT("Fast Victory/Defeat completion is NOT IMPLEMENTED as reward integration; previews stay simulated."), 13, DominoPresentationStyle::DangerText);
	}
	else if (Index == 1)
	{
		AddActionButton(Actions, TEXT("RUN AUTHORITATIVE GAME FLOW TEST"), TEXT("HandleRunRulesTests"), true);
		AddActionButton(Actions, TEXT("RUN HAND RULES TEST"), TEXT("HandleRunHandRulesTest"));
	}
	else if (Index == 2)
	{
		AddActionButton(Actions, TEXT("RUN BOT DECISION TEST"), TEXT("HandleRunBotTests"), true);
		AddActionButton(Actions, TEXT("RUN FULL-MATCH BATCH"), TEXT("HandleRunCurrentMatchSimulation"));
		AddText(Workspace, TEXT("Batch presets beyond the existing seeded automation are NOT IMPLEMENTED in the dashboard."), 13, DominoPresentationStyle::Muted);
	}
	else if (Index == 3)
	{
		AddActionButton(Actions, TEXT("PREVIEW VICTORY"), TEXT("HandlePreviewVictory"), true);
		AddActionButton(Actions, TEXT("PREVIEW DEFEAT"), TEXT("HandlePreviewDefeat"));
		AddActionButton(Actions, TEXT("PREVIEW LEVEL UP"), TEXT("HandlePreviewLevelUp"));
		AddActionButton(Actions, TEXT("RUN PREVIEW NO-WRITE TEST"), TEXT("HandleRunRewardTests"));
		AddText(Workspace, TEXT("Isolated QA reward SaveGame and persisted Fast Match transactions: NOT IMPLEMENTED. Production account/balance mutations are disabled."), 13, DominoPresentationStyle::DangerText);
	}
	else if (Index == 4)
	{
		AddText(Workspace, TEXT("PROFILE DATA AND AUTH TOKENS ARE NEVER DISPLAYED IN THIS PANEL."), 14, DominoPresentationStyle::AntiqueGold);
		AddText(Workspace, TEXT("There is no disposable local QA profile slot or normal XP/Coin SaveGame pipeline."), 14, DominoPresentationStyle::DangerText);
		AddActionButton(Actions, TEXT("RUN ISOLATED ACCOUNT FIXTURE TESTS"), TEXT("HandleRunProfileTests"), true);
		AddActionButton(Actions, TEXT("EXPORT SANITIZED STATUS REPORT"), TEXT("HandleExportSanitizedReport"));
	}
	else if (Index == 5)
	{
		AddActionButton(Actions, TEXT("OPEN REAL VICTORY RESULT PREVIEW"), TEXT("HandlePreviewVictory"), true);
		AddActionButton(Actions, TEXT("OPEN REAL DEFEAT RESULT PREVIEW"), TEXT("HandlePreviewDefeat"));
		AddActionButton(Actions, TEXT("OPEN REAL LEVEL-UP PREVIEW"), TEXT("HandlePreviewLevelUp"));
		AddActionButton(Actions, TEXT("RUN RESPONSIVE LAYOUT ASSERTIONS"), TEXT("HandleRunResponsiveUITest"));
	}
	else if (Index == 6)
	{
		AddActionButton(Actions, TEXT("TOGGLE TABLE / SEATED CAMERA"), TEXT("HandleToggleCameraMode"), true);
		AddActionButton(Actions, TEXT("FIT TABLE"), TEXT("HandleFitCamera"));
		AddActionButton(Actions, TEXT("RESET CAMERA ORBIT"), TEXT("HandleResetCamera"));
		AddActionButton(Actions, TEXT("RUN CAMERA MODE TEST"), TEXT("HandleRunCameraTests"));
	}
	else if (Index == 7)
	{
		AddActionButton(Actions, TEXT("START ISOLATED LOCAL MOCK"), TEXT("HandleStartLocalMock"), true);
		AddActionButton(Actions, TEXT("ADVANCE MOCK LEGAL MOVE"), TEXT("HandleAdvanceLocalMockMove"));
		AddActionButton(Actions, TEXT("ADVANCE MOCK PASS"), TEXT("HandleAdvanceLocalMockPass"));
		AddActionButton(Actions, TEXT("COMPLETE MOCK ROUND"), TEXT("HandleCompleteLocalMockRound"));
		AddActionButton(Actions, TEXT("RUN LOCAL MOCK PROTOCOL TEST"), TEXT("HandleRunTransportTests"));
		AddText(Workspace, TEXT("This is an in-process LocalMock fixture, not four local clients or an actual UDP/WebSocket room."), 13, DominoPresentationStyle::Muted);
	}
	else if (Index == 8)
	{
		AddActionButton(Actions, TEXT("SIMULATE LOCAL MOCK DISCONNECT"), TEXT("HandleSimulateLocalMockDisconnect"), true);
		AddActionButton(Actions, TEXT("RECOVER LOCAL MOCK"), TEXT("HandleRecoverLocalMock"));
		AddActionButton(Actions, TEXT("CLEAR LOCAL MOCK TRANSPORT"), TEXT("HandleDisconnectLocalMock"));
		AddActionButton(Actions, TEXT("RUN TRANSPORT RECOVERY TEST"), TEXT("HandleRunTransportTests"));
		AddText(Workspace, TEXT("Packet loss, duplication, reorder, delayed snapshot and stale-sequence injection: NOT IMPLEMENTED."), 13, DominoPresentationStyle::DangerText);
	}
	else if (Index == 9)
	{
		AddActionButton(Actions, TEXT("CAPTURE PERFORMANCE SNAPSHOT"), TEXT("HandleCapturePerformanceSnapshot"), true);
		AddActionButton(Actions, TEXT("TOGGLE FPS OVERLAY"), TEXT("HandleToggleStatFPS"));
		AddActionButton(Actions, TEXT("TOGGLE FRAME-TIME OVERLAY"), TEXT("HandleToggleStatUnit"));
		AddText(Workspace, TEXT("No continuous trace or memory profiler runs in the background."), 13, DominoPresentationStyle::Muted);
	}
	else if (Index == 10)
	{
		AddActionButton(Actions, TEXT("RUN DOMINO RULES"), TEXT("HandleRunRulesTests"), true);
		AddActionButton(Actions, TEXT("RUN BOT DECISIONS"), TEXT("HandleRunBotTests"));
		AddActionButton(Actions, TEXT("RUN GAME-001 REWARD SAFETY"), TEXT("HandleRunRewardTests"));
		AddActionButton(Actions, TEXT("RUN RESPONSIVE UI"), TEXT("HandleRunResponsiveUITest"));
		AddActionButton(Actions, TEXT("RUN LOCAL TRANSPORT"), TEXT("HandleRunTransportTests"));
		AddActionButton(Actions, TEXT("RUN SEEDED MATCH BATCH"), TEXT("HandleRunCurrentMatchSimulation"));
		AddText(Workspace, TEXT("Only explicit local fixture/unit test groups are dispatched. Live, Visual and Admin tests are excluded."), 13, DominoPresentationStyle::Muted);
	}
	else if (Index == 12)
	{
		Initial13LiveText = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::Text(Initial13LiveText,14);
		Initial13LiveText->SetAutoWrapText(true);
		Initial13LiveText->SetText(FText::FromString(GetInitial13Diagnostic()));
		Workspace->AddChildToVerticalBox(Initial13LiveText)->SetPadding(FMargin(4,4,4,10));
		const TCHAR* Captions[] = {TEXT("12 + 10 + 13 → 35 XAL"),TEXT("12 + 10 + 9 → SIFIR"),
			TEXT("12 + 10 → RƏQİB 8"),TEXT("RƏQİB 8 + 13 → 21 XAL"),TEXT("8 + 7 + 6 → SIFIR"),
			TEXT("13 XAL → DƏRHAL AÇILIŞ"),TEXT("1–1 QOŞA BAŞLANĞICI"),TEXT("BÜTÜN SSENARİLƏRİ YOXLA"),TEXT("SİMULYASİYANI SIFIRLA")};
		const FName Handlers[] = {TEXT("HandleInitial13Commit35"),TEXT("HandleInitial13Expire31"),TEXT("HandleInitial13Interrupt"),
			TEXT("HandleInitial13Opponent21"),TEXT("HandleInitial13Expire21"),TEXT("HandleInitial13Immediate"),TEXT("HandleInitial13Opening"),
			TEXT("HandleInitial13All"),TEXT("HandleInitial13Reset")};
		for (int32 I=0;I<UE_ARRAY_COUNT(Captions);++I)
		{
			AddActionButton(Workspace,Captions[I],Handlers[I]);
			Initial13SimulationButtons.Add(Cast<UButton>(Workspace->GetChildAt(Workspace->GetChildrenCount()-1)));
		}
		AddActionButton(Workspace,TEXT("13 XAL AVTOMAT TESTLƏRİNİ NÖVBƏYƏ ƏLAVƏ ET"),TEXT("HandleInitial13Automation"));
		if (!Initial13Output.IsEmpty()) AddText(Workspace,Initial13Output,14,DominoPresentationStyle::Ivory);
	}
	else if (Index == 13)
	{
		UXLiveText = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::Text(UXLiveText, 14);
		UXLiveText->SetAutoWrapText(true);
		UXLiveText->SetText(FText::FromString(GetUXDiagnostic()));
		Workspace->AddChildToVerticalBox(UXLiveText)->SetPadding(FMargin(4, 4, 4, 12));
		AddActionButton(Actions, TEXT("KAMERA / 4 OTURACAQ"), TEXT("HandleUXCameraTests"), true);
		AddActionButton(Actions, TEXT("MENYU KEÇİDLƏRİ"), TEXT("HandleUXMenuTests"));
		AddActionButton(Actions, TEXT("ƏL SIRALAMASI"), TEXT("HandleUXHandTests"));
		AddActionButton(Actions, TEXT("DAŞ SÜRÜŞDÜRMƏ"), TEXT("HandleUXDragTests"));
		AddActionButton(Actions, TEXT("BÜTÜN UX TESTLƏRİ"), TEXT("HandleUXAllTests"));
	}
	else if (Index == 14)
	{
		PremiumVisualLiveText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PremiumTableVisualDiagnostic"));
		DominoPresentationStyle::Text(PremiumVisualLiveText, 14);
		PremiumVisualLiveText->SetAutoWrapText(true);
		PremiumVisualLiveText->SetText(FText::FromString(GetPremiumGameplayDiagnostic()));
		Workspace->AddChildToVerticalBox(PremiumVisualLiveText)->SetPadding(FMargin(4,4,4,12));
	}
	else if(Index==15)
    {
        Master6LiveText=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("Master6MultiplayerDiagnostic"));
        DominoPresentationStyle::Text(Master6LiveText,14);Master6LiveText->SetAutoWrapText(true);
        Master6LiveText->SetText(FText::FromString(GetMaster6Diagnostic()));
        Workspace->AddChildToVerticalBox(Master6LiveText)->SetPadding(FMargin(4,4,4,12));
        AddActionButton(Actions,TEXT("LOKAL MASTER 6.0 TESTLƏRİ"),TEXT("HandleMaster6Tests"));
    }
	else
	{
		AddActionButton(Actions, TEXT("REFRESH ENVIRONMENT AND MATCH STATUS"), TEXT("HandleRefresh"), true);
		AddActionButton(Actions, TEXT("EXPORT SANITIZED JSON + MARKDOWN"), TEXT("HandleExportSanitizedReport"));
		AddActionButton(Actions, TEXT("CLEAR LOCAL ACTION HISTORY"), TEXT("HandleClearActivityLog"));
	}

	RefreshSnapshot();
	if (TestStatus) TestStatus->SetText(DominoText::Text(DominoText::Format(TEXT("TEST RUNNER: %s"), *LastTestStatus)));
	if (ActivityLogText)
	{
		FString Combined;
		for (const FString& Entry : ActivityLog) Combined += Entry + TEXT("\n");
		ActivityLogText->SetText(DominoText::Text(Combined.IsEmpty() ? TEXT("ACTIVITY: No QA action yet.") : Combined));
	}
}

FString UDominonlineQAControlCenter::GetPremiumGameplayDiagnostic() const
{
	if (!Controller || !GetWorld()) return TEXT("No local controller/world.");
	FString Result;
	for (TActorIterator<ADominoCafeEnvironmentV2> It(GetWorld()); It; ++It)
	{
		Result = It->GetPremiumVisualDiagnostic();
		break;
	}
	if (Result.IsEmpty()) Result = TEXT("Premium cafe environment: MISSING");
	int32 Width = 0, Height = 0;
	Controller->GetViewportSize(Width, Height);
	const ADominoPlayerState* Player = Controller->GetPlayerState<ADominoPlayerState>();
	const ADominoViewRig* Rig = Controller->GetViewRig();
	const ADominoGameState* State = GetWorld()->GetGameState<ADominoGameState>();
	Result += FString::Printf(TEXT("\nLocal authoritative seat: %d · local hand maps to near edge\nCamera: %s · near anchor: %s\nViewport: %d x %d · aspect %.3f\nPublic chain tiles: %d · board/input coordinates unchanged"),
		Player ? Player->SeatIndex : INDEX_NONE,
		Controller->GetViewMode() == EDominoViewMode::ClassicTable ? TEXT("CLASSIC TABLE") : TEXT("IMMERSIVE SEATED"),
		Rig && Rig->LocalSeatAnchor ? *Rig->LocalSeatAnchor->GetRelativeLocation().ToString() : TEXT("MISSING"),
		Width, Height, Height > 0 ? float(Width) / Height : 0.f, State ? State->PublicPlayedTiles.Num() : 0);
	int32 Count=0;
	for(TActorIterator<ADominoCharacterPresentation> It(GetWorld());It && Count<3;++It)
	{
		if(It->GetRole()==EDominoCharacterRole::Invalid) continue;
		TArray<USkeletalMeshComponent*> Meshes; It->GetComponents(Meshes);
		for(const auto* Mesh:Meshes)
		{
            const int32 SkinSlot=Mesh->GetMaterialIndex(TEXT("M_Stage5_Skin"));
            UMaterialInterface* Skin=SkinSlot!=INDEX_NONE?Mesh->GetMaterial(SkinSlot):nullptr;
			if(!Skin) continue;
			FLinearColor Tint; Skin->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Color")),Tint);
			Result+=FString::Printf(TEXT("\nSeat %d skin: %s · tint %s"),It->GetAssignedSeatIndex(),*Skin->GetBaseMaterial()->GetName(),*Tint.ToString());
			++Count; break;
		}
	}
	return Result;
}

void UDominonlineQAControlCenter::RefreshSnapshot()
{
	if (!Controller) return;
	UWorld* World = GetWorld();
	const bool bSafeContext = World && DominonlineQASafety::CanOpen(World->WorldType == EWorldType::PIE,
		World->GetNetMode(), Controller->IsLocalController(), UE_BUILD_SHIPPING);
	if (EnvironmentStatus)
	{
		EnvironmentStatus->SetText(DominoText::Text(bSafeContext
			? TEXT("ENVIRONMENT: Unreal Editor · Standalone PIE · Local only · Non-Shipping")
			: TEXT("ENVIRONMENT: BLOCKED — requires Standalone PIE")));
	}
	if (ProfileStatus)
	{
		ProfileStatus->SetText(DominoText::Text(HasAuthenticatedSession()
			? TEXT("PROFILE: Authenticated session detected · READ ONLY · match/mock mutations locked")
			: TEXT("PROFILE: No authenticated session · offline-only QA")));
	}
	if (MatchStatus) MatchStatus->SetText(DominoText::Text(GetMatchSnapshot()));
	const bool bCanSimulate = DominonlineQASafety::CanRunInitial13Simulation(bSafeContext,HasAuthenticatedSession());
	for (UButton* Button : Initial13SimulationButtons) if (Button) Button->SetIsEnabled(bCanSimulate);
}

bool UDominonlineQAControlCenter::IsSafeContext(FString& OutReason) const
{
	OutReason.Empty();
	UWorld* World = GetWorld();
	if (!Controller || !World || !DominonlineQASafety::CanOpen(World->WorldType == EWorldType::PIE,
		World->GetNetMode(), Controller->IsLocalController(), UE_BUILD_SHIPPING))
	{
		OutReason = TEXT("BLOCKED: dashboard actions require a local Standalone PIE controller.");
		return false;
	}
	return true;
}

bool UDominonlineQAControlCenter::HasAuthenticatedSession() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UDominonlineAccountSubsystem* Account = GameInstance ? GameInstance->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
	return Account && Account->HasSession();
}

FString UDominonlineQAControlCenter::GetUXDiagnostic() const
{
	if (!Controller) return TEXT("Yerli controller yoxdur.");
	const ADominoPlayerState* Seat = Controller->GetPlayerState<ADominoPlayerState>();
	const UDominoPrototypeHUDWidget* HUD = Controller->GetPrototypeHUDWidget();
	const UDominoMainMenuWidget* Menu = Controller->GetMainMenuWidget();
	const FIntPoint Viewport = Controller->GetPresentationViewport();
	const bool bFocused = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetKeyboardFocusedWidget().IsValid();
	const FString UXState = FString::Printf(TEXT("Oturacaq: %d · Kamera: %s (sabit yerli V2 çərçivə)\n")
		TEXT("Giriş rejimi: QA açıq — GameAndUI · Fokus: %s\n")
		TEXT("Bloklayıcılar: QA=%s · hesab modalı=%s · oyun ayarları=%s · hesab üst qatı keçidlidir=%s\n")
		TEXT("Əl jesti: %s · Masa sürüşdürməsi: %s\n")
		TEXT("Son buraxma: %s · Sürüşdürmə ilə göndərilən gedişlər: %d\n")
		TEXT("Ekran: %d×%d · DPI: %.2f\n")
		TEXT("Testlər ayrı yaddaşda işləyir; aktiv matça və hesaba müdaxilə etmir."),
		Seat ? Seat->SeatIndex : INDEX_NONE,
		Controller->GetViewMode() == EDominoViewMode::ClassicTable ? TEXT("MASA") : TEXT("OTURACAQ"),
		bFocused ? TEXT("VAR") : TEXT("YOX"), TEXT("BƏLİ"),
		Menu && Menu->IsAccountModalBlocking() ? TEXT("AÇIQ") : TEXT("BAĞLI"),
		HUD && HUD->IsSettingsVisible() ? TEXT("AÇIQ") : TEXT("BAĞLI"),
		Menu && Menu->IsAccountLayerPassThrough() ? TEXT("BƏLİ") : TEXT("YOX"),
		HUD ? *HUD->GetHandGestureStateName() : TEXT("YOX"),
		HUD && HUD->GetHandGestureStateName() == TEXT("BOARD DRAG") ? TEXT("AKTİV") : TEXT("YOX"),
		HUD ? *HUD->GetLastDropValidation() : TEXT("YOX"),
		HUD ? HUD->GetDragSubmittedMoveCount() : 0,
		Viewport.X, Viewport.Y, UWidgetLayoutLibrary::GetViewportScale(this));
	const TSharedPtr<SWidget> FocusOwner = FSlateApplication::IsInitialized()
		? FSlateApplication::Get().GetKeyboardFocusedWidget() : nullptr;
	const ADominoViewRig* MenuRig = Controller->GetViewRig();
	const UGameUserSettings* RenderSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	const FString QualityTier = RenderSettings
		? FString::Printf(TEXT("%s / %d"), PLATFORM_ANDROID ? TEXT("MOBİL") : TEXT("DESKTOP"), RenderSettings->GetOverallScalabilityLevel())
		: TEXT("NAMƏLUM");
	const TCHAR* CameraState = TEXT("YOX");
	if (MenuRig)
	{
		switch (MenuRig->GetMenuCameraState())
		{
		case EDominoMenuCameraState::Off: CameraState = TEXT("BAĞLI"); break;
		case EDominoMenuCameraState::Establishing: CameraState = TEXT("GENİŞ KADR"); break;
		case EDominoMenuCameraState::Approaching: CameraState = TEXT("YAXINLAŞIR"); break;
		case EDominoMenuCameraState::Idle: CameraState = TEXT("MASA"); break;
		case EDominoMenuCameraState::ModeSelection: CameraState = TEXT("OYUN NÖVLƏRİ"); break;
		}
	}
	return UXState + FString::Printf(TEXT("\nPREMIUM MENU 3.0 / CINEMATIC — YALNIZ OXU\n")
		TEXT("Menyu: %s · Panel: %s · Tərtibat: %s\n")
		TEXT("Kamera: %s · İrəliləyiş: %.0f%% · UI keçidi: %s\n")
		TEXT("Fokus sahibi: %s · Keyfiyyət: %s\n")
		TEXT("Təhlükəsiz zona: Windows PIE cihaz kənarlarını ölçmür."),
		Menu ? TEXT("VAR") : TEXT("YOX"),
		Menu && Menu->IsShowingSubPanel() ? *Menu->GetLastPanelName() : TEXT("BAĞLI"),
		Viewport.Y > Viewport.X ? TEXT("PORTRET") : TEXT("LANDŞAFT"),
		CameraState, MenuRig ? MenuRig->GetMenuCameraProgress() * 100.f : 0.f,
		Menu ? *Menu->GetPresentationTransitionStateForQA() : TEXT("YOX"),
		FocusOwner.IsValid() ? *FocusOwner->GetTypeAsString() : TEXT("YOX"),
		*QualityTier);
}

FString UDominonlineQAControlCenter::GetInitial13Diagnostic() const
{
	const UDominoTransportSubsystem* Transport = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
	if (Transport && Transport->GetTransportMode() != EDominoTransportMode::Udp)
	{
		return FString::Printf(TEXT("CANLI 13 XAL: ƏLÇATMAZ · daşıma rejimi %s-dir; yalnız UDP/Replication matçı oxunur."),
			*DominoText::String(SafeModeName(Transport->GetTransportMode())));
	}
	const UWorld* World = GetWorld();
	const ADominoGameState* State = World ? World->GetGameState<ADominoGameState>() : nullptr;
	if (!State || !State->Initial13.bAvailable)
		return TEXT("CANLI 13 XAL: AKTİV/SONA ÇATMIŞ MATÇ YOXDUR · canlı xal vəziyyəti yoxdur.");

	const auto& Live = State->Initial13;
	const TCHAR* Team = Live.PhantomTeam == 0 ? TEXT("A") : Live.PhantomTeam == 1 ? TEXT("B") : TEXT("—");
	const TCHAR* LastTeam = Live.LastScoringTeam == 0 ? TEXT("A") : Live.LastScoringTeam == 1 ? TEXT("B") : TEXT("—");
	const TCHAR* Opening = Live.bActive ? TEXT("Hər yeni əl [1|1] sahibindən") : TEXT("Normal əvvəlki qalib / set Qoşa dövrü");
	FString OpeningText = Opening;
	if (!Live.bActive && State->RequiredStartingDoublePip != INDEX_NONE)
		OpeningText = FString::Printf(TEXT("Normal set dövrü: [%d|%d] sahibi"), State->RequiredStartingDoublePip, State->RequiredStartingDoublePip);
	const FString Phase = Live.bActive ? TEXT("AKTİV") : Live.bFirstOfficialScoreCommitted ? TEXT("TAMAMLANIB") : TEXT("AKTİV MATÇ · İLK ƏL GÖZLƏNİR");
	return FString::Printf(TEXT("CANLI 13 XAL: %s\nRəsmi hesab A/B: %d:%d\nXəyali balans: komanda %s · %d xal · %d/3 ardıcıl xallı əl\nHədd: bir əl üzrə yekun mükafat ≥13 (tie-carry daxil)\nAçılış: %s\nSon əl: ID %lld · komanda %s · yekun mükafat %d · rəsmi +%d\nSəbəb: %s"),
		*Phase, Live.OfficialTeamA, Live.OfficialTeamB, Team, Live.PhantomPoints, Live.ConsecutiveHands,
		*OpeningText, Live.LastProcessedHandId, LastTeam, Live.LastHandAward, Live.LastOfficialAward,
		*Live.LastTransitionReason);
}

bool UDominonlineQAControlCenter::CanRunInitial13(FString& Reason) const
{
	if (!IsSafeContext(Reason)) return false;
	if (!DominonlineQASafety::CanRunInitial13Simulation(true, HasAuthenticatedSession()))
	{
		Reason = TEXT("BLOCKED: aktiv hesab zamanı 13 xal simulyasiyası bağlıdır.");
		return false;
	}
	return true;
}

void UDominonlineQAControlCenter::RecordInitial13Result(const FDominoInitial13ScenarioResult& Result)
{
	Initial13History.Add(Result);
	if (Initial13History.Num() > 64) Initial13History.RemoveAt(0, Initial13History.Num() - 64);
	if (Result.Status == TEXT("PASS") || Result.Status == TEXT("FAIL") || Result.Status == TEXT("BLOCKED"))
		LastTestStatus = Result.Status;
	AppendActivity(FString::Printf(TEXT("13 xal %s · %s · %s"), *Result.TestId, *Result.Status, *Result.Reason), Result.Status == TEXT("FAIL") || Result.Status == TEXT("BLOCKED"));
}

void UDominonlineQAControlCenter::RunInitial13Scenario(int32 Index)
{
	FString Reason;
	if (!CanRunInitial13(Reason))
	{
		FDominoInitial13ScenarioResult Blocked;
		Blocked.TestId = FString::Printf(TEXT("GAME003.SCENARIO.%02d"), Index + 1);
		Blocked.TimestampUTC = FDateTime::UtcNow().ToIso8601(); Blocked.Status = TEXT("BLOCKED");
		Blocked.Input = FString::Printf(TEXT("Ssenari %d"), Index + 1); Blocked.Expected = TEXT("İzolyasiya edilmiş Standalone PIE, hesab yoxdur");
		Blocked.Actual = TEXT("İcra edilmədi"); Blocked.Reason = Reason; RecordInitial13Result(Blocked);
		Initial13Output = Blocked.ToDisplayString();
		if (ActiveModule == 12) RenderModule();
		return;
	}
	const FDominoInitial13ScenarioResult Result = DominoInitial13Scenarios::Run(Index, Initial13Simulator, Initial13SimulatorScores);
	RecordInitial13Result(Result);
	Initial13Output = Result.ToDisplayString();
	if (ActiveModule == 12) { RenderModule(); if (WorkspaceScroll) WorkspaceScroll->ScrollToEnd(); }
}

void UDominonlineQAControlCenter::SelectInitial13()
{
	ActiveModule = 12; RenderModule();
	if (WorkspaceScroll) WorkspaceScroll->ScrollToStart();
}

void UDominonlineQAControlCenter::HandleInitial13Commit35() { RunInitial13Scenario(0); }
void UDominonlineQAControlCenter::HandleInitial13Expire31() { RunInitial13Scenario(1); }
void UDominonlineQAControlCenter::HandleInitial13Interrupt() { RunInitial13Scenario(2); }
void UDominonlineQAControlCenter::HandleInitial13Opponent21() { RunInitial13Scenario(3); }
void UDominonlineQAControlCenter::HandleInitial13Expire21() { RunInitial13Scenario(4); }
void UDominonlineQAControlCenter::HandleInitial13Immediate() { RunInitial13Scenario(5); }
void UDominonlineQAControlCenter::HandleInitial13Opening() { RunInitial13Scenario(6); }

void UDominonlineQAControlCenter::HandleInitial13All()
{
	FString Reason;
	if (!CanRunInitial13(Reason))
	{
		FDominoInitial13ScenarioResult Blocked;
		Blocked.TestId = TEXT("GAME003.SCENARIO.ALL"); Blocked.TimestampUTC = FDateTime::UtcNow().ToIso8601();
		Blocked.Status = TEXT("BLOCKED"); Blocked.Input = TEXT("Bütün 7 saf ssenari");
		Blocked.Expected = TEXT("İzolyasiya edilmiş Standalone PIE, hesab yoxdur"); Blocked.Actual = TEXT("İcra edilmədi"); Blocked.Reason = Reason;
		RecordInitial13Result(Blocked); Initial13Output = Blocked.ToDisplayString(); RenderModule(); return;
	}
	int32 Passed = 0;
	FString Output;
	for (int32 Index = 0; Index < DominoInitial13Scenarios::Count; ++Index)
	{
		const auto Result = DominoInitial13Scenarios::Run(Index, Initial13Simulator, Initial13SimulatorScores);
		Passed += Result.IsPass() ? 1 : 0;
		RecordInitial13Result(Result);
		Output += Result.ToDisplayString() + TEXT("\n\n");
	}
	Initial13Output = FString::Printf(TEXT("YEKUN: %d/%d PASS · %d FAIL\n\n%s"), Passed, DominoInitial13Scenarios::Count,
		DominoInitial13Scenarios::Count - Passed, *Output);
	LastTestStatus = Passed == DominoInitial13Scenarios::Count ? TEXT("PASS") : TEXT("FAIL");
	RenderModule(); if (WorkspaceScroll) WorkspaceScroll->ScrollToEnd();
}

void UDominonlineQAControlCenter::HandleInitial13Reset()
{
	FString Reason;
	if (!CanRunInitial13(Reason))
	{
		AppendActivity(Reason, true); return;
	}
	Initial13Simulator.ResetForNewMatch(); Initial13SimulatorScores.Reset();
	FDominoInitial13ScenarioResult Result;
	Result.TestId = TEXT("GAME003.SIMULATION.RESET"); Result.TimestampUTC = FDateTime::UtcNow().ToIso8601();
	Result.Status = TEXT("RESET"); Result.Input = TEXT("Simulyasiyanı sıfırla");
	Result.Expected = TEXT("Rəsmi A/B 0:0 · xəyali komanda — · xal 0 · sayğac 0/3 · mərhələ AKTİV · başlanğıc [1|1]");
	Result.Actual = DominoInitial13Scenarios::DescribeState(Initial13Simulator, Initial13SimulatorScores);
	Result.Reason = TEXT("Yalnız QA-nın yaddaşdakı modeli sıfırlandı; canlı matç və profil toxunulmadı");
	RecordInitial13Result(Result); Initial13Output = Result.ToDisplayString();
	if (ActiveModule == 12) { RenderModule(); if (WorkspaceScroll) WorkspaceScroll->ScrollToEnd(); }
}

void UDominonlineQAControlCenter::HandleInitial13Automation()
{
	FString Reason;
	if (!CanRunInitial13(Reason)) { AppendActivity(Reason, true); return; }
	RunAutomationTest(TEXT("StartsWith:Dominonline.Initial13Point"));
	FDominoInitial13ScenarioResult Queued;
	Queued.TestId = TEXT("Dominonline.Initial13Point"); Queued.TimestampUTC = FDateTime::UtcNow().ToIso8601();
	Queued.Status = LastTestStatus.StartsWith(TEXT("QUEUED")) ? TEXT("QUEUED") : TEXT("BLOCKED");
	Queued.Input = TEXT("UE automation filter"); Queued.Expected = TEXT("Yekun Automation nəticəsi mühərrikdə tamamlandıqdan sonra");
	Queued.Actual = Queued.Status == TEXT("QUEUED") ? TEXT("Növbəyə əlavə edildi") : TEXT("İcraçı qəbul etmədi");
	Queued.Reason = Queued.Status == TEXT("QUEUED") ? TEXT("QUEUED yekun PASS demək deyil; Automation/Output Log-da nəticəni yoxlayın") : TEXT("Təhlükəsiz Standalone PIE kontekstində növbəyə əlavə edilmədi");
	RecordInitial13Result(Queued); Initial13Output = Queued.ToDisplayString();
	if (ActiveModule == 12) RenderModule();
}

FString UDominonlineQAControlCenter::GetMatchSnapshot() const
{
	const UWorld* World = GetWorld();
	const ADominoGameState* State = World ? World->GetGameState<ADominoGameState>() : nullptr;
	const UDominoTransportSubsystem* Transport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
	if (!State)
	{
		return DominoText::Format(TEXT("MATCH: no local Domino match · TRANSPORT: %s"),
			Transport ? *DominoText::String(SafeModeName(Transport->GetTransportMode())) : *DominoText::String(TEXT("unavailable")));
	}
	const UEnum* PhaseEnum = StaticEnum<EDominoGameplayPhase>();
	const FString Phase = DominoText::String(PhaseEnum ? PhaseEnum->GetNameStringByValue(static_cast<int64>(State->GameplayPhase)) : TEXT("unknown"));
	return DominoText::Format(TEXT("MATCH: phase=%s · score=%d:%d · wins=%d:%d / target=%d · turn=%d · board=%d · hand-counts=%d · complete=%s · TRANSPORT=%s"),
		*Phase, State->TeamASetScore, State->TeamBSetScore, State->TeamAMatchWins, State->TeamBMatchWins,
		State->MatchTarget, State->CurrentPlayerIndex, State->PublicPlayedTiles.Num(), State->PublicSeatHandCounts.Num(),
		*DominoText::String(State->bMatchComplete ? TEXT("yes") : TEXT("no")),
		Transport ? *DominoText::String(SafeModeName(Transport->GetTransportMode())) : *DominoText::String(TEXT("unavailable")));
}

void UDominonlineQAControlCenter::AppendActivity(const FString& Message, bool bError)
{
	const FString Prefix = bError ? TEXT("[BLOKLANIB] ") : TEXT("");
	ActivityLog.Insert(FString::Printf(TEXT("%s%s %s"), *FDateTime::Now().ToString(TEXT("%H:%M:%S")), *Prefix, *DominoText::String(Message)), 0);
	if (ActivityLog.Num() > 10) ActivityLog.SetNum(10);
	if (TestStatus) TestStatus->SetText(DominoText::Text(DominoText::Format(TEXT("TEST RUNNER: %s"), *LastTestStatus)));
	if (ActivityLogText)
	{
		FString Combined;
		for (const FString& Entry : ActivityLog) Combined += Entry + TEXT("\n");
		ActivityLogText->SetText(DominoText::Text(Combined));
	}
}

void UDominonlineQAControlCenter::RunAutomationTest(const TCHAR* TestName)
{
	static const TCHAR* SafeTests[] = {
		TEXT("Dominonline.DominoGameFlow"), TEXT("Dominonline.DominoHandRules"),
		TEXT("Dominonline.OfflineBot.DecisionRules"), TEXT("Dominonline.Simulation.FullMatchBatch"),
		TEXT("Dominonline.FastMatch.Isolated.GameModeCompletion"),
		TEXT("Dominonline.RewardPreview.Unit.NoPersistentProfileMutation"), TEXT("Dominonline.Reward.Unit"),
		TEXT("Dominonline.Account.Unit"), TEXT("Dominonline.AndroidHotfix.Unit.ResponsiveLayout"),
		TEXT("Dominonline.DominoViewMode"), TEXT("Dominonline.Transport.LocalMockProtocolFlow"),
		TEXT("Dominonline.QA.ControlCenter.SafetyGates"), TEXT("StartsWith:Dominonline.Initial13Point"),
		TEXT("StartsWith:Dominonline.MasterFix001.Camera"), TEXT("StartsWith:Dominonline.MasterFix001.Menu"),
		TEXT("StartsWith:Dominonline.MasterFix001.Hand"), TEXT("StartsWith:Dominonline.MasterFix001.Drag"),
		TEXT("StartsWith:Dominonline.MasterFix001"),TEXT("StartsWith:Dominonline.Master6.Unit")
	};
	bool bIsWhitelisted = false;
	for (const TCHAR* SafeTest : SafeTests) bIsWhitelisted |= FCString::Stricmp(TestName, SafeTest) == 0;
	FString Reason;
	if (!bIsWhitelisted || !IsSafeContext(Reason))
	{
		AppendActivity(bIsWhitelisted ? Reason : TEXT("Blocked unlisted automation test name."), true);
		LastTestStatus = TEXT("BLOCKED");
		return;
	}
	if (GEngine && GetWorld())
	{
		const FString Command = FString::Printf(TEXT("Automation RunTests %s"), TestName);
		if (GEngine->Exec(GetWorld(), *Command))
		{
			LastTestStatus = DominoText::Format(TEXT("QUEUED · %s · inspect Automation/Output Log for final result"), TestName);
			AppendActivity(DominoText::Format(TEXT("Local automation requested: %s"), TestName));
			return;
		}
	}
	LastTestStatus = TEXT("BLOCKED");
	AppendActivity(TEXT("Unreal Automation command was not accepted in this editor context."), true);
}

void UDominonlineQAControlCenter::StartOfflineBotMatch()
{
	FString Reason;
	UWorld* World = GetWorld();
	ADominoGameMode* Mode = World ? World->GetAuthGameMode<ADominoGameMode>() : nullptr;
	ADominoGameState* State = World ? World->GetGameState<ADominoGameState>() : nullptr;
	const bool bIdle = Mode && State && Mode->GetGameplayPhase() == EDominoGameplayPhase::WaitingForPlayers && !State->bHandActive && !State->bMatchComplete;
	const bool bAllowed = IsSafeContext(Reason) && DominonlineQASafety::CanStartOfflineMatch(true,
		HasAuthenticatedSession(), Controller && Controller->IsShowingMainMenu(), bIdle);
	if (!bAllowed)
	{
		if (Reason.IsEmpty()) Reason = HasAuthenticatedSession()
			? TEXT("BLOCKED: authenticated production account; offline match start is locked.")
			: TEXT("BLOCKED: start is available only from an idle local main menu.");
		AppendActivity(Reason, true);
		return;
	}
	AppendActivity(TEXT("Started a real local vs-computer Domino 101 match; no authenticated profile is present."));
	CloseControlCenter();
	Controller->StartVsComputerFromMainMenu();
}

void UDominonlineQAControlCenter::PreviewVictory()
{
	FString Reason;
	if (!IsSafeContext(Reason) || !Controller || !Controller->IsShowingMainMenu())
	{
		AppendActivity(Reason.IsEmpty() ? TEXT("Preview requires the main menu in Standalone PIE.") : Reason, true);
		return;
	}
	UDominonlineRewardSubsystem* Rewards = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>() : nullptr;
	if (!Rewards)
	{
		AppendActivity(TEXT("GAME-001 reward subsystem is unavailable."), true);
		return;
	}
	Rewards->ResetDeveloperPreview();
	AppendActivity(TEXT("Opened the real GAME-001 Victory widget with test data only."));
	CloseControlCenter();
	Rewards->ShowDeveloperPreview(EDominonlineRewardPreviewKind::Victory);
}

void UDominonlineQAControlCenter::PreviewDefeat()
{
	FString Reason;
	if (!IsSafeContext(Reason) || !Controller || !Controller->IsShowingMainMenu())
	{
		AppendActivity(Reason.IsEmpty() ? TEXT("Preview requires the main menu in Standalone PIE.") : Reason, true);
		return;
	}
	UDominonlineRewardSubsystem* Rewards = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>() : nullptr;
	if (!Rewards) { AppendActivity(TEXT("GAME-001 reward subsystem is unavailable."), true); return; }
	Rewards->ResetDeveloperPreview();
	AppendActivity(TEXT("Opened the real GAME-001 Defeat widget with test data only."));
	CloseControlCenter();
	Rewards->ShowDeveloperPreview(EDominonlineRewardPreviewKind::Defeat);
}

void UDominonlineQAControlCenter::PreviewLevelUp()
{
	FString Reason;
	if (!IsSafeContext(Reason) || !Controller || !Controller->IsShowingMainMenu())
	{
		AppendActivity(Reason.IsEmpty() ? TEXT("Preview requires the main menu in Standalone PIE.") : Reason, true);
		return;
	}
	UDominonlineRewardSubsystem* Rewards = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>() : nullptr;
	if (!Rewards) { AppendActivity(TEXT("GAME-001 reward subsystem is unavailable."), true); return; }
	Rewards->ResetDeveloperPreview();
	AppendActivity(TEXT("Opened the real GAME-001 Level Up widget with simulated XP only."));
	CloseControlCenter();
	Rewards->ShowDeveloperPreview(EDominonlineRewardPreviewKind::LevelUp);
}

void UDominonlineQAControlCenter::ResetRewardPreview()
{
	FString Reason;
	if (!IsSafeContext(Reason)) { AppendActivity(Reason, true); return; }
	if (UDominonlineRewardSubsystem* Rewards = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineRewardSubsystem>() : nullptr)
	{
		Rewards->ResetDeveloperPreview();
		AppendActivity(TEXT("GAME-001 visual preview reset. Persistent profile and balances are unchanged."));
	}
}

void UDominonlineQAControlCenter::RunCurrentMatchSimulation() { RunAutomationTest(TEXT("Dominonline.Simulation.FullMatchBatch")); }
void UDominonlineQAControlCenter::RunFastMatchCompletionTest() { RunAutomationTest(TEXT("Dominonline.FastMatch.Isolated.GameModeCompletion")); }
void UDominonlineQAControlCenter::RunRulesTests() { RunAutomationTest(TEXT("Dominonline.DominoGameFlow")); }
void UDominonlineQAControlCenter::RunHandRulesTest() { RunAutomationTest(TEXT("Dominonline.DominoHandRules")); }
void UDominonlineQAControlCenter::RunBotTests() { RunAutomationTest(TEXT("Dominonline.OfflineBot.DecisionRules")); }
void UDominonlineQAControlCenter::RunRewardTests() { RunAutomationTest(TEXT("Dominonline.RewardPreview.Unit.NoPersistentProfileMutation")); }
void UDominonlineQAControlCenter::RunProfileTests() { RunAutomationTest(TEXT("Dominonline.Account.Unit")); }
void UDominonlineQAControlCenter::RunResponsiveUITest() { RunAutomationTest(TEXT("Dominonline.AndroidHotfix.Unit.ResponsiveLayout")); }
void UDominonlineQAControlCenter::RunCameraTests() { RunAutomationTest(TEXT("Dominonline.DominoViewMode")); }
void UDominonlineQAControlCenter::RunTransportTests() { RunAutomationTest(TEXT("Dominonline.Transport.LocalMockProtocolFlow")); }

void UDominonlineQAControlCenter::ToggleCameraMode()
{
	FString Reason;
	if (!IsSafeContext(Reason) || !Controller) { AppendActivity(Reason, true); return; }
	Controller->ToggleViewMode();
	AppendActivity(TEXT("Toggled the current local camera presentation."));
	RefreshSnapshot();
}

void UDominonlineQAControlCenter::FitCamera()
{
	FString Reason;
	if (!IsSafeContext(Reason) || !Controller) { AppendActivity(Reason, true); return; }
	Controller->FitTableCamera();
	Controller->ResetCameraOrbit();
	AppendActivity(TEXT("Fitted the local table and reset the camera orbit."));
}

void UDominonlineQAControlCenter::ResetCamera()
{
	FString Reason;
	if (!IsSafeContext(Reason) || !Controller) { AppendActivity(Reason, true); return; }
	Controller->ResetCameraOrbit();
	AppendActivity(TEXT("Reset the local camera orbit."));
}

void UDominonlineQAControlCenter::StartLocalMock()
{
	FString Reason;
	UDominoTransportSubsystem* Transport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
	const bool bTransportIdle = Transport && Transport->GetTransportMode() == EDominoTransportMode::Udp &&
		Transport->GetTransportState() == EDominoTransportState::Disconnected;
	if (!IsSafeContext(Reason) || !DominonlineQASafety::CanStartLocalMock(true, HasAuthenticatedSession(), bTransportIdle))
	{
		if (Reason.IsEmpty()) Reason = HasAuthenticatedSession()
			? TEXT("BLOCKED: authenticated account prevents starting a QA transport fixture.")
			: TEXT("BLOCKED: LocalMock requires the transport to be UDP and disconnected.");
		AppendActivity(Reason, true);
		return;
	}
	if (Transport->StartLocalMock()) AppendActivity(TEXT("Started the in-process LocalMock protocol fixture."));
	else AppendActivity(TEXT("LocalMock refused to start; inspect its test state."), true);
	RefreshSnapshot();
}

void UDominonlineQAControlCenter::AdvanceLocalMockMove()
{
	UDominoTransportSubsystem* Transport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
	FString Reason;
	if (!IsSafeContext(Reason) || !Transport || !DominonlineQASafety::CanControlLocalMock(true, Transport->GetTransportMode() == EDominoTransportMode::LocalMock))
	{ AppendActivity(Reason.IsEmpty() ? TEXT("BLOCKED: no safe local mock is active.") : Reason, true); return; }
	AppendActivity(Transport->AdvanceMockLegalMove() ? TEXT("Advanced one LocalMock legal move.") : TEXT("LocalMock rejected the requested legal move."), false);
	RefreshSnapshot();
}

void UDominonlineQAControlCenter::AdvanceLocalMockPass()
{
	UDominoTransportSubsystem* Transport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
	FString Reason;
	if (!IsSafeContext(Reason) || !Transport || !DominonlineQASafety::CanControlLocalMock(true, Transport->GetTransportMode() == EDominoTransportMode::LocalMock))
	{ AppendActivity(Reason.IsEmpty() ? TEXT("BLOCKED: no safe local mock is active.") : Reason, true); return; }
	AppendActivity(Transport->AdvanceMockPass() ? TEXT("Advanced a LocalMock pass.") : TEXT("LocalMock does not currently allow a pass."), false);
	RefreshSnapshot();
}

void UDominonlineQAControlCenter::CompleteLocalMockRound()
{
	UDominoTransportSubsystem* Transport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
	FString Reason;
	if (!IsSafeContext(Reason) || !Transport || !DominonlineQASafety::CanControlLocalMock(true, Transport->GetTransportMode() == EDominoTransportMode::LocalMock))
	{ AppendActivity(Reason.IsEmpty() ? TEXT("BLOCKED: no safe local mock is active.") : Reason, true); return; }
	AppendActivity(Transport->CompleteMockRound() ? TEXT("Completed the LocalMock round.") : TEXT("LocalMock round could not complete from its current state."), false);
	RefreshSnapshot();
}

void UDominonlineQAControlCenter::SimulateLocalMockDisconnect()
{
	UDominoTransportSubsystem* Transport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
	FString Reason;
	if (!IsSafeContext(Reason) || !Transport || !DominonlineQASafety::CanControlLocalMock(true, Transport->GetTransportMode() == EDominoTransportMode::LocalMock))
	{ AppendActivity(Reason.IsEmpty() ? TEXT("BLOCKED: disconnect simulation is limited to LocalMock.") : Reason, true); return; }
	Transport->SimulateMockConnectionLoss();
	AppendActivity(TEXT("Simulated a disconnect in LocalMock only."));
	RefreshSnapshot();
}

void UDominonlineQAControlCenter::RecoverLocalMock()
{
	UDominoTransportSubsystem* Transport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
	FString Reason;
	if (!IsSafeContext(Reason) || !Transport || !DominonlineQASafety::CanControlLocalMock(true, Transport->GetTransportMode() == EDominoTransportMode::LocalMock))
	{ AppendActivity(Reason.IsEmpty() ? TEXT("BLOCKED: recovery is limited to LocalMock.") : Reason, true); return; }
	AppendActivity(Transport->RecoverLocalMock() ? TEXT("Recovered the LocalMock connection.") : TEXT("LocalMock recovery was rejected."), false);
	RefreshSnapshot();
}

void UDominonlineQAControlCenter::DisconnectLocalMock()
{
	UDominoTransportSubsystem* Transport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
	FString Reason;
	if (!IsSafeContext(Reason) || !Transport || !DominonlineQASafety::CanControlLocalMock(true, Transport->GetTransportMode() == EDominoTransportMode::LocalMock))
	{ AppendActivity(Reason.IsEmpty() ? TEXT("BLOCKED: clear is limited to LocalMock and cannot disconnect WebSocket/UDP sessions.") : Reason, true); return; }
	Transport->DisconnectTransport();
	AppendActivity(TEXT("Cleared LocalMock transport state."));
	RefreshSnapshot();
}

void UDominonlineQAControlCenter::CapturePerformanceSnapshot()
{
	FString Reason;
	if (!IsSafeContext(Reason)) { AppendActivity(Reason, true); return; }
	const double Delta = FApp::GetDeltaTime();
	const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
	int32 WidgetCount = 0;
	for (TObjectIterator<UUserWidget> It; It; ++It) if (!It->IsTemplate()) ++WidgetCount;
	const FString Snapshot = DominoText::Format(TEXT("PERF SNAPSHOT: fps=%.1f · frame_ms=%.2f · physical_used_mb=%.0f · widget_objects=%d"),
		Delta > SMALL_NUMBER ? 1.0 / Delta : 0.0, Delta * 1000.0,
		static_cast<double>(Memory.UsedPhysical) / (1024.0 * 1024.0), WidgetCount);
	AppendActivity(Snapshot);
	if (Workspace) AddText(Workspace, Snapshot, 14, DominoPresentationStyle::AntiqueGold);
}

void UDominonlineQAControlCenter::ToggleStatFPS()
{
	FString Reason;
	if (!IsSafeContext(Reason) || !Controller) { AppendActivity(Reason, true); return; }
	Controller->ConsoleCommand(TEXT("stat fps"), true);
	AppendActivity(TEXT("Toggled the Unreal FPS overlay."));
}

void UDominonlineQAControlCenter::ToggleStatUnit()
{
	FString Reason;
	if (!IsSafeContext(Reason) || !Controller) { AppendActivity(Reason, true); return; }
	Controller->ConsoleCommand(TEXT("stat unit"), true);
	AppendActivity(TEXT("Toggled the Unreal frame-time overlay."));
}

void UDominonlineQAControlCenter::ExportSanitizedReport()
{
	FString Reason;
	if (!IsSafeContext(Reason)) { AppendActivity(Reason, true); return; }
	const FString Directory = FPaths::ProjectSavedDir() / TEXT("QA001");
	IFileManager::Get().MakeDirectory(*Directory, true);
	const FString Stamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S"));
	const FString Suffix = FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8);
	const FString Stem = FString::Printf(TEXT("QA001_%s_%s"), *Stamp, *Suffix);
	TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
	Json->SetStringField(TEXT("schema"), TEXT("dominonline.qa001.report.v1"));
	Json->SetStringField(TEXT("timestamp_utc"), FDateTime::UtcNow().ToIso8601());
	Json->SetStringField(TEXT("environment"), TEXT("Standalone PIE / local only"));
	Json->SetStringField(TEXT("build_configuration"), TEXT("Development Editor"));
	Json->SetBoolField(TEXT("authenticated_session_present"), HasAuthenticatedSession());
	Json->SetStringField(TEXT("active_module"), ModuleNames[FMath::Clamp(ActiveModule, 0, UE_ARRAY_COUNT(ModuleNames) - 1)]);
	Json->SetStringField(TEXT("test_status"), LastTestStatus);
	Json->SetStringField(TEXT("match_snapshot"), GetMatchSnapshot());
	Json->SetStringField(TEXT("premium_gameplay_visuals"), GetPremiumGameplayDiagnostic());
	TArray<TSharedPtr<FJsonValue>> Entries;
	for (const FString& Entry : ActivityLog) Entries.Add(MakeShared<FJsonValueString>(Entry));
	Json->SetArrayField(TEXT("recent_activity"), Entries);
	TArray<TSharedPtr<FJsonValue>> InitialEntries;
	FString InitialMarkdown;
	for (const auto& Record : Initial13History)
	{
		auto Entry=MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("test_id"),Record.TestId); Entry->SetStringField(TEXT("timestamp_utc"),Record.TimestampUTC);
		Entry->SetStringField(TEXT("status"),Record.Status); Entry->SetStringField(TEXT("input"),Record.Input);
		Entry->SetStringField(TEXT("expected"),Record.Expected); Entry->SetStringField(TEXT("actual"),Record.Actual);
		Entry->SetStringField(TEXT("reason"),Record.Reason); Entry->SetStringField(TEXT("trace"),Record.Trace);
		InitialEntries.Add(MakeShared<FJsonValueObject>(Entry));
		InitialMarkdown += TEXT("\n\n### ")+Record.TestId+TEXT(" · ")+Record.TimestampUTC+TEXT("\n\n")+Record.ToDisplayString()+TEXT("\n\n")+Record.Trace;
	}
	Json->SetArrayField(TEXT("initial13_history"),InitialEntries);
	Json->SetStringField(TEXT("initial13_live_diagnostic"),GetInitial13Diagnostic());
	FString JsonText;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonText);
	const bool bJson = FJsonSerializer::Serialize(Json, Writer);
	const FString Markdown = FString::Printf(TEXT("# DOMINONLINE QA Report\n\n- Schema: `dominonline.qa001.report.v1`\n- UTC: %s\n- Environment: Standalone PIE / local only\n- Build: Development Editor\n- Authenticated session present: %s\n- Module: %s\n- Test status: %s\n- Match snapshot: %s\n\n## Recent dashboard activity\n\n%s"),
		*FDateTime::UtcNow().ToIso8601(), HasAuthenticatedSession() ? TEXT("yes (read-only)") : TEXT("no"),
		ModuleNames[FMath::Clamp(ActiveModule, 0, UE_ARRAY_COUNT(ModuleNames) - 1)], *LastTestStatus,
		*GetMatchSnapshot(), *FString::Join(ActivityLog, TEXT("\n"))) + TEXT("\n\n## 13 XAL / XƏYALİ XALLAR\n\n") + GetInitial13Diagnostic() + InitialMarkdown;
	const bool bSaved = bJson && FFileHelper::SaveStringToFile(JsonText, *(Directory / (Stem + TEXT(".json")))) &&
		FFileHelper::SaveStringToFile(Markdown, *(Directory / (Stem + TEXT(".md"))));
	if (bSaved) AppendActivity(DominoText::Format(TEXT("Exported sanitized report: Saved/QA001/%s.json and .md"), *Stem));
	else AppendActivity(TEXT("Could not write the local sanitized report."), true);
}

void UDominonlineQAControlCenter::ClearActivityLog()
{
	ActivityLog.Reset();
	Initial13History.Reset(); Initial13Output.Empty();
	LastTestStatus = TEXT("NOT RUN");
	AppendActivity(TEXT("Cleared this dashboard's in-memory activity history."));
}

void UDominonlineQAControlCenter::CloseControlCenter()
{
	RemoveFromParent();
}

void UDominonlineQAControlCenter::HandleRefresh() { RefreshSnapshot(); RenderModule(); AppendActivity(TEXT("Refreshed local environment and public match state.")); }
void UDominonlineQAControlCenter::HandleStartOfflineBotMatch() { StartOfflineBotMatch(); }
void UDominonlineQAControlCenter::HandleRunCurrentMatchSimulation() { RunCurrentMatchSimulation(); }
void UDominonlineQAControlCenter::HandleRunFastMatchCompletionTest() { RunFastMatchCompletionTest(); }
void UDominonlineQAControlCenter::HandleRunRulesTests() { RunRulesTests(); }
void UDominonlineQAControlCenter::HandleRunBotTests() { RunBotTests(); }
void UDominonlineQAControlCenter::HandleRunRewardTests() { RunRewardTests(); }
void UDominonlineQAControlCenter::HandleRunProfileTests() { RunProfileTests(); }
void UDominonlineQAControlCenter::HandleRunResponsiveUITest() { RunResponsiveUITest(); }
void UDominonlineQAControlCenter::HandleRunCameraTests() { RunCameraTests(); }
void UDominonlineQAControlCenter::HandleRunTransportTests() { RunTransportTests(); }
void UDominonlineQAControlCenter::HandlePreviewVictory() { PreviewVictory(); }
void UDominonlineQAControlCenter::HandlePreviewDefeat() { PreviewDefeat(); }
void UDominonlineQAControlCenter::HandlePreviewLevelUp() { PreviewLevelUp(); }
void UDominonlineQAControlCenter::HandleResetRewardPreview() { ResetRewardPreview(); }
void UDominonlineQAControlCenter::HandleToggleCameraMode() { ToggleCameraMode(); }
void UDominonlineQAControlCenter::HandleFitCamera() { FitCamera(); }
void UDominonlineQAControlCenter::HandleStartLocalMock() { StartLocalMock(); }
void UDominonlineQAControlCenter::HandleAdvanceLocalMockMove() { AdvanceLocalMockMove(); }
void UDominonlineQAControlCenter::HandleAdvanceLocalMockPass() { AdvanceLocalMockPass(); }
void UDominonlineQAControlCenter::HandleCompleteLocalMockRound() { CompleteLocalMockRound(); }
void UDominonlineQAControlCenter::HandleSimulateLocalMockDisconnect() { SimulateLocalMockDisconnect(); }
void UDominonlineQAControlCenter::HandleRecoverLocalMock() { RecoverLocalMock(); }
void UDominonlineQAControlCenter::HandleDisconnectLocalMock() { DisconnectLocalMock(); }
void UDominonlineQAControlCenter::HandleCapturePerformanceSnapshot() { CapturePerformanceSnapshot(); }
void UDominonlineQAControlCenter::HandleToggleStatFPS() { ToggleStatFPS(); }
void UDominonlineQAControlCenter::HandleToggleStatUnit() { ToggleStatUnit(); }
void UDominonlineQAControlCenter::HandleExportSanitizedReport() { ExportSanitizedReport(); }
void UDominonlineQAControlCenter::HandleClearActivityLog() { ClearActivityLog(); }
void UDominonlineQAControlCenter::HandleClose() { CloseControlCenter(); }
void UDominonlineQAControlCenter::HandleRunHandRulesTest() { RunHandRulesTest(); }
void UDominonlineQAControlCenter::HandleResetCamera() { ResetCamera(); }

void UDominonlineQAControlCenter::SelectMatchControl() { ActiveModule = 0; RenderModule(); }
void UDominonlineQAControlCenter::SelectDominoRules() { ActiveModule = 1; RenderModule(); }
void UDominonlineQAControlCenter::SelectBotAI() { ActiveModule = 2; RenderModule(); }
void UDominonlineQAControlCenter::SelectRewards() { ActiveModule = 3; RenderModule(); }
void UDominonlineQAControlCenter::SelectProfile() { ActiveModule = 4; RenderModule(); }
void UDominonlineQAControlCenter::SelectUI() { ActiveModule = 5; RenderModule(); }
void UDominonlineQAControlCenter::SelectCamera() { ActiveModule = 6; RenderModule(); }
void UDominonlineQAControlCenter::SelectLocalMultiplayer() { ActiveModule = 7; RenderModule(); }
void UDominonlineQAControlCenter::SelectNetworkFaults() { ActiveModule = 8; RenderModule(); }
void UDominonlineQAControlCenter::SelectPerformance() { ActiveModule = 9; RenderModule(); }
void UDominonlineQAControlCenter::SelectTestRunner() { ActiveModule = 10; RenderModule(); }
void UDominonlineQAControlCenter::SelectLogs() { ActiveModule = 11; RenderModule(); }
void UDominonlineQAControlCenter::SelectMobileUX() { ActiveModule = 13; RenderModule(); }
void UDominonlineQAControlCenter::SelectPremiumVisuals() { ActiveModule = 14; RenderModule(); }
void UDominonlineQAControlCenter::SelectMaster6Multiplayer(){ActiveModule=15;RenderModule();}
void UDominonlineQAControlCenter::HandleMaster6Tests(){RunAutomationTest(TEXT("StartsWith:Dominonline.Master6.Unit"));}

FString UDominonlineQAControlCenter::GetMaster6Diagnostic() const
{
    const auto* World=Controller?Controller->GetWorld():GetWorld();
    const auto* GI=World?World->GetGameInstance():nullptr;
    const auto* S=World?World->GetGameState<ADominoGameState>():nullptr;
    const auto* P=Controller?Controller->GetPlayerState<ADominoPlayerState>():nullptr;
    const auto* T=GI?GI->GetSubsystem<UDominoTransportSubsystem>():nullptr;
    const auto* Rooms=GI?GI->GetSubsystem<UDominonlineFriendRoomSubsystem>():nullptr;
    const auto* Routing=GI?GI->GetSubsystem<UDominonlineMatchRoutingSubsystem>():nullptr;
    const auto* Account=GI?GI->GetSubsystem<UDominonlineAccountSubsystem>():nullptr;
    const auto* Secure=Cast<UDominonlineSecureGameInstance>(GI);
    const bool Cloud=T && T->GetTransportMode()==EDominoTransportMode::CloudflareWebSocket;
    FString Out=TEXT("MASTER 8.0 / CLOUDFLARE ONLINE — YALNIZ OXU\n");
    Out+=FString::Printf(TEXT("Transport: %s\nYerli bağlantı: %s (NetMode %d)\nOtaq: %s\nYerli oturacaq: %d\nMatç mərhələsi: %d\nCari növbə: %d\n"),
        T?*SafeModeName(T->GetTransportMode()):TEXT("mövcud deyil"),T?*T->GetTransportStatusText().ToString():TEXT("mövcud deyil"),
        World?static_cast<int32>(World->GetNetMode()):INDEX_NONE,
        Cloud?*T->GetDiagnosticMatchId():(Secure?*Secure->GetPlayerHostedRoomCode():TEXT("mövcud deyil")),
        Cloud?T->GetRemoteMatchView().LocalSeat:(P?P->SeatIndex:INDEX_NONE),S?static_cast<int32>(S->GameplayPhase):INDEX_NONE,
        Cloud?T->GetRemoteMatchView().Turn:(S?S->CurrentPlayerIndex:INDEX_NONE));
    Out+=TEXT("Son təsdiqlənmiş reviziya: ")+(Cloud?FString::Printf(TEXT("%lld"),T->GetLastAcknowledgedRevision()):FString::Printf(TEXT("%lld"),S?S->AuthoritativeRevision:0))+TEXT("\n");
    if(Secure&&!Cloud)Out+=FString::Printf(TEXT("Bağlantı ID: %s\nSessiya epoch: %lld\nMatç ID: %s\nSon tətbiq edilən snapshot: %lld\nSnapshot hazır: %d\nGözləyən UDP əmr: %d\nReconnect cəhdləri: %d\nQalan bərpa müddəti: %.1f s\nUDP vəziyyəti: %s\nSon transport xətası: %s\n"),
        *Secure->GetUdpConnectionId(),Secure->GetUdpEpoch(),*Secure->GetUdpMatchId(),Controller?Controller->GetLastAppliedUdpRevision():0,
        Controller&&Controller->IsUdpSnapshotReady(),Controller&&Controller->IsUdpActionPending(),Secure->GetUdpReconnectAttempts(),Secure->GetUdpRecoveryRemaining(),*Secure->GetUdpStatus(),*Secure->GetUdpError());
    Out+=FString::Printf(TEXT("Gözləyən sorğular: %d\nTəkrar vəziyyəti: %s\nSon şəbəkə xəta kodu: %s\n"),
        (T?T->GetPendingRequestCount():0)+(Rooms&&Rooms->IsBusy()?1:0)+(Routing&&Routing->Busy()?1:0)+(Account&&Account->IsBusy()?1:0),
        T&&T->GetRemoteActionLifecycle()==EDominoRemoteActionLifecycle::Recovering?TEXT("bərpa gözləyir"):TEXT("avtomatik təkrar işləmir"),
        T&&!T->GetLastNetworkErrorCode().IsEmpty()?*T->GetLastNetworkErrorCode():TEXT("qeyd yoxdur"));
    if(Cloud)
    {
        const auto& V=T->GetRemoteMatchView();
        Out+=FString::Printf(TEXT("Auth hazır: %d\nEndpoint kateqoriyası: %s\nWorker status: %s\nSnapshot reviziya: %lld\nÖzəl snapshot sinxron: %d\nSnapshot yaşı: %.2f s\nReconnect cəhdləri: %d\nOnlayn input hazır: %d\n"),
            Account&&Account->IsReady(),T->GetConfiguredOnlineBaseUrl().StartsWith(TEXT("http://127.0.0.1:"))?TEXT("LOKAL QA"):TEXT("HTTPS/WSS"),
            *V.Status,V.StateVersion,V.bPrivateHandSynchronized,V.bValid?FMath::Max(0.,FPlatformTime::Seconds()-V.ReceivedSeconds):0.,T->GetOnlineRecoveryAttempts(),T->CanSubmitOnlineAction());
    }
    Out+=TEXT("Backend inteqrasiyası: ")+(Cloud?FString(TEXT("Worker authority → yalnız oxunan 3D təqdimat; UDP authority boş qalır")):FString(TEXT("UDP / LAN; Cloudflare ayrıca rejimdir")))+TEXT("\n");
    Out+=TEXT("Mükafat yaddaşı: production provider inteqrasiyası BLOCKED. İzolə lokal QA outbox → imza → receipt → öz profil oxusu ayrıca sınaqdan keçirilir; bu panel yazı etmir.\n");
    Out+=TEXT("Hesab tokeni, açar, parol, dəqiq əl daşları və şəxsi balanslar göstərilmir.");
    return Out;
}
void UDominonlineQAControlCenter::HandleUXCameraTests() { RunAutomationTest(TEXT("StartsWith:Dominonline.MasterFix001.Camera")); }
void UDominonlineQAControlCenter::HandleUXMenuTests() { RunAutomationTest(TEXT("StartsWith:Dominonline.MasterFix001.Menu")); }
void UDominonlineQAControlCenter::HandleUXHandTests() { RunAutomationTest(TEXT("StartsWith:Dominonline.MasterFix001.Hand")); }
void UDominonlineQAControlCenter::HandleUXDragTests() { RunAutomationTest(TEXT("StartsWith:Dominonline.MasterFix001.Drag")); }
void UDominonlineQAControlCenter::HandleUXAllTests() { RunAutomationTest(TEXT("StartsWith:Dominonline.MasterFix001")); }

#endif // WITH_EDITOR && !UE_BUILD_SHIPPING

