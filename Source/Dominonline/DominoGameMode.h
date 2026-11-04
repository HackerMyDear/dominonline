// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoReconnect.h"
#include "GameFramework/GameModeBase.h"
#include "DominoAutoMoveRules.h"
#include "DominoAutoPassRules.h"
#include "DominoConnectionRules.h"
#include "DominoExtensionVoteRules.h"
#include "DominoGameState.h"
#include "DominoHandStartRules.h"
#include "DominoHandOutcomeRules.h"
#include "DominoMatchState.h"
#include "DominoOfflineBotRules.h"
#include "DominoSetScoreState.h"
#include "DominoInitial13PointRule.h"
#include "DominoTurnTimerRules.h"
#include "DominoTableProps.h"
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
	InvalidBoardSide,
	LobbyNotFull,
	InvalidVsComputerLobby,
	MatchAlreadyStarted,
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

class ADominoGameMode;
DECLARE_MULTICAST_DELEGATE_TwoParams(FDominoAuthoritativeMatchCompleted,ADominoGameMode*,const FDominoMatchState&);

/** Server-only coordinator that composes the existing pure-domain rule systems. */
UCLASS()
class DOMINONLINE_API ADominoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	FDominoReconnectRegistry ReconnectRegistry;
	bool UsesUdpReconnect() const;
	FString UdpAdmissionError(const FString& Options) const;
	void EnrollUdpController(class ADominoPlayerController* Controller,const FString& PublicKey);
	void CompleteUdpReconnect(class ADominoPlayerController* Controller,const FString& Signature);
	ADominoGameMode();
	/** Native server observation of the existing winner; never a client result RPC. */
	FDominoAuthoritativeMatchCompleted OnAuthoritativeMatchCompleted;
	class UDominonlineTournamentServerBridge* GetTournamentServerBridge() const { return TournamentServerBridge; }
	class UDominonlineMatchServerRuntime* GetMatchServerRuntime() const { return MatchServerRuntime; }
	virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage) override;
	virtual void PreLoginAsync(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,const FOnPreLoginCompleteDelegate& OnComplete) override;
	virtual APlayerController* Login(UPlayer* NewPlayer,ENetRole RemoteRole,const FString& Portal,const FString& Options,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage) override;

	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	FDominoGameFlowResult StartDominoMatch(
		int32 InitialMatchTarget,
		const FRandomStream& RandomStream);
	FDominoGameFlowResult TryStartMatchFromLobby(
		int32 InitialMatchTarget,
		const FRandomStream& RandomStream);
	FDominoGameFlowResult TryStartVsComputerFromLobby(
		APlayerController* RequestingController,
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
	void SetOfflineBotDifficulty(EDominoOfflineBotDifficulty Difficulty);
	/** Computer ladder level 1-7 for the opponents; the player's partner never drops below level 4. */
	void SetOfflineBotLevel(int32 Level);
	int32 GetOfflineBotLevel() const { return OfflineBotLevel; }
	/** Short turn timers for the next computer match. Ignored while no seat is an intentional bot. */
	void SetBlitzTurns(bool bEnabled) { bBlitzTurns = bEnabled; }
	bool IsBlitzActive() const;

	FDominoTurnTimerResult GetCurrentTurnTimerDecision() const;
	FDominoGameFlowResult ResolvePassTimeout(
		int32 PlayerIndex,
		bool bPassTimeoutExpired);
	FDominoGameFlowResult ResolveMoveTimeout(
		int32 PlayerIndex,
		bool bNormalTimeoutExpired,
		const FRandomStream& RandomStream);

	FDominoGameFlowResult TryPlayTileForController(
		APlayerController* RequestingController,
		int32 HandTileIndex,
		int32 BoardSide);
	FDominoGameFlowResult TryPassForController(APlayerController* RequestingController);
	FDominoGameFlowResult TryContinueHandForController(APlayerController* RequestingController, int32 ResultSerial);
	FDominoGameFlowResult SubmitExtensionVoteForController(
		APlayerController* RequestingController,
		EDominoExtensionVote Vote);

	EDominoGameplayPhase GetGameplayPhase() const;
	int32 GetCurrentPlayerIndex() const;
	int32 GetServerHandCount() const;
	int32 GetServerHandTileCount(int32 PlayerIndex) const;
	bool GetServerHandForSeat(int32 PlayerIndex, TArray<FDominoTile>& OutHand) const;
	int32 GetTotalServerTileCount() const;
	const FDominoBoard& GetAuthoritativeBoard() const;
	const FDominoSetScoreState& GetAuthoritativeSetScore() const;
	const FDominoInitial13PointRule& GetInitial13PointRule() const { return Initial13PointRule; }
	const FDominoMatchState& GetAuthoritativeMatchState() const;
	const FDominoTieCarryState& GetAuthoritativeTieCarry() const;
	const FDominoHandStartResult& GetActiveHandStart() const;
	int32 GetCompletedPhysicalSetCount() const;
	int32 GetLobbyPlayerCount() const;
	bool IsLobbySeatOccupied(int32 SeatIndex) const;
	bool CanStartMatchFromLobby() const;
	bool CanStartVsComputerFromLobby() const;
	bool UsesSeatSelectionLobby() const;
	bool RequestLobbySeat(APlayerController* Controller, int32 SeatIndex);
	bool SetLobbyReady(APlayerController* Controller, bool bReady);
	bool IsLobbyHost(const APlayerController* Controller) const;
	FDominoGameFlowResult TryStartMatchForController(APlayerController* Controller, int32 Target, const FRandomStream& Random);
	/** Host-only player-room start; fills vacant seats with level-four computers. */
	FDominoGameFlowResult TryStartLobbyWithBots(APlayerController* RequestingController);
	/** Server-only hook for a trusted prototype reconnect association; not a client RPC. */
	bool TryRestoreDisconnectedSeat(
		APlayerController* Controller,
		int32 SeatIndex);

	static TOptional<EDominoTeam> GetTeamForPlayer(int32 PlayerIndex);
	static int32 GetTeamIndexForPlayer(int32 PlayerIndex);
	static int32 GetTeammatePlayer(int32 PlayerIndex);

private:
#if !UE_BUILD_SHIPPING
    // TEMP MASTER 10.3: remove with Plugins/DominoDevQA. Native only, no RPC.
    friend class FDominoDevActions;
#endif
	UPROPERTY(Transient) TObjectPtr<class UDominonlineTournamentServerBridge> TournamentServerBridge;
	UPROPERTY(Transient) TObjectPtr<class UDominonlineMatchServerRuntime> MatchServerRuntime;
	EDominoGameplayPhase GameplayPhase = EDominoGameplayPhase::WaitingForPlayers;
	FDominoBoard Board;
	FDominoTurnState TurnState;
	FDominoSetScoreState SetScoreState;
	FDominoInitial13PointRule Initial13PointRule;
	int64 ScoringHandId = 1;
	FDominoMatchState MatchState;
	FDominoTieCarryState TieCarryState;
	FDominoHandStartState HandStartState;
	FDominoHandStartResult ActiveHandStart;
	FDominoConnectionRules ConnectionRules;
	FDominoExtensionVoteRules ExtensionVoteRules;
	TArray<TArray<FDominoTile>> ServerHands;
	FRandomStream DealRandomStream;
	int32 CompletedPhysicalSetCount = 0;
	TMap<TWeakObjectPtr<APlayerController>, int32> ControllerSeats;
	TSet<TWeakObjectPtr<APlayerController>> ConnectedLobbyControllers;
	TWeakObjectPtr<APlayerController> LobbyHost;
	bool bIntentionalBotSeats[FDominoConnectionRules::PlayerCount] = {};
	FDominoOfflineBotProfile OpponentBotProfile = FDominoOfflineBotProfile::ForDifficulty(EDominoOfflineBotDifficulty::Medium);
	FDominoOfflineBotProfile PartnerBotProfile = OpponentBotProfile;
	int32 OfflineBotLevel = 0;
	bool bBlitzTurns = false;
	/** Per seat, the open pips it has publicly passed on during the current hand. */
	uint8 PassedPipMasks[FDominoConnectionRules::PlayerCount] = {};
	void RememberPublicPass(int32 PlayerIndex);

	FTimerHandle TurnTimerHandle;
	FTimerHandle BotActionTimerHandle;
	FTimerHandle ExtensionVoteTimerHandle;
	FTimerHandle HandPresentationTimer;
	enum class EHandContinuation : uint8 { NextHand, NextSet, ExtensionVote, MatchComplete };
	EHandContinuation PendingHandContinuation = EHandContinuation::NextHand;
	FDominoGameFlowResult ContinueAfterHandPresentation(EHandContinuation Continuation);
	void FinishHandPresentation();
	void BeginHandTransition();
	void MaybeFinishHandReview();
	bool UsesHandEndPanelFlow() const;

	void StartTurnTimer();
	void ClearAllTimers();
	void HandleTurnTimeout();
	void HandleVoteTimeoutTimer();
	void ScheduleBotAction();
	void ExecuteBotAction();
	void OrchestrateTimers();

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
	void SyncPlayerStatesFromServerHands();
	void SyncPlayerStateFromServerHands(class ADominoPlayerState& DominoPlayerState);
	int32 HandleControllerJoined(APlayerController* Controller);
	void HandleControllerLeaving(APlayerController* Controller);
	int32 AssignSeatToController(APlayerController* Controller);
	int32 ResolveSeatForController(const APlayerController* Controller) const;
	class ADominoPlayerState* ResolveDominoPlayerState(
		const APlayerController* Controller) const;
	bool IsSeatOwnedByConnectedController(int32 PlayerIndex) const;
	bool IsSeatBotControlled(int32 PlayerIndex) const;
	bool CanStartLobbyWithBots() const;
	ADominoGameState* ResolvePublicGameState() const;
	FDominoGameFlowResult MakeFailure(
		EDominoGameFlowFailure Failure,
		EDominoTurnActionFailure TurnFailure = EDominoTurnActionFailure::None) const;
	FDominoGameFlowResult MakeSuccess(bool bStateChanged = true) const;
	bool IsGameplayInputPhase() const;

#if WITH_DEV_AUTOMATION_TESTS
	friend struct FDominoHandEndTestAccessor;
	friend struct FDominoInitial13TestAccessor;
	bool bHandEndPanelTestOverride = false;
	friend struct FDominoGameFlowTestAccessor;
	friend struct FDominoPreviewTestAccessor;
	friend struct FDominoDragTestAccessor;
	friend struct FDominoIntegrationTestAccessor;
	friend struct FDominoPrototypeRuntimeTestAccessor;
	friend struct FDominoReplicationTestAccessor;
	friend struct FDominoLobbyTestAccessor;
	friend struct FDominoSeatSelectionTestAccessor;
	friend struct FDominoSocialBotsTestAccessor;
	bool bSeatSelectionTestOverride = false;
	friend struct FDominoVsComputerTestAccessor;
	friend struct FDominoFullMatchSimulationTestAccessor;
	friend struct FDominonlineTournamentCompletionTestAccessor;
	TObjectPtr<ADominoGameState> TestGameStateOverride;
#endif
private:
	/** Last table props of a seat whose human left mid-match, restored on reconnect. */
	struct FDisconnectedSeatCosmetics
	{
		FString BackendUserId;
		FDominoTablePropLoadout Loadout;
	};
	FDisconnectedSeatCosmetics DisconnectedTableProps[FDominoConnectionRules::PlayerCount];
};
