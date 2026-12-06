// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DominonlineAccountTypes.h"
#include "DominoDailyPuzzle.h"
#include "DominoMainMenuWidget.generated.h"

class ADominoPlayerController;
enum class EDominoVariant : uint8;
class UBorder;
enum class EDominoVenueInstall : uint8;
enum class EDominoQuickPlayState : uint8;
class UTextBlock;
class UVerticalBox;
class UHorizontalBox;
class UButton;
class UEditableTextBox;
class USizeBox;
class UWrapBox;
class UCanvasPanel;
class UScrollBox;
class UImage;
class UTexture2D;
class UDominonlineAccountSubsystem;
class UDominonlineAccountWidget;
class UDominoNewsCardWidget;
class UDominonlineFriendRoomSubsystem;
class UDominonlineSocialSubsystem;
struct FDominonlineSocialFriend;
struct FPlatformRect;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDominoFriendRoomChosen, const FString&, Code);

/** Carries a public room code, or a computer level number, through a native button. */
UCLASS()
class DOMINONLINE_API UDominoFriendRoomButton : public UButton
{
	GENERATED_BODY()
public:
	void InitializeRoom(const FString& InCode);
	UPROPERTY(Transient)
	FDominoFriendRoomChosen OnRoomChosen;
private:
	friend struct FDominoFvbInviteUiTestAccessor;
	FString RoomCode;
	UFUNCTION() void HandleChosen();
};

/** Native front-end surface kept separate from the in-match HUD. */
UCLASS()
class DOMINONLINE_API UDominoMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void InitializeForPlayer(ADominoPlayerController* InController);
    void SuspendForExternalSheet();
    void ResumeFromExternalSheet();

	int32 GetPrimaryActionCount() const { return bCafeLayout ? 1 + CafeActionSizes.Num() : 6; }
	bool IsShowingSubPanel() const { return bShowingSubPanel; }
	FString GetLastPanelName() const { return LastPanelName; }
	bool IsAccountModalBlocking() const;
	bool IsAccountLayerPassThrough() const;
	FString GetPresentationTransitionStateForQA() const
	{
		if (!bCafeLayout) return TEXT("KÖHNƏ MENYU");
		if (bPanelClosing) return TEXT("PANEL BAĞLANIR");
		if (bShowingSubPanel && PanelRevealTime < 0.18f) return TEXT("PANEL AÇILIR");
		if (EntranceTime < 0.24f) return TEXT("GİRİŞ ANİMASİYASI");
		return TEXT("SABİT");
	}
	bool HasPlayModeNavigation() const { return PlayModeControls != nullptr; }
	bool HasSettingsShortcut() const;
