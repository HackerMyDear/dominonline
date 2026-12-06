// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoMainMenuWidget.h"
#include "DominoUiMotion.h"
#include "DominoUiKit.h"
#include "DominoTutorial.h"
#include "DominoTutorialWidget.h"
#include "DominoQuickPlaySubsystem.h"
#include "DominoTransportProtocol.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "DominoPushSubsystem.h"
#include "DominoBranding.h"
#include "DominonlineAdsSubsystem.h"
#include "HAL/PlatformTime.h"
#include "Misc/ConfigCacheIni.h"
#include "DominoTransportSubsystem.h"
#include "DominoTransportProtocol.h"
#include "DominoText.h"
#include "DominoVenueContent.h"
#include "DominoVenues.h"
#include "DominoGuestFeature.h"
#include "DominoComputerLevels.h"
#include "DominoMatchOptions.h"
#include "DominoSeasonalEvents.h"
#include "DominoSeason.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominoTileFaceWidget.h"
#include "Internationalization/Internationalization.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineAccountWidget.h"
#include "DominoNewsSubsystem.h"
#include "DominoNewsCardWidget.h"
#include "DominonlineFriendRoomSubsystem.h"
#include "DominonlineSocialSubsystem.h"
#include "DominonlineDailySubsystem.h"
#include "Engine/GameInstance.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Engine/Texture2D.h"

#include "DominoPlayerController.h"
#include "DominoViewRig.h"
#include "DominoPresentationAudio.h"
#include "DominoPresentationStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplication.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/Spacer.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Kismet/KismetSystemLibrary.h"

namespace DominoMenuVisuals
{
	const FLinearColor Backdrop = DominoPresentationStyle::Charcoal.CopyWithNewOpacity(0.90f);
	const FLinearColor Panel = DominoPresentationStyle::Walnut;
	const FLinearColor Gold = DominoPresentationStyle::AntiqueGold;
	const FLinearColor Ivory = DominoPresentationStyle::Ivory;
	const FLinearColor Muted = DominoPresentationStyle::Muted;
}

namespace
{
	bool IsValidOnlineInviteCode(const FString& InviteCode)
	{
		// The Worker uses its opaque, lowercase 32-character match id as the
		// invite code. Validate it before a request is made so a LAN code cannot
		// accidentally enter the authenticated online path.
		return DominoTransportProtocol::IsValidMatchId(InviteCode);
	}
}

void UDominoFriendRoomButton::InitializeRoom(const FString& InCode)
{
	RoomCode = InCode;
	OnClicked.AddUniqueDynamic(this, &UDominoFriendRoomButton::HandleChosen);
}

void UDominoFriendRoomButton::HandleChosen()
{
	OnRoomChosen.Broadcast(RoomCode);
}

void UDominoMainMenuWidget::InitializeForPlayer(ADominoPlayerController* InController)
{
	OwningDominoController = InController;
}

TSharedRef<SWidget> UDominoMainMenuWidget::RebuildWidget()
{
	// The controller restores UIOnly focus to this root after gameplay and QA.
	SetIsFocusable(true);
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
		AccountWidget = CreateWidget<UDominonlineAccountWidget>(this, UDominonlineAccountWidget::StaticClass());
		if (AccountWidget)
		{
			AccountWidget->OnSettingsRequested.AddUObject(this, &UDominoMainMenuWidget::HandleSettingsClicked);
			AccountWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			auto* AccountSlot = GateRoot->AddChildToOverlay(AccountWidget);
			AccountSlot->SetHorizontalAlignment(HAlign_Fill); AccountSlot->SetVerticalAlignment(VAlign_Fill);
		}
		TutorialOverlay = CreateWidget<UDominoTutorialWidget>(this, UDominoTutorialWidget::StaticClass());
		if (TutorialOverlay)
		{
			TutorialOverlay->SetVisibility(ESlateVisibility::Collapsed);
			auto* TutSlot = GateRoot->AddChildToOverlay(TutorialOverlay);
			TutSlot->SetHorizontalAlignment(HAlign_Fill); TutSlot->SetVerticalAlignment(VAlign_Fill);
		}
	}
	return Super::RebuildWidget();
}

void UDominoMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (VenueLabel && !VenueContentChangedHandle.IsValid())
	{
		VenueContentChangedHandle = FDominoVenueContent::Get().OnChanged.AddUObject(
			this, &UDominoMainMenuWidget::HandleVenueContentChanged);
		RefreshVenueLabel();
	}
	FInternationalization::Get().OnCultureChanged().AddWeakLambda(this, [this]()
	{
		RefreshLocalizedPanelText();
		RefreshAudioControls();
		RefreshLanguageControls();
		RefreshFriendRoomControls();
		RefreshOnlineRoomControls();
	});
	if (const auto* Ads = GetAds())
		bAdGrantObserved = Ads->GetRewardedState() == EDominonlineRewardedAdState::Granted;
	if (auto* Brand = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>() : nullptr)
	{
		BrandLogoChangedHandle = Brand->OnBrandLogoChanged.AddWeakLambda(this, [this](UTexture2D* NewLogo)
		{
			RefreshBrandLogo(NewLogo);
		});
		RefreshBrandLogo(Brand->GetLogo());
	}
	AccountSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
	if (AccountSubsystem)
	{
		AccountSubsystem->OnAuthStateChanged.AddUniqueDynamic(this, &UDominoMainMenuWidget::HandleAccountState);
		AccountSubsystem->OnProfileRefreshed.AddUniqueDynamic(this, &UDominoMainMenuWidget::HandleProfileRefreshed);
	}
	FriendRoomSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>() : nullptr;
	if (FriendRoomSubsystem) FriendRoomSubsystem->OnChanged.AddUniqueDynamic(this, &UDominoMainMenuWidget::HandleFriendRoomsChanged);
	FriendsVsBotsSocial = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineSocialSubsystem>() : nullptr;
	if (FriendsVsBotsSocial) FriendsVsBotsSocial->OnChanged.AddUniqueDynamic(this, &ThisClass::RefreshFriendsVsBotsControls);
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UDominoQuickPlaySubsystem* QP = GI->GetSubsystem<UDominoQuickPlaySubsystem>())
		{
			QuickPlayStateHandle = QP->OnStateChanged.AddUObject(this, &UDominoMainMenuWidget::HandleQuickPlayStateChanged);
		}
		if (UDominoPushSubsystem* Push = GI->GetSubsystem<UDominoPushSubsystem>())
		{
			PushPrimerHandle = Push->OnPermissionPrimerRequested.AddUObject(this, &UDominoMainMenuWidget::HandlePushPermissionPrimerRequested);
			PushDeepLinkHandle = Push->OnDeepLinkReceived.AddUObject(this, &UDominoMainMenuWidget::HandlePushDeepLink);
			FDominoPushDeepLink PendingLink;
			if (Push->ConsumePendingDeepLink(PendingLink))
			{
				HandlePushDeepLink(PendingLink);
			}
			else if (Push->ShouldShowPermissionPrimer() && !GIsAutomationTesting)
			{
				HandlePushPermissionPrimerRequested();
			}
		}
	}
	RefreshQuickPlayControls();
	if (!GIsAutomationTesting) ProbeOnlineModes();
	RefreshPushSettingsControls();
	if (FSlateApplication::IsInitialized())
		if (auto Application = FSlateApplication::Get().GetPlatformApplication())
		{
			KeyboardShownHandle = Application->OnVirtualKeyboardShown().AddUObject(this, &UDominoMainMenuWidget::HandleMenuKeyboardShown);
			KeyboardHiddenHandle = Application->OnVirtualKeyboardHidden().AddUObject(this, &UDominoMainMenuWidget::HandleMenuKeyboardHidden);
		}
	HandleAccountState(AccountSubsystem ? AccountSubsystem->GetAuthState() : EDominonlineAuthState::Unauthenticated);
	const FString PendingError = FriendRoomSubsystem ? FriendRoomSubsystem->ConsumeMenuError() : FString();
	if (!PendingError.IsEmpty())
	{
		ShowPanel(TEXT("FRIEND ROOMS"), PendingError);
		LastPanelTitleSource = TEXT("Dosta qoşul");
		if (PanelTitleText) PanelTitleText->SetText(DominoText::Text(LastPanelTitleSource));
	}
}
void UDominoMainMenuWidget::NativeDestruct()
{
	if (VenueContentChangedHandle.IsValid())
	{
		FDominoVenueContent::Get().OnChanged.Remove(VenueContentChangedHandle);
		VenueContentChangedHandle.Reset();
	}
	FInternationalization::Get().OnCultureChanged().RemoveAll(this);
	if (BrandLogoChangedHandle.IsValid())
	{
		if (auto* Brand = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>() : nullptr)
			Brand->OnBrandLogoChanged.Remove(BrandLogoChangedHandle);
		BrandLogoChangedHandle.Reset();
	}
	if (OwningDominoController && OwningDominoController->GetViewRig())
		OwningDominoController->GetViewRig()->SetMenuPanelOpen(false);
	ClearRoomPasswords();
	if (FSlateApplication::IsInitialized())
		if (auto Application = FSlateApplication::Get().GetPlatformApplication())
		{
			Application->OnVirtualKeyboardShown().Remove(KeyboardShownHandle);
			Application->OnVirtualKeyboardHidden().Remove(KeyboardHiddenHandle);
		}
	if (FriendRoomSubsystem) FriendRoomSubsystem->OnChanged.RemoveDynamic(this, &UDominoMainMenuWidget::HandleFriendRoomsChanged);
	FriendRoomSubsystem = nullptr;
	if (FriendsVsBotsSocial) FriendsVsBotsSocial->OnChanged.RemoveDynamic(this, &ThisClass::RefreshFriendsVsBotsControls);
	FriendsVsBotsSocial = nullptr;
	if (UGameInstance* GI = GetGameInstance())
	{
		if (QuickPlayStateHandle.IsValid())
		{
			if (UDominoQuickPlaySubsystem* QP = GI->GetSubsystem<UDominoQuickPlaySubsystem>())
				QP->OnStateChanged.Remove(QuickPlayStateHandle);
			QuickPlayStateHandle.Reset();
		}
		if (UDominoPushSubsystem* Push = GI->GetSubsystem<UDominoPushSubsystem>())
		{
			if (PushPrimerHandle.IsValid()) { Push->OnPermissionPrimerRequested.Remove(PushPrimerHandle); PushPrimerHandle.Reset(); }
			if (PushDeepLinkHandle.IsValid()) { Push->OnDeepLinkReceived.Remove(PushDeepLinkHandle); PushDeepLinkHandle.Reset(); }
		}
	}
	if (AccountSubsystem)
	{
		AccountSubsystem->OnAuthStateChanged.RemoveDynamic(this, &UDominoMainMenuWidget::HandleAccountState);
		AccountSubsystem->OnProfileRefreshed.RemoveDynamic(this, &UDominoMainMenuWidget::HandleProfileRefreshed);
	}
	AccountSubsystem = nullptr;
	Super::NativeDestruct();
}
void UDominoMainMenuWidget::RefreshBrandLogo(UTexture2D* OverrideTexture)
{
	if (!BrandLogoImage) return;
	UTexture2D* Texture = OverrideTexture ? OverrideTexture : UDominoBrandTransitionSubsystem::ResolveActiveLogo(this);
	if (Texture) BrandLogoImage->SetBrushFromTexture(Texture, !bCafeLayout);
}
void UDominoMainMenuWidget::HandleAccountState(EDominonlineAuthState NewState)
{
	RefreshFriendsVsBotsControls();
	const bool bWasVisible = MainMenuSurface && MainMenuSurface->GetVisibility() == ESlateVisibility::Visible;
	const bool bReady = AccountSubsystem && AccountSubsystem->IsReady();
	const bool bOfflineGuest = AccountSubsystem && AccountSubsystem->IsOfflineGuest();
	if (MainMenuSurface) MainMenuSurface->SetVisibility(bReady || bOfflineGuest
		? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (ComputerActionButton) ComputerActionButton->SetIsEnabled(bReady || bOfflineGuest);
	for (UButton* Button : { OnlineActionButton.Get(), OnlineModeButton.Get(),
		OnlineCreateButton.Get(), OnlineChaosButton.Get(), OnlineJoinButton.Get() })
		if (Button) Button->SetIsEnabled(bReady);
	for (UButton* Button : { LanActionButton.Get(), HostActionButton.Get(), JoinActionButton.Get(), HostModeButton.Get(), JoinModeButton.Get() })
		if (Button) Button->SetIsEnabled(bReady || bOfflineGuest);
    // Account-only features stay reachable in Guest mode so a tap explains the restriction.
    for (UButton* Button : { TournamentActionButton.Get(), CosmeticsActionButton.Get() })
        if (Button) Button->SetIsEnabled(bReady || bOfflineGuest);
    for(const TCHAR* Name:{TEXT("SocialOnline"),TEXT("SocialLan")})
        if(auto* Control=Cast<UButton>(GetWidgetFromName(Name)))Control->SetIsEnabled(bReady);
    if (auto* Settings = GetWidgetFromName(TEXT("HeaderSettings")))
        if (auto* Frame = Settings->GetParent())
            Frame->SetVisibility(bOfflineGuest ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if ((bReady || bOfflineGuest) && !bWasVisible && OwningDominoController && OwningDominoController->GetViewRig())
		OwningDominoController->GetViewRig()->StartMenuIntro();
	if (!bReady) ClearRoomPasswords();
	if (bReady) HandleProfileRefreshed();
	if (bReady)
		if (auto* GI = GetGameInstance())
			if (auto* Tournaments = GI->GetSubsystem<UDominonlineTournamentSubsystem>()) Tournaments->RefreshWeeklyCup();
	RefreshFriendRoomControls();
	RefreshQuickPlayControls();
	RefreshPushSettingsControls();
	if (bReady || bOfflineGuest) MaybeAutoOpenTutorial();
	if (bHasDeferredPush && (bReady || bOfflineGuest || FPlatformTime::Seconds() > DeferredPushUntil))
	{
		bHasDeferredPush = false;
		if (bReady && FPlatformTime::Seconds() <= DeferredPushUntil) OpenPushTarget(DeferredPushKind, DeferredPushTarget);
	}
}
void UDominoMainMenuWidget::HandleProfileRefreshed()
{
	if (!bShowingSubPanel) return;
	if (LastPanelName == TEXT("DAILY"))
	{
		if (auto* Daily = GetDaily()) Daily->Refresh();
		if (auto* Ads = GetAds()) Ads->RefreshStatus();
		RefreshDailyControls();
	}
	else if (LastPanelName == TEXT("ACHIEVEMENTS"))
	{
		if (auto* Daily = GetDaily()) Daily->Refresh();
		RefreshAchievementControls();
	}
}
bool UDominoMainMenuWidget::IsAccountModalBlocking() const
{
	return AccountWidget && AccountWidget->IsBlockingModalActive();
}
bool UDominoMainMenuWidget::HasSettingsShortcut() const
{
	return AccountWidget && AccountWidget->HasMenuSettingsShortcut();
}
bool UDominoMainMenuWidget::IsAccountLayerPassThrough() const
{
	return AccountWidget && (AccountWidget->GetVisibility() == ESlateVisibility::SelfHitTestInvisible
		|| AccountWidget->GetVisibility() == ESlateVisibility::Collapsed);
}
#if WITH_DEV_AUTOMATION_TESTS
bool UDominoMainMenuWidget::IsMenuSurfaceVisibleForTest() const
{
	return MainMenuSurface && MainMenuSurface->GetVisibility() == ESlateVisibility::Visible;
}
bool UDominoMainMenuWidget::AreGuestOnlineActionsDisabledForTest() const
{
	if (!AccountSubsystem || !AccountSubsystem->IsOfflineGuest()) return false;
	for (const UButton* Button : { OnlineActionButton.Get(), OnlineModeButton.Get(), OnlineCreateButton.Get(), OnlineChaosButton.Get(), OnlineJoinButton.Get() })
		if (Button && Button->GetIsEnabled()) return false;
	return OnlineActionButton && OnlineCreateButton && OnlineJoinButton
		&& (!bCafeLayout || OnlineModeButton);
}

#if WITH_DEV_AUTOMATION_TESTS
FText UDominoMainMenuWidget::GetVenueLabelForTest() const
{
	return VenueLabel ? VenueLabel->GetText() : FText::GetEmpty();
}

bool UDominoMainMenuWidget::IsOnlineInviteCodeValidForTest(const FString& InviteCode) const
{
	return IsValidOnlineInviteCode(InviteCode);
}
#endif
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
		Label->SetText(DominoText::Text(Text));
		Label->SetColorAndOpacity(FSlateColor(Color));
		Label->SetJustification(Justification);
		Label->SetAutoWrapText(true);
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Parent->AddChildToVerticalBox(Label)->SetPadding(FMargin(4.f, 3.f));
		return Label;
	};

	auto* LogoSize=WidgetTree->ConstructWidget<USizeBox>();LogoSize->SetHeightOverride(160);
	auto* Fit=WidgetTree->ConstructWidget<UScaleBox>();Fit->SetStretch(EStretch::ScaleToFit);LogoSize->SetContent(Fit);
	auto* Logo=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("MenuBrand"));
	BrandLogoImage=Logo;
	RefreshBrandLogo();
	Logo->SetDesiredSizeOverride(FVector2D(1024,1024));Fit->SetContent(Logo);
	Content->AddChildToVerticalBox(LogoSize);
	AddText(Content, TEXT("MenuSubtitle"), TEXT("AZERBAIJANI TEA-HOUSE DOMINO"), 13, Gold);
	AddText(Content, TEXT("MenuHint"), TEXT("Choose your table"), 18, Muted);

	ActionList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ActionList"));
	Content->AddChildToVerticalBox(ActionList)->SetPadding(FMargin(34.f, 20.f, 34.f, 8.f));

	auto AddButton = [this, Ivory](const FName Name, const TCHAR* Label)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		DominoPresentationStyle::Button(Button);
		UTextBlock* ButtonLabel = WidgetTree->ConstructWidget<UTextBlock>();
		ButtonLabel->SetText(DominoText::Text(Label));
		ButtonLabel->SetColorAndOpacity(FSlateColor(Ivory));
		ButtonLabel->SetJustification(ETextJustify::Center);
		FSlateFontInfo Font = ButtonLabel->GetFont();
		Font.Size = 24;
		ButtonLabel->SetFont(Font);
		Button->SetContent(ButtonLabel);
		this->ActionList->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 6.f));
		return Button;
	};

	UButton* PlayButton = AddButton(TEXT("PlayVsComputer"), TEXT("KOMPÜTERƏ QARŞI")); ComputerActionButton = PlayButton;
	UButton* OnlineButton = AddButton(TEXT("OnlineGame"), TEXT("ONLAYN OYUN")); OnlineActionButton = OnlineButton;
	UButton* LanButton = AddButton(TEXT("LocalNetwork"), TEXT("YERLİ ŞƏBƏKƏ (LAN)")); LanActionButton = LanButton;
	UButton* HowToPlayButton = AddButton(TEXT("HowToPlay"), TEXT("HOW TO PLAY"));
	UButton* SettingsButton = AddButton(TEXT("Settings"), TEXT("SETTINGS"));
	UButton* ExitButton = AddButton(TEXT("Exit"), TEXT("EXIT"));
	// Make the only immediately playable route the visual primary action.
	DominoPresentationStyle::Button(PlayButton, true);
	QuickPlayActionButton = AddButton(TEXT("QuickPlay"), TEXT("Sürətli oyun"));
	QuickPlayActionCaption = Cast<UTextBlock>(QuickPlayActionButton->GetContent());
	QuickPlayActionButton->OnClicked.AddDynamic(this, &ThisClass::HandleQuickPlayClicked);
	FriendsVsBotsActionButton = AddButton(TEXT("FriendsVsBots"), TEXT("Dostla botlara qarşı"));
	FriendsVsBotsActionCaption = Cast<UTextBlock>(FriendsVsBotsActionButton->GetContent());
	FriendsVsBotsActionButton->OnClicked.AddDynamic(this, &ThisClass::HandleFriendsVsBotsClicked);
	AddButton(TEXT("PrimaryTutorial"), TEXT("Təlim"))->OnClicked.AddDynamic(this, &ThisClass::HandleStartTutorialClicked);
	AddVariantModeEntry(ActionList);
	PlayButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandlePlayVsComputerClicked);
	OnlineButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleOnlineClicked);
	LanButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleLanClicked);
	HowToPlayButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHowToPlayClicked);
	SettingsButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleSettingsClicked);
	ExitButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleExitClicked);

	PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InfoPanel"));
	DominoPresentationStyle::Panel(PanelBorder, DominoPresentationStyle::Charcoal.CopyWithNewOpacity(0.98f));
	PanelBorder->SetPadding(FMargin(18.f));
	PanelBorder->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBoxSlot* PanelSlot = Content->AddChildToVerticalBox(PanelBorder);
	PanelSlot->SetPadding(FMargin(12.f, 14.f));
	PanelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UVerticalBox* PanelContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("InfoPanelContent"));
	PanelBorder->SetContent(PanelContent);
	PanelTitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("InfoTitle"));
	PanelTitleText->SetColorAndOpacity(FSlateColor(Gold));
	PanelTitleText->SetJustification(ETextJustify::Center);
	PanelContent->AddChildToVerticalBox(PanelTitleText);
	UScrollBox* InfoScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("InfoScroll"));
	PanelScroll = InfoScroll;
	InfoScroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll);
	InfoScroll->SetNavigationDestination(EDescendantScrollDestination::Center);
	PanelContent->AddChildToVerticalBox(InfoScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	PanelBodyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("InfoBody"));
	PanelBodyText->SetColorAndOpacity(FSlateColor(Ivory));
	PanelBodyText->SetJustification(ETextJustify::Left);
	PanelBodyText->SetAutoWrapText(true);
	FSlateFontInfo BodyFont = PanelBodyText->GetFont();
	BodyFont.Size = 16;
	PanelBodyText->SetFont(BodyFont);
	UVerticalBox* ScrollContent = WidgetTree->ConstructWidget<UVerticalBox>();
	InfoScroll->AddChild(ScrollContent);
	ScrollContent->AddChildToVerticalBox(PanelBodyText)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	BuildVariantModeCards(ScrollContent);
	BuildFriendRoomControls(ScrollContent);
	BuildFriendsVsBotsControls(ScrollContent);
	BuildAdPrivacyControl(ScrollContent);
	UButton* BackButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Back"));
	PanelBackButton = BackButton;
	DominoPresentationStyle::Button(BackButton);
	UTextBlock* BackLabel = WidgetTree->ConstructWidget<UTextBlock>();
	BackLabel->SetText(DominoText::Text(TEXT("GERİ")));
	BackLabel->SetColorAndOpacity(FSlateColor(Ivory));
	BackLabel->SetJustification(ETextJustify::Center);
	BackButton->SetContent(BackLabel);
	PanelContent->AddChildToVerticalBox(BackButton)->SetPadding(FMargin(0.f, 6.f));
	BackButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleBackClicked);
}

