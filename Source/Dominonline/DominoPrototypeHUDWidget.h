// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DominoGameState.h"
#include "DominoPresentationState.h"
#include "DominoTile.h"
#include "DominoTransportSubsystem.h"
#include "DominoOnboarding.h"
#include "DominoCommentator.h"
#include "DominoPrototypeHUDWidget.generated.h"

class ADominoPlayerController;
class ADominoPlayerState;
class UBorder;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;
class UDominoPlacementWidget;
class UDominoTileFaceWidget;
class USizeBox;
class UDominoTransportSubsystem;
class UDominoQuickReactionWidget;
class UDominoPlayerBadge;

UENUM()
enum class EDominoPrototypeHUDAction : uint8
{
	None = 0,
	PlayLeft,
	PlayRight,
	Pass,
	VoteYes,
	VoteNo,
	StartMatch,
	VsComputer,
};

class UDominoPrototypeHUDWidget;

enum class EDominoHandDragDecision : uint8 { None, Reorder, BoardPlacement };

/** Small indexed button used by the native prototype hand list. */
UCLASS()
class DOMINONLINE_API UDominoPrototypeTileButton : public UButton
{
	GENERATED_BODY()

public:
	void Configure(
		UDominoPrototypeHUDWidget* InOwnerWidget,
		int32 InHandIndex,
		const FText& Label,
		bool bSelected);

private:
	UPROPERTY(Transient)
	TObjectPtr<UDominoPrototypeHUDWidget> OwnerWidget;

	int32 HandIndex = INDEX_NONE;

	UFUNCTION()
	void HandleClicked();
};

/**
 * Minimal native UMG surface for manually driving the replicated prototype.
 * It contains presentation and input routing only; all rule decisions remain server-side.
 */
UCLASS()
class DOMINONLINE_API UDominoPrototypeHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void InitializeForPlayer(ADominoPlayerController* InController);
	void InitializeWithState(
		ADominoPlayerController* InController,
		ADominoGameState* InGameState,
		ADominoPlayerState* InPlayerState);
	void RefreshFromReplicatedState();

	bool TrySelectHandIndex(int32 HandIndex);
	bool RequestPlayLeft();
	bool RequestPlayRight();
	bool RequestPass();
	bool RequestVoteYes();
	bool RequestVoteNo();
	bool RequestStartMatch();
	bool RequestVsComputer();
	bool RequestToggleView();
	void SetSettingsVisible(bool bVisible);
	bool IsSettingsVisible() const { return bSettingsVisible; }
	/** Android back or Escape: closes the in-game menu when open, otherwise opens it. */
	bool HandleBackRequest();
	bool IsCameraOrbitStartAllowed(const FVector2D& ScreenPosition, FIntPoint Viewport) const;
	int32 GetPresentationSlotForHandIndex(int32 HandIndex) const;
	bool ReorderHandLocally(int32 HandIndex, int32 TargetHandIndex, bool bAfterTarget = false);
	FString GetHandGestureStateName() const;
	const FString& GetLastDropValidation() const { return LastDropValidation; }
	int32 GetDragSubmittedMoveCount() const { return DragSubmittedMoveCount; }
	bool ShouldSuppressHandClick() const { return bSuppressHandClick; }
	static EDominoHandDragDecision ClassifyDrag(const FVector2D& Travel);
	bool BeginHandPointer(const FVector2D& AbsolutePosition);
	void MoveHandPointer(const FVector2D& AbsolutePosition);
	void EndHandPointer(const FVector2D& AbsolutePosition);
	void CancelHandPointer();

	void SetFeedbackText(const FString& Message, bool bSuccess = false);
	void SetRoomInviteCode(const FString& RoomCode, const FString& RoomName = FString());

	bool IsInitializedForPlayer() const;
	bool IsGameplayInputEnabled() const;
	bool IsVotePanelVisible() const;
	int32 GetSelectedHandIndex() const;
	int32 GetDisplayedPublicHandCount(int32 SeatIndex) const;
	const TArray<FDominoTile>& GetDisplayedPrivateHand() const;
	EDominoPrototypeHUDAction GetLastRoutedAction() const;
	const FString& GetLobbySummaryText() const;
	const FString& GetGameSummaryText() const;
	const FString& GetSeatSummaryText() const;
	const FString& GetPrivateHandSummaryText() const;
	const FString& GetTimerSummaryText() const;
	const FString& GetFeedbackText() const;
	FString GetDisplayedSeatPanelText(int32 SeatIndex) const;
	/** Cafe seat panel for an absolute seat, for reaction bubbles and gift taps; null in the classic layout. */
	UWidget* GetSeatPanelForSocial(int32 Seat) const;
	/** True only in rooms that wait for humans; a computer match waits just for its shuffle. */
	static bool IsWaitingForRoomPlayers(const FDominoPresentationState& State);

	// --- UX state accessors (used by automation tests) ---

	/** True when the public gameplay turn belongs to the local seat, including auto-pass. */
	bool IsLocalPlayerTurn() const;

	/** Client guidance from the own tile and public state; the server validates the request. */
	bool IsPlayLeftLegal() const;

	/** Client guidance from the own tile and public state; the server validates the request. */
	bool IsPlayRightLegal() const;

	/**
	 * True when the current player has no legal move and must wait
	 * for the pass timer or pass is already auto-resolving.
	 */
	bool IsPassRequired() const;

	/** Returns the current-turn indicator driven by replicated public state. */
	const FString& GetTurnIndicatorText() const;

	/** Returns the timer mode label string (Turn / Pass / Vote). */
	const FString& GetTimerModeLabel() const;

	/** Returns a condensed score line text for automated assertions. */
	const FString& GetScorePanelText() const;