#if WITH_DEV_AUTOMATION_TESTS
	bool IsMenuSurfaceVisibleForTest() const;
	bool AreGuestOnlineActionsDisabledForTest() const;
	bool IsOnlineInviteCodeValidForTest(const FString& InviteCode) const;
	void ShowSettingsForTest() { HandleSettingsClicked(); }
	FText GetVenueLabelForTest() const;
	void ShowPlayModesForTest() { HandlePlayClicked(); }
	void ShowComputerLevelsForTest() { ShowComputerLevels(); }
	bool IsComputerLevelEnabledForTest(int32 Level) const
	{ return ComputerLevelButtons.IsValidIndex(Level - 1) && ComputerLevelButtons[Level - 1]->GetIsEnabled(); }
	void ClosePanelForTest() { ReturnToMainPanel(); }
    void ShowOnlineBrowserForTest();
	friend struct FDominoMasterFixTestAccessor;
	friend struct FDominoWalletRefreshTestAccessor;
    friend struct FDominoMaster105GuestAccessor;
    friend struct FDominoAutonomousPerfectionAccessor;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    int32 ExternalSheetDepth = 0;
    ESlateVisibility VisibilityBeforeSheet = ESlateVisibility::Visible;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> OnlineControls;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> OnlineMatchInput;
	UPROPERTY(Transient) TObjectPtr<UButton> OnlineCreateButton;
	/** Creates a chaos friend room: one random house rule per round, unrated. */
	UPROPERTY(Transient) TObjectPtr<UButton> OnlineChaosButton;
	UPROPERTY(Transient) TObjectPtr<UButton> OnlineJoinButton;
    UPROPERTY(Transient) TObjectPtr<UButton> OnlineRetryButton;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> OnlineRoomList;
    UPROPERTY(Transient) TArray<TObjectPtr<UDominoFriendRoomButton>> OnlineRoomButtons;
    FString OnlineRoomSignature;
    UFUNCTION() void HandleOnlineRefresh();
    UFUNCTION() void HandleOnlineRetry();
    UFUNCTION() void HandleOnlineRoomSelected(const FString& Id);
    void RefreshOnlineRoomControls();
	UFUNCTION() void HandleOnlineClicked();
	UFUNCTION() void HandleOnlineCreate();
	UFUNCTION() void HandleOnlineChaosCreate();
	UFUNCTION() void HandleOnlineJoin();
	UFUNCTION() void HandleLanClicked();

	UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> AccountSubsystem;
	UPROPERTY(Transient) TObjectPtr<UDominonlineAccountWidget> AccountWidget;
	UPROPERTY(Transient) TObjectPtr<UWidget> MainMenuSurface;
	UPROPERTY(Transient) TObjectPtr<UButton> ComputerActionButton;
	UPROPERTY(Transient) TObjectPtr<UButton> OnlineActionButton;
	UPROPERTY(Transient) TObjectPtr<UButton> LanActionButton;
	UPROPERTY(Transient) TObjectPtr<UButton> HostActionButton;
	UPROPERTY(Transient) TObjectPtr<UButton> JoinActionButton;
	UPROPERTY(Transient) TObjectPtr<UButton> HostModeButton;
	UPROPERTY(Transient) TObjectPtr<UButton> JoinModeButton;
	UPROPERTY(Transient) TObjectPtr<UButton> OnlineModeButton;
	UPROPERTY(Transient) TObjectPtr<UButton> TournamentActionButton;
	UPROPERTY(Transient) TObjectPtr<UButton> CosmeticsActionButton;
	UFUNCTION() void HandleAccountState(EDominonlineAuthState NewState);
	UPROPERTY(Transient)
	TObjectPtr<ADominoPlayerController> OwningDominoController;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PanelBodyText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> PanelBorder;
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> NetworkControls;
	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> RoomCodeInput;
	UPROPERTY(Transient) TObjectPtr<UDominonlineFriendRoomSubsystem> FriendRoomSubsystem;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> HostRoomControls;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> JoinRoomControls;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> RoomNameInput;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> HostRoomPasswordInput;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> JoinRoomPasswordInput;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> RoomSearchInput;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> RoomHostAddressInput;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> HostConnectionControls;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> RoomList;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> PanelScroll;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelectedRoomText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> JoinRoomFeedbackText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HostPasswordVisibilityText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> JoinPasswordVisibilityText;
	UPROPERTY(Transient) TObjectPtr<UButton> CreateRoomButton;
	UPROPERTY(Transient) TObjectPtr<UButton> JoinRoomButton;
	UPROPERTY(Transient) TObjectPtr<UButton> RefreshRoomsButton;
	UPROPERTY(Transient) TObjectPtr<UButton> PanelBackButton;
	UPROPERTY(Transient) TArray<TObjectPtr<UDominoFriendRoomButton>> RoomSelectionButtons;
	FString RoomListSignature;
	FString SelectedRoomCode;
	FString SelectedRoomName;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ActionList;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> PlayModeControls;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> VariantModeControls;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> StitchFriendsControls;
    UPROPERTY(Transient) TObjectPtr<UWrapBox> StitchModeWrap;
    UPROPERTY(Transient) TArray<TObjectPtr<USizeBox>> StitchModeSizes;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> LanModeControls;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CafeLogoBorder;
	UPROPERTY(Transient)
	TObjectPtr<UImage> BrandLogoImage;
	FDelegateHandle BrandLogoChangedHandle;
	void RefreshBrandLogo(UTexture2D* OverrideTexture = nullptr);
	UPROPERTY(Transient) TObjectPtr<UBorder> CafeModalDimmer;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CafeWordmark;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CafeActionsBorder;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CafePrimaryBorder;
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> CafePrimaryActionSize;
	UPROPERTY(Transient) TObjectPtr<USizeBox> CafePrimaryModesSize;
	UPROPERTY(Transient) TObjectPtr<USizeBox> FriendsVsBotsActionSize;
	UPROPERTY(Transient) TObjectPtr<USizeBox> PrimaryTutorialSize;
	UPROPERTY(Transient) TObjectPtr<UButton> CafePrimaryButton;
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> CafeActionLeadSpacer;
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> SoundControls;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SoundToggleLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MasterVolumeLabel;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> SoundExtraControls;
	// No-scroll pass: settings sit in three columns in landscape, one column in portrait.
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> PushSettingsControls;
	UPROPERTY(Transient) TObjectPtr<class UWrapBox> SettingsColumns;
	UPROPERTY(Transient) TArray<TObjectPtr<USizeBox>> SettingsColumnSizes;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> AmbienceLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HapticsLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TableClothLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VenueLabel;
	UPROPERTY(Transient) TObjectPtr<UButton> VenueActionButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VenueActionLabel;
	FName BrowsedVenue;
	FDelegateHandle VenueContentChangedHandle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SeasonalGreeting;
	/** Header ribbon around SeasonalGreeting: season countdown / weekly cup / season days left; tap opens it. */
	UPROPERTY(Transient) TObjectPtr<UButton> SeasonRibbonButton;
	double NextSeasonRibbonRefresh = 0.;
	int32 SeasonRibbonTarget = 0; // 0 none, 1 season, 2 weekly cup
	void RefreshSeasonRibbon();
	UFUNCTION() void HandleSeasonRibbonClicked();
	UFUNCTION() void HandleTableClothClicked();
	UFUNCTION() void HandleVenueClicked();
	UFUNCTION() void HandleVenueActionClicked();
	void HandleVenueContentChanged(FName VenueId, EDominoVenueInstall State, float Progress01);
	/** Settings footer: game version and third-party credits (CC BY attribution lives here). */
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> AboutControls;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> AboutText;
	UPROPERTY(Transient) TObjectPtr<USizeBox> CafeDesignSize;
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> CafeCanvas;
	UPROPERTY(Transient) TObjectPtr<UWrapBox> CafeActionWrap;
	UPROPERTY(Transient) TArray<TObjectPtr<USizeBox>> CafeActionSizes;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> ComputerLevelControls;
	UPROPERTY(Transient) TObjectPtr<UWrapBox> ComputerLevelWrap;
	UPROPERTY(Transient) TArray<TObjectPtr<UDominoFriendRoomButton>> ComputerLevelButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<USizeBox>> ComputerLevelSizes;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MatchLengthLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BlitzLabel;
	UFUNCTION() void HandleMatchLengthClicked();
	/** Club panels (DominoClubMenu.cpp): play record and achievement badges. */
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> AchievementControls;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatsSummaryText;
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> AchievementRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> AchievementStatusTexts;
	UPROPERTY(Transient) TArray<TObjectPtr<UDominoFriendRoomButton>> AchievementClaimButtons;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> DailyControls;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DailyMessageText;
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> DailyLadderCells;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> DailyLadderTexts;
	UPROPERTY(Transient) TObjectPtr<UButton> DailyClaimButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DailyClaimLabel;
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> DailyTaskRows;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> DailyTaskTexts;
	UPROPERTY(Transient) TArray<TObjectPtr<UDominoFriendRoomButton>> DailyTaskButtons;
	int32 DailyRevisionSeen = INDEX_NONE;
	int32 AdsRevisionSeen = INDEX_NONE;
	bool bAdGrantObserved = false;
	double AdGrantUntil = 0.;
	UPROPERTY(Transient) TObjectPtr<UBorder> FreeCoinsCard;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> FreeCoinsLadder;
	UPROPERTY(Transient) TObjectPtr<UButton> FreeCoinsAd;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FreeCoinsAdMessage;
	class UDominonlineAdsSubsystem* GetAds() const;
	void RefreshDailyAds();
	UFUNCTION() void HandleProfileRefreshed();