void UDominoMainMenuWidget::BuildFriendRoomControls(UVerticalBox* Parent)
{
	using namespace DominoPresentationStyle;
	NetworkControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("NetworkControls"));
	Parent->AddChildToVerticalBox(NetworkControls);
	HostRoomControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("HostRoomControls"));
	JoinRoomControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("JoinRoomControls"));
	NetworkControls->AddChildToVerticalBox(HostRoomControls);
	NetworkControls->AddChildToVerticalBox(JoinRoomControls);
	auto Label = [this](UVerticalBox* Box, const TCHAR* Caption)
	{
		UTextBlock* Result = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::Text(Result, 17, DominoPresentationStyle::Ivory);
		Result->SetText(DominoText::Text(Caption));
		Result->SetAutoWrapText(true);
		Box->AddChildToVerticalBox(Result)->SetPadding(FMargin(0.f, 7.f, 0.f, 4.f));
		return Result;
	};
	auto Field = [this](const FName Name, const TCHAR* Hint, bool bPassword = false)
	{
		UEditableTextBox* Result = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), Name);
		Result->SetHintText(DominoText::Text(Hint));
		Result->SetIsPassword(bPassword);
		auto Style = Result->GetWidgetStyle();
		FSlateFontInfo Font = Style.TextStyle.Font;
		Font.Size = 18;
		Style.SetFont(Font);
		const FSlateColor InputTextColor(DominoPresentationStyle::InputInk);
		Style.SetForegroundColor(InputTextColor).SetFocusedForegroundColor(InputTextColor);
		Style.TextStyle.SetColorAndOpacity(InputTextColor);
		Result->SetWidgetStyle(Style);
		DominoPresentationStyle::Input(Result);
        Result->SetSelectAllTextWhenFocused(true);
		return Result;
	};
	auto Control = [this](const FName Name, const TCHAR* Caption, bool bPrimary = false)
	{
		UButton* Result = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
		DominoPresentationStyle::Button(Result, bPrimary);
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::Text(Text, 22, DominoPresentationStyle::Ivory);
        Text->SetColorAndOpacity(FSlateColor::UseForeground());
		Text->SetText(DominoText::Text(Caption));
		Text->SetJustification(ETextJustify::Center);
		Result->SetContent(Text);
		return Result;
	};
	auto AddField = [this](UVerticalBox* Box, UWidget* FieldWidget)
	{
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetMinDesiredHeight(bCafeLayout?96.f:48.f);
		Size->SetContent(FieldWidget);
		Box->AddChildToVerticalBox(Size)->SetPadding(FMargin(0.f, 2.f));
	};
	OnlineControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("OnlineControls"));
	Parent->AddChildToVerticalBox(OnlineControls);
	OnlineCreateButton = Control(TEXT("OnlineCreate"), TEXT("ONLAYN OTAQ YARAT"), true);
	AddField(OnlineControls, OnlineCreateButton);
	OnlineCreateButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleOnlineCreate);
	OnlineChaosButton = Control(TEXT("OnlineChaosCreate"), TEXT("XAOS STOLU YARAT"));
	AddField(OnlineControls, OnlineChaosButton);
	OnlineChaosButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleOnlineChaosCreate);
	OnlineJoinButton = Control(TEXT("OnlineJoin"), TEXT("REFRESH ROOMS"));
	AddField(OnlineControls, OnlineJoinButton);
    OnlineJoinButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleOnlineRefresh);
    OnlineRetryButton = Control(TEXT("OnlineRetry"), TEXT("YENİDƏN CƏHD ET"), true);
    AddField(OnlineControls, OnlineRetryButton);
    OnlineRetryButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleOnlineRetry);
    OnlineRetryButton->SetVisibility(ESlateVisibility::Collapsed);
    USizeBox* OnlineRoomScrollSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("OnlineRoomScrollSize"));
    OnlineRoomScrollSize->SetMaxDesiredHeight(bCafeLayout ? 420.f : 320.f);
    UScrollBox* OnlineRoomScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("OnlineRoomScroll"));
    OnlineRoomList=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("OnlineRoomList"));
    OnlineRoomScroll->AddChild(OnlineRoomList);
    OnlineRoomScrollSize->SetContent(OnlineRoomScroll);
    OnlineControls->AddChildToVerticalBox(OnlineRoomScrollSize);
	OnlineControls->SetVisibility(ESlateVisibility::Collapsed);

	LanModeControls = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LanModeControls"));
	Parent->AddChildToVerticalBox(LanModeControls);
	Label(LanModeControls, TEXT("Eyni Wi-Fi və ya yerli şəbəkədə oynamaq üçün otaq yarat və ya otağa qoşul."));
	HostActionButton = Control(TEXT("HostGame"), TEXT("OTAQ YARAT (LAN)"), true);
	AddField(LanModeControls, HostActionButton);
	HostActionButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHostClicked);
	JoinActionButton = Control(TEXT("JoinGame"), TEXT("OTAĞA QOŞUL (LAN)"));
	AddField(LanModeControls, JoinActionButton);
	JoinActionButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleJoinClicked);
	LanModeControls->SetVisibility(ESlateVisibility::Collapsed);
	auto PasswordRow = [this, &Control](UEditableTextBox* Input, const FName Name, UTextBlock*& ToggleLabel, UButton*& OutToggle)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		UHorizontalBoxSlot* InputSlot = Row->AddChildToHorizontalBox(Input);
		InputSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		InputSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		UButton* Toggle = Control(Name, TEXT("Göstər"));
		ToggleLabel = Cast<UTextBlock>(Toggle->GetContent());
		OutToggle = Toggle;
		USizeBox* ToggleSize = WidgetTree->ConstructWidget<USizeBox>();
		ToggleSize->SetMinDesiredWidth(96.f);
		ToggleSize->SetMinDesiredHeight(bCafeLayout ? 96.f : 48.f);
		ToggleSize->SetContent(Toggle);
		Row->AddChildToHorizontalBox(ToggleSize);
		return Row;
	};

	Label(HostRoomControls, TEXT("Otağın adı"));
	RoomNameInput = Field(TEXT("RoomNameInput"), TEXT("Məsələn: Dostların masası"));
	AddField(HostRoomControls, RoomNameInput);
	Label(HostRoomControls, TEXT("Otaq parolu · 4–32 simvol"));
	HostRoomPasswordInput = Field(TEXT("HostRoomPasswordInput"), TEXT("Məsələn: 1234"), true);
	UTextBlock* HostToggleLabel = nullptr;
	UButton* HostToggleButton = nullptr;
	UHorizontalBox* HostPasswordRow = PasswordRow(HostRoomPasswordInput, TEXT("HostPasswordVisibility"), HostToggleLabel, HostToggleButton);
	HostPasswordVisibilityText = HostToggleLabel;
	HostToggleButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHostPasswordVisibilityClicked);
	AddField(HostRoomControls, HostPasswordRow);
	CreateRoomButton = Control(TEXT("CreateFriendRoom"), TEXT("OTAĞI AÇ"), true);
	AddField(HostRoomControls, CreateRoomButton);
	CreateRoomButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleCreateRoomClicked);
	UButton* ConnectionButton = Control(TEXT("HostRoomConnectionOptions"), TEXT("Bağlantı ayarları"));
	AddField(HostRoomControls, ConnectionButton);
	ConnectionButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleHostConnectionClicked);
	HostConnectionControls = WidgetTree->ConstructWidget<UVerticalBox>();
	HostRoomControls->AddChildToVerticalBox(HostConnectionControls);
	Label(HostConnectionControls, TEXT("Eyni Wi-Fi üçün boş saxla. Başqa şəbəkə üçün public IP və routerdə UDP 7777 yönləndirməsi lazımdır."));
	RoomHostAddressInput = Field(TEXT("RoomHostAddressInput"), TEXT("Public IP və ya ünvan (istəyə görə)"));
	AddField(HostConnectionControls, RoomHostAddressInput);
	HostConnectionControls->SetVisibility(ESlateVisibility::Collapsed);
	Label(HostRoomControls, TEXT("Otaq açıldıqdan sonra dəvətini kopyalayıb dostlarına göndər."));

	Label(JoinRoomControls, TEXT("Dostunun otağını tap"));
	UHorizontalBox* SearchRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	RoomSearchInput = Field(TEXT("RoomSearchInput"), TEXT("Otaq adı və ya dəvət kodu"));
	UHorizontalBoxSlot* SearchSlot = SearchRow->AddChildToHorizontalBox(RoomSearchInput);
	SearchSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	SearchSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	RefreshRoomsButton = Control(TEXT("RefreshFriendRooms"), TEXT("Axtar / yenilə"));
	SearchRow->AddChildToHorizontalBox(RefreshRoomsButton);
	RefreshRoomsButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleRefreshRoomsClicked);
	AddField(JoinRoomControls, SearchRow);
	SelectedRoomText = Label(JoinRoomControls, TEXT("Dəvət kodunu yaz və ya aşağıdakı siyahıdan otaq seç."));
	SelectedRoomText->SetVisibility(ESlateVisibility::Collapsed);
	RoomCodeInput = Field(TEXT("RoomCodeInput"), TEXT("6 simvolluq dəvət kodu"));
	RoomCodeInput->OnTextChanged.AddDynamic(this, &UDominoMainMenuWidget::HandleRoomCodeChanged);
	AddField(JoinRoomControls, RoomCodeInput);
	JoinRoomFeedbackText = Label(JoinRoomControls, TEXT(""));
	JoinRoomFeedbackText->SetColorAndOpacity(FSlateColor(AntiqueGold));
	JoinRoomFeedbackText->SetVisibility(ESlateVisibility::Collapsed);
	Label(JoinRoomControls, TEXT("Otaq parolu"));
	JoinRoomPasswordInput = Field(TEXT("JoinRoomPasswordInput"), TEXT("Dostunun verdiyi parol"), true);
	UTextBlock* JoinToggleLabel = nullptr;
	UButton* JoinToggleButton = nullptr;
	UHorizontalBox* JoinPasswordRow = PasswordRow(JoinRoomPasswordInput, TEXT("JoinPasswordVisibility"), JoinToggleLabel, JoinToggleButton);
	JoinPasswordVisibilityText = JoinToggleLabel;
	JoinToggleButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleJoinPasswordVisibilityClicked);
	AddField(JoinRoomControls, JoinPasswordRow);
	JoinRoomButton = Control(TEXT("ConnectRoom"), TEXT("QOŞUL"), true);
	AddField(JoinRoomControls, JoinRoomButton);
	JoinRoomButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleRoomConnectClicked);
	UTextBlock* PublicRoomsLabel = Label(JoinRoomControls, TEXT("Açıq otaqlar"));
	if (UVerticalBoxSlot* PublicRoomsSlot = Cast<UVerticalBoxSlot>(PublicRoomsLabel->Slot))
		PublicRoomsSlot->SetPadding(FMargin(0.f, 16.f, 0.f, 4.f));
	RoomList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("FriendRoomList"));
	USizeBox* RoomListSize = WidgetTree->ConstructWidget<USizeBox>();
	RoomListSize->SetHeightOverride(168.f);
	RoomListSize->SetContent(RoomList);
	JoinRoomControls->AddChildToVerticalBox(RoomListSize)->SetPadding(FMargin(0.f, 2.f, 0.f, 8.f));
	NetworkControls->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoMainMenuWidget::ClearRoomPasswords()
{
	for (UEditableTextBox* Input : { HostRoomPasswordInput.Get(), JoinRoomPasswordInput.Get() })
	{
		if (!Input) continue;
		Input->SetText(FText::GetEmpty());
		Input->SetIsPassword(true);
	}
	if (HostPasswordVisibilityText) HostPasswordVisibilityText->SetText(DominoText::Text(TEXT("Göstər")));
	if (JoinPasswordVisibilityText) JoinPasswordVisibilityText->SetText(DominoText::Text(TEXT("Göstər")));
}

