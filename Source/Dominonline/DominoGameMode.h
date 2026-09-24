// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DominoAutoMoveRules.h"
#include "DominoAutoPassRules.h"
#include "DominoConnectionRules.h"
#include "DominoExtensionVoteRules.h"
#include "DominoGameState.h"
#include "DominoHandStartRules.h"
#include "DominoHandOutcomeRules.h"
#include "DominoMatchState.h"
#include "DominoSetScoreState.h"
#include "DominoTurnTimerRules.h"
#include "DominoGameMode.generated.h"

enum class EDominoGameFlowFailure : uint8
{
	None = 0,
	NotAuthority,
	InvalidPhase,
	InvalidInitialTarget,
	DealFailed,
	HandStartFailed,
	TurnInitializationFailed,
	InvalidPlayerIndex,
	NotCurrentPlayer,
	InvalidTileIndex,
	MandatoryStartingDoubleRequired,
	ImmediateLockMoveForbidden,
	TurnActionFailed,
	FirstResponseEvaluationFailed,
	HandOutcomeResolutionFailed,
	SetScoreApplicationFailed,
	SetResultClassificationFailed,
	MatchScoreApplicationFailed,
	ExtensionVoteOperationFailed,
	TimerEvaluationFailed,
	AutoPassFailed,
	AutoMoveFailed,
	MalformedAuthoritativeState,
};

struct DOMINONLINE_API FDominoGameFlowResult
{
	EDominoGameFlowFailure Failure = EDominoGameFlowFailure::None;
	EDominoTurnActionFailure TurnFailure = EDominoTurnActionFailure::None;
	EDominoExtensionVoteFailure VoteFailure = EDominoExtensionVoteFailure::None;
	bool bStateChanged = false;

	bool IsSuccess() const
	{
		return Failure == EDominoGameFlowFailure::None;
	}
};

/** Server-only coordinator that composes the existing pure-domain rule systems. */
UCLASS()
class DOMINONLINE_API ADominoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADominoGameMode();

	FDominoGameFlowResult StartDominoMatch(
		int32 InitialMatchTarget,
		const FRandomStream& RandomStream);
	FDominoGameFlowResult TryPlayTile(
		int32 PlayerIndex,
		int32 HandTileIndex,
		EDominoBoardSide Side);
	FDominoGameFlowResult TryPass(int32 PlayerIndex);

	FDominoGameFlowResult BeginExtensionVote();
	FDominoGameFlowResult SubmitExtensionVote(
		int32 PlayerIndex,
		EDominoExtensionVote Vote);
	FDominoGameFlowResult ResolveExtensionVoteTimeout();

	FDominoConnectionResult HandlePlayerDisconnected(int32 PlayerIndex);
	FDominoConnectionResult HandlePlayerReconnected(int32 PlayerIndex);
	bool ShouldBotActForCurrentTurn(int32 PlayerIndex) const;

	FDominoTurnTimerResult GetCurrentTurnTimerDecision() const;
	FDominoGameFlowResult ResolvePassTimeout(
		int32 PlayerIndex,
		bool bPassTimeoutExpired);
	FDominoGameFlowResult ResolveMoveTimeout(
		int32 PlayerIndex,
		bool bNormalTimeoutExpired,
		const FRandomStream& RandomStream);

	EDominoGameplayPhase GetGameplayPhase() const;
	int32 GetCurrentPlayerIndex() const;
	int32 GetServerHandCount() const;
	int32 GetServerHandTileCount(int32 PlayerIndex) const;
	int32 GetTotalServerTileCount() const;
	const FDominoBoard& GetAuthoritativeBoard() const;
	const FDominoSetScoreState& GetAuthoritativeSetScore() const;
	const FDominoMatchState& GetAuthoritativeMatchState() const;
	const FDominoTieCarryState& GetAuthoritativeTieCarry() const;
	const FDominoHandStartResult& GetActiveHandStart() const;
	int32 GetCompletedPhysicalSetCount() const;

	static TOptional<EDominoTeam> GetTeamForPlayer(int32 PlayerIndex);
	static int32 GetTeammatePlayer(int32 PlayerIndex);

private:
	EDominoGameplayPhase GameplayPhase = EDominoGameplayPhase::WaitingForPlayers;
	FDominoBoard Board;
	FDominoTurnState TurnState;
	FDominoSetScoreState SetScoreState;
	FDominoMatchState MatchState;
	FDominoTieCarryState TieCarryState;
	FDominoHandStartState HandStartState;
	FDominoHandStartResult ActiveHandStart;
	FDominoConnectionRules ConnectionRules;
	FDominoExtensionVoteRules ExtensionVoteRules;
	TArray<TArray<FDominoTile>> ServerHands;
	FRandomStream DealRandomStream;
	int32 CompletedPhysicalSetCount = 0;

	FDominoGameFlowResult StartHand();
	FDominoGameFlowResult StartPreparedNextSet();
	FDominoGameFlowResult CompleteSuccessfulAction(
		int32 ActingPlayerIndex,
		bool bWasOpeningMove,
		FDominoBoard&& NextBoard,
		TArray<TArray<FDominoTile>>&& NextHands,
		FDominoTurnState&& NextTurnState);
	FDominoGameFlowResult CompleteResolvedHand(
		const FDominoHandOutcome& Outcome,
		int32 ActingPlayerIndex);
	FDominoGameFlowResult CompletePhysicalSet();
	FDominoGameFlowResult FinalizeExtensionVoteIfResolved();
	int32 ResolveNextHandStartingPlayer(
		const FDominoHandOutcome& Outcome,
		int32 ActingPlayerIndex) const;

	void RefreshPublicGameState();
	ADominoGameState* ResolvePublicGameState() const;
	FDominoGameFlowResult MakeFailure(
		EDominoGameFlowFailure Failure,
		EDominoTurnActionFailure TurnFailure = EDominoTurnActionFailure::None) const;
	FDominoGameFlowResult MakeSuccess(bool bStateChanged = true) const;
	bool IsGameplayInputPhase() const;

#if WITH_DEV_AUTOMATION_TESTS
	friend struct FDominoGameFlowTestAccessor;
	TObjectPtr<ADominoGameState> TestGameStateOverride;
#endif
};