#if WITH_DEV_AUTOMATION_TESTS
	friend class FDominoAdsDailyWidgetTest;
#endif
	UPROPERTY(Transient) TObjectPtr<UButton> AdPrivacyButton;
	void BuildAdPrivacyControl(UVerticalBox* Parent);
	void RefreshAdPrivacyControl();
	double NextAdPrivacyCheck = 0.;
	UFUNCTION() void HandleAdPrivacyClicked();
	UFUNCTION() void HandleFreeCoinsAd();
	UPROPERTY(Transient) TObjectPtr<UButton> DailyDoubleAd;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DailyDoubleAdMessage;
	bool bDailyBonusClaimed = false;
	UFUNCTION() void HandleDailyDoubleAd();
	/** Daily puzzle (DominoDailyPuzzle): works offline and for guests. */
	FDominoPuzzleState PuzzleState;
	FString PuzzleDayKey;
	FString PuzzleMessage;
	int32 PuzzleSelected = INDEX_NONE;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PuzzleEndsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PuzzleStatusText;
	UPROPERTY(Transient) TArray<TObjectPtr<UDominoFriendRoomButton>> PuzzleTileButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<class UDominoTileFaceWidget>> PuzzleTileFaces;
	UPROPERTY(Transient) TObjectPtr<UWidget> PuzzleSideRow;
	void StartPuzzle();
	void PlayPuzzleTile(int32 Index, bool bLeftEnd);
	void RefreshPuzzleControls();
	UFUNCTION() void HandlePuzzleTileChosen(const FString& Index);
	UFUNCTION() void HandlePuzzleLeftClicked();
	UFUNCTION() void HandlePuzzleRightClicked();
	UFUNCTION() void HandlePuzzleResetClicked();
	void BuildClubControls(UVerticalBox* ScrollContent);
	void RefreshAchievementControls();
	void RefreshDailyControls();
	class UDominonlineDailySubsystem* GetDaily() const;
	UFUNCTION() void HandleAchievementsClicked();
	UFUNCTION() void HandleDailyClicked();
	/** Məhəllə klubları entry in the club hub (DominoClubMenu.cpp -> UDominoClubsSubsystem). */
	UFUNCTION() void HandleNeighbourhoodClubsClicked();
	UPROPERTY(Transient) TObjectPtr<UButton> NeighbourhoodClubsButton;
	/** Ustanın stolu entry beside the daily puzzle (DominoClubMenu.cpp -> DominoUstaEntry.cpp). */
	UFUNCTION() void HandleUstaClicked();
	UFUNCTION() void HandleDailyClaimClicked();
	UFUNCTION() void HandleDailyTaskChosen(const FString& Key);
	UFUNCTION() void HandleAchievementClaimChosen(const FString& Key);
	UFUNCTION() void HandleBlitzClicked();
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> LanguageControls;
	FIntPoint LastLayoutViewport = FIntPoint::ZeroValue;
	FIntPoint KeyboardLayoutViewport = FIntPoint::ZeroValue;
	FDelegateHandle KeyboardShownHandle, KeyboardHiddenHandle;
	bool bMenuKeyboardVisible = false;
	bool bAwaitingKeyboardViewportRestore = false;
	int32 MenuKeyboardLeft = 0, MenuKeyboardTop = 0, MenuKeyboardRight = 0, MenuKeyboardBottom = 0;
	bool bCafeLayout = false;
	float LastProfileBottom = -1.f;
	bool bLastNewsVisible = false;
	/** Admin announcements + personal inbox card (DominoNewsCardWidget, Docs/ADMIN_GM_PLAN.md). */
	UPROPERTY(Transient) TObjectPtr<UDominoNewsCardWidget> CafeNewsCard;
	bool bLastAccountModalOpen = false;
	bool bActionLayoutInitialized = false;
	bool bActionLayoutPortrait = false;
	float EntranceTime = 0.f;
	float PanelRevealTime = 0.f;
	float PanelExitTime = 0.f;
	float PrimaryPressScale = 1.f;
	bool bPanelClosing = false;

	bool bShowingSubPanel = false;
	bool bOpenedFromPlayModes = false;
	FString LastPanelName;
	FString LastPanelTitleSource;
	FString LastPanelBodySource;

	void RefreshLocalizedPanelText();
	void BuildWidgetTree();
	void BuildCafeWidgetTree();
	void AddVariantModeEntry(UVerticalBox* Parent);
	void BuildVariantModeCards(UVerticalBox* Parent);
	void ShowVariantRules(EDominoVariant Mode);
	void StartVariant(EDominoVariant Mode);
	UFUNCTION() void HandleVariantModesClicked();
	UFUNCTION() void HandleDrawRulesClicked();
	UFUNCTION() void HandleBlockRulesClicked();
	UFUNCTION() void HandleFivesRulesClicked();
	UFUNCTION() void HandleDrawStartClicked();
	UFUNCTION() void HandleBlockStartClicked();
	UFUNCTION() void HandleFivesStartClicked();
	UFUNCTION() void HandleChaosRulesClicked();
	UFUNCTION() void HandleChaosStartClicked();
	void BuildFriendRoomControls(UVerticalBox* Parent);
	void RefreshFriendRoomControls();
	void ClearRoomPasswords();
	void HandleMenuKeyboardShown(FPlatformRect Rect);
	void HandleMenuKeyboardHidden();
	void ScrollFocusedRoomInputIntoView();
	void ShowPanel(const FString& Title, const FString& Body);
	void StaggerPanelItems(const FString& Title);
	void StaggerHomeTiles();
    bool ShowGuestFeaturePrompt(const FString& FeatureTitle);
	void SetNetworkPanelMessage(const FString& Message);
	void SetJoinRoomFeedback(const FString& Message);
	void ClearJoinRoomFeedback();
	void ClearJoinRoomSelection();
	void ReturnToMainPanel();
	void RefreshAudioControls();
	void RefreshVenueLabel();
	void PlayClick();
	void UpdateResponsiveLayout(FIntPoint Viewport);
	void RefreshLanguageControls();
	void ShowComputerLevels();
	void RefreshComputerLevels();
	void StartChosenComputerLevel();

	UFUNCTION()
	void HandlePlayVsComputerClicked();
	UFUNCTION() void HandlePlayClicked();
    UFUNCTION() void HandleFriendsClicked();
    UFUNCTION() void HandleMyFriendsClicked();
	UFUNCTION() void HandleTournamentsClicked();
	UFUNCTION() void HandleCosmeticsClicked();

	UFUNCTION()
	void HandleHostClicked();

	UFUNCTION()
	void HandleJoinClicked();
	UFUNCTION()
	void HandleRoomConnectClicked();
	UFUNCTION() void HandleCreateRoomClicked();
	UFUNCTION() void HandleLanguageAz();
	UFUNCTION() void HandleLanguageEn();
	UFUNCTION() void HandleRefreshRoomsClicked();
	UFUNCTION() void HandleRoomSelected(const FString& Code);
	UFUNCTION() void HandleRoomCodeChanged(const FText& Text);
	UFUNCTION() void HandleFriendRoomsChanged();
	UFUNCTION() void HandleHostPasswordVisibilityClicked();
	UFUNCTION() void HandleJoinPasswordVisibilityClicked();
	UFUNCTION() void HandleHostConnectionClicked();

	UFUNCTION()
	void HandleHowToPlayClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	UFUNCTION()
	void HandleExitClicked();

	UFUNCTION()
	void HandleBackClicked();
	UFUNCTION()
	void HandleSoundToggleClicked();
	UFUNCTION()
	void HandleVolumeDownClicked();
	UFUNCTION()
	void HandleVolumeUpClicked();
	UFUNCTION() void HandleAmbienceClicked();
	UFUNCTION() void HandleHapticsClicked();
	UFUNCTION() void HandleComputerLevelChosen(const FString& Level);

	// --- Wave 4: G13 (Tutorial), G14 (Quick Play), G15 (Push Notifications) ---
	UPROPERTY(Transient) TObjectPtr<class UDominoTutorialWidget> TutorialOverlay;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> HowToPlayTutorialControls;
	UPROPERTY(Transient) TObjectPtr<UButton> HowToPlayTutorialButton;
	bool bCheckedFirstLaunchTutorial = false;
	UFUNCTION() void HandleStartTutorialClicked();
	void MaybeAutoOpenTutorial();

	UPROPERTY(Transient) TObjectPtr<UButton> QuickPlayActionButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> QuickPlayActionCaption;
	UPROPERTY(Transient) TObjectPtr<UButton> FriendsVsBotsActionButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FriendsVsBotsActionCaption;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> FriendsVsBotsControls;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> FriendsVsBotsCode;
	UPROPERTY(Transient) TObjectPtr<UDominonlineSocialSubsystem> FriendsVsBotsSocial;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> FriendsVsBotsRows;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> FriendsVsBotsEmpty;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> FriendsVsBotsCodeControls;
	UPROPERTY(Transient) TObjectPtr<UButton> FriendsVsBotsCodeToggle;
	UPROPERTY(Transient) TObjectPtr<UButton> FriendsVsBotsCreate;
	UPROPERTY(Transient) TObjectPtr<UButton> FriendsVsBotsJoin;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FriendsVsBotsGuestHint;
	bool bFriendsVsBotsCodeExpanded = false;
	bool bQuickPlayDisabled = false;
	bool bFriendsVsBotsDisabled = false;
	bool bFriendsVsBotsConnecting = false;
	void BuildFriendsVsBotsControls(UVerticalBox* Parent);
	void UpdateFriendsVsBotsControls(bool bAvailable, const TArray<FDominonlineSocialFriend>& Friends);
	UFUNCTION() void RefreshFriendsVsBotsControls();
	UFUNCTION() void HandlePlayFriendsVsBots(const FString& FriendId);
	UFUNCTION() void HandleShowFriendsVsBotsFriends();
	UFUNCTION() void HandleToggleFriendsVsBotsCode();
	friend struct FDominoFvbInviteUiTestAccessor;
	void ProbeOnlineModes();
	void ApplyOnlineModeStatus(bool bFriends, int32 HttpStatus);
	void StartFriendsVsBots(bool bCreate);
	UFUNCTION() void HandleFriendsVsBotsClicked();
	UFUNCTION() void HandleCreateFriendsVsBots();
	UFUNCTION() void HandleJoinFriendsVsBots();