protected:
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<ADominoPlayerController> OwningDominoController;

	UPROPERTY(Transient)
	TObjectPtr<ADominoGameState> UdpGameState;
	FDominoPresentationState PresentationState;
	const FDominoPresentationState* DominoGameState = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<ADominoPlayerState> UdpPlayerState;
	FDominoPresentationPlayer PresentationPlayer;
	const FDominoPresentationPlayer* DominoPlayerState = nullptr;

	// --- Primary layout blocks ---

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TurnIndicatorTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PhaseTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ScorePanelTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BoardTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TimerTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ConnectionStatusTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UDominoTransportSubsystem> TransportSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SeatTextBlock;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SeatPanelTextBlocks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> SeatPanelBorders;

	// UI redesign: player identity badges inside the seat panels and the room lobby.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDominoPlayerBadge>> SeatBadges;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDominoPlayerBadge>> LobbySeatBadges;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LobbyCountsText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LobbyReadyReason;

	UPROPERTY(Transient)
	TObjectPtr<UDominoQuickReactionWidget> QuickReactions;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HandTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LegalMoveTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PassStateTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FeedbackTextBlock;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> RoomInviteBorder;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RoomInviteCodeText;

	// --- Legacy summary accessors (kept for existing test compatibility) ---
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LobbyTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GameTextBlock;

	// --- Hand and action controls ---

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> HandButtonBox;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> VotePanel;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> VoteContainerBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> VotePromptTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UButton> PlayLeftButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> PlayRightButton;

	UPROPERTY(Transient)
	TObjectPtr<UDominoPlacementWidget> PlacementTargets;

	UPROPERTY(Transient)
	TObjectPtr<UButton> PassButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> StartMatchButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> VsComputerButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ViewModeButton;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SoundToggleText;
	UPROPERTY(Transient) TObjectPtr<USizeBox> CafeDesignSize;
	UPROPERTY(Transient) TObjectPtr<UBorder> SettingsShade;
	UPROPERTY(Transient) TObjectPtr<UBorder> SettingsBorder;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsTimerNote;
	UPROPERTY(Transient) TObjectPtr<UButton> SettingsGyroscope;
	UPROPERTY(Transient) TObjectPtr<UButton> SettingsGyroscopeSensitivity;
	UPROPERTY(Transient) TObjectPtr<UButton> SettingsTouchSensitivity;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsGyroscopeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsGyroscopeSensitivityText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsTouchSensitivityText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsSoundText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsAmbienceText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsHapticsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsVolumeText;
	FIntPoint LastLayoutViewport = FIntPoint::ZeroValue;
	float StateRefreshAccumulator = 0.f;
	/** Seat whose panel pulses because it is on turn. */
	int32 PulsingSeat = INDEX_NONE;
	/** Last score pair shown, and when it last changed, for the score pop. */
	FIntPoint LastShownScore = FIntPoint(INDEX_NONE, INDEX_NONE);
	double ScorePopStart = -10.0;
	/** Turn arrival and countdown feedback: each fires once per turn or per second. */
	double TurnPopStart = -10.0;
	double TimerPopStart = -10.0;
	bool bTurnSignalled = false;
	int32 LastTickSecond = INDEX_NONE;
	int32 LastObservedPlayedCount = INDEX_NONE;
	bool bLastTurnWasLocal = false;
	/** First-match tips above the hand (DominoOnboarding); a tap hides them for good. */
	EDominoCoachStep CoachStep = EDominoCoachStep::None;
	double CoachStepStart = 0.0;
	int32 CoachPlayedCount = INDEX_NONE;
	UPROPERTY(Transient) TObjectPtr<UButton> CoachButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CoachText;
	void UpdateCoach(bool bPlaying);
	bool ShouldSuppressCoachFeedback(const FString& Message) const;
	UFUNCTION() void HandleCoachClicked();
	/** Hand tile that shakes after a tap it cannot join the chain with. */
	int32 ShakeHandIndex = INDEX_NONE;
	double ShakeStart = -10.0;
	bool IsHandTilePlayable(int32 HandIndex) const;
	void UpdateTurnFeedback(float Remaining, bool bPlaying);
	bool bPortraitLayout = false;
	bool bSettingsVisible = false;
	/** "Leave match" in an online match needs a second tap within this time (FPlatformTime seconds). */
	double LeaveConfirmUntil = 0.0;
	void SetLeaveCaption(bool bArmed);
	FString SettingsLanguage;
	FDelegateHandle RemoteMatchViewChangedHandle;

	// --- Cached state ---

	TArray<FDominoTile> DisplayedPrivateHand;
	TArray<int32> HandPresentationOrder;
	enum class EHandGesture : uint8 { Idle, Pressed, Reorder, BoardDrag };
	EHandGesture HandGesture = EHandGesture::Idle;
	int32 GestureHandIndex = INDEX_NONE;
	int32 GestureTargetIndex = INDEX_NONE;
	int32 GesturePreviousSelection = INDEX_NONE;
	FVector2D GestureStart = FVector2D::ZeroVector;
	FVector2D GesturePosition = FVector2D::ZeroVector;
	bool bSuppressHandClick = false;
	FString LastDropValidation;
	int32 DragSubmittedMoveCount = 0;
	FDominoTile GestureTile;
	TArray<int32> DisplayedPublicHandCounts;
	int32 SelectedHandIndex = INDEX_NONE;
	int32 ObservedFeedbackRevision = INDEX_NONE;
	bool bGameplayInputEnabled = false;
	bool bPlacementRequestPending = false;
	bool bVotePanelVisible = false;
	bool bLocalPlayerTurn = false;
	bool bPlayLeftLegal = false;
	bool bPlayRightLegal = false;
	bool bPassRequired = false;
	EDominoPrototypeHUDAction LastRoutedAction = EDominoPrototypeHUDAction::None;

	// --- Cached text strings ---
	FString LobbySummaryText;
	FString GameSummaryText;
	FString SeatSummaryText;
	FString PrivateHandSummaryText;
	FString TimerSummaryText;
	FString FeedbackText;
	FString FeedbackSource;
	FString RoomInviteName;
	FString RoomInviteCode;
	FString RoomInvitation;
	FString TurnIndicatorText;
	FString TimerModeLabel;
	FString ScorePanelText;

	// --- Internal helpers ---

	void BuildWidgetTree();
	void UpdateTransportStatus();
	void UpdateRemoteMatchStatus();
	void HandleRemoteMatchViewChanged(const FDominoRemoteMatchView& View);
	UFUNCTION() void HandleTransportStateChanged(EDominoTransportState State, const FText& Status);
	void BuildClassicWidgetTree();
	void BuildCafeWidgetTree();
	void UpdateCafePresentation();
	void UpdateTablePlacementTargets();
	void UpdateResponsiveLayout(FIntPoint Viewport);
	void BuildInGameSettings(class UCanvasPanel* Canvas);
	void BuildSeatSelectionLobby(class UCanvasPanel* Canvas);
	void UpdateSeatSelectionLobby();
	UPROPERTY(Transient) TObjectPtr<UBorder> SeatLobbyBorder;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> LobbySeatButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> LobbySeatLabels;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SeatLobbyStatus;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SeatLobbyConnectionHint;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SeatLobbyInvite;
	UPROPERTY(Transient) TObjectPtr<UButton> LobbyReadyButton;
	UPROPERTY(Transient) TObjectPtr<UButton> LobbyStartButton;
	UPROPERTY(Transient) TObjectPtr<UButton> LobbyInviteButton;
	FString FriendsVsBotsLobbyId;
	double FriendsVsBotsWaitStarted = 0.;
	UPROPERTY(Transient) TObjectPtr<UButton> LobbyStandButton;
	UPROPERTY(Transient) TObjectPtr<UButton> LobbyLeaveButton;
	/** Fills empty seats with computer players in a player-hosted room (Codex, CODEX_SOCIAL_PROMPT.md S3). */
	UPROPERTY(Transient) TObjectPtr<UButton> LobbyFillBotsButton;
	UFUNCTION() void HandleLobbyFillBotsClicked();
	UFUNCTION() void HandleSeat0();
	UFUNCTION() void HandleSeat1();
	UFUNCTION() void HandleSeat2();
	UFUNCTION() void HandleSeat3();
	UFUNCTION() void HandleStandUp();
	UFUNCTION() void HandleLobbyReady();
	UFUNCTION() void HandleLeaveOnlineLobby();
	void RefreshGameMenuSettings();
	bool bCafeLayout = false;
	bool bHasScoreSnapshot = false;
	int32 PreviousAScore = 0;
	int32 PreviousBScore = 0;
	float ResultUntil = 0.f;
	float ResultShownAt = -1.f;
	// Text commentator caption (Docs/OYUN_YENILIKLER_PLANI.md item 10).
	FDominoCommentator Commentator;
	float CommentaryUntil = 0.f;
	float NextCommentaryAt = 0.f;
	uint32 CommentarySeed = 0;
	UPROPERTY(Transient) TObjectPtr<UBorder> CommentaryBorder;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CommentaryText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SettingsCommentaryText;
	void UpdateCommentary(const FDominoPresentationState& State, int32 LocalTeam, float Now);