void UDominoMainMenuWidget::HandleMenuKeyboardShown(FPlatformRect Rect)
{
	if (!bMenuKeyboardVisible && !bAwaitingKeyboardViewportRestore)
		KeyboardLayoutViewport = LastLayoutViewport.X > 0 && LastLayoutViewport.Y > 0
			? LastLayoutViewport : OwningDominoController ? OwningDominoController->GetPresentationViewport() : FIntPoint(1280, 720);
	bMenuKeyboardVisible = true;
	bAwaitingKeyboardViewportRestore = false;
	MenuKeyboardLeft = Rect.Left; MenuKeyboardTop = Rect.Top;
	MenuKeyboardRight = Rect.Right; MenuKeyboardBottom = Rect.Bottom;
	const FIntPoint Viewport = LastLayoutViewport;
	LastLayoutViewport = FIntPoint::ZeroValue;
	UpdateResponsiveLayout(Viewport.X > 0 && Viewport.Y > 0 ? Viewport : KeyboardLayoutViewport);
	ForceLayoutPrepass();
	ScrollFocusedRoomInputIntoView();
}

void UDominoMainMenuWidget::HandleMenuKeyboardHidden()
{
	bMenuKeyboardVisible = false;
	bAwaitingKeyboardViewportRestore = KeyboardLayoutViewport.X > 0 && KeyboardLayoutViewport.Y > 0;
	const FIntPoint Viewport = LastLayoutViewport;
	LastLayoutViewport = FIntPoint::ZeroValue;
	UpdateResponsiveLayout(Viewport);
}

void UDominoMainMenuWidget::ScrollFocusedRoomInputIntoView()
{
	if (!PanelScroll || (LastPanelName != TEXT("CREATE ROOM") && LastPanelName != TEXT("FRIEND ROOMS")
		&& LastPanelName != TEXT("ONLAYN OYUN") && LastPanelName != TEXT("Dostla botlara qarşı"))) return;
	for (UEditableTextBox* Input : { FriendsVsBotsCode.Get(), OnlineMatchInput.Get(), RoomNameInput.Get(), HostRoomPasswordInput.Get(),
		JoinRoomPasswordInput.Get(), RoomSearchInput.Get(), RoomCodeInput.Get(), RoomHostAddressInput.Get() })
		if (Input && (Input->HasKeyboardFocus() || Input->HasFocusedDescendants()))
		{
			PanelScroll->ScrollWidgetIntoView(Input, false, EDescendantScrollDestination::Center, 16.f);
			return;
		}
}

void UDominoMainMenuWidget::RefreshFriendRoomControls()
{
	const bool bBusy = FriendRoomSubsystem && FriendRoomSubsystem->IsBusy();
	const bool bAvailable = FriendRoomSubsystem && AccountSubsystem && (AccountSubsystem->IsReady() || AccountSubsystem->IsOfflineGuest());
	if (HostRoomControls) HostRoomControls->SetIsEnabled(bAvailable && !bBusy);
	if (JoinRoomControls) JoinRoomControls->SetIsEnabled(bAvailable && !bBusy);
	if (PanelBackButton) PanelBackButton->SetIsEnabled(!bBusy || FriendRoomSubsystem->CanCancelRoomListRequest());
	if (!RoomList || !FriendRoomSubsystem) return;
	FString Signature = DominoText::GetLanguage()+TEXT(";")+SelectedRoomCode + TEXT(";");
	for (const FDominonlineFriendRoom& Room : FriendRoomSubsystem->GetRooms())
		Signature += FString::Printf(TEXT("%s|%s|%s|%s|%d|%d;"), *Room.Id, *Room.Code, *Room.Name, *Room.HostDisplayName, Room.Players, Room.bInProgress ? 1 : 0);
	// Preserve scroll position and keyboard focus during status-only updates.
	if (Signature == RoomListSignature && RoomList->GetChildrenCount() > 0) return;
	RoomListSignature = Signature;
	RoomList->ClearChildren();
	RoomSelectionButtons.Reset();
	for (const FDominonlineFriendRoom& Room : FriendRoomSubsystem->GetRooms())
	{
		UDominoFriendRoomButton* Row = WidgetTree->ConstructWidget<UDominoFriendRoomButton>();
		Row->InitializeRoom(Room.Code);
		Row->OnRoomChosen.AddDynamic(this, &UDominoMainMenuWidget::HandleRoomSelected);
		DominoPresentationStyle::Button(Row, Room.Code == SelectedRoomCode);
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::Text(Text, 22, DominoPresentationStyle::Ivory);
        Text->SetColorAndOpacity(FSlateColor::UseForeground());
		Text->SetAutoWrapText(true);
		Text->SetJustification(ETextJustify::Left);
		const FString Name = Room.Name.Replace(TEXT("\r"), TEXT(" ")).Replace(TEXT("\n"), TEXT(" ")).Left(40);
		const FString Host = Room.HostDisplayName.Replace(TEXT("\r"), TEXT(" ")).Replace(TEXT("\n"), TEXT(" ")).Left(32);
		Text->SetText(DominoText::Text(DominoText::Format(TEXT("%s\n%s  ·  %d/4 oyunçu%s"), *Name, *Host,
			FMath::Clamp(Room.Players, 0, 4), Room.bInProgress ? *DominoText::String(TEXT("  ·  Oyun gedir")) : Room.Players >= 4 ? *DominoText::String(TEXT("  ·  Doludur")) : TEXT(""))));
		Row->SetContent(Text);
		if (UButtonSlot* ContentSlot = Cast<UButtonSlot>(Text->Slot))
		{
			ContentSlot->SetHorizontalAlignment(HAlign_Fill);
			ContentSlot->SetVerticalAlignment(VAlign_Center);
		}
		Row->SetIsEnabled(!Room.bInProgress && Room.Players < 4);
		RoomList->AddChild(Row);
		RoomSelectionButtons.Add(Row);
	}
	if (RoomSelectionButtons.IsEmpty())
	{
		UTextBlock* EmptyText = WidgetTree->ConstructWidget<UTextBlock>();
		DominoPresentationStyle::Text(EmptyText, 16, DominoPresentationStyle::Muted);
		EmptyText->SetText(DominoText::Text(TEXT("Açıq otaq tapılmadı. Dostundan dəvət kodunu al və ya öz otağını aç.")));
		EmptyText->SetAutoWrapText(true);
		RoomList->AddChild(EmptyText);
	}
}