#if WITH_DEV_AUTOMATION_TESTS
public:
	void ApplyOnlineModeStatusForTest(bool bFriends, int32 HttpStatus) { ApplyOnlineModeStatus(bFriends, HttpStatus); }
private:
#endif
	UPROPERTY(Transient) TObjectPtr<USizeBox> QuickPlayActionSize;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> QuickPlayControls;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> QuickPlayStatusText;
	UPROPERTY(Transient) TObjectPtr<UButton> QuickPlayCancelButton;
	FDelegateHandle QuickPlayStateHandle;
	UFUNCTION() void HandleQuickPlayClicked();
	UFUNCTION() void HandleQuickPlayCancelClicked();
	void HandleQuickPlayStateChanged(EDominoQuickPlayState NewState, const FString& Message);
	void RefreshQuickPlayControls();

	UPROPERTY(Transient) TObjectPtr<UTextBlock> PushFriendsLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PushTournamentsLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PushDailyLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PushPermissionLabel;
	UPROPERTY(Transient) TObjectPtr<UButton> PushPermissionButton;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> PushPrimerControls;
	FDelegateHandle PushPrimerHandle;
	FDelegateHandle PushDeepLinkHandle;
	UFUNCTION() void HandlePushFriendsToggle();
	UFUNCTION() void HandlePushTournamentsToggle();
	UFUNCTION() void HandlePushDailyToggle();
	UFUNCTION() void HandlePushPermissionSettingsClicked();
	UFUNCTION() void HandlePushPrimerAllowClicked();
	UFUNCTION() void HandlePushPrimerLaterClicked();
	void RefreshPushSettingsControls();
	void HandlePushPermissionPrimerRequested();
	void HandlePushDeepLink(const struct FDominoPushDeepLink& Link);
	/** Opens the screen a notification points at (EDominoPushTargetKind as uint8). */
	void OpenPushTarget(uint8 Kind, const FString& TargetId = FString());
	/** A notification tapped on a cold start waits (up to 30 s) for the saved sign-in to finish. */
	bool bHasDeferredPush = false;
	uint8 DeferredPushKind = 0;
	FString DeferredPushTarget;
	double DeferredPushUntil = 0.0;
#if WITH_DEV_AUTOMATION_TESTS
	friend struct FDominoMobilePresentationTestAccessor;
	friend struct FDominoFriendRoomVisualTestAccessor;
	friend struct FDominoPremiumMenuTestAccessor;
#endif
};
