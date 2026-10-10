// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DominoGameState.h"
#include "DominoTile.h"
#include "DominoPrototypeHUDWidget.generated.h"

class ADominoPlayerController;
class ADominoPlayerState;
class UBorder;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;
class UDominoPlacementWidget;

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

	void SetFeedbackText(const FString& Message, bool bSuccess = false);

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
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<ADominoPlayerController> OwningDominoController;

	UPROPERTY(Transient)
	TObjectPtr<ADominoGameState> DominoGameState;

	UPROPERTY(Transient)
	TObjectPtr<ADominoPlayerState> DominoPlayerState;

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
	TObjectPtr<UTextBlock> SeatTextBlock;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SeatPanelTextBlocks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> SeatPanelBorders;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HandTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LegalMoveTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PassStateTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FeedbackTextBlock;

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

	// --- Cached state ---

	TArray<FDominoTile> DisplayedPrivateHand;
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
	FString TurnIndicatorText;
	FString TimerModeLabel;
	FString ScorePanelText;

	// --- Internal helpers ---

	void BuildWidgetTree();
	void BuildClassicWidgetTree();
	void BuildCafeWidgetTree();
	void UpdateCafePresentation();
	void UpdateTablePlacementTargets();
	bool bCafeLayout = false;
	bool bHasScoreSnapshot = false;
	int32 PreviousAScore = 0;
	int32 PreviousBScore = 0;
	float ResultUntil = 0.f;
	float FeedbackUntil = 0.f;
	bool bFeedbackWasSuccessful = false;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> ResultBorder;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResultText;
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> LookControls;
	UPROPERTY(Transient) TObjectPtr<class UDominoHandEndWidget> HandEndPanel;
	void RebuildHandButtons();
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
	UFUNCTION()
	void HandleSoundToggleClicked();
};