public:
	/** Shows one commentator line in the caption for a few seconds (also used by visual tests). */
	void ShowCommentary(const FString& Line, float Seconds = 4.f);
	FString GetCommentaryLine() const;
	bool IsCommentaryVisible() const;
private:
	float FeedbackUntil = 0.f;
	bool bFeedbackWasSuccessful = false;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> ResultBorder;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResultText;
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> LookControls;
	UPROPERTY(Transient) TObjectPtr<class UDominoHandEndWidget> HandEndPanel;
	UPROPERTY(Transient) TObjectPtr<class UDominoMatchEndWidget> MatchEndPanel;
	void RebuildHandButtons();
	void ReconcileHandPresentation(const TArray<FDominoTile>& NewHand);
	void TickHandGesture();
	void UpdateHandDragVisual();
	void CancelHandGesture();
	void UpdateLegalMoveLegality();
	bool CanRouteGameplayAction();
	bool CanRouteVote();
	bool RoutePlay(bool bLeftSide);

	UFUNCTION()
	void HandlePlayLeftClicked();

	UFUNCTION()
	void HandlePlayRightClicked();

	UFUNCTION()
	void HandlePassClicked();

	UFUNCTION()
	void HandleVoteYesClicked();

	UFUNCTION()
	void HandleVoteNoClicked();

	UFUNCTION()
	void HandleStartMatchClicked();

	UFUNCTION()
	void HandleVsComputerClicked();

	UFUNCTION()
	void HandleViewModeClicked();
	UFUNCTION()
	void HandleLookLeftClicked();
	UFUNCTION()
	void HandleLookRightClicked();
	UFUNCTION()
	void HandleLookCenterClicked();
	UFUNCTION()
	void HandleMenuClicked();
	UFUNCTION() void HandleCopyRoomInviteCodeClicked();
	UFUNCTION() void HandleSeatLobbyInviteClicked();
	UFUNCTION()
	void HandleSoundToggleClicked();
	UFUNCTION() void HandleSettingsAmbienceClicked();
	UFUNCTION() void HandleSettingsHapticsClicked();
	UFUNCTION() void HandleSettingsCommentaryClicked();
	UFUNCTION() void HandleSettingsVolumeDownClicked();
	UFUNCTION() void HandleSettingsVolumeUpClicked();
	UFUNCTION() void HandleSettingsGyroscopeClicked();
	UFUNCTION() void HandleSettingsGyroscopeSensitivityClicked();
	UFUNCTION() void HandleSettingsTouchSensitivityClicked();
	UFUNCTION() void HandleSettingsResetCameraClicked();
	UFUNCTION() void HandleSettingsFitTableClicked();
	UFUNCTION() void HandleLanguageAz();
	UFUNCTION() void HandleLanguageEn();
	UFUNCTION() void HandleSettingsResumeClicked();
	UFUNCTION() void HandleSettingsMainMenuClicked();
#if WITH_DEV_AUTOMATION_TESTS
	friend struct FDominoCoachReviewAccessor;
	friend struct FDominoMobilePresentationTestAccessor;
	friend struct FDominoMasterFixTestAccessor;
	friend struct FDominoAutonomousPerfectionAccessor;
#endif
};