void UDominoMainMenuWidget::ShowPanel(const FString& Title, const FString& Body)
{
    if (OwningDominoController && OwningDominoController->GetViewRig())
    {
        OwningDominoController->GetViewRig()->SkipMenuIntro();
        OwningDominoController->GetViewRig()->SetMenuModeSelection(Title == TEXT("PLAY MODES"));
    }
    if (PanelScroll) PanelScroll->SetScrollOffset(0.f);
	if (AccountWidget && AccountSubsystem && (AccountSubsystem->IsReady() || AccountSubsystem->IsOfflineGuest())) AccountWidget->SetVisibility(ESlateVisibility::Collapsed);
	bShowingSubPanel = true;
	LastPanelName = Title;
	LastPanelTitleSource = Title;
	LastPanelBodySource = Body;
	if (ActionList) ActionList->SetVisibility(ESlateVisibility::Collapsed);
	if (PanelTitleText) PanelTitleText->SetText(DominoText::Text(Title));
	if (PanelBodyText) PanelBodyText->SetText(DominoText::Text(Body));
	if (PanelBodyText) PanelBodyText->SetVisibility(Title == TEXT("COMPUTER LEVELS") || Title == TEXT("PLAY MODES") || Title == TEXT("SETTINGS")
		? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	if (PanelBorder) PanelBorder->SetVisibility(ESlateVisibility::Visible);
	bPanelClosing = false;
	PanelRevealTime = 0.f;
	if (bCafeLayout && PanelBorder)
	{
		PanelBorder->SetRenderOpacity(0.f);
		PanelBorder->SetRenderTranslation(FVector2D(0.f, 8.f));
	}
	if(StitchFriendsControls) StitchFriendsControls->SetVisibility(Title==TEXT("FRIENDS")?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
	if (AchievementControls) AchievementControls->SetVisibility(Title == TEXT("ACHIEVEMENTS") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (DailyControls) DailyControls->SetVisibility(Title == TEXT("DAILY") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (OnlineControls) OnlineControls->SetVisibility(Title == TEXT("ONLAYN OYUN") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (LanModeControls) LanModeControls->SetVisibility(Title == TEXT("YERLİ ŞƏBƏKƏ (LAN)") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	const bool bRoomPanel = Title == TEXT("CREATE ROOM") || Title == TEXT("FRIEND ROOMS");
	if (!bRoomPanel) ClearRoomPasswords();
	if (Title == TEXT("FRIEND ROOMS")) ClearJoinRoomFeedback();
	if (NetworkControls) NetworkControls->SetVisibility(bRoomPanel ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (HostRoomControls) HostRoomControls->SetVisibility(Title == TEXT("CREATE ROOM") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (JoinRoomControls) JoinRoomControls->SetVisibility(Title == TEXT("FRIEND ROOMS") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bCafeLayout && CafeActionsBorder) CafeActionsBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (bCafeLayout && CafePrimaryBorder) CafePrimaryBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (SoundControls) SoundControls->SetVisibility(Title == TEXT("SETTINGS") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (SoundExtraControls) SoundExtraControls->SetVisibility(Title == TEXT("SETTINGS") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (AboutControls) AboutControls->SetVisibility(Title == TEXT("SETTINGS") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (PushSettingsControls) PushSettingsControls->SetVisibility(Title == TEXT("SETTINGS") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (SettingsColumns) SettingsColumns->SetVisibility(Title == TEXT("SETTINGS") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (PlayModeControls) PlayModeControls->SetVisibility(Title == TEXT("PLAY MODES") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (VariantModeControls) VariantModeControls->SetVisibility(Title == TEXT("Yeni oyun növləri") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (ComputerLevelControls) ComputerLevelControls->SetVisibility(Title == TEXT("COMPUTER LEVELS") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (LanguageControls) LanguageControls->SetVisibility(Title == TEXT("SETTINGS")
		? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (HowToPlayTutorialControls) HowToPlayTutorialControls->SetVisibility(
		Title == TEXT("HOW TO PLAY") && DominoTutorial::IsFeatureEnabled()
		? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (FriendsVsBotsControls) FriendsVsBotsControls->SetVisibility(
		Title == TEXT("Dostla botlara qarşı") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (Title == TEXT("Dostla botlara qarşı"))
	{
		bFriendsVsBotsCodeExpanded = false;
		RefreshFriendsVsBotsControls();
		if (FriendsVsBotsSocial && FriendsVsBotsSocial->IsAvailable()) FriendsVsBotsSocial->RefreshFriends();
	}
	if (QuickPlayControls) QuickPlayControls->SetVisibility(
		Title == TEXT("QUICK PLAY") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (PushPrimerControls) PushPrimerControls->SetVisibility(
		Title == TEXT("NOTIFICATIONS") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	RefreshAudioControls();
	RefreshLanguageControls();
	RefreshAdPrivacyControl();
	RefreshFriendRoomControls();
	RefreshQuickPlayControls();
	RefreshPushSettingsControls();
	LastLayoutViewport = FIntPoint::ZeroValue;
	if (OwningDominoController) UpdateResponsiveLayout(OwningDominoController->GetPresentationViewport());
	if (bCafeLayout) StaggerPanelItems(Title);
	if (PanelBackButton) PanelBackButton->SetKeyboardFocus();
}

void UDominoMainMenuWidget::StaggerPanelItems(const FString& Title)
{
	// Pass 2: the cards and rows of the panel that just opened arrive one after another.
	TArray<UWidget*> Items;
	auto AddChildren = [&Items](UPanelWidget* Panel)
	{
		if (!Panel || Panel->GetVisibility() == ESlateVisibility::Collapsed) return;
		for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index) Items.Add(Panel->GetChildAt(Index));
	};
	if (Title == TEXT("PLAY MODES")) for (USizeBox* Size : StitchModeSizes) Items.Add(Size);
	if (Title == TEXT("COMPUTER LEVELS")) for (USizeBox* Size : ComputerLevelSizes) Items.Add(Size);
	if (Title == TEXT("SETTINGS")) { AddChildren(SoundExtraControls); AddChildren(PushSettingsControls); }
	if (Title == TEXT("FRIENDS")) AddChildren(StitchFriendsControls);
	if (Title == TEXT("DAILY")) AddChildren(DailyControls);
	if (Title == TEXT("ACHIEVEMENTS")) AddChildren(AchievementControls);
	DominoUiMotion::Stagger(Items, .025f, .08f);
}

void UDominoMainMenuWidget::StaggerHomeTiles()
{
	TArray<UWidget*> Items;
	for (USizeBox* Size : { QuickPlayActionSize.Get(), FriendsVsBotsActionSize.Get(), PrimaryTutorialSize.Get() }) Items.Add(Size);
	for (USizeBox* Size : CafeActionSizes) Items.Add(Size);
	DominoUiMotion::Stagger(Items, .025f, .06f);
}

void UDominoMainMenuWidget::SetNetworkPanelMessage(const FString& Message)
{
	LastPanelBodySource = Message;
	if (PanelBodyText) PanelBodyText->SetText(DominoText::Text(Message));
	if (PanelScroll && PanelBodyText && (!FriendRoomSubsystem || !FriendRoomSubsystem->IsBusy()))
	{
		ForceLayoutPrepass();
		PanelScroll->ScrollWidgetIntoView(PanelBodyText, false, EDescendantScrollDestination::IntoView, 8.f);
	}
}

void UDominoMainMenuWidget::SetJoinRoomFeedback(const FString& Message)
{
	if (JoinRoomFeedbackText)
	{
		JoinRoomFeedbackText->SetText(DominoText::Text(Message));
		JoinRoomFeedbackText->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	if (PanelScroll && JoinRoomFeedbackText && !Message.IsEmpty() && (!FriendRoomSubsystem || !FriendRoomSubsystem->IsBusy()))
	{
		ForceLayoutPrepass();
		PanelScroll->ScrollWidgetIntoView(JoinRoomFeedbackText, false, EDescendantScrollDestination::Center, 8.f);
	}
}

void UDominoMainMenuWidget::ClearJoinRoomFeedback()
{
	if (!JoinRoomFeedbackText) return;
	JoinRoomFeedbackText->SetText(FText::GetEmpty());
	JoinRoomFeedbackText->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoMainMenuWidget::ClearJoinRoomSelection()
{
	SelectedRoomCode.Reset();
	SelectedRoomName.Reset();
	RoomListSignature.Reset();
	if (RoomCodeInput) RoomCodeInput->SetText(FText::GetEmpty());
	if (SelectedRoomText)
	{
		SelectedRoomText->SetText(FText::GetEmpty());
		SelectedRoomText->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UDominoMainMenuWidget::ReturnToMainPanel()
{
	if (OwningDominoController && OwningDominoController->GetViewRig())
		OwningDominoController->GetViewRig()->SetMenuModeSelection(false);
	if (AccountWidget) AccountWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	bShowingSubPanel = false;
	if (CafeModalDimmer) CafeModalDimmer->SetVisibility(ESlateVisibility::Collapsed);
	LastPanelName.Reset();
	LastPanelTitleSource.Reset();
	LastPanelBodySource.Reset();
	bOpenedFromPlayModes = false;
	ClearRoomPasswords();
	ClearJoinRoomFeedback();
	ClearJoinRoomSelection();
	if (ActionList) ActionList->SetVisibility(ESlateVisibility::Visible);
	if (bCafeLayout && CafeActionsBorder) CafeActionsBorder->SetVisibility(ESlateVisibility::Visible);
	if (bCafeLayout && PanelBorder)
	{
		bPanelClosing = true; PanelExitTime = 0.f;
		PanelBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else if (PanelBorder) PanelBorder->SetVisibility(ESlateVisibility::Collapsed);
	LastLayoutViewport=FIntPoint::ZeroValue;
	if(OwningDominoController)UpdateResponsiveLayout(OwningDominoController->GetPresentationViewport());
	if (auto* Primary = GetWidgetFromName(bCafeLayout ? TEXT("Play") : TEXT("PlayVsComputer"))) Primary->SetKeyboardFocus();
}

FReply UDominoMainMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if ((Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back) && bShowingSubPanel) { HandleBackClicked(); return FReply::Handled(); }
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UDominoMainMenuWidget::HandlePlayVsComputerClicked()
{
	if (!AccountSubsystem || (!AccountSubsystem->IsReady() && !AccountSubsystem->IsOfflineGuest())) return;
	PlayClick();
	if (ComputerLevelControls) { ShowComputerLevels(); return; }
	StartChosenComputerLevel();
}

void UDominoMainMenuWidget::StartChosenComputerLevel()
{
	if (OwningDominoController) OwningDominoController->StartVsComputerFromMainMenu();
}

void UDominoMainMenuWidget::ShowComputerLevels()
{
	bOpenedFromPlayModes = LastPanelName == TEXT("PLAY MODES");
	ShowPanel(TEXT("COMPUTER LEVELS"), FString());
	RefreshComputerLevels();
	const int32 Focus = DominoComputerLevels::LoadSelected(GGameUserSettingsIni);
	if (ComputerLevelButtons.IsValidIndex(Focus - 1)) ComputerLevelButtons[Focus - 1]->SetKeyboardFocus();
}

void UDominoMainMenuWidget::HandleTableClothClicked()
{
	PlayClick();
	DominoTableCloth::Save(DominoTableCloth::Next(DominoTableCloth::Load(GGameUserSettingsIni), DominoSeasonalEvents::ActiveToday()), GGameUserSettingsIni);
	if (OwningDominoController) OwningDominoController->RefreshTableCloth();
	RefreshAudioControls();
}

void UDominoMainMenuWidget::HandleVenueClicked()
{
	PlayClick();
	const auto Venues = DominoVenues::All();
	const FName CurrentVenue = BrowsedVenue.IsNone() ? DominoVenues::GetSelected() : BrowsedVenue;
	int32 NextIndex = 0;
	for (int32 Index = 0; Index < Venues.Num(); ++Index)
	{
		if (Venues[Index].Id == CurrentVenue)
		{
			NextIndex = (Index + 1) % Venues.Num();
			break;
		}
	}
	BrowsedVenue = Venues[NextIndex].Id;
	if (FDominoVenueContent::Get().IsVenueInstalled(BrowsedVenue))
	{
		DominoVenues::SetSelected(BrowsedVenue, GetWorld());
	}
	RefreshVenueLabel();
}

void UDominoMainMenuWidget::HandleVenueActionClicked()
{
	FDominoVenueContent& Content = FDominoVenueContent::Get();
	switch (Content.GetState(BrowsedVenue))
	{
	case EDominoVenueInstall::NotInstalled:
	case EDominoVenueInstall::Failed:
		PlayClick();
		Content.RequestVenueDownload(BrowsedVenue);
		break;
	case EDominoVenueInstall::Downloading:
		PlayClick();
		Content.CancelDownload(BrowsedVenue);
		break;
	case EDominoVenueInstall::Installed:
		PlayClick();
		Content.RemoveVenue(BrowsedVenue, GetWorld());
		break;
	default:
		break;
	}
}

void UDominoMainMenuWidget::HandleVenueContentChanged(FName VenueId, EDominoVenueInstall State, float)
{
	if (VenueId == BrowsedVenue && State == EDominoVenueInstall::Installed)
	{
		DominoVenues::SetSelected(VenueId, GetWorld());
	}
	RefreshVenueLabel();
}

void UDominoMainMenuWidget::RefreshVenueLabel()
{
	if (!VenueLabel) return;
	if (BrowsedVenue.IsNone()) BrowsedVenue = DominoVenues::GetSelected();
	const DominoVenues::FVenueInfo* Info = DominoVenues::Find(BrowsedVenue);
	if (!Info) return;

	const FDominoVenueContent& Content = FDominoVenueContent::Get();
	const EDominoVenueInstall State = Content.GetState(BrowsedVenue);
	const int64 SizeBytes = Content.GetDownloadSizeBytes(BrowsedVenue);
	const FString SizeMB = SizeBytes >= 0
		? FString::Printf(TEXT("%.1f"), static_cast<double>(SizeBytes) / (1024.0 * 1024.0))
		: FString();
	FString Caption = DominoText::Format(TEXT("Venue: %s"), DominoText::String(Info->DisplayName));
	if (State == EDominoVenueInstall::Unavailable)
		Caption += DominoText::String(TEXT(" · not available"));
	else if (!Content.IsVenueInstalled(BrowsedVenue) && !SizeMB.IsEmpty())
		Caption += DominoText::Format(TEXT(" · %s MB"), SizeMB);
	VenueLabel->SetText(FText::FromString(Caption));

	FString Action;
	switch (State)
	{
	case EDominoVenueInstall::NotInstalled:
		Action = SizeMB.IsEmpty() ? DominoText::String(TEXT("Download"))
			: DominoText::Format(TEXT("Download (%s MB)"), SizeMB);
		break;
	case EDominoVenueInstall::Failed:
		Action = DominoText::String(TEXT("Download failed - try again"));
		break;
	case EDominoVenueInstall::Downloading:
		Action = DominoText::Format(TEXT("Downloading %d%%"), FMath::FloorToInt(Content.GetProgress(BrowsedVenue) * 100.f));
		break;
	case EDominoVenueInstall::Installed:
		Action = DominoText::String(TEXT("Remove"));
		break;
	default:
		break;
	}

	if (!VenueActionLabel || !VenueActionButton || !VenueActionButton->GetParent()) return;
	VenueActionLabel->SetText(FText::FromString(Action));
	VenueActionButton->GetParent()->SetVisibility(Action.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
}

void UDominoMainMenuWidget::HandleMatchLengthClicked()
{
	PlayClick();
	const bool bQuick = DominoMatchOptions::LoadSetTarget(GGameUserSettingsIni) == DominoMatchOptions::QuickSetTarget;
	DominoMatchOptions::SaveSetTarget(bQuick ? DominoMatchOptions::StandardSetTarget : DominoMatchOptions::QuickSetTarget, GGameUserSettingsIni);
	RefreshComputerLevels();
}

void UDominoMainMenuWidget::HandleBlitzClicked()
{
	PlayClick();
	DominoMatchOptions::SaveBlitz(!DominoMatchOptions::LoadBlitz(GGameUserSettingsIni), GGameUserSettingsIni);
	RefreshComputerLevels();
}

void UDominoMainMenuWidget::RefreshComputerLevels()
{
	using namespace DominoPresentationStyle;
	if (MatchLengthLabel) MatchLengthLabel->SetText(DominoText::Text(
		DominoMatchOptions::LoadSetTarget(GGameUserSettingsIni) == DominoMatchOptions::QuickSetTarget ? TEXT("Match: 1 set") : TEXT("Match: 3 sets")));
	if (BlitzLabel) BlitzLabel->SetText(DominoText::Text(
		DominoMatchOptions::LoadBlitz(GGameUserSettingsIni) ? TEXT("Blitz: on, 8 s turns") : TEXT("Blitz: off")));
	const int32 Unlocked = DominoComputerLevels::LoadUnlocked(GGameUserSettingsIni);
	const int32 Beaten = DominoComputerLevels::LoadBeaten(GGameUserSettingsIni);
	const int32 Selected = DominoComputerLevels::LoadSelected(GGameUserSettingsIni);
	for (int32 Index = 0; Index < ComputerLevelButtons.Num(); ++Index)
	{
		const int32 Level = Index + 1;
		const bool bLocked = Level > Unlocked, bBeaten = Level <= Beaten;
		// Every level is open; the last chosen one is the gold call to action.
		const bool bChallenge = Level == Selected;
		UButton* Card = ComputerLevelButtons[Index];
		Button(Card, bChallenge);
		// Two lines of text share a short row, so the shared button inset is trimmed.
		FButtonStyle Compact = Card->GetStyle();
		Compact.SetNormalPadding(FMargin(0.f)); Compact.SetPressedPadding(FMargin(0.f, 1.f, 0.f, 0.f));
		Card->SetStyle(Compact);
		Card->SetIsEnabled(!bLocked);
		Card->SetRenderOpacity(bLocked ? .55f : 1.f);
		const FLinearColor Body = bChallenge ? OnGold : (bLocked ? Muted : Ivory);
		auto Paint = [&](const TCHAR* Part, const FLinearColor& Color)
		{
			if (auto* T = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("ComputerLevel%s%d"), Part, Level)))) T->SetColorAndOpacity(Color);
		};
		Paint(TEXT("Number"), bChallenge ? OnGold : (bLocked ? Muted : AntiqueGold));
		Paint(TEXT("Name"), Body);
		Paint(TEXT("Hint"), bChallenge ? OnGold : Muted);
		if (auto* Hint = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("ComputerLevelHint%d"), Level))))
			Hint->SetText(FText::FromString(FString::Printf(TEXT("%s  \u00B7  %s%s"), *DominoText::String(DominoComputerLevels::Name(Level)),
				*DominoText::String(DominoComputerLevels::Opponents(Level)),
				bBeaten ? *(FString(TEXT("  \u00B7  ")) + DominoText::String(TEXT("BEATEN"))) : TEXT(""))));
		Paint(TEXT("Status"), bChallenge ? OnGold : AntiqueGold);
		// The right column shows what a win on this level pays (server table computer_level_rewards).
		if (auto* Status = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("ComputerLevelStatus%d"), Level))))
			Status->SetText(FText::FromString(DominoText::Format(TEXT("+%d coins \u00B7 +%d XP"),
				DominoComputerLevels::WinCoins(Level), DominoComputerLevels::WinXp(Level))));
		if (auto* Lock = GetWidgetFromName(*FString::Printf(TEXT("ComputerLevelLock%d"), Level)))
			Lock->SetVisibility(bLocked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UDominoMainMenuWidget::HandleComputerLevelChosen(const FString& Level)
{
	if (!AccountSubsystem || (!AccountSubsystem->IsReady() && !AccountSubsystem->IsOfflineGuest())) return;
	if (!DominoComputerLevels::Select(FCString::Atoi(*Level), GGameUserSettingsIni)) return;
	PlayClick();
	StartChosenComputerLevel();
}

void UDominoMainMenuWidget::HandlePlayClicked()
{
	PlayClick();
	bOpenedFromPlayModes = false;
	ShowPanel(TEXT("PLAY MODES"), FString());
}

void UDominoMainMenuWidget::HandleFriendsClicked()
{
    PlayClick();
    if (ShowGuestFeaturePrompt(TEXT("Dostlar"))) return;
    ShowPanel(TEXT("FRIENDS"),TEXT("Dostlarınla çayxanada görüş."));
    LastPanelTitleSource=TEXT("Dostlar");
    if(PanelTitleText)PanelTitleText->SetText(DominoText::Text(LastPanelTitleSource));
}
void UDominoMainMenuWidget::HandleMyFriendsClicked()
{
    PlayClick();
    if (ShowGuestFeaturePrompt(TEXT("Dostlar"))) return;
    if (UDominonlineSocialSubsystem* Social = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineSocialSubsystem>() : nullptr) Social->ShowFriends();
}

void UDominoMainMenuWidget::HandleLanClicked()
{
	if (!AccountSubsystem || (!AccountSubsystem->IsReady() && !AccountSubsystem->IsOfflineGuest())) return;
	bOpenedFromPlayModes = LastPanelName == TEXT("PLAY MODES");
	PlayClick();
	ShowPanel(TEXT("YERLİ ŞƏBƏKƏ (LAN)"), TEXT("Eyni Wi-Fi və ya yerli şəbəkə üçün otaq yarat və ya otağa qoşul."));
}

void UDominoMainMenuWidget::HandleTournamentsClicked()
{
	PlayClick();
    if (ShowGuestFeaturePrompt(TEXT("TURNİR ARENASI"))) return;
	if (AccountWidget) AccountWidget->OpenTournamentsFromMenu();
}

void UDominoMainMenuWidget::HandleCosmeticsClicked()
{
	PlayClick();
    if (ShowGuestFeaturePrompt(TEXT("Mağaza"))) return;
	if (AccountWidget) AccountWidget->OpenCosmeticsFromMenu();
}

bool UDominoMainMenuWidget::ShowGuestFeaturePrompt(const FString& FeatureTitle)
{
    if (AccountSubsystem && AccountSubsystem->IsReady()) return false;
    // A plain panel has only Back. No room, login, or account RPC controls are exposed.
    ShowPanel(TEXT("GUEST FEATURE"), DominoGuestFeature::Message());
    LastPanelTitleSource = FeatureTitle;
    if (PanelTitleText) PanelTitleText->SetText(DominoText::Text(FeatureTitle));
    return true;
}

void UDominoMainMenuWidget::RefreshLocalizedPanelText()
{
	if (bShowingSubPanel)
	{
		if (PanelTitleText && !LastPanelTitleSource.IsEmpty())
			PanelTitleText->SetText(DominoText::Text(LastPanelTitleSource));
		if (PanelBodyText && !LastPanelBodySource.IsEmpty() && LastPanelName != TEXT("ONLAYN OYUN"))
			PanelBodyText->SetText(DominoText::Text(LastPanelBodySource));
	}
	if (SelectedRoomText && !SelectedRoomName.IsEmpty())
		SelectedRoomText->SetText(DominoText::Text(DominoText::Format(TEXT("Seçildi: %s"), *SelectedRoomName)));
}

void UDominoMainMenuWidget::RefreshLanguageControls()
{
	const bool bAz = DominoText::GetLanguage() == TEXT("az");
	if (auto* AzBtn = Cast<UButton>(GetWidgetFromName(TEXT("LanguageAz"))))
	{
		DominoUi::StyleTile(AzBtn, bAz);
		if (auto* L = Cast<UTextBlock>(AzBtn->GetContent())) L->SetColorAndOpacity(FSlateColor::UseForeground());
	}
	if (auto* EnBtn = Cast<UButton>(GetWidgetFromName(TEXT("LanguageEn"))))
	{
		DominoUi::StyleTile(EnBtn, !bAz);
		if (auto* L = Cast<UTextBlock>(EnBtn->GetContent())) L->SetColorAndOpacity(FSlateColor::UseForeground());
	}
}

void UDominoMainMenuWidget::HandleHostClicked()
{
	if (!AccountSubsystem || (!AccountSubsystem->IsReady() && !AccountSubsystem->IsOfflineGuest()) || (FriendRoomSubsystem && FriendRoomSubsystem->IsBusy())) return;
	PlayClick();
	ClearRoomPasswords();
	ShowPanel(TEXT("CREATE ROOM"), TEXT("Yerli şəbəkə otağı üçün ad və parol yaz."));
	LastPanelTitleSource = TEXT("YERLİ ŞƏBƏKƏ — OTAQ YARAT");
	if (PanelTitleText) PanelTitleText->SetText(DominoText::Text(LastPanelTitleSource));
	if (RoomNameInput) RoomNameInput->SetKeyboardFocus();
}

void UDominoMainMenuWidget::HandleJoinClicked()
{
	if (!AccountSubsystem || (!AccountSubsystem->IsReady() && !AccountSubsystem->IsOfflineGuest()) || (FriendRoomSubsystem && FriendRoomSubsystem->IsBusy())) return;
	PlayClick();
	ClearRoomPasswords();
	ClearJoinRoomSelection();
	ShowPanel(TEXT("FRIEND ROOMS"), TEXT("Yerli şəbəkə otağının kodunu yaz və ya siyahıdan otaq seç."));
	LastPanelTitleSource = TEXT("YERLİ ŞƏBƏKƏ — OTAĞA QOŞUL");
	if (PanelTitleText) PanelTitleText->SetText(DominoText::Text(LastPanelTitleSource));
	HandleRefreshRoomsClicked();
}

void UDominoMainMenuWidget::HandleRoomConnectClicked()
{
	if (!AccountSubsystem || (!AccountSubsystem->IsReady() && !AccountSubsystem->IsOfflineGuest()) || !FriendRoomSubsystem
		|| FriendRoomSubsystem->IsBusy() || !RoomCodeInput || !JoinRoomPasswordInput) return;
	PlayClick();
	ClearJoinRoomFeedback();
	const FString Code = RoomCodeInput->GetText().ToString().TrimStartAndEnd().ToUpper();
	const FString Password = JoinRoomPasswordInput->GetText().ToString();
	if (Code.Len() != 6)
	{
		SetJoinRoomFeedback(TEXT("Siyahıdan otaq seç və ya 6 simvolluq dəvət kodunu yaz."));
		return;
	}
	if (Password.Len() < 4 || Password.Len() > 32)
	{
		SetJoinRoomFeedback(TEXT("Dostunun verdiyi otaq parolunu yaz (4–32 simvol)."));
		return;
	}
	ClearRoomPasswords();
	FriendRoomSubsystem->JoinRoom(Code, Password);
	RefreshFriendRoomControls();
}

void UDominoMainMenuWidget::HandleCreateRoomClicked()
{
	if (!AccountSubsystem || (!AccountSubsystem->IsReady() && !AccountSubsystem->IsOfflineGuest()) || !FriendRoomSubsystem
		|| FriendRoomSubsystem->IsBusy() || !RoomNameInput || !HostRoomPasswordInput) return;
	PlayClick();
	const FString Name = RoomNameInput->GetText().ToString().TrimStartAndEnd();
	const FString Password = HostRoomPasswordInput->GetText().ToString();
	const FString Address = RoomHostAddressInput ? RoomHostAddressInput->GetText().ToString().TrimStartAndEnd() : FString();
	if (Name.Len() < 1 || Name.Len() > 40)
	{
		SetNetworkPanelMessage(TEXT("Otağın adını yaz (1–40 simvol)."));
		return;
	}
	if (Password.Len() < 4 || Password.Len() > 32)
	{
		SetNetworkPanelMessage(TEXT("Otaq üçün 4–32 simvolluq parol yaz. Məsələn: 1234."));
		return;
	}
	ClearRoomPasswords();
	FriendRoomSubsystem->CreateRoom(Name, Password, Address);
	RefreshFriendRoomControls();
}

void UDominoMainMenuWidget::HandleRefreshRoomsClicked()
{
	if (!AccountSubsystem || (!AccountSubsystem->IsReady() && !AccountSubsystem->IsOfflineGuest()) || !FriendRoomSubsystem || FriendRoomSubsystem->IsBusy()) return;
	ClearJoinRoomFeedback();
	FriendRoomSubsystem->FetchRooms(RoomSearchInput ? RoomSearchInput->GetText().ToString().TrimStartAndEnd() : FString());
	RefreshFriendRoomControls();
}

void UDominoMainMenuWidget::HandleRoomSelected(const FString& Code)
{
	if (!AccountSubsystem || (!AccountSubsystem->IsReady() && !AccountSubsystem->IsOfflineGuest()) || !FriendRoomSubsystem || FriendRoomSubsystem->IsBusy()) return;
	PlayClick();
	ClearRoomPasswords();
	ClearJoinRoomFeedback();
	for (const FDominonlineFriendRoom& Room : FriendRoomSubsystem->GetRooms())
	{
		if (Room.Code != Code || Room.bInProgress || Room.Players >= 4) continue;
		SelectedRoomCode = Room.Code;
		SelectedRoomName = Room.Name.Replace(TEXT("\r"), TEXT(" ")).Replace(TEXT("\n"), TEXT(" ")).Left(40);
		if (RoomCodeInput) RoomCodeInput->SetText(FText::FromString(Room.Code));
		if (SelectedRoomText)
		{
			SelectedRoomText->SetText(DominoText::Text(DominoText::Format(TEXT("Seçildi: %s"), *SelectedRoomName)));
			SelectedRoomText->SetVisibility(ESlateVisibility::Visible);
		}
		RefreshFriendRoomControls();
		if (JoinRoomPasswordInput) JoinRoomPasswordInput->SetKeyboardFocus();
		if (PanelScroll && JoinRoomPasswordInput)
		{
			ForceLayoutPrepass();
			PanelScroll->ScrollWidgetIntoView(JoinRoomPasswordInput, false, EDescendantScrollDestination::Center, 8.f);
		}
		return;
	}
}

void UDominoMainMenuWidget::HandleRoomCodeChanged(const FText& Text)
{
	if (!SelectedRoomCode.IsEmpty() && Text.ToString().TrimStartAndEnd().ToUpper() == SelectedRoomCode) return;
	SelectedRoomCode.Reset();
	SelectedRoomName.Reset();
	ClearJoinRoomFeedback();
	if (SelectedRoomText)
	{
		SelectedRoomText->SetText(FText::GetEmpty());
		SelectedRoomText->SetVisibility(ESlateVisibility::Collapsed);
	}
	RefreshFriendRoomControls();
}

void UDominoMainMenuWidget::HandleFriendRoomsChanged()
{
	if (!FriendRoomSubsystem) return;
	if (LastPanelName == TEXT("CREATE ROOM") || LastPanelName == TEXT("FRIEND ROOMS"))
	{
		const FString Status = FriendRoomSubsystem->GetStatusMessage();
		if (!Status.IsEmpty())
		{
			const bool bRoutineListStatus = Status == TEXT("Otaqlar yüklənir…") || Status == TEXT("Dostunun otağını seç və parolu yaz.");
			if (LastPanelName == TEXT("FRIEND ROOMS") && !bRoutineListStatus) SetJoinRoomFeedback(Status);
			else if (LastPanelName == TEXT("CREATE ROOM")) SetNetworkPanelMessage(Status);
		}
	}
	RefreshFriendRoomControls();
}

void UDominoMainMenuWidget::HandleHostPasswordVisibilityClicked()
{
	if (!HostRoomPasswordInput) return;
	HostRoomPasswordInput->SetIsPassword(!HostRoomPasswordInput->GetIsPassword());
	if (HostPasswordVisibilityText) HostPasswordVisibilityText->SetText(DominoText::Text(HostRoomPasswordInput->GetIsPassword() ? TEXT("Göstər") : TEXT("Gizlət")));
}

void UDominoMainMenuWidget::HandleJoinPasswordVisibilityClicked()
{
	if (!JoinRoomPasswordInput) return;
	JoinRoomPasswordInput->SetIsPassword(!JoinRoomPasswordInput->GetIsPassword());
	if (JoinPasswordVisibilityText) JoinPasswordVisibilityText->SetText(DominoText::Text(JoinRoomPasswordInput->GetIsPassword() ? TEXT("Göstər") : TEXT("Gizlət")));
}

void UDominoMainMenuWidget::HandleHostConnectionClicked()
{
	if (!HostConnectionControls) return;
	HostConnectionControls->SetVisibility(HostConnectionControls->GetVisibility() == ESlateVisibility::Collapsed
		? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UDominoMainMenuWidget::HandleHowToPlayClicked()
{
	PlayClick();
	ShowPanel(TEXT("HOW TO PLAY"), TEXT("HOW TO PLAY GUIDE"));
}

void UDominoMainMenuWidget::BuildAdPrivacyControl(UVerticalBox* Parent)
{
	using namespace DominoPresentationStyle;
	AdPrivacyButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("AdPrivacyButton"));
	Button(AdPrivacyButton, false);
	auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Text(Label, 19, Ivory);
	Label->SetAutoWrapText(true);
	Label->SetJustification(ETextJustify::Center);
	Label->SetColorAndOpacity(FSlateColor::UseForeground());
	Label->SetText(DominoText::Text(TEXT("Ad privacy")));
	AdPrivacyButton->SetContent(Label);
	AdPrivacyButton->SetVisibility(ESlateVisibility::Collapsed);
	AdPrivacyButton->OnClicked.AddDynamic(this, &UDominoMainMenuWidget::HandleAdPrivacyClicked);
	Parent->AddChildToVerticalBox(AdPrivacyButton)->SetPadding(FMargin(0.f, 4.f));
}

void UDominoMainMenuWidget::RefreshAdPrivacyControl()
{
	NextAdPrivacyCheck = FPlatformTime::Seconds() + .5;
	const auto* Ads = GetAds();
	if (AdPrivacyButton)
		AdPrivacyButton->SetVisibility(LastPanelName == TEXT("SETTINGS") && Ads && Ads->IsPrivacyOptionsRequired()
			? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UDominoMainMenuWidget::HandleAdPrivacyClicked()
{
	if (auto* Ads = GetAds(); Ads && Ads->IsPrivacyOptionsRequired())
	{
		PlayClick();
		Ads->ShowPrivacyOptions();
	}
}

void UDominoMainMenuWidget::HandleSettingsClicked()
{
	PlayClick();
	ShowPanel(TEXT("SETTINGS"), TEXT("Səs və dil seçimləri dərhal tətbiq olunur."));
	if (VenueLabel) FDominoVenueContent::Get().RefreshCatalog();
}
void UDominoMainMenuWidget::HandleLanguageAz(){DominoText::SetLanguage(TEXT("az"),GGameUserSettingsIni); RefreshLocalizedPanelText(); RefreshAudioControls(); RefreshLanguageControls();}
void UDominoMainMenuWidget::HandleLanguageEn(){DominoText::SetLanguage(TEXT("en"),GGameUserSettingsIni); RefreshLocalizedPanelText(); RefreshAudioControls(); RefreshLanguageControls();}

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
	if (LastPanelName == TEXT("QUICK PLAY"))
	{
		auto* GI = GetGameInstance();
		if (auto* QP = GI ? GI->GetSubsystem<UDominoQuickPlaySubsystem>() : nullptr;
			QP && QP->GetState() != EDominoQuickPlayState::Cancelling)
		{
			if (QP->GetState() == EDominoQuickPlayState::Matched)
				if (auto* T = GI->GetSubsystem<UDominoTransportSubsystem>()) T->DisconnectTransport();
			QP->CancelQuickPlay();
		}
	}
	if (LastPanelName == TEXT("Dostla botlara qarşı") && bFriendsVsBotsConnecting)
	{
		bFriendsVsBotsConnecting = false;
		if (FriendsVsBotsSocial) FriendsVsBotsSocial->CancelQueuedMatchInvite();
		RefreshFriendsVsBotsControls();
		if (auto* GI = GetGameInstance())
			if (auto* T = GI->GetSubsystem<UDominoTransportSubsystem>()) T->DisconnectTransport();
	}
    if(LastPanelName==TEXT("ONLAYN OYUN") && OwningDominoController)
        if(auto* T=OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>())T->DisconnectTransport();
	if (FriendRoomSubsystem && FriendRoomSubsystem->IsBusy() && !FriendRoomSubsystem->CancelRoomListRequest()) return;
	PlayClick();
	if (LastPanelName == TEXT("Oyun növünün qaydaları"))
	{
		ShowPanel(TEXT("Yeni oyun növləri"), FString());
		return;
	}
	if (LastPanelName == TEXT("Yeni oyun növləri") && bOpenedFromPlayModes)
	{
		bOpenedFromPlayModes = false;
		ShowPanel(TEXT("PLAY MODES"), FString());
		return;
	}
	if (bOpenedFromPlayModes && (LastPanelName == TEXT("CREATE ROOM") || LastPanelName == TEXT("FRIEND ROOMS")))
	{
		ClearRoomPasswords();
		ClearJoinRoomFeedback();
		ClearJoinRoomSelection();
		ShowPanel(TEXT("YERLİ ŞƏBƏKƏ (LAN)"), TEXT("Eyni Wi-Fi və ya yerli şəbəkə üçün otaq yarat və ya otağa qoşul."));
		return;
	}
	if (bOpenedFromPlayModes && (LastPanelName == TEXT("COMPUTER LEVELS")
		|| LastPanelName == TEXT("ONLAYN OYUN") || LastPanelName == TEXT("YERLİ ŞƏBƏKƏ (LAN)")))
	{
		bOpenedFromPlayModes = false;
		ShowPanel(TEXT("PLAY MODES"), FString());
		return;
	}
	ReturnToMainPanel();
}

void UDominoMainMenuWidget::PlayClick()
{
	if (bCafeLayout) UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::UIClick);
	if (OwningDominoController && OwningDominoController->GetViewRig())
		OwningDominoController->GetViewRig()->SkipMenuIntro();
}

void UDominoMainMenuWidget::RefreshAudioControls()
{
	if (!bCafeLayout) return;
	if (SoundToggleLabel) SoundToggleLabel->SetText(DominoText::Text(UDominoPresentationAudio::IsSoundEnabled(this) ? TEXT("Sound on") : TEXT("Sound off")));
	if (MasterVolumeLabel) MasterVolumeLabel->SetText(DominoText::Text(DominoText::Format(TEXT("Volume  %d%%"), FMath::RoundToInt(UDominoPresentationAudio::GetMasterVolume(this) * 100.f))));
	if (AmbienceLabel) AmbienceLabel->SetText(DominoText::Text(DominoText::Format(TEXT("Cafe ambience: %s"),
		*DominoText::String(UDominoPresentationAudio::AmbienceLevelName(UDominoPresentationAudio::GetAmbienceVolume(this))))));
	if (HapticsLabel) HapticsLabel->SetText(DominoText::Text(DominoText::Format(TEXT("Vibration: %s"),
		*DominoText::String(UDominoPresentationAudio::IsHapticsEnabled(this) ? TEXT("on") : TEXT("off")))));
	if (TableClothLabel) TableClothLabel->SetText(FText::FromString(DominoText::Format(TEXT("Table cloth: %s"),
		DominoText::String(DominoTableCloth::Name(DominoTableCloth::Load(GGameUserSettingsIni), DominoSeasonalEvents::ActiveToday())))));
	RefreshVenueLabel();
	if (AboutText)
	{
		// Unset in config means the engine default, so the label never shows an empty version.
		FString Version;
		if (!GConfig || !GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni) || Version.IsEmpty())
			Version = TEXT("1.0.0.0");
		AboutText->SetText(DominoText::Text(DominoText::Format(TEXT("Dominonline version %s"), *Version) + TEXT("  ·  ")
			+ DominoText::String(TEXT("Cafe ambience: \"Turkish Cafe Breakfast Ambience\" by TheFieldRecordist (freesound.org/s/789044), CC BY 4.0, modified.")) + TEXT("\n")
			+ DominoText::String(TEXT("Wood, panel, parquet, chair and sconce assets: Poly Haven (CC0).")) + TEXT("\n")
			+ DominoText::String(TEXT("Fonts: Epilogue and Plus Jakarta Sans, SIL Open Font License 1.1."))));
	}
}

void UDominoMainMenuWidget::HandleAmbienceClicked()
{
	UDominoPresentationAudio::CycleAmbienceLevel(this);
	PlayClick(); RefreshAudioControls();
}

void UDominoMainMenuWidget::HandleHapticsClicked()
{
	UDominoPresentationAudio::SetHapticsEnabled(this, !UDominoPresentationAudio::IsHapticsEnabled(this));
	PlayClick(); RefreshAudioControls();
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
    // Friends-vs-bots connection failures surface while the panel waits (not only on Back).
    if (bFriendsVsBotsConnecting && LastPanelName == TEXT("Dostla botlara qarşı"))
    {
        auto* GI = GetGameInstance();
        auto* T = GI ? GI->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
        if (T && (T->GetTransportState() == EDominoTransportState::ConnectionFailed ||
            T->GetTransportState() == EDominoTransportState::AuthenticationExpired))
        {
            const FText Status = T->GetTransportStatusText();
            if (T->WasFriendsVsBotsCreateUnavailable()) ApplyOnlineModeStatus(true, 404);
            T->DisconnectTransport();
            bFriendsVsBotsConnecting = false;
            if (FriendsVsBotsSocial) FriendsVsBotsSocial->CancelQueuedMatchInvite();
            RefreshFriendsVsBotsControls();
            if (PanelBodyText) PanelBodyText->SetText(Status);
        }
    }
    // Quick Play hides Cancel once a match is found; if the room connection then fails for
    // good, say so and free the transport instead of showing "Connecting..." forever.
    if (auto* GI = GetGameInstance())
        if (auto* QuickPlay = GI->GetSubsystem<UDominoQuickPlaySubsystem>(); QuickPlay && QuickPlay->GetState() == EDominoQuickPlayState::Matched)
            if (auto* T = GI->GetSubsystem<UDominoTransportSubsystem>(); T
                // AuthenticationExpired is left to the transport's own session-refresh recovery.
                && T->GetTransportState() == EDominoTransportState::ConnectionFailed && !T->CanRetryOnlineConnection())
            {
                const FText Why = T->GetTransportStatusText();
                T->DisconnectTransport();
                QuickPlay->FailMatchedJoin(Why.ToString());
            }
	if (SeasonRibbonButton && FPlatformTime::Seconds() >= NextSeasonRibbonRefresh) RefreshSeasonRibbon();
	// Admin announcements and the personal inbox refresh only while the menu is on screen (throttled inside).
	if (CafeNewsCard && MainMenuSurface && MainMenuSurface->GetVisibility() != ESlateVisibility::Collapsed)
		if (auto* GI = GetGameInstance()) if (auto* News = GI->GetSubsystem<UDominoNewsSubsystem>()) News->Poll();
	if (const UDominonlineDailySubsystem* Daily = GetDaily(); Daily && Daily->GetRevision() != DailyRevisionSeen)
	{
		DailyRevisionSeen = Daily->GetRevision();
		const auto& Status = Daily->GetStatus();
		const bool bClaimedToday = Status.bValid && Status.bClaimedToday;
		if (bClaimedToday && !bDailyBonusClaimed)
			if (auto* Ads = GetAds()) Ads->RefreshStatus();
		bDailyBonusClaimed = bClaimedToday;
		if (LastPanelName == TEXT("DAILY")) RefreshDailyControls();
		if (LastPanelName == TEXT("ACHIEVEMENTS")) RefreshAchievementControls();
	}
	if (const auto* Ads = GetAds(); Ads && (Ads->GetRevision() != AdsRevisionSeen
		|| (AdGrantUntil > 0. && FPlatformTime::Seconds() >= AdGrantUntil)))
	{
		AdsRevisionSeen = Ads->GetRevision();
		RefreshDailyAds();
	}
	// Consent can change even if the SDK cannot initialize and send its Ready event.
	if (LastPanelName == TEXT("SETTINGS") && FPlatformTime::Seconds() >= NextAdPrivacyCheck)
		RefreshAdPrivacyControl();
    // The account layer is a sibling: keep its live 3D backdrop free of home controls.
    if (MainMenuSurface && AccountSubsystem)
        MainMenuSurface->SetVisibility((AccountSubsystem->IsReady() || AccountSubsystem->IsOfflineGuest()) && !IsAccountModalBlocking()
            ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if(LastPanelName==TEXT("ONLAYN OYUN") && OwningDominoController)
    {
        if(auto* T=OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>())
        {
            const bool Idle=T->GetTransportMode()==EDominoTransportMode::Udp;
            const bool bAccountReady=AccountSubsystem && AccountSubsystem->IsReady();
            if(OnlineCreateButton)OnlineCreateButton->SetIsEnabled(Idle && bAccountReady);
            if(OnlineChaosButton)OnlineChaosButton->SetIsEnabled(Idle && bAccountReady);
            if(OnlineJoinButton)OnlineJoinButton->SetIsEnabled(Idle && bAccountReady && !T->IsOnlineRoomListBusy());
            if(OnlineRetryButton)
            {
                const bool Retryable=bAccountReady && T->CanRetryOnlineConnection();
                OnlineRetryButton->SetVisibility(Retryable?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
                OnlineRetryButton->SetIsEnabled(Retryable);
            }
            RefreshOnlineRoomControls();
            if(!Idle && PanelBodyText)PanelBodyText->SetText(T->GetTransportStatusText());
        }
    }
	const FVector2D Size = MyGeometry.GetLocalSize();
	UpdateResponsiveLayout(FIntPoint(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y)));
	if (!bCafeLayout) return;
	if (OwningDominoController && OwningDominoController->GetViewRig())
		OwningDominoController->GetViewRig()->SetMenuPanelOpen(bShowingSubPanel || IsAccountModalBlocking());
	if (EntranceTime < 0.24f)
	{
		if (EntranceTime <= 0.f) StaggerHomeTiles();
		EntranceTime = FMath::Min(0.24f, EntranceTime + InDeltaTime);
		const float Alpha = FMath::SmoothStep(0.f, 1.f, EntranceTime / 0.24f);
		for (UBorder* Border : { CafeLogoBorder.Get(), CafeActionsBorder.Get(), CafePrimaryBorder.Get() })
		{
			if (!Border) continue;
			Border->SetRenderOpacity(Alpha);
			Border->SetRenderTranslation(FVector2D(0.f, 6.f * (1.f - Alpha)));
		}
		if (CafeWordmark) CafeWordmark->SetRenderScale(FVector2D(FMath::Lerp(0.97f,1.f,Alpha)));
	}
	if (CafePrimaryButton && CafePrimaryActionSize)
	{
		PrimaryPressScale=FMath::FInterpTo(PrimaryPressScale,CafePrimaryButton->IsPressed()?0.975f:1.f,InDeltaTime,18.f);
		CafePrimaryActionSize->SetRenderScale(FVector2D(PrimaryPressScale));
	}
	if (bShowingSubPanel && PanelBorder && PanelRevealTime < 0.18f)
	{
		PanelRevealTime = FMath::Min(0.18f, PanelRevealTime + InDeltaTime);
		const float Alpha = FMath::SmoothStep(0.f, 1.f, PanelRevealTime / 0.18f);
		PanelBorder->SetRenderOpacity(Alpha);
		PanelBorder->SetRenderTranslation(FVector2D(0.f, 8.f * (1.f - Alpha)));
	}
	if (bPanelClosing && PanelBorder)
	{
		PanelExitTime=FMath::Min(0.16f,PanelExitTime+InDeltaTime);
		const float Alpha=1.f-FMath::SmoothStep(0.f,1.f,PanelExitTime/0.16f);
		PanelBorder->SetRenderOpacity(Alpha);
		PanelBorder->SetRenderTranslation(FVector2D(0.f,6.f*(1.f-Alpha)));
		if (PanelExitTime>=0.16f)
		{
			PanelBorder->SetVisibility(ESlateVisibility::Collapsed);
			bPanelClosing=false;
		}
	}
}

void UDominoMainMenuWidget::HandleOnlineClicked()
{
    if (!AccountSubsystem || !AccountSubsystem->IsReady()) return;
    bOpenedFromPlayModes = LastPanelName == TEXT("PLAY MODES");
    PlayClick(); ShowPanel(TEXT("ONLAYN OYUN"),TEXT("Choose a room and tap Join. No invite code needed."));
    HandleOnlineRefresh();
}
void UDominoMainMenuWidget::HandleOnlineRefresh()
{
    if (!AccountSubsystem || !AccountSubsystem->IsReady()) return;
    if(!OwningDominoController)return;
    if(auto* T=OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>())
    {
        if(!T->RefreshOnlineRooms()&&T->GetConfiguredOnlineBaseUrl().IsEmpty())SetNetworkPanelMessage(TEXT("Onlayn server ünvanı hələ konfiqurasiya edilməyib."));
        RefreshOnlineRoomControls();
    }
}
void UDominoMainMenuWidget::HandleOnlineRetry()
{
    if (!OwningDominoController || !AccountSubsystem || !AccountSubsystem->IsReady()) return;
    if (auto* T=OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>())
    {
        if (!T->CanRetryOnlineConnection()) return;
        PlayClick();
        T->RetryOnlineConnection();
        if (PanelBodyText) PanelBodyText->SetText(T->GetTransportStatusText());
        if (OnlineRetryButton) OnlineRetryButton->SetVisibility(ESlateVisibility::Collapsed);
    }
}
#if WITH_DEV_AUTOMATION_TESTS
void UDominoMainMenuWidget::ShowOnlineBrowserForTest()
{
    ShowPanel(TEXT("ONLAYN OYUN"),TEXT("Choose a room and tap Join. No invite code needed."));
    if(OwningDominoController)if(auto* T=OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>())T->PreviewOnlineRoomsForTest();
    RefreshOnlineRoomControls();
}
#endif
void UDominoMainMenuWidget::HandleOnlineRoomSelected(const FString& Id)
{
    if(!OwningDominoController||!AccountSubsystem||!AccountSubsystem->IsReady())return;
    auto* T=OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
    if(!T||!T->GetOnlineRooms().ContainsByPredicate([&](const FDominoOnlineRoom& Room){return Room.MatchId==Id;}))return;
    if(!AccountSubsystem->BeginCloudflareOnline(T->GetConfiguredOnlineBaseUrl(),Id,false))SetNetworkPanelMessage(TEXT("Could not join the room. Refresh the list and try again."));
}
void UDominoMainMenuWidget::RefreshOnlineRoomControls()
{
    if(!OnlineRoomList||!OwningDominoController)return;
    auto* T=OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();if(!T)return;
    const bool Ready=AccountSubsystem&&AccountSubsystem->IsReady();
    if(!Ready){T->CancelOnlineRoomList();OnlineRoomList->ClearChildren();OnlineRoomButtons.Reset();OnlineRoomSignature.Reset();return;}
    const FString Signature=DominoText::GetLanguage()+FString::FromInt(T->GetOnlineRoomListRevision());
    if(Signature==OnlineRoomSignature)return;OnlineRoomSignature=Signature;
    OnlineRoomList->ClearChildren();OnlineRoomButtons.Reset();
    if(T->GetTransportMode()==EDominoTransportMode::Udp&&PanelBodyText&&!T->GetOnlineRoomListStatus().IsEmpty())PanelBodyText->SetText(T->GetOnlineRoomListStatus());
    int32 Index=0;
    for(const auto& Room:T->GetOnlineRooms())
    {
        auto* Row=WidgetTree->ConstructWidget<UDominoFriendRoomButton>();Row->InitializeRoom(Room.MatchId);
        Row->OnRoomChosen.AddDynamic(this,&UDominoMainMenuWidget::HandleOnlineRoomSelected);
        DominoPresentationStyle::Button(Row);
        auto* Line=WidgetTree->ConstructWidget<UHorizontalBox>();Row->SetContent(Line);
        if(auto* LineSlot=Cast<UButtonSlot>(Line->Slot)){LineSlot->SetHorizontalAlignment(HAlign_Fill);LineSlot->SetPadding(FMargin(12,0));}
        auto* Label=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),*FString::Printf(TEXT("OnlineRoomTitle%d"),Index));
        DominoPresentationStyle::BrandText(Label,20);Label->SetColorAndOpacity(DominoPresentationStyle::Ivory);
        Label->SetText(DominoText::Text(DominoText::Format(TEXT("Room %d"),++Index)));
        auto* LabelSlot=Line->AddChildToHorizontalBox(Label);LabelSlot->SetVerticalAlignment(VAlign_Center);LabelSlot->SetPadding(FMargin(4,0,10,0));
        // Seat chip: gold once the table is full, so a waiting room reads apart from a ready one.
        const bool bFull=Room.Players>=4;
        auto* Chip=WidgetTree->ConstructWidget<UBorder>();
        Chip->SetBrush(DominoPresentationStyle::PillBrush(DominoPresentationStyle::GlassFill, bFull?DominoPresentationStyle::Gold:DominoPresentationStyle::Hairline,1.f));
        Chip->SetPadding(FMargin(10,3));
        auto* ChipText=WidgetTree->ConstructWidget<UTextBlock>();DominoPresentationStyle::Text(ChipText,15,bFull?DominoPresentationStyle::AntiqueGold:DominoPresentationStyle::Muted);
        ChipText->SetText(DominoText::Text(DominoText::Format(TEXT("%d/4 players"),Room.Players)));Chip->SetContent(ChipText);
        auto* ChipSlot=Line->AddChildToHorizontalBox(Chip);ChipSlot->SetVerticalAlignment(VAlign_Center);
        ChipSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));ChipSlot->SetHorizontalAlignment(HAlign_Left);
        auto* Action=WidgetTree->ConstructWidget<UBorder>();
        Action->SetBrush(FSlateRoundedBoxBrush(DominoPresentationStyle::AntiqueGold,10.f));Action->SetPadding(FMargin(14,6));
        auto* ActionText=WidgetTree->ConstructWidget<UTextBlock>();DominoPresentationStyle::BrandText(ActionText,16);ActionText->SetColorAndOpacity(DominoPresentationStyle::OnGold);
        ActionText->SetText(DominoText::Text(Room.bResume?TEXT("RETURN"):TEXT("JOIN")));Action->SetContent(ActionText);
        Line->AddChildToHorizontalBox(Action)->SetVerticalAlignment(VAlign_Center);
        auto* Size=WidgetTree->ConstructWidget<USizeBox>();Size->SetMinDesiredHeight(96.f);Size->SetContent(Row);
        OnlineRoomList->AddChildToVerticalBox(Size)->SetPadding(FMargin(0,6));OnlineRoomButtons.Add(Row);
        Row->SetIsEnabled(T->GetTransportMode()==EDominoTransportMode::Udp);
    }
}
void UDominoMainMenuWidget::HandleOnlineChaosCreate()
{
    if(AccountSubsystem && AccountSubsystem->IsOfflineGuest()){SetNetworkPanelMessage(DominoGuestFeature::Message());return;}
    if(!OwningDominoController)return;
    auto* T=OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
    const FString Url=T?T->GetConfiguredOnlineBaseUrl():FString();
    if(!AccountSubsystem || !AccountSubsystem->IsReady()){SetNetworkPanelMessage(TEXT("Əvvəlcə hesabınıza daxil olun."));return;}
    if(Url.IsEmpty()){SetNetworkPanelMessage(TEXT("Onlayn server ünvanı hələ konfiqurasiya edilməyib."));return;}
    if(!AccountSubsystem->BeginCloudflareOnline(Url,FString(),true,true))SetNetworkPanelMessage(TEXT("Otaq açıla bilmədi. Yenidən cəhd edin."));
}
void UDominoMainMenuWidget::HandleOnlineCreate()
{
    if(AccountSubsystem && AccountSubsystem->IsOfflineGuest()){SetNetworkPanelMessage(DominoGuestFeature::Message());return;}
    if(!OwningDominoController)return;
    auto* T=OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
    const FString Url=T?T->GetConfiguredOnlineBaseUrl():FString();
    if(!AccountSubsystem || !AccountSubsystem->IsReady()){SetNetworkPanelMessage(TEXT("Əvvəlcə hesabınıza daxil olun."));return;}
    if(Url.IsEmpty()){SetNetworkPanelMessage(TEXT("Onlayn server ünvanı hələ konfiqurasiya edilməyib."));return;}
    if(!AccountSubsystem->BeginCloudflareOnline(Url,FString(),true))SetNetworkPanelMessage(TEXT("Otaq açıla bilmədi. Yenidən cəhd edin."));
}
void UDominoMainMenuWidget::HandleOnlineJoin()
{
    if(AccountSubsystem && AccountSubsystem->IsOfflineGuest()){SetNetworkPanelMessage(DominoGuestFeature::Message());return;}
    if(!OwningDominoController || !OnlineMatchInput)return;
    auto* T=OwningDominoController->GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
    const FString Url=T?T->GetConfiguredOnlineBaseUrl():FString();
    if(!AccountSubsystem || !AccountSubsystem->IsReady()){SetNetworkPanelMessage(TEXT("Əvvəlcə hesabınıza daxil olun."));return;}
    if(Url.IsEmpty()){SetNetworkPanelMessage(TEXT("Onlayn server ünvanı hələ konfiqurasiya edilməyib."));return;}
	const FString InviteCode = OnlineMatchInput->GetText().ToString().TrimStartAndEnd();
	if (!IsValidOnlineInviteCode(InviteCode))
	{
		SetNetworkPanelMessage(TEXT("Dəvət kodu 32 kiçik hərfli onaltılıq simvoldan ibarət olmalıdır."));
		OnlineMatchInput->SetKeyboardFocus();
		return;
	}
    if(!AccountSubsystem->BeginCloudflareOnline(Url,InviteCode,false))
        SetNetworkPanelMessage(TEXT("Dəvət kodunu və bağlantını yoxlayın."));
}

void UDominoMainMenuWidget::SuspendForExternalSheet()
{
    if (ExternalSheetDepth++ == 0)
    {
        VisibilityBeforeSheet = GetVisibility();
        SetVisibility(ESlateVisibility::Collapsed);
    }
}
void UDominoMainMenuWidget::ResumeFromExternalSheet()
{
    if (ExternalSheetDepth > 0 && --ExternalSheetDepth == 0)
    {
        SetVisibility(VisibilityBeforeSheet);
        if (IsVisible()) SetKeyboardFocus();
    }
}

// --- Wave 4: G13 (Tutorial), G14 (Quick Play), G15 (Push Notifications) ---

void UDominoMainMenuWidget::MaybeAutoOpenTutorial()
{
    if (bCheckedFirstLaunchTutorial || GIsAutomationTesting || IsAccountModalBlocking())
    {
        return;
    }
    bCheckedFirstLaunchTutorial = true;
    if (TutorialOverlay && DominoTutorial::ShouldAutoOpenOnFirstLaunch(GGameUserSettingsIni))
    {
        TutorialOverlay->OpenTutorial(GGameUserSettingsIni);
        // Opens by itself only on the very first launch, even if it is closed early;
        // the menu's tutorial button still reopens it on request.
        DominoTutorial::MarkCompleted(GGameUserSettingsIni);
    }
}

void UDominoMainMenuWidget::HandleStartTutorialClicked()
{
    PlayClick();
    if (TutorialOverlay)
    {
        TutorialOverlay->OpenTutorial(GGameUserSettingsIni);
    }
}

void UDominoMainMenuWidget::RefreshQuickPlayControls()
{
    const UGameInstance* GI = GetGameInstance();
    const UDominoQuickPlaySubsystem* QP = GI ? GI->GetSubsystem<UDominoQuickPlaySubsystem>() : nullptr;
    const bool bAvailable = !bQuickPlayDisabled && (!QP || QP->IsQuickPlayAvailable());
    const bool bReady = AccountSubsystem && AccountSubsystem->IsReady();

    if (QuickPlayActionSize)
    {
        QuickPlayActionSize->SetVisibility(ESlateVisibility::Visible);
    }
    if (QuickPlayActionCaption)
        QuickPlayActionCaption->SetText(DominoText::Text(bAvailable ? TEXT("Sürətli oyun") : TEXT("Sürətli oyun · Tezliklə")));
    if (FriendsVsBotsActionCaption)
        FriendsVsBotsActionCaption->SetText(DominoText::Text(bFriendsVsBotsDisabled ? TEXT("Dostla botlara qarşı · Tezliklə") : TEXT("Dostla botlara qarşı")));
    if (FriendsVsBotsActionButton)
        FriendsVsBotsActionButton->SetIsEnabled(!bFriendsVsBotsDisabled && AccountSubsystem
            && (AccountSubsystem->IsReady() || AccountSubsystem->IsOfflineGuest()));
    if (QuickPlayActionButton)
    {
        QuickPlayActionButton->SetIsEnabled(bAvailable && bReady);
    }
    if (QuickPlayStatusText && QP)
    {
        QuickPlayStatusText->SetText(FText::FromString(QP->GetStatusMessage()));
    }
    if (QuickPlayCancelButton && QP)
    {
        QuickPlayCancelButton->SetVisibility(QP->IsSearchingOrJoining() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
}

void UDominoMainMenuWidget::ProbeOnlineModes()
{
    auto* GI = GetGameInstance();
    auto* T = GI ? GI->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
    const FString Base = T ? T->GetConfiguredOnlineBaseUrl() : FString();
    if (Base.IsEmpty()) return;
    for (const bool bFriends : {false, true})
    {
        auto Request = FHttpModule::Get().CreateRequest();
        Request->SetURL(Base + (bFriends ? TEXT("/friends-vs-bots") : TEXT("/quickplay")));
        Request->SetVerb(TEXT("GET"));
        Request->SetTimeout(5.f);
        Request->OnProcessRequestComplete().BindWeakLambda(this,
            [Weak = TWeakObjectPtr<UDominoMainMenuWidget>(this), bFriends](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
            {
                if (Weak.IsValid() && bOk && Response) Weak->ApplyOnlineModeStatus(bFriends, Response->GetResponseCode());
            });
        Request->ProcessRequest();
    }
}

void UDominoMainMenuWidget::ApplyOnlineModeStatus(bool bFriends, int32 HttpStatus)
{
    if (bFriends)
    {
        if (HttpStatus == 404 || HttpStatus == 200) bFriendsVsBotsDisabled = HttpStatus == 404;
    }
    else if (HttpStatus == 404 || HttpStatus == 200)
    {
        bQuickPlayDisabled = HttpStatus == 404;
        if (auto* GI = GetGameInstance())
            if (auto* QP = GI->GetSubsystem<UDominoQuickPlaySubsystem>()) QP->ApplyAvailabilityStatus(HttpStatus);
    }
    RefreshQuickPlayControls();
    if (bFriends) RefreshFriendsVsBotsControls();
}

void UDominoMainMenuWidget::BuildFriendsVsBotsControls(UVerticalBox* Parent)
{
    FriendsVsBotsControls = WidgetTree->ConstructWidget<UVerticalBox>();
    Parent->AddChildToVerticalBox(FriendsVsBotsControls);
    FriendsVsBotsRows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("FriendsVsBotsRows"));
    FriendsVsBotsControls->AddChildToVerticalBox(FriendsVsBotsRows);
    FriendsVsBotsEmpty = WidgetTree->ConstructWidget<UVerticalBox>();
    FriendsVsBotsControls->AddChildToVerticalBox(FriendsVsBotsEmpty);
    auto* EmptyCaption = WidgetTree->ConstructWidget<UTextBlock>();
    DominoUi::Type(EmptyCaption, DominoPresentationStyle::ETypeRole::Body, false, DominoPresentationStyle::Muted);
    EmptyCaption->SetAutoWrapText(true);
    EmptyCaption->SetText(FText::AsCultureInvariant(TEXT("Hələ dostun yoxdur — Dostlar bölməsindən dost əlavə et.")));
    FriendsVsBotsEmpty->AddChildToVerticalBox(EmptyCaption)->SetPadding(FMargin(0, 6));
    auto* Friends = DominoUi::MakeButton(*WidgetTree, DominoUi::EButtonKind::Secondary,
        DominoText::Text(TEXT("Dostlar")), false, TEXT("FriendsVsBotsAddFriends"));
    Friends->OnClicked.AddDynamic(this, &ThisClass::HandleShowFriendsVsBotsFriends);
    FriendsVsBotsEmpty->AddChildToVerticalBox(Friends);
    FriendsVsBotsCreate = DominoUi::MakeButton(*WidgetTree, DominoUi::EButtonKind::Secondary,
        DominoText::Text(TEXT("Otaq aç")), false, TEXT("FriendsVsBotsCreate"));
    FriendsVsBotsCreate->OnClicked.AddDynamic(this, &ThisClass::HandleCreateFriendsVsBots);
    FriendsVsBotsControls->AddChildToVerticalBox(FriendsVsBotsCreate)->SetPadding(FMargin(0, 6));
    FriendsVsBotsGuestHint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("FriendsVsBotsGuestHint"));
    DominoUi::Type(FriendsVsBotsGuestHint, DominoPresentationStyle::ETypeRole::Body, false, DominoPresentationStyle::Muted);
    FriendsVsBotsGuestHint->SetAutoWrapText(true);
    FriendsVsBotsGuestHint->SetText(FText::AsCultureInvariant(TEXT("Dostlarla kodsuz oynamaq üçün hesaba daxil ol.")));
    FriendsVsBotsControls->AddChildToVerticalBox(FriendsVsBotsGuestHint)->SetPadding(FMargin(0, 6));
    FriendsVsBotsCodeToggle = DominoUi::MakeButton(*WidgetTree, DominoUi::EButtonKind::Ghost,
        DominoText::Text(TEXT("Kodla qoşul")), false, TEXT("FriendsVsBotsCodeToggle"));
    FriendsVsBotsCodeToggle->OnClicked.AddDynamic(this, &ThisClass::HandleToggleFriendsVsBotsCode);
    FriendsVsBotsControls->AddChildToVerticalBox(FriendsVsBotsCodeToggle)->SetPadding(FMargin(0, 2));
    FriendsVsBotsCodeControls = WidgetTree->ConstructWidget<UVerticalBox>();
    FriendsVsBotsControls->AddChildToVerticalBox(FriendsVsBotsCodeControls);
    FriendsVsBotsCode = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("FriendsVsBotsCode"));
    FriendsVsBotsCode->SetHintText(DominoText::Text(TEXT("Dəvət kodu")));
    DominoPresentationStyle::Input(FriendsVsBotsCode);
    FriendsVsBotsCodeControls->AddChildToVerticalBox(FriendsVsBotsCode)->SetPadding(FMargin(0, 2, 0, 4));
    FriendsVsBotsJoin = DominoUi::MakeButton(*WidgetTree, DominoUi::EButtonKind::Secondary,
        DominoText::Text(TEXT("Dəvətlə qoşul")), false, TEXT("FriendsVsBotsJoin"));
    FriendsVsBotsJoin->OnClicked.AddDynamic(this, &ThisClass::HandleJoinFriendsVsBots);
    FriendsVsBotsCodeControls->AddChildToVerticalBox(FriendsVsBotsJoin)->SetPadding(FMargin(0, 2));
    RefreshFriendsVsBotsControls();
    FriendsVsBotsControls->SetVisibility(ESlateVisibility::Collapsed);
}

void UDominoMainMenuWidget::RefreshFriendsVsBotsControls()
{
    const TArray<FDominonlineSocialFriend> Empty;
    UpdateFriendsVsBotsControls(FriendsVsBotsSocial && FriendsVsBotsSocial->IsAvailable(),
        FriendsVsBotsSocial ? FriendsVsBotsSocial->GetFriends() : Empty);
}

void UDominoMainMenuWidget::UpdateFriendsVsBotsControls(bool bAvailable, const TArray<FDominonlineSocialFriend>& Friends)
{
    if (!FriendsVsBotsRows) return;
    FriendsVsBotsRows->ClearChildren();
    FriendsVsBotsRows->SetVisibility(bAvailable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    FriendsVsBotsGuestHint->SetVisibility(bAvailable ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    FriendsVsBotsCodeToggle->SetVisibility(bAvailable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    FriendsVsBotsCodeControls->SetVisibility(!bAvailable || bFriendsVsBotsCodeExpanded ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    const bool bCanStart = !bFriendsVsBotsConnecting && !bFriendsVsBotsDisabled;
    FriendsVsBotsCreate->SetIsEnabled(bCanStart);
    FriendsVsBotsJoin->SetIsEnabled(bCanStart);
    FriendsVsBotsCode->SetIsEnabled(bCanStart);
    TArray<FDominonlineSocialFriend> Accepted;
    if (bAvailable) for (const auto& Friend : Friends)
        if (Friend.Status == TEXT("accepted")) Accepted.Add(Friend);
    Accepted.StableSort([](const auto& A, const auto& B) { return A.bOnline && !B.bOnline; });
    FriendsVsBotsEmpty->SetVisibility(bAvailable && Accepted.IsEmpty() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    for (int32 Index = 0; Index < FMath::Min(6, Accepted.Num()); ++Index)
    {
        const auto& Friend = Accepted[Index];
        auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
        FriendsVsBotsRows->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 4));
        auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
        DominoUi::Type(Label, DominoPresentationStyle::ETypeRole::Body, false, DominoPresentationStyle::Ivory);
        Label->SetAutoWrapText(true);
        Label->SetText(FText::AsCultureInvariant(Friend.DisplayName));
        auto* NameSlot = Row->AddChildToHorizontalBox(Label);
        NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        NameSlot->SetVerticalAlignment(VAlign_Center);
        NameSlot->SetPadding(FMargin(0, 0, 8, 0));
        if (Friend.bOnline)
            Row->AddChildToHorizontalBox(DominoUi::MakeChip(*WidgetTree, DominoText::Text(TEXT("onlayn")),
                DominoUi::EChipTone::Felt))->SetVerticalAlignment(VAlign_Center);
        auto* Play = WidgetTree->ConstructWidget<UDominoFriendRoomButton>();
        Play->InitializeRoom(Friend.FriendId);
        Play->OnRoomChosen.AddDynamic(this, &ThisClass::HandlePlayFriendsVsBots);
        DominoUi::StyleButton(Play, DominoUi::EButtonKind::Primary);
        auto* Caption = WidgetTree->ConstructWidget<UTextBlock>();
        // Dark text on the gold primary button, like every other primary action.
        DominoUi::Type(Caption, DominoPresentationStyle::ETypeRole::Body, false, DominoPresentationStyle::OnGold);
        Caption->SetText(DominoText::Text(TEXT("Oyna")));
        Play->SetContent(Caption);
        Play->SetIsEnabled(bCanStart);
        Row->AddChildToHorizontalBox(DominoUi::TouchTarget(*WidgetTree, Play))->SetPadding(FMargin(8, 0, 0, 0));
    }
    if (Accepted.Num() > 6)
    {
        // Only the first six (online first) fit here; anyone else is invited from the lobby.
        auto* More = WidgetTree->ConstructWidget<UTextBlock>();
        DominoUi::Type(More, DominoPresentationStyle::ETypeRole::Body, false, DominoPresentationStyle::Muted);
        More->SetAutoWrapText(true);
        More->SetText(FText::FromString(DominoText::Format(TEXT("%d more friends: open a room, then tap \"Invite a friend\"."), Accepted.Num() - 6)));
        FriendsVsBotsRows->AddChildToVerticalBox(More)->SetPadding(FMargin(0, 4));
    }
}

void UDominoMainMenuWidget::HandlePlayFriendsVsBots(const FString& FriendId)
{
    auto* Social = FriendsVsBotsSocial.Get();
    if (!Social || !Social->IsAvailable() || bFriendsVsBotsConnecting || bFriendsVsBotsDisabled) return;
    if (!Social->GetFriends().ContainsByPredicate([&](const auto& Friend)
        { return Friend.Status == TEXT("accepted") && Friend.FriendId == FriendId; })) return;
    // Starting updates the rows, so copy the button-owned payload before it is removed.
    const FString Invitee = FriendId;
    StartFriendsVsBots(true);
    if (bFriendsVsBotsConnecting) Social->QueueMatchInvite(Invitee);
}

void UDominoMainMenuWidget::HandleShowFriendsVsBotsFriends()
{
    if (FriendsVsBotsSocial && FriendsVsBotsSocial->IsAvailable()) FriendsVsBotsSocial->ShowFriends();
}

void UDominoMainMenuWidget::HandleToggleFriendsVsBotsCode()
{
    bFriendsVsBotsCodeExpanded = !bFriendsVsBotsCodeExpanded;
    if (FriendsVsBotsCodeControls) FriendsVsBotsCodeControls->SetVisibility(
        bFriendsVsBotsCodeExpanded ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UDominoMainMenuWidget::HandleFriendsVsBotsClicked()
{
    if (!bFriendsVsBotsDisabled)
        ShowPanel(TEXT("Dostla botlara qarşı"), TEXT("Bir dostunla eyni komandada iki bota qarşı oyna."));
}
void UDominoMainMenuWidget::HandleCreateFriendsVsBots() { StartFriendsVsBots(true); }
void UDominoMainMenuWidget::HandleJoinFriendsVsBots() { StartFriendsVsBots(false); }

void UDominoMainMenuWidget::StartFriendsVsBots(bool bCreate)
{
    if (!AccountSubsystem || bFriendsVsBotsConnecting || bFriendsVsBotsDisabled) return;
    const FString Code = FriendsVsBotsCode ? FriendsVsBotsCode->GetText().ToString().TrimStartAndEnd().ToLower() : FString();
    if (!bCreate && !DominoTransportProtocol::IsValidMatchId(Code))
    {
        SetNetworkPanelMessage(TEXT("Dostunun göndərdiyi dəvət kodunu yaz."));
        return;
    }
    bFriendsVsBotsConnecting = true;
    RefreshFriendsVsBotsControls();
    SetNetworkPanelMessage(TEXT("Otağa bağlanılır…"));
    TWeakObjectPtr<UDominoMainMenuWidget> Weak(this);
    auto Start = [Weak, Code, bCreate](bool bOk)
    {
        if (!Weak.IsValid() || !Weak->bFriendsVsBotsConnecting || Weak->LastPanelName != TEXT("Dostla botlara qarşı")) return;
        if (bOk && Weak->AccountSubsystem && Weak->AccountSubsystem->BeginFriendsVsBots(Code, bCreate)) return;
        Weak->bFriendsVsBotsConnecting = false;
        if (Weak->FriendsVsBotsSocial) Weak->FriendsVsBotsSocial->CancelQueuedMatchInvite();
        Weak->RefreshFriendsVsBotsControls();
        Weak->SetNetworkPanelMessage(TEXT("Otağa bağlanmaq mümkün olmadı. Yenidən cəhd et."));
    };
    if (AccountSubsystem->IsOfflineGuest()) AccountSubsystem->EnsureGuestFriendSession(MoveTemp(Start));
    else Start(AccountSubsystem->IsReady());
}

void UDominoMainMenuWidget::HandleQuickPlayClicked()
{
    PlayClick();
    if (ShowGuestFeaturePrompt(TEXT("QUICK PLAY")))
    {
        return;
    }
    UGameInstance* GI = GetGameInstance();
    UDominoQuickPlaySubsystem* QP = GI ? GI->GetSubsystem<UDominoQuickPlaySubsystem>() : nullptr;
    if (!QP)
    {
        return;
    }
    ShowPanel(TEXT("QUICK PLAY"), TEXT("Instant 2x2 online match"));
    QP->StartQuickPlay();
    RefreshQuickPlayControls();
}

void UDominoMainMenuWidget::HandleQuickPlayCancelClicked()
{
    PlayClick();
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UDominoQuickPlaySubsystem* QP = GI->GetSubsystem<UDominoQuickPlaySubsystem>())
        {
            QP->CancelQuickPlay();
        }
    }
    ReturnToMainPanel();
}

void UDominoMainMenuWidget::HandleQuickPlayStateChanged(EDominoQuickPlayState NewState, const FString& Message)
{
    RefreshQuickPlayControls();
    if (QuickPlayStatusText && !Message.IsEmpty())
    {
        QuickPlayStatusText->SetText(FText::FromString(Message));
    }
    if (NewState == EDominoQuickPlayState::Idle && LastPanelName == TEXT("QUICK PLAY"))
    {
        ReturnToMainPanel();
    }
}

void UDominoMainMenuWidget::RefreshPushSettingsControls()
{
    const UGameInstance* GI = GetGameInstance();
    const UDominoPushSubsystem* Push = GI ? GI->GetSubsystem<UDominoPushSubsystem>() : nullptr;
    if (!Push)
    {
        return;
    }
    const FDominoPushPreferences& Prefs = Push->GetPreferences();
    const FString OnStr = DominoText::String(TEXT("ON"));
    const FString OffStr = DominoText::String(TEXT("OFF"));

    if (PushFriendsLabel)
    {
        PushFriendsLabel->SetText(FText::FromString(DominoText::Format(TEXT("Friend invites: %s"), Prefs.bFriends ? *OnStr : *OffStr)));
    }
    if (PushTournamentsLabel)
    {
        PushTournamentsLabel->SetText(FText::FromString(DominoText::Format(TEXT("Tournament reminders: %s"), Prefs.bTournaments ? *OnStr : *OffStr)));
    }
    if (PushDailyLabel)
    {
        PushDailyLabel->SetText(FText::FromString(DominoText::Format(TEXT("Daily bonus reminders: %s"), Prefs.bDaily ? *OnStr : *OffStr)));
    }
    if (PushPermissionLabel && PushPermissionButton)
    {
        const bool bSupported = Push->IsPlatformSupported();
        if (UWidget* Parent = PushPermissionButton->GetParent())
        {
            Parent->SetVisibility(bSupported ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        }
        const FString PermState = DominoText::String(Push->HasOsPermission() ? TEXT("Granted") : TEXT("Off"));
        PushPermissionLabel->SetText(FText::FromString(DominoText::Format(TEXT("Notification permission: %s"), *PermState)));
    }
}

void UDominoMainMenuWidget::HandlePushFriendsToggle()
{
    PlayClick();
    if (UDominoPushSubsystem* Push = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoPushSubsystem>() : nullptr)
    {
        Push->ToggleFriendsPref();
    }
    RefreshPushSettingsControls();
}

void UDominoMainMenuWidget::HandlePushTournamentsToggle()
{
    PlayClick();
    if (UDominoPushSubsystem* Push = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoPushSubsystem>() : nullptr)
    {
        Push->ToggleTournamentsPref();
    }
    RefreshPushSettingsControls();
}

void UDominoMainMenuWidget::HandlePushDailyToggle()
{
    PlayClick();
    if (UDominoPushSubsystem* Push = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoPushSubsystem>() : nullptr)
    {
        Push->ToggleDailyPref();
    }
    RefreshPushSettingsControls();
}

void UDominoMainMenuWidget::HandlePushPermissionSettingsClicked()
{
    PlayClick();
    if (UDominoPushSubsystem* Push = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoPushSubsystem>() : nullptr)
    {
        Push->RequestPermissionFromSettings();
    }
    RefreshPushSettingsControls();
}

void UDominoMainMenuWidget::HandlePushPermissionPrimerRequested()
{
    if (GIsAutomationTesting)
    {
        return;
    }
    ShowPanel(TEXT("NOTIFICATIONS"),
        TEXT("Turn on notifications to get friend table invites, 10-minute tournament reminders, and daily bonus alerts."));
}

void UDominoMainMenuWidget::HandlePushPrimerAllowClicked()
{
    PlayClick();
    if (UDominoPushSubsystem* Push = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoPushSubsystem>() : nullptr)
    {
        Push->AcceptPermissionPrimer();
    }
    ReturnToMainPanel();
}

void UDominoMainMenuWidget::HandlePushPrimerLaterClicked()
{
    PlayClick();
    if (UDominoPushSubsystem* Push = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoPushSubsystem>() : nullptr)
    {
        Push->DeclinePermissionPrimer();
    }
    ReturnToMainPanel();
}

void UDominoMainMenuWidget::HandlePushDeepLink(const FDominoPushDeepLink& Link)
{
    if (!Link.IsValid())
    {
        return;
    }
    // On a cold start the saved session is still being restored: opening now would show the
    // guest wall and lose the link. Wait for the account instead (HandleAccountState).
    if (AccountSubsystem && !AccountSubsystem->IsReady() && !AccountSubsystem->IsOfflineGuest())
    {
        bHasDeferredPush = true;
        DeferredPushKind = uint8(Link.Kind);
        DeferredPushTarget = Link.TargetId;
        DeferredPushUntil = FPlatformTime::Seconds() + 30.0;
        return;
    }
    OpenPushTarget(uint8(Link.Kind), Link.TargetId);
}

void UDominoMainMenuWidget::OpenPushTarget(uint8 Kind, const FString& TargetId)
{
    switch (EDominoPushTargetKind(Kind))
    {
    case EDominoPushTargetKind::Table:
    {
        // A shared table link sits the player straight at that room.
        if (AccountSubsystem && AccountSubsystem->IsOfflineGuest()) { ShowPanel(TEXT("ONLAYN OYUN"), DominoGuestFeature::Message()); break; }
        auto* T = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
        if (!T || !AccountSubsystem || !AccountSubsystem->IsReady() ||
            !AccountSubsystem->BeginCloudflareOnline(T->GetConfiguredOnlineBaseUrl(), TargetId, false))
            ShowPanel(TEXT("ONLAYN OYUN"), TEXT("Could not join the shared table. It may be full or closed."));
        break;
    }
    case EDominoPushTargetKind::Tournament:
        HandleTournamentsClicked();
        break;
    case EDominoPushTargetKind::Daily:
        HandleDailyClicked();
        break;
    case EDominoPushTargetKind::Room:
        // Invites (friend rooms and friends-vs-bots) are accepted from the invite banner on the
        // home screen. The friends sheet would cover that banner, so close it instead; the
        // social ticker re-fetches invites as soon as the app is in the foreground.
        if (auto* Social = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineSocialSubsystem>() : nullptr)
            Social->HideFriends();
        break;
    default:
        break;
    }
}

void UDominoMainMenuWidget::RefreshSeasonRibbon()
{
	NextSeasonRibbonRefresh = FPlatformTime::Seconds() + 1.;
	if (!SeasonalGreeting || !SeasonRibbonButton) return;
	FText Line;
	SeasonRibbonTarget = 0;
	UGameInstance* GI = GetGameInstance();
	const UDominoSeasonSubsystem* Season = GI ? GI->GetSubsystem<UDominoSeasonSubsystem>() : nullptr;
	const UDominonlineTournamentSubsystem* Tournaments = GI ? GI->GetSubsystem<UDominonlineTournamentSubsystem>() : nullptr;
	if (Season && Season->GetStatus().bHasSeason)
	{
		const FDominoSeasonStatus& S = Season->GetStatus();
		const FDateTime Now = DominoSeason::ServerNow(S);
		Line = DominoSeason::CountdownBanner(S, Now);
		if (Line.IsEmpty() && S.bEarning && !S.Title.IsEmpty())
		{
			const int32 Days = DominoSeason::DaysLeft(S, Now);
			FString Text = S.Title;
			if (Days >= 0) Text += TEXT(" · ") + DominoText::Format(TEXT("%d days left"), Days);
			if (DominoSeason::ClaimableCount(S) > 0) Text += TEXT(" · ") + DominoText::String(TEXT("Reward ready"));
			Line = FText::FromString(Text);
		}
		if (!Line.IsEmpty()) SeasonRibbonTarget = 1;
	}
	if (Line.IsEmpty() && Tournaments && Tournaments->ShouldHighlightWeeklyCup())
	{
		Line = FText::FromString(Tournaments->GetWeeklyCupHeadline());
		if (!Line.IsEmpty()) SeasonRibbonTarget = 2;
	}
	if (Line.IsEmpty())
		if (const FDominoSeasonalEvent* Event = DominoSeasonalEvents::ActiveToday()) Line = DominoText::Text(Event->Greeting);
	SeasonalGreeting->SetText(Line);
	SeasonRibbonButton->SetVisibility(Line.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
}

void UDominoMainMenuWidget::HandleSeasonRibbonClicked()
{
	UGameInstance* GI = GetGameInstance();
	if (!GI) return;
	if (SeasonRibbonTarget == 1) { if (auto* Season = GI->GetSubsystem<UDominoSeasonSubsystem>()) Season->ShowSeason(); }
	else if (SeasonRibbonTarget == 2) { if (auto* Tournaments = GI->GetSubsystem<UDominonlineTournamentSubsystem>()) Tournaments->Show(); }
}
