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
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;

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

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LobbyTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GameTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SeatTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HandTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TimerTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FeedbackTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> HandButtonBox;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> VotePanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> VotePromptTextBlock;

	UPROPERTY(Transient)
	TObjectPtr<UButton> PlayLeftButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> PlayRightButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> PassButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> StartMatchButton;

	TArray<FDominoTile> DisplayedPrivateHand;
	TArray<int32> DisplayedPublicHandCounts;
	int32 SelectedHandIndex = INDEX_NONE;
	int32 ObservedFeedbackRevision = INDEX_NONE;
	bool bGameplayInputEnabled = false;
	bool bVotePanelVisible = false;
	EDominoPrototypeHUDAction LastRoutedAction = EDominoPrototypeHUDAction::None;
	FString LobbySummaryText;
	FString GameSummaryText;
	FString SeatSummaryText;
	FString PrivateHandSummaryText;
	FString TimerSummaryText;
	FString FeedbackText;

	void BuildWidgetTree();
	void RebuildHandButtons();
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
};
