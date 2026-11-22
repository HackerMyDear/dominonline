// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoGameMode.h"
#include "DominonlineTournamentServerBridge.h"
#include "DominonlineMatchServerRuntime.h"
#include "DominonlineSecureGameInstance.h"
#include "DominoPresentationTiming.h"

#include "DominoDealer.h"
#include "DominoFirstResponseRules.h"
#include "DominoImmediateLockRules.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoSetResultRules.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/LocalPlayer.h"
#include "HAL/PlatformTime.h"

namespace
{
    FString FriendRoomAdmissionError(const ADominoGameMode& Mode)
    {
        const auto* Secure = Cast<UDominonlineSecureGameInstance>(Mode.GetGameInstance());
        if (!Secure || !Secure->IsHostingPlayerRoom() || Mode.GetNetMode() != NM_ListenServer) return FString();
        if (Mode.GetGameplayPhase() != EDominoGameplayPhase::WaitingForPlayers) return TEXT("FRIEND_ROOM_STARTED");
        if (Mode.GetLobbyPlayerCount() >= 4) return TEXT("FRIEND_ROOM_FULL");
        return FString();
    }
}

ADominoGameMode::ADominoGameMode()
{
	TournamentServerBridge = CreateDefaultSubobject<UDominonlineTournamentServerBridge>(TEXT("TournamentServerBridge"));
	MatchServerRuntime = CreateDefaultSubobject<UDominonlineMatchServerRuntime>(TEXT("MatchServerRuntime"));
	GameStateClass = ADominoGameState::StaticClass();
	PlayerControllerClass = ADominoPlayerController::StaticClass();
	PlayerStateClass = ADominoPlayerState::StaticClass();
	// The prototype controller supplies its own camera and has no pawn-driven gameplay.
	DefaultPawnClass = nullptr;
}

void ADominoGameMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& Id,FString& Error)
{
 Super::PreLogin(Options,Address,Id,Error);
 if(MatchServerRuntime->IsManaged())Error=TEXT("MATCH_ASYNC_ADMISSION_REQUIRED");
 else if(Error.IsEmpty())Error=UdpAdmissionError(Options);
}
void ADominoGameMode::PreLoginAsync(const FString& Options,const FString& Address,const FUniqueNetIdRepl& Id,const FOnPreLoginCompleteDelegate& Complete)
{
 if(!MatchServerRuntime->IsManaged()){Super::PreLoginAsync(Options,Address,Id,Complete);return;}
 FString Error;Super::PreLogin(Options,Address,Id,Error);
 if(!Error.IsEmpty()){Complete.ExecuteIfBound(Error);return;}
 MatchServerRuntime->Validate(Options,[Complete](const FString& Result){Complete.ExecuteIfBound(Result);});
}
APlayerController* ADominoGameMode::Login(UPlayer* Player,ENetRole InRemoteRole,const FString& Portal,const FString& Options,const FUniqueNetIdRepl& Id,FString& Error)
{
 if(!MatchServerRuntime->IsManaged()&&!Cast<ULocalPlayer>(Player)){Error=UdpAdmissionError(Options);if(!Error.IsEmpty())return nullptr;}
 auto* Controller=Super::Login(Player,InRemoteRole,Portal,Options,Id,Error);
 if(Controller&&MatchServerRuntime->IsManaged()&&!MatchServerRuntime->Reserve(Options,Controller))
 {Error=TEXT("MATCH_ADMISSION_DENIED");Controller->Destroy();return nullptr;}
 if(auto* PC=Cast<ADominoPlayerController>(Controller);PC&&UsesUdpReconnect())
 {
     PC->UdpConnectionId=FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
     PC->UdpSessionId=UGameplayStatics::ParseOption(Options,TEXT("DominoResume"));
     PC->bUdpReconnectCandidate=!PC->UdpSessionId.IsEmpty();
 }
 return Controller;
}

void ADominoGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if(auto* PC=Cast<ADominoPlayerController>(NewPlayer);PC&&PC->bUdpReconnectCandidate)
	{
		const auto* S=ResolvePublicGameState();FString Challenge;int64 Epoch=0;
		if(S&&ReconnectRegistry.Begin(PC->UdpSessionId,PC->UdpConnectionId,S->ReconnectRoomId,S->AuthoritativeMatchId,FPlatformTime::Seconds(),Challenge,Epoch))
			PC->ClientUdpChallenge(Challenge);
		else PC->ClientUdpReconnectDenied(TEXT("RECONNECT_DENIED"));
		TWeakObjectPtr<ADominoPlayerController> Weak=PC;
		FTimerHandle Handle;GetWorldTimerManager().SetTimer(Handle,FTimerDelegate::CreateLambda([Weak](){if(Weak.IsValid()&&Weak->bUdpReconnectCandidate)Weak->Destroy();}),12.f,false);
		return;
	}
	HandleControllerJoined(NewPlayer);
	if(MatchServerRuntime->IsManaged())MatchServerRuntime->Connected(NewPlayer);
}

void ADominoGameMode::Logout(AController* Exiting)
{
	APlayerController* ExitingPlayer = Cast<APlayerController>(Exiting);
	if(auto* PC=Cast<ADominoPlayerController>(ExitingPlayer))ReconnectRegistry.Disconnect(PC->UdpConnectionId,FPlatformTime::Seconds());
	HandleControllerLeaving(ExitingPlayer);
	if(MatchServerRuntime->IsManaged())MatchServerRuntime->Disconnected(ExitingPlayer);
	Super::Logout(Exiting);
	RefreshPublicGameState();
	MaybeFinishHandReview();
}

FDominoGameFlowResult ADominoGameMode::TryStartMatchFromLobby(
	int32 InitialMatchTarget,
	const FRandomStream& RandomStream)
{
	if (!HasAuthority())
	{
		return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	}
	if (GameplayPhase != EDominoGameplayPhase::WaitingForPlayers)
	{
		return MakeFailure(EDominoGameFlowFailure::MatchAlreadyStarted);
	}
	if (!CanStartMatchFromLobby())
	{
		return MakeFailure(EDominoGameFlowFailure::LobbyNotFull);
	}

	return StartDominoMatch(InitialMatchTarget, RandomStream);
}

FDominoGameFlowResult ADominoGameMode::TryStartVsComputerFromLobby(
	APlayerController* RequestingController,
	int32 InitialMatchTarget,
	const FRandomStream& RandomStream)
{
	if (!HasAuthority())
	{
		return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	}
	if (GameplayPhase != EDominoGameplayPhase::WaitingForPlayers)
	{
		return MakeFailure(EDominoGameFlowFailure::MatchAlreadyStarted);
	}
	if (UsesSeatSelectionLobby() || !CanStartVsComputerFromLobby()
		|| ResolveSeatForController(RequestingController) == INDEX_NONE)
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidVsComputerLobby);
	}

	for (int32 SeatIndex = 0; SeatIndex < FDominoConnectionRules::PlayerCount; ++SeatIndex)
	{
		bIntentionalBotSeats[SeatIndex] = !IsSeatOwnedByConnectedController(SeatIndex);
	}

	const FDominoGameFlowResult Result = TryStartMatchFromLobby(
		InitialMatchTarget,
		RandomStream);
	if (!Result.IsSuccess())
	{
		FMemory::Memzero(bIntentionalBotSeats, sizeof(bIntentionalBotSeats));
		RefreshPublicGameState();
	}
	return Result;
}

FDominoGameFlowResult ADominoGameMode::StartDominoMatch(
	int32 InitialMatchTarget,
	const FRandomStream& RandomStream)
{
	if(MatchServerRuntime->IsManaged()&&!MatchServerRuntime->CanStart())return MakeFailure(EDominoGameFlowFailure::LobbyNotFull);
	if (!HasAuthority())
	{
		return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	}

	FDominoMatchState NewMatchState;
	if (!NewMatchState.Reset(InitialMatchTarget).IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidInitialTarget);
	}

	FRandomStream NewRandomStream = RandomStream;
	const FDominoDealResult DealResult = FDominoDealer::DealStandardSet(NewRandomStream);
	if (!DealResult.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::DealFailed);
	}

	FDominoHandStartState NewHandStartState;
	FDominoInitial13PointRule NewInitial13;
	NewInitial13.ResetForNewMatch();
	const FDominoHandStartResult NewHandStart =
		NewInitial13.ResolveStart(NewHandStartState, DealResult.Hands);
	if (!NewHandStart.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::HandStartFailed);
	}

	FDominoTurnState NewTurnState;
	if (!NewTurnState.Initialize(NewHandStart.StartingPlayerIndex).IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::TurnInitializationFailed);
	}

	GetWorld()->GetTimerManager().ClearTimer(HandPresentationTimer);
	if (auto* Public = ResolvePublicGameState())
	{
		const int32 Serial = Public->LastHandResult.Serial;
		Public->LastHandResult = FDominoPublicHandResult{};
		Public->LastHandResult.Serial = Serial;
	}
	MatchState = MoveTemp(NewMatchState);
	SetScoreState.Reset();
	Initial13PointRule = MoveTemp(NewInitial13);
	ScoringHandId = 1;
	TieCarryState.Reset();
	HandStartState = MoveTemp(NewHandStartState);
	ActiveHandStart = NewHandStart;
	Board = FDominoBoard{};
	TurnState = MoveTemp(NewTurnState);
	ServerHands = DealResult.Hands;
	ConnectionRules = FDominoConnectionRules{};
	ExtensionVoteRules = FDominoExtensionVoteRules{};
	DealRandomStream = NewRandomStream;
	CompletedPhysicalSetCount = 0;
	GameplayPhase = EDominoGameplayPhase::WaitingForOpeningMove;
	RefreshPublicGameState();
	OrchestrateTimers();
	return MakeSuccess();
}

FDominoGameFlowResult ADominoGameMode::TryPlayTile(
	int32 PlayerIndex,
	int32 HandTileIndex,
	EDominoBoardSide Side)
{
	if (!HasAuthority())
	{
		return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	}
	if (!IsGameplayInputPhase())
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidPhase);
	}
	if (!FDominoConnectionRules::IsValidPlayerIndex(PlayerIndex))
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidPlayerIndex);
	}
	if (TurnState.GetCurrentPlayerIndex() != PlayerIndex)
	{
		return MakeFailure(
			EDominoGameFlowFailure::NotCurrentPlayer,
			EDominoTurnActionFailure::NotCurrentPlayer);
	}
	if (!ServerHands.IsValidIndex(PlayerIndex)
		|| !ServerHands[PlayerIndex].IsValidIndex(HandTileIndex))
	{
		return MakeFailure(
			EDominoGameFlowFailure::InvalidTileIndex,
			EDominoTurnActionFailure::InvalidTileIndex);
	}

	const bool bWasOpeningMove = Board.IsEmpty();
	if (bWasOpeningMove != (GameplayPhase == EDominoGameplayPhase::WaitingForOpeningMove))
	{
		return MakeFailure(EDominoGameFlowFailure::MalformedAuthoritativeState);
	}

	const FDominoTile CandidateTile = ServerHands[PlayerIndex][HandTileIndex];
	if (bWasOpeningMove
		&& ActiveHandStart.bMandatoryStartingDouble
		&& (!ActiveHandStart.RequiredStartingDouble.IsSet()
			|| CandidateTile != ActiveHandStart.RequiredStartingDouble.GetValue()))
	{
		return MakeFailure(EDominoGameFlowFailure::MandatoryStartingDoubleRequired);
	}

	if (!bWasOpeningMove)
	{
		FDominoImmediateLockCandidate Candidate;
		Candidate.HandTileIndex = HandTileIndex;
		Candidate.Side = Side;
		const FDominoImmediateLockMoveResult ImmediateLockResult =
			FDominoImmediateLockRules::Evaluate(
				Board, ServerHands, PlayerIndex, Candidate, TieCarryState);
		if (!ImmediateLockResult.IsSuccess())
		{
			return MakeFailure(
				EDominoGameFlowFailure::TurnActionFailed,
				EDominoTurnActionFailure::IllegalBoardPlacement);
		}
		if (!ImmediateLockResult.bCandidateAllowed)
		{
			return MakeFailure(EDominoGameFlowFailure::ImmediateLockMoveForbidden);
		}
	}

	FDominoBoard NextBoard = Board;
	TArray<TArray<FDominoTile>> NextHands = ServerHands;
	FDominoTurnState NextTurnState = TurnState;
	const FDominoTurnActionResult TurnResult = bWasOpeningMove
		? NextTurnState.TryPlayFirstTile(
			PlayerIndex, HandTileIndex, CandidateTile, NextHands[PlayerIndex], NextBoard)
		: NextTurnState.TryPlayTile(
			PlayerIndex, HandTileIndex, CandidateTile, NextHands[PlayerIndex], NextBoard, Side);
	if (!TurnResult.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::TurnActionFailed, TurnResult.Failure);
	}

	return CompleteSuccessfulAction(
		PlayerIndex,
		bWasOpeningMove,
		MoveTemp(NextBoard),
		MoveTemp(NextHands),
		MoveTemp(NextTurnState));
}

FDominoGameFlowResult ADominoGameMode::TryPass(int32 PlayerIndex)
{
	if (!HasAuthority())
	{
		return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	}
	if (GameplayPhase != EDominoGameplayPhase::TurnInProgress || Board.IsEmpty())
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidPhase);
	}
	if (!FDominoConnectionRules::IsValidPlayerIndex(PlayerIndex))
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidPlayerIndex);
	}

	FDominoTurnState NextTurnState = TurnState;
	const FDominoTurnActionResult TurnResult = NextTurnState.TryPass(
		PlayerIndex,
		ServerHands[PlayerIndex],
		Board);
	if (!TurnResult.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::TurnActionFailed, TurnResult.Failure);
	}

	RememberPublicPass(PlayerIndex);
	const auto Result = CompleteSuccessfulAction(
		PlayerIndex,
		false,
		FDominoBoard(Board),
		TArray<TArray<FDominoTile>>(ServerHands),
		MoveTemp(NextTurnState));
	if (Result.IsSuccess()) if(auto* State=ResolvePublicGameState()) {++State->ConfirmedPassSerial; RefreshPublicGameState();}
	return Result;
}

FDominoGameFlowResult ADominoGameMode::TryPlayTileForController(
	APlayerController* RequestingController,
	int32 HandTileIndex,
	int32 BoardSide)
{
	const int32 PlayerIndex = ResolveSeatForController(RequestingController);
	if (!FDominoConnectionRules::IsValidPlayerIndex(PlayerIndex))
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidPlayerIndex);
	}
	if (BoardSide != static_cast<int32>(EDominoBoardSide::Left)
		&& BoardSide != static_cast<int32>(EDominoBoardSide::Right))
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidBoardSide);
	}

	return TryPlayTile(
		PlayerIndex,
		HandTileIndex,
		static_cast<EDominoBoardSide>(BoardSide));
}

FDominoGameFlowResult ADominoGameMode::TryPassForController(
	APlayerController* RequestingController)
{
	const int32 PlayerIndex = ResolveSeatForController(RequestingController);
	return FDominoConnectionRules::IsValidPlayerIndex(PlayerIndex)
		? TryPass(PlayerIndex)
		: MakeFailure(EDominoGameFlowFailure::InvalidPlayerIndex);
}

FDominoGameFlowResult ADominoGameMode::SubmitExtensionVoteForController(
	APlayerController* RequestingController,
	EDominoExtensionVote Vote)
{
	const int32 PlayerIndex = ResolveSeatForController(RequestingController);
	return FDominoConnectionRules::IsValidPlayerIndex(PlayerIndex)
		? SubmitExtensionVote(PlayerIndex, Vote)
		: MakeFailure(EDominoGameFlowFailure::InvalidPlayerIndex);
}

FDominoGameFlowResult ADominoGameMode::BeginExtensionVote()
{
	if (!HasAuthority())
	{
		return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	}
	if (GameplayPhase != EDominoGameplayPhase::SetComplete)
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidPhase);
	}

	ExtensionVoteRules = FDominoExtensionVoteRules{};
	const FDominoExtensionVoteResult VoteResult = ExtensionVoteRules.BeginVote(MatchState);
	if (!VoteResult.IsSuccess())
	{
		FDominoGameFlowResult Result =
			MakeFailure(EDominoGameFlowFailure::ExtensionVoteOperationFailed);
		Result.VoteFailure = VoteResult.Failure;
		return Result;
	}

	ClearAllTimers();
	GameplayPhase = EDominoGameplayPhase::ExtensionVote;
	RefreshPublicGameState();

	GetWorld()->GetTimerManager().SetTimer(
		ExtensionVoteTimerHandle,
		this,
		&ADominoGameMode::HandleVoteTimeoutTimer,
		15.0f,
		false);
	// Publish the existing server vote deadline for the HUD countdown.
	if (ADominoGameState* PublicState = ResolvePublicGameState())
	{
		PublicState->ServerTimerEndTime = GetWorld()->GetTimeSeconds()
			+ GetWorld()->GetTimerManager().GetTimerRemaining(ExtensionVoteTimerHandle);
		PublicState->ForceNetUpdate();
	}

	return MakeSuccess();
}

FDominoGameFlowResult ADominoGameMode::SubmitExtensionVote(
	int32 PlayerIndex,
	EDominoExtensionVote Vote)
{
	if (!HasAuthority())
	{
		return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	}
	if (GameplayPhase != EDominoGameplayPhase::ExtensionVote)
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidPhase);
	}

	const FDominoExtensionVoteResult VoteResult =
		ExtensionVoteRules.SubmitVote(PlayerIndex, Vote);
	if (!VoteResult.IsSuccess())
	{
		FDominoGameFlowResult Result =
			MakeFailure(EDominoGameFlowFailure::ExtensionVoteOperationFailed);
		Result.VoteFailure = VoteResult.Failure;
		return Result;
	}

	if (ExtensionVoteRules.IsResolved())
	{
		return FinalizeExtensionVoteIfResolved();
	}

	RefreshPublicGameState();
	return MakeSuccess();
}

FDominoGameFlowResult ADominoGameMode::ResolveExtensionVoteTimeout()
{
	if (!HasAuthority())
	{
		return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	}
	if (GameplayPhase != EDominoGameplayPhase::ExtensionVote)
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidPhase);
	}

	const FDominoExtensionVoteResult VoteResult = ExtensionVoteRules.ResolveOnTimeout();
	if (!VoteResult.IsSuccess())
	{
		FDominoGameFlowResult Result =
			MakeFailure(EDominoGameFlowFailure::ExtensionVoteOperationFailed);
		Result.VoteFailure = VoteResult.Failure;
		return Result;
	}
	return FinalizeExtensionVoteIfResolved();
}

FDominoConnectionResult ADominoGameMode::HandlePlayerDisconnected(int32 PlayerIndex)
{
	const FDominoConnectionResult Result = ConnectionRules.DisconnectPlayer(PlayerIndex);
	if (Result.IsSuccess())
	{
		RefreshPublicGameState();
		OrchestrateTimers();
	}
	return Result;
}

FDominoConnectionResult ADominoGameMode::HandlePlayerReconnected(int32 PlayerIndex)
{
	const FDominoConnectionResult Result = ConnectionRules.ReconnectPlayer(PlayerIndex);
	if (Result.IsSuccess())
	{
		RefreshPublicGameState();
		OrchestrateTimers();
	}
	return Result;
}

bool ADominoGameMode::ShouldBotActForCurrentTurn(int32 PlayerIndex) const
{
	return IsGameplayInputPhase()
		&& PlayerIndex == TurnState.GetCurrentPlayerIndex()
		&& IsSeatBotControlled(PlayerIndex);
}

void ADominoGameMode::SetOfflineBotDifficulty(EDominoOfflineBotDifficulty Difficulty)
{
	if (!HasAuthority()) return;
	bool bHasIntentionalBotSeat = false;
	for (bool bBotSeat : bIntentionalBotSeats) bHasIntentionalBotSeat |= bBotSeat;
	if (!bHasIntentionalBotSeat) return;
	OpponentBotProfile = PartnerBotProfile = FDominoOfflineBotProfile::ForDifficulty(Difficulty);
	OfflineBotLevel = 0;
}

void ADominoGameMode::SetOfflineBotLevel(int32 Level)
{
	if (!HasAuthority()) return;
	bool bHasIntentionalBotSeat = false;
	for (bool bBotSeat : bIntentionalBotSeats) bHasIntentionalBotSeat |= bBotSeat;
	if (!bHasIntentionalBotSeat) return;
	OfflineBotLevel = FMath::Clamp(Level, 1, 7);
	OpponentBotProfile = FDominoOfflineBotProfile::ForLevel(OfflineBotLevel);
	// A clumsy partner would make the early levels harder, not easier.
	PartnerBotProfile = FDominoOfflineBotProfile::ForLevel(FMath::Max(OfflineBotLevel, 4));
}

void ADominoGameMode::RememberPublicPass(int32 PlayerIndex)
{
	if (Board.IsEmpty() || !FDominoConnectionRules::IsValidPlayerIndex(PlayerIndex)) return;
	PassedPipMasks[PlayerIndex] |= (1 << Board.GetLeftOpenPip()) | (1 << Board.GetRightOpenPip());
}

FDominoTurnTimerResult ADominoGameMode::GetCurrentTurnTimerDecision() const
{
	if (!IsGameplayInputPhase())
	{
		FDominoTurnTimerResult Result;
		Result.Failure = EDominoTurnTimerFailure::InvalidPlayerIndex;
		return Result;
	}
	const FDominoTurnTimerResult Decision = FDominoTurnTimerRules::Evaluate(
		Board,
		ServerHands,
		TurnState.GetCurrentPlayerIndex());
	return IsBlitzActive() ? FDominoTurnTimerRules::ApplyBlitz(Decision) : Decision;
}

bool ADominoGameMode::IsBlitzActive() const
{
	if (!bBlitzTurns) return false;
	for (bool bBotSeat : bIntentionalBotSeats) if (bBotSeat) return true;
	return false;
}

FDominoGameFlowResult ADominoGameMode::ResolvePassTimeout(
	int32 PlayerIndex,
	bool bPassTimeoutExpired)
{
	if (!HasAuthority())
	{
		return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	}
	if (GameplayPhase != EDominoGameplayPhase::TurnInProgress || Board.IsEmpty())
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidPhase);
	}

	FDominoTurnState NextTurnState = TurnState;
	const FDominoAutoPassResult AutoPassResult = FDominoAutoPassRules::Execute(
		NextTurnState,
		Board,
		ServerHands,
		PlayerIndex,
		bPassTimeoutExpired);
	if (!AutoPassResult.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::AutoPassFailed);
	}

	RememberPublicPass(PlayerIndex);
	const auto Result = CompleteSuccessfulAction(
		PlayerIndex,
		false,
		FDominoBoard(Board),
		TArray<TArray<FDominoTile>>(ServerHands),
		MoveTemp(NextTurnState));
	if (Result.IsSuccess()) if(auto* State=ResolvePublicGameState()) {++State->ConfirmedPassSerial; RefreshPublicGameState();}
	return Result;
}

FDominoGameFlowResult ADominoGameMode::ResolveMoveTimeout(
	int32 PlayerIndex,
	bool bNormalTimeoutExpired,
	const FRandomStream& RandomStream)
{
	if (!HasAuthority())
	{
		return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	}
	if (!IsGameplayInputPhase())
	{
		return MakeFailure(EDominoGameFlowFailure::InvalidPhase);
	}

	if (Board.IsEmpty() && ActiveHandStart.bMandatoryStartingDouble)
	{
		if (!bNormalTimeoutExpired || !ServerHands.IsValidIndex(PlayerIndex)
			|| !ActiveHandStart.RequiredStartingDouble.IsSet())
		{
			return MakeFailure(EDominoGameFlowFailure::AutoMoveFailed);
		}
		const int32 RequiredIndex = ServerHands[PlayerIndex].IndexOfByKey(
			ActiveHandStart.RequiredStartingDouble.GetValue());
		if (RequiredIndex == INDEX_NONE)
		{
			return MakeFailure(EDominoGameFlowFailure::MalformedAuthoritativeState);
		}
		return TryPlayTile(PlayerIndex, RequiredIndex, EDominoBoardSide::Left);
	}

	FDominoBoard NextBoard = Board;
	TArray<TArray<FDominoTile>> NextHands = ServerHands;
	FDominoTurnState NextTurnState = TurnState;
	const FDominoAutoMoveResult AutoMoveResult = FDominoAutoMoveRules::Execute(
		NextTurnState,
		NextBoard,
		NextHands,
		PlayerIndex,
		bNormalTimeoutExpired,
		RandomStream,
		TieCarryState);
	if (!AutoMoveResult.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::AutoMoveFailed);
	}

	if (!Board.IsEmpty())
	{
		FDominoImmediateLockCandidate Candidate;
		Candidate.HandTileIndex = AutoMoveResult.SelectedTileIndex;
		Candidate.Side = AutoMoveResult.SelectedSide;
		const FDominoImmediateLockMoveResult ImmediateLockResult =
			FDominoImmediateLockRules::Evaluate(
				Board, ServerHands, PlayerIndex, Candidate, TieCarryState);
		if (!ImmediateLockResult.IsSuccess() || !ImmediateLockResult.bCandidateAllowed)
		{
			return MakeFailure(EDominoGameFlowFailure::ImmediateLockMoveForbidden);
		}
	}

	return CompleteSuccessfulAction(
		PlayerIndex,
		Board.IsEmpty(),
		MoveTemp(NextBoard),
		MoveTemp(NextHands),
		MoveTemp(NextTurnState));
}

EDominoGameplayPhase ADominoGameMode::GetGameplayPhase() const
{
	return GameplayPhase;
}

int32 ADominoGameMode::GetCurrentPlayerIndex() const
{
	return TurnState.GetCurrentPlayerIndex();
}

int32 ADominoGameMode::GetServerHandCount() const
{
	return ServerHands.Num();
}

int32 ADominoGameMode::GetServerHandTileCount(int32 PlayerIndex) const
{
	return ServerHands.IsValidIndex(PlayerIndex) ? ServerHands[PlayerIndex].Num() : INDEX_NONE;
}

bool ADominoGameMode::GetServerHandForSeat(
	int32 PlayerIndex,
	TArray<FDominoTile>& OutHand) const
{
	if (!ServerHands.IsValidIndex(PlayerIndex))
	{
		OutHand.Reset();
		return false;
	}

	OutHand = ServerHands[PlayerIndex];
	return true;
}

int32 ADominoGameMode::GetTotalServerTileCount() const
{
	int32 TileCount = Board.GetPlayedTileCount();
	for (const TArray<FDominoTile>& Hand : ServerHands)
	{
		TileCount += Hand.Num();
	}
	return TileCount;
}

const FDominoBoard& ADominoGameMode::GetAuthoritativeBoard() const
{
	return Board;
}

const FDominoSetScoreState& ADominoGameMode::GetAuthoritativeSetScore() const
{
	return SetScoreState;
}

const FDominoMatchState& ADominoGameMode::GetAuthoritativeMatchState() const
{
	return MatchState;
}

const FDominoTieCarryState& ADominoGameMode::GetAuthoritativeTieCarry() const
{
	return TieCarryState;
}

const FDominoHandStartResult& ADominoGameMode::GetActiveHandStart() const
{
	return ActiveHandStart;
}

int32 ADominoGameMode::GetCompletedPhysicalSetCount() const
{
	return CompletedPhysicalSetCount;
}

int32 ADominoGameMode::GetLobbyPlayerCount() const
{
	if (UsesSeatSelectionLobby())
	{
		int32 Count = 0;
		for (const auto& Controller : ConnectedLobbyControllers) if (Controller.IsValid()) ++Count;
		return Count;
	}
	TSet<int32> OccupiedSeats;
	for (const TPair<TWeakObjectPtr<APlayerController>, int32>& Pair : ControllerSeats)
	{
		if (Pair.Key.IsValid() && FDominoConnectionRules::IsValidPlayerIndex(Pair.Value))
		{
			OccupiedSeats.Add(Pair.Value);
		}
	}
	return OccupiedSeats.Num();
}

bool ADominoGameMode::UsesSeatSelectionLobby() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bSeatSelectionTestOverride) return true;
#endif
	const auto* Secure = Cast<UDominonlineSecureGameInstance>(GetGameInstance());
	return Secure && Secure->IsHostingPlayerRoom() && !MatchServerRuntime->IsManaged();
}

bool ADominoGameMode::IsLobbyHost(const APlayerController* Controller) const
{
	return Controller && (UsesSeatSelectionLobby() ? LobbyHost.Get() == Controller : Controller->IsLocalController());
}

bool ADominoGameMode::RequestLobbySeat(APlayerController* Controller, int32 SeatIndex)
{
	if (!HasAuthority() || !UsesSeatSelectionLobby() || GameplayPhase != EDominoGameplayPhase::WaitingForPlayers
		|| !Controller || !ResolveDominoPlayerState(Controller) || !ConnectedLobbyControllers.Contains(Controller) || SeatIndex < INDEX_NONE || SeatIndex > 3) return false;
	const int32 Previous = ResolveSeatForController(Controller);
	if (Previous == SeatIndex) return true;
	// RPCs execute serially on the game thread. Validate before releasing the old seat;
	// a rejected competing request must leave the caller's previous ownership intact.
	if (SeatIndex != INDEX_NONE && IsSeatOwnedByConnectedController(SeatIndex)) return false;
	ControllerSeats.Remove(Controller);
	if (SeatIndex != INDEX_NONE) ControllerSeats.Add(Controller, SeatIndex);
	if (auto* State = ResolveDominoPlayerState(Controller))
	{
		State->bLobbyReady = false;
		State->SetSeatPublicState(SeatIndex, SeatIndex == INDEX_NONE ? INDEX_NONE : SeatIndex % 2,
			SeatIndex != INDEX_NONE, false, 0);
		State->ClearPrivateHand();
	}
	RefreshPublicGameState();
	return true;
}

bool ADominoGameMode::SetLobbyReady(APlayerController* Controller, bool bReady)
{
	if (!HasAuthority() || !UsesSeatSelectionLobby() || GameplayPhase != EDominoGameplayPhase::WaitingForPlayers
		|| !ConnectedLobbyControllers.Contains(Controller) || ResolveSeatForController(Controller) == INDEX_NONE) return false;
	if (auto* State = ResolveDominoPlayerState(Controller))
	{
		State->bLobbyReady = bReady; State->ForceNetUpdate(); RefreshPublicGameState(); return true;
	}
	return false;
}

FDominoGameFlowResult ADominoGameMode::TryStartMatchForController(APlayerController* Controller, int32 Target, const FRandomStream& Random)
{
	if (!IsLobbyHost(Controller)) return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	return TryStartMatchFromLobby(Target, Random);
}

bool ADominoGameMode::CanStartLobbyWithBots() const
{
	if (!HasAuthority() || !UsesSeatSelectionLobby() || MatchServerRuntime->IsManaged()
		|| GameplayPhase != EDominoGameplayPhase::WaitingForPlayers) return false;
	bool bListenRoom = GetNetMode() == NM_ListenServer;
#if WITH_DEV_AUTOMATION_TESTS
	// Existing seat-lobby fixtures have an authoritative isolated preview world.
	if (bSeatSelectionTestOverride) bListenRoom = true;
#endif
	if (!bListenRoom) return false;
	const auto* Host = LobbyHost.Get();
	const auto* HostState = ResolveDominoPlayerState(Host);
	if (!Host || !HostState || !HostState->bLobbyHost || !ConnectedLobbyControllers.Contains(LobbyHost)) return false;
	for (bool bBot : bIntentionalBotSeats) if (bBot) return false;
	TSet<int32> HumanSeats;
	for (const auto& Controller : ConnectedLobbyControllers)
	{
		if (!Controller.IsValid()) continue;
		const int32 Seat = ResolveSeatForController(Controller.Get());
		// Every connected human must explicitly choose a seat before the host
		// fills empty places; no connected player is silently made a spectator.
		if (!FDominoConnectionRules::IsValidPlayerIndex(Seat) || HumanSeats.Contains(Seat)
			|| !ResolveDominoPlayerState(Controller.Get())) return false;
		HumanSeats.Add(Seat);
	}
	for (const auto& Pair : ControllerSeats)
		if (Pair.Key.IsValid() && !ConnectedLobbyControllers.Contains(Pair.Key)) return false;
	return HumanSeats.Num() >= 1 && HumanSeats.Num() < FDominoConnectionRules::PlayerCount;
}

FDominoGameFlowResult ADominoGameMode::TryStartLobbyWithBots(APlayerController* RequestingController)
{
	if (!HasAuthority() || !IsLobbyHost(RequestingController)) return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	if (GameplayPhase != EDominoGameplayPhase::WaitingForPlayers) return MakeFailure(EDominoGameFlowFailure::MatchAlreadyStarted);
	if (!CanStartLobbyWithBots()) return MakeFailure(EDominoGameFlowFailure::InvalidVsComputerLobby);
	bool PreviousBots[FDominoConnectionRules::PlayerCount];
	FMemory::Memcpy(PreviousBots, bIntentionalBotSeats, sizeof(PreviousBots));
	const int32 PreviousLevel = OfflineBotLevel;
	const auto PreviousOpponents = OpponentBotProfile;
	const auto PreviousPartner = PartnerBotProfile;
	for (int32 Seat = 0; Seat < FDominoConnectionRules::PlayerCount; ++Seat)
		bIntentionalBotSeats[Seat] = !IsSeatOwnedByConnectedController(Seat);
	SetOfflineBotLevel(4);
	// This explicit host action starts now, independently of the four-human
	// Ready gate. Existing human Ready flags and seat assignments are preserved.
	const auto Result = StartDominoMatch(FDominoMatchState::DefaultTarget, FRandomStream(FMath::Rand()));
	if (!Result.IsSuccess())
	{
		FMemory::Memcpy(bIntentionalBotSeats, PreviousBots, sizeof(PreviousBots));
		OfflineBotLevel = PreviousLevel;
		OpponentBotProfile = PreviousOpponents;
		PartnerBotProfile = PreviousPartner;
		RefreshPublicGameState();
	}
	return Result;
}

bool ADominoGameMode::IsLobbySeatOccupied(int32 SeatIndex) const
{
	if (!FDominoConnectionRules::IsValidPlayerIndex(SeatIndex))
	{
		return false;
	}

	return IsSeatOwnedByConnectedController(SeatIndex)
		|| bIntentionalBotSeats[SeatIndex]
		|| (GameplayPhase != EDominoGameplayPhase::WaitingForPlayers
			&& ConnectionRules.IsDisconnected(SeatIndex));
}

bool ADominoGameMode::CanStartMatchFromLobby() const
{
	if (GameplayPhase != EDominoGameplayPhase::WaitingForPlayers)
	{
		return false;
	}

	for (int32 SeatIndex = 0; SeatIndex < FDominoConnectionRules::PlayerCount; ++SeatIndex)
	{
		if (UsesSeatSelectionLobby())
		{
			const ADominoPlayerState* Occupant = nullptr;
			for (const auto& Pair : ControllerSeats)
				if (Pair.Key.IsValid() && ConnectedLobbyControllers.Contains(Pair.Key) && Pair.Value == SeatIndex)
					Occupant = ResolveDominoPlayerState(Pair.Key.Get());
			if (!Occupant || !Occupant->bLobbyReady) return false;
			continue;
		}
		if (!IsSeatOwnedByConnectedController(SeatIndex) && !bIntentionalBotSeats[SeatIndex])
		{
			return false;
		}
	}
	return true;
}

bool ADominoGameMode::CanStartVsComputerFromLobby() const
{
	if (UsesSeatSelectionLobby()) return CanStartLobbyWithBots();
	if (GameplayPhase != EDominoGameplayPhase::WaitingForPlayers
		|| GetLobbyPlayerCount() != 1)
	{
		return false;
	}

	for (bool bIsBotSeat : bIntentionalBotSeats)
	{
		if (bIsBotSeat)
		{
			return false;
		}
	}
	return true;
}

bool ADominoGameMode::TryRestoreDisconnectedSeat(
	APlayerController* Controller,
	int32 SeatIndex)
{
	if (!HasAuthority()
		|| !Controller
		|| GameplayPhase == EDominoGameplayPhase::WaitingForPlayers
		|| !FDominoConnectionRules::IsValidPlayerIndex(SeatIndex)
		|| ControllerSeats.Contains(Controller)
		|| IsSeatOwnedByConnectedController(SeatIndex)
		|| !ConnectionRules.IsDisconnected(SeatIndex))
	{
		return false;
	}

	ControllerSeats.Add(Controller, SeatIndex);
	if (ADominoPlayerState* DominoPlayerState = ResolveDominoPlayerState(Controller))
	{
		DominoPlayerState->SeatIndex = SeatIndex;
		const auto& Saved = DisconnectedTableProps[SeatIndex];
		DominoPlayerState->SetTableProps(Saved.BackendUserId == DominoPlayerState->BackendUserId
			? Saved.Loadout : FDominoTablePropLoadout{});
	}
	DisconnectedTableProps[SeatIndex] = {};
	HandlePlayerReconnected(SeatIndex);
	RefreshPublicGameState();
	return true;
}

TOptional<EDominoTeam> ADominoGameMode::GetTeamForPlayer(int32 PlayerIndex)
{
	switch (PlayerIndex)
	{
	case FDominoLockRules::TeamAFirstPlayer:
	case FDominoLockRules::TeamASecondPlayer:
		return EDominoTeam::TeamA;
	case FDominoLockRules::TeamBFirstPlayer:
	case FDominoLockRules::TeamBSecondPlayer:
		return EDominoTeam::TeamB;
	default:
		return {};
	}
}

int32 ADominoGameMode::GetTeamIndexForPlayer(int32 PlayerIndex)
{
	const TOptional<EDominoTeam> Team = GetTeamForPlayer(PlayerIndex);
	return Team.IsSet() ? static_cast<int32>(Team.GetValue()) : INDEX_NONE;
}

int32 ADominoGameMode::GetTeammatePlayer(int32 PlayerIndex)
{
	return FDominoConnectionRules::IsValidPlayerIndex(PlayerIndex)
		? FDominoFirstResponseRules::GetTeammate(PlayerIndex)
		: INDEX_NONE;
}

FDominoGameFlowResult ADominoGameMode::StartHand()
{
	if (!HasAuthority() || ScoringHandId == MAX_int64) return MakeFailure(EDominoGameFlowFailure::MalformedAuthoritativeState);
	GameplayPhase = EDominoGameplayPhase::Dealing;
	const FDominoDealResult DealResult = FDominoDealer::DealStandardSet(DealRandomStream);
	if (!DealResult.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::DealFailed);
	}

	const FDominoHandStartResult HandStart =
		Initial13PointRule.ResolveStart(HandStartState, DealResult.Hands);
	if (!HandStart.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::HandStartFailed);
	}

	FDominoTurnState NewTurnState;
	if (!NewTurnState.Initialize(HandStart.StartingPlayerIndex).IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::TurnInitializationFailed);
	}

	ServerHands = DealResult.Hands;
	Board = FDominoBoard{};
	FMemory::Memzero(PassedPipMasks, sizeof(PassedPipMasks));
	TurnState = MoveTemp(NewTurnState);
	ActiveHandStart = HandStart;
	++ScoringHandId;
	GameplayPhase = EDominoGameplayPhase::WaitingForOpeningMove;
	RefreshPublicGameState();
	OrchestrateTimers();
	return MakeSuccess();
}

FDominoGameFlowResult ADominoGameMode::StartPreparedNextSet()
{
	SetScoreState.Reset();
	TieCarryState.Reset();
	return StartHand();
}

FDominoGameFlowResult ADominoGameMode::CompleteSuccessfulAction(
	int32 ActingPlayerIndex,
	bool bWasOpeningMove,
	FDominoBoard&& NextBoard,
	TArray<TArray<FDominoTile>>&& NextHands,
	FDominoTurnState&& NextTurnState)
{
	if (!HasAuthority()) return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	if (bWasOpeningMove)
	{
		// Every initial-phase hand is a mandatory-double opening. Reuse the
		// existing mandatory-start exception to first-response redeals.
		const auto OpeningContext = Initial13PointRule.IsActive() ? FDominoHandStartState{} : HandStartState;
		const FDominoFirstResponseResult FirstResponse =
			FDominoFirstResponseRules::Evaluate(
				NextBoard, NextHands, ActingPlayerIndex, OpeningContext);
		if (!FirstResponse.IsSuccess())
		{
			return MakeFailure(EDominoGameFlowFailure::FirstResponseEvaluationFailed);
		}
		if (FirstResponse.bSpecialRedealRequired)
		{
			HandStartState.PrepareRedeal();
			return StartHand();
		}
	}

	FDominoTieCarryState NextTieCarry = TieCarryState;
	const FDominoHandOutcome Outcome = FDominoHandOutcomeRules::Resolve(
		NextBoard,
		NextHands,
		ActingPlayerIndex,
		NextTieCarry);
	if (!Outcome.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::HandOutcomeResolutionFailed);
	}

	FDominoSetScoreState NextSetScore = SetScoreState;
	FDominoInitial13PointRule NextInitial13 = Initial13PointRule;
	if (Outcome.IsFinished())
	{
		const FDominoInitial13Application ScoreResult =
			NextInitial13.ApplyCompletedHand(Outcome, ScoringHandId, NextSetScore);
		if (!ScoreResult.IsSuccess())
		{
			return MakeFailure(EDominoGameFlowFailure::SetScoreApplicationFailed);
		}
	}

	Board = MoveTemp(NextBoard);
	ServerHands = MoveTemp(NextHands);
	TurnState = MoveTemp(NextTurnState);
	TieCarryState = MoveTemp(NextTieCarry);
	SetScoreState = MoveTemp(NextSetScore);
	Initial13PointRule = MoveTemp(NextInitial13);

	if (Outcome.IsFinished())
	{
		return CompleteResolvedHand(Outcome, ActingPlayerIndex);
	}

	GameplayPhase = EDominoGameplayPhase::TurnInProgress;
	RefreshPublicGameState();
	OrchestrateTimers();
	return MakeSuccess();
}

FDominoGameFlowResult ADominoGameMode::CompleteResolvedHand(
	const FDominoHandOutcome& Outcome,
	int32 ActingPlayerIndex)
{
	// Publish the completed public hand before presentation yields to the next deal.
	// Existing scoring, next-starter and deal rules still run on the server.
	if (ADominoGameState* Public = ResolvePublicGameState())
	{
		auto& Result = Public->LastHandResult;
		++Result.Serial;
		Result.WinningTeam = Outcome.WinningTeam.IsSet() ? static_cast<int32>(Outcome.WinningTeam.GetValue()) : INDEX_NONE;
		Result.Points = Initial13PointRule.GetLastOfficialAward();
		Result.PresentationStartTime = GetWorld()->GetTimeSeconds();
		Result.FinalBoard.Reset();
		Result.RemainingCounts.Reset();
		Result.ContinuedSeats.Reset();
		Result.bAwaitingContinue = false;
		const int32 NextSeat = SetScoreState.IsSetComplete() || Initial13PointRule.IsActive() ? INDEX_NONE : ResolveNextHandStartingPlayer(Outcome, ActingPlayerIndex);
		Result.Summary = FDominoHandEndSummaryBuilder::Build(Outcome, ServerHands, ActingPlayerIndex, NextSeat);
		Result.Summary.bInitial13RuleApplied = Initial13PointRule.WasLastHandInitialPhase();
		Result.Summary.bInitial13PhaseStillActive = Initial13PointRule.IsActive();
		Result.Summary.OfficialAwardedPoints = Initial13PointRule.GetLastOfficialAward();
		if (Result.Summary.bInitial13RuleApplied)
			Result.Summary.Initial13Explanation = FString::Printf(TEXT("13 XAL: əl mükafatı %d · rəsmi +%d · xəyali %d (%d/3). %s"),
				Outcome.FinalAwardedPoints, Initial13PointRule.GetLastOfficialAward(), Initial13PointRule.GetPhantomPoints(),
				Initial13PointRule.GetConsecutiveHands(), FDominoInitial13PointRule::DescribeTransition(Initial13PointRule.GetLastTransition()));
		Result.Summary.Team0SetScore = SetScoreState.GetTeamAScore();
		Result.Summary.Team1SetScore = SetScoreState.GetTeamBScore();
		Result.Summary.Team0MatchWins = MatchState.GetTeamAMatchWins();
		Result.Summary.Team1MatchWins = MatchState.GetTeamBMatchWins();
		Result.Summary.MatchTarget = MatchState.GetTargetMatchWins();
		Result.Summary.bSetComplete = SetScoreState.IsSetComplete();
		for (const auto& Hand : ServerHands) Result.RemainingCounts.Add(Hand.Num());
		for (const FDominoBoardTile& Tile : Board.GetPlayedTiles())
			Result.FinalBoard.Add({Tile.PhysicalTile.Left, Tile.PhysicalTile.Right,
				Tile.OrientedLeft, Tile.OrientedRight, Tile.PlacementSequence, Tile.PlacementSide});
	}
	GameplayPhase = EDominoGameplayPhase::ResolvingHand;
	if (SetScoreState.IsSetComplete())
	{
		return CompletePhysicalSet();
	}

	const int32 NextStartingPlayer =
		ResolveNextHandStartingPlayer(Outcome, ActingPlayerIndex);
	if (!FDominoConnectionRules::IsValidPlayerIndex(NextStartingPlayer))
	{
		return MakeFailure(EDominoGameFlowFailure::MalformedAuthoritativeState);
	}
	HandStartState.PrepareNextHand(NextStartingPlayer);
	return ContinueAfterHandPresentation(EHandContinuation::NextHand);
}

FDominoGameFlowResult ADominoGameMode::CompletePhysicalSet()
{
	const FDominoSetResult SetResult = FDominoSetResultRules::Resolve(SetScoreState);
	if (!SetResult.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::SetResultClassificationFailed);
	}
	const FDominoMatchApplicationResult MatchResult = MatchState.ApplySetResult(SetResult);
	if (!MatchResult.IsSuccess())
	{
		return MakeFailure(EDominoGameFlowFailure::MatchScoreApplicationFailed);
	}

	++CompletedPhysicalSetCount;
	if (auto* Public = ResolvePublicGameState(); Public && Public->LastHandResult.Summary.bValid)
	{
		auto& Summary = Public->LastHandResult.Summary;
		Summary.Team0MatchWins = MatchState.GetTeamAMatchWins();
		Summary.Team1MatchWins = MatchState.GetTeamBMatchWins();
		Summary.bMatchComplete = MatchState.IsMatchComplete();
		if (SetResult.bIsSpecial101To0)
		{
			if (!Summary.SpecialRuleNotes.IsEmpty()) Summary.SpecialRuleNotes += TEXT("  ");
			Summary.SpecialRuleNotes += TEXT("101-to-0 set: two match wins awarded by the existing set rule.");
		}
		if (Summary.bMatchComplete) Summary.NextStarterText = TEXT("Match complete - no next hand");
	}
	GameplayPhase = EDominoGameplayPhase::SetComplete;
	if (MatchState.IsMatchComplete())
	{
		GameplayPhase = EDominoGameplayPhase::MatchComplete;
		RefreshPublicGameState();
		if (UsesHandEndPanelFlow() && ResolvePublicGameState() && ResolvePublicGameState()->LastHandResult.Summary.bValid)
			return ContinueAfterHandPresentation(EHandContinuation::MatchComplete);
		OnAuthoritativeMatchCompleted.Broadcast(this, MatchState);
		return MakeSuccess();
	}

	// Exactly one start-cycle advancement per completed physical set, even when
	// the classified result awards two match wins for a 101-to-0 score.
	HandStartState.PrepareNewSet();
	if (FDominoExtensionVoteRules::CanOfferExtension(MatchState))
	{
		return ContinueAfterHandPresentation(EHandContinuation::ExtensionVote);
	}
	return ContinueAfterHandPresentation(EHandContinuation::NextSet);
}

FDominoGameFlowResult ADominoGameMode::FinalizeExtensionVoteIfResolved()
{
	if (!ExtensionVoteRules.IsResolved())
	{
		RefreshPublicGameState();
		return MakeSuccess();
	}

	if (ExtensionVoteRules.IsAccepted())
	{
		const FDominoExtensionVoteResult ApplyResult =
			ExtensionVoteRules.ApplyAcceptedExtension(MatchState);
		if (!ApplyResult.IsSuccess())
		{
			FDominoGameFlowResult Result =
				MakeFailure(EDominoGameFlowFailure::ExtensionVoteOperationFailed);
			Result.VoteFailure = ApplyResult.Failure;
			return Result;
		}
	}

	return StartPreparedNextSet();
}

int32 ADominoGameMode::ResolveNextHandStartingPlayer(
	const FDominoHandOutcome& Outcome,
	int32 ActingPlayerIndex) const
{
	if (Outcome.Type == EDominoHandOutcomeType::NormalWin
		|| Outcome.Type == EDominoHandOutcomeType::LockedTie)
	{
		return ActingPlayerIndex;
	}
	if (Outcome.Type != EDominoHandOutcomeType::LockedWin
		|| !Outcome.WinningTeam.IsSet())
	{
		return INDEX_NONE;
	}

	const TOptional<EDominoTeam> ActingTeam = GetTeamForPlayer(ActingPlayerIndex);
	return ActingTeam.IsSet() && ActingTeam.GetValue() == Outcome.WinningTeam.GetValue()
		? ActingPlayerIndex
		: GetTeammatePlayer(ActingPlayerIndex);
}

void ADominoGameMode::RefreshPublicGameState()
{
	ADominoGameState* PublicState = ResolvePublicGameState();
	if (!PublicState)
	{
		return;
	}

	if(PublicState->AuthoritativeMatchId.IsEmpty())PublicState->AuthoritativeMatchId=FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
	if(UsesUdpReconnect())
		if(const auto* GI=Cast<UDominonlineSecureGameInstance>(GetGameInstance()))PublicState->ReconnectRoomId=GI->GetPlayerHostedEncryptionReference();
	++PublicState->AuthoritativeRevision;
	PublicState->GameplayPhase = GameplayPhase;
	PublicState->CurrentPlayerIndex = TurnState.GetCurrentPlayerIndex();
	PublicState->LeftOpenPip = Board.GetLeftOpenPip();
	PublicState->RightOpenPip = Board.GetRightOpenPip();
	PublicState->PlayedTileCount = Board.GetPlayedTileCount();

	PublicState->PublicPlayedTiles.Empty(Board.GetPlayedTiles().Num());
	for (const FDominoBoardTile& Tile : Board.GetPlayedTiles())
	{
		FDominoPublicBoardTile PublicTile;
		PublicTile.LeftPip = Tile.PhysicalTile.Left;
		PublicTile.RightPip = Tile.PhysicalTile.Right;
		PublicTile.OrientedLeft = Tile.OrientedLeft;
		PublicTile.OrientedRight = Tile.OrientedRight;
		PublicTile.PlacementSequence = Tile.PlacementSequence;
		PublicTile.PlacementSide = Tile.PlacementSide;
		PublicState->PublicPlayedTiles.Add(PublicTile);
	}

	PublicState->TeamASetScore = SetScoreState.GetTeamAScore();
	PublicState->TeamBSetScore = SetScoreState.GetTeamBScore();
	auto& Initial = PublicState->Initial13;
	Initial.bAvailable = Initial13PointRule.IsInitialized();
	Initial.bActive = Initial13PointRule.IsActive();
	Initial.bFirstOfficialScoreCommitted = Initial13PointRule.IsFirstOfficialScoreCommitted();
	Initial.OfficialTeamA = SetScoreState.GetTeamAScore(); Initial.OfficialTeamB = SetScoreState.GetTeamBScore();
	Initial.PhantomTeam = Initial13PointRule.GetPhantomTeam(); Initial.PhantomPoints = Initial13PointRule.GetPhantomPoints();
	Initial.ConsecutiveHands = Initial13PointRule.GetConsecutiveHands();
	Initial.LastProcessedHandId = Initial13PointRule.GetLastProcessedHandId();
	Initial.LastScoringTeam = Initial13PointRule.GetLastScoringTeam(); Initial.LastHandAward = Initial13PointRule.GetLastHandAward();
	Initial.LastOfficialAward = Initial13PointRule.GetLastOfficialAward();
	Initial.LastTransitionReason = FDominoInitial13PointRule::DescribeTransition(Initial13PointRule.GetLastTransition());
	PublicState->TeamAMatchWins = MatchState.GetTeamAMatchWins();
	PublicState->TeamBMatchWins = MatchState.GetTeamBMatchWins();
	PublicState->MatchTarget = MatchState.GetTargetMatchWins();
	PublicState->RequiredStartingDoublePip =
		ActiveHandStart.RequiredStartingDouble.IsSet()
		? ActiveHandStart.RequiredStartingDouble.GetValue().Left
		: INDEX_NONE;
	PublicState->bHandActive = IsGameplayInputPhase();
	PublicState->bSetComplete = SetScoreState.IsSetComplete();
	PublicState->bMatchComplete = MatchState.IsMatchComplete();
	const TOptional<EDominoTeam> PublicWinner = MatchState.GetWinningTeam().IsSet()
		? MatchState.GetWinningTeam()
		: SetScoreState.GetWinningTeam();
	PublicState->WinningTeamIndex = PublicWinner.IsSet()
		? static_cast<int32>(PublicWinner.GetValue())
		: INDEX_NONE;
	PublicState->bExtensionVoteActive = ExtensionVoteRules.IsActive();
	PublicState->ProposedMatchTarget = ExtensionVoteRules.IsActive()
		? ExtensionVoteRules.GetProposedTarget()
		: 0;
	PublicState->bCurrentPlayerBotControlled = IsSeatBotControlled(
		TurnState.GetCurrentPlayerIndex());
	PublicState->PublicSeatHandCounts.SetNum(FDominoConnectionRules::PlayerCount);
	PublicState->PublicSeatConnected.SetNum(FDominoConnectionRules::PlayerCount);
	PublicState->PublicSeatBotControlled.SetNum(FDominoConnectionRules::PlayerCount);
	PublicState->LobbyPlayerCount = GetLobbyPlayerCount();
	PublicState->bSeatSelectionLobby = UsesSeatSelectionLobby();
	PublicState->LobbySeatNames.Init(FString(), 4);
	PublicState->LobbySeatReady.Init(false, 4);
	for (const auto& Pair : ControllerSeats)
		if (Pair.Key.IsValid() && Pair.Value >= 0 && Pair.Value < 4)
			if (const auto* Occupant = ResolveDominoPlayerState(Pair.Key.Get()))
			{
				PublicState->LobbySeatNames[Pair.Value] = Occupant->GetPlayerName();
				PublicState->LobbySeatReady[Pair.Value] = Occupant->bLobbyReady;
			}
	PublicState->PublicSeatOccupied.SetNum(FDominoConnectionRules::PlayerCount);
	PublicState->PublicSeatTeamIndices.SetNum(FDominoConnectionRules::PlayerCount);
	PublicState->bCanStartMatch = CanStartMatchFromLobby();
	PublicState->bCanStartVsComputer = CanStartVsComputerFromLobby();
	for (int32 PlayerIndex = 0; PlayerIndex < FDominoConnectionRules::PlayerCount; ++PlayerIndex)
	{
		PublicState->PublicSeatHandCounts[PlayerIndex] = ServerHands.IsValidIndex(PlayerIndex)
			? ServerHands[PlayerIndex].Num()
			: 0;
		PublicState->PublicSeatConnected[PlayerIndex] =
			IsSeatOwnedByConnectedController(PlayerIndex)
			&& !ConnectionRules.IsDisconnected(PlayerIndex);
		PublicState->PublicSeatBotControlled[PlayerIndex] =
			IsSeatBotControlled(PlayerIndex);
		PublicState->PublicSeatOccupied[PlayerIndex] = IsLobbySeatOccupied(PlayerIndex);
		PublicState->PublicSeatTeamIndices[PlayerIndex] = GetTeamIndexForPlayer(PlayerIndex);
	}
	PublicState->CurrentTimerMode = EDominoPublicTimerMode::None;
	PublicState->CurrentTimerDurationSeconds = 0;

	if (IsGameplayInputPhase())
	{
		const FDominoTurnTimerResult TimerResult = GetCurrentTurnTimerDecision();
		if (TimerResult.IsSuccess())
		{
			PublicState->CurrentTimerMode = TimerResult.bPassTimerApplies
				? EDominoPublicTimerMode::Pass
				: EDominoPublicTimerMode::NormalMove;
			PublicState->CurrentTimerDurationSeconds = TimerResult.DurationSeconds;
		}
	}
	PublicState->ForceNetUpdate();
	SyncPlayerStatesFromServerHands();
	PublicState->RefreshSocialRoster();
}

void ADominoGameMode::SyncPlayerStatesFromServerHands()
{
	ADominoGameState* PublicState = ResolvePublicGameState();
	if (!PublicState)
	{
		return;
	}

	for (APlayerState* PlayerState : PublicState->PlayerArray)
	{
		if (ADominoPlayerState* DominoPlayerState = Cast<ADominoPlayerState>(PlayerState))
		{
			SyncPlayerStateFromServerHands(*DominoPlayerState);
		}
	}
}

void ADominoGameMode::SyncPlayerStateFromServerHands(
	ADominoPlayerState& DominoPlayerState)
{
	const int32 PlayerIndex = DominoPlayerState.SeatIndex;
	if (!FDominoConnectionRules::IsValidPlayerIndex(PlayerIndex))
	{
		DominoPlayerState.SetSeatPublicState(
			INDEX_NONE,
			INDEX_NONE,
			false,
			false,
			0);
		DominoPlayerState.ClearPrivateHand();
		return;
	}

	const int32 PublicHandCount = ServerHands.IsValidIndex(PlayerIndex)
		? ServerHands[PlayerIndex].Num()
		: 0;
	DominoPlayerState.SetSeatPublicState(
		PlayerIndex,
		GetTeamIndexForPlayer(PlayerIndex),
		IsSeatOwnedByConnectedController(PlayerIndex)
			&& !ConnectionRules.IsDisconnected(PlayerIndex),
		IsSeatBotControlled(PlayerIndex),
		PublicHandCount);

	if (ServerHands.IsValidIndex(PlayerIndex))
	{
		DominoPlayerState.SetPrivateHand(ServerHands[PlayerIndex]);
	}
	else
	{
		DominoPlayerState.ClearPrivateHand();
	}
	if(const auto* PC=Cast<ADominoPlayerController>(DominoPlayerState.GetOwner()))
		if(const auto* S=ResolvePublicGameState();S&&PC->UdpOwnershipEpoch>0)
		{
			DominoPlayerState.OwnerRevision.Epoch=PC->UdpOwnershipEpoch;
			DominoPlayerState.OwnerRevision.Revision=S->AuthoritativeRevision;
			DominoPlayerState.OwnerRevision.Digest=DominoReconnect::Digest(*S,PlayerIndex,DominoPlayerState.PrivateHand);
		}
}

int32 ADominoGameMode::HandleControllerJoined(APlayerController* Controller)
{
	if (!Controller)
	{
		return INDEX_NONE;
	}
	if(MatchServerRuntime->IsManaged())
	{
		const int32 Seat=MatchServerRuntime->Seat(Controller);
		if(Seat<0||Seat>3||IsSeatOwnedByConnectedController(Seat))return INDEX_NONE;
		if(auto* State=ResolveDominoPlayerState(Controller))State->BackendUserId=MatchServerRuntime->User(Controller);
		if(GameplayPhase!=EDominoGameplayPhase::WaitingForPlayers)return TryRestoreDisconnectedSeat(Controller,Seat)?Seat:INDEX_NONE;
		ControllerSeats.Add(Controller,Seat);
		if(auto* State=ResolveDominoPlayerState(Controller)){State->BackendUserId=MatchServerRuntime->User(Controller);State->SeatIndex=Seat;SyncPlayerStateFromServerHands(*State);}
		HandlePlayerReconnected(Seat);RefreshPublicGameState();return Seat;
	}

	if (GameplayPhase == EDominoGameplayPhase::WaitingForPlayers)
	{
		if (UsesSeatSelectionLobby())
		{
			if (!ConnectedLobbyControllers.Contains(Controller) && GetLobbyPlayerCount() >= 4) return INDEX_NONE;
			ConnectedLobbyControllers.Add(Controller);
			if (!LobbyHost.IsValid() && Controller->IsLocalController()) LobbyHost = Controller;
			if (auto* State = ResolveDominoPlayerState(Controller))
			{
				State->bLobbyHost = LobbyHost.Get() == Controller;
				if (!ControllerSeats.Contains(Controller))
				{
					State->bLobbyReady = false;
					State->SetSeatPublicState(INDEX_NONE, INDEX_NONE, false, false, 0);
					State->ClearPrivateHand();
				}
			}
			RefreshPublicGameState();
			return ResolveSeatForController(Controller);
		}
		const int32 AssignedSeat = AssignSeatToController(Controller);
		if (AssignedSeat != INDEX_NONE)
		{
			HandlePlayerReconnected(AssignedSeat);
		}
		RefreshPublicGameState();
		return AssignedSeat;
	}

	const ADominoPlayerState* DominoPlayerState = ResolveDominoPlayerState(Controller);
	const int32 PreviousSeat = DominoPlayerState ? DominoPlayerState->SeatIndex : INDEX_NONE;
	if (TryRestoreDisconnectedSeat(Controller, PreviousSeat))
	{
		return PreviousSeat;
	}

	if (ADominoPlayerState* MutablePlayerState = ResolveDominoPlayerState(Controller))
	{
		MutablePlayerState->SetSeatPublicState(
			INDEX_NONE,
			INDEX_NONE,
			false,
			false,
			0);
		MutablePlayerState->ClearPrivateHand();
	}
	RefreshPublicGameState();
	return INDEX_NONE;
}

void ADominoGameMode::HandleControllerLeaving(APlayerController* Controller)
{
	ConnectedLobbyControllers.Remove(Controller);
	if (auto* State = ResolveDominoPlayerState(Controller)) State->bLobbyReady = false;
	const int32 SeatIndex = ResolveSeatForController(Controller);
	if (SeatIndex == INDEX_NONE)
	{
		RefreshPublicGameState();
		return;
	}

	if (GameplayPhase == EDominoGameplayPhase::WaitingForPlayers)
	{
		ControllerSeats.Remove(Controller);
		if (ADominoPlayerState* DominoPlayerState = ResolveDominoPlayerState(Controller))
		{
			DominoPlayerState->SetSeatPublicState(
				INDEX_NONE,
				INDEX_NONE,
				false,
				false,
				0);
			DominoPlayerState->ClearPrivateHand();
		}
	}
	else
	{
		if (const auto* State = ResolveDominoPlayerState(Controller))
			DisconnectedTableProps[SeatIndex] = {State->BackendUserId, State->GetTableProps()};
		HandlePlayerDisconnected(SeatIndex);
		ControllerSeats.Remove(Controller);
	}

	RefreshPublicGameState();
}

int32 ADominoGameMode::AssignSeatToController(APlayerController* Controller)
{
	if (!Controller || GameplayPhase != EDominoGameplayPhase::WaitingForPlayers)
	{
		return INDEX_NONE;
	}

	if (const int32* ExistingSeat = ControllerSeats.Find(Controller))
	{
		return *ExistingSeat;
	}

	ADominoPlayerState* DominoPlayerState = ResolveDominoPlayerState(Controller);
	if (DominoPlayerState)
	{
		// A joining client cannot request a seat by changing its mirrored PlayerState.
		DominoPlayerState->SetSeatPublicState(
			INDEX_NONE,
			INDEX_NONE,
			false,
			false,
			0);
		DominoPlayerState->ClearPrivateHand();
	}

	for (int32 CandidateSeat = 0;
		CandidateSeat < FDominoConnectionRules::PlayerCount;
		++CandidateSeat)
	{
		if (!IsSeatOwnedByConnectedController(CandidateSeat)
			&& !bIntentionalBotSeats[CandidateSeat])
		{
			ControllerSeats.Add(Controller, CandidateSeat);
			if (DominoPlayerState)
			{
				DominoPlayerState->SeatIndex = CandidateSeat;
				SyncPlayerStateFromServerHands(*DominoPlayerState);
			}
			return CandidateSeat;
		}
	}
	if (DominoPlayerState)
	{
		SyncPlayerStateFromServerHands(*DominoPlayerState);
	}
	return INDEX_NONE;
}

int32 ADominoGameMode::ResolveSeatForController(
	const APlayerController* Controller) const
{
	if (!Controller)
	{
		return INDEX_NONE;
	}

	if (const int32* SeatIndex = ControllerSeats.Find(Controller))
	{
		return *SeatIndex;
	}
	return INDEX_NONE;
}

ADominoPlayerState* ADominoGameMode::ResolveDominoPlayerState(
	const APlayerController* Controller) const
{
	return Controller
		? Cast<ADominoPlayerState>(Controller->PlayerState)
		: nullptr;
}

bool ADominoGameMode::IsSeatOwnedByConnectedController(int32 PlayerIndex) const
{
	if (!FDominoConnectionRules::IsValidPlayerIndex(PlayerIndex))
	{
		return false;
	}

	for (const TPair<TWeakObjectPtr<APlayerController>, int32>& Pair : ControllerSeats)
	{
		if (Pair.Value == PlayerIndex && Pair.Key.IsValid())
		{
			return true;
		}
	}
	return false;
}

ADominoGameState* ADominoGameMode::ResolvePublicGameState() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (TestGameStateOverride)
	{
		return TestGameStateOverride;
	}
#endif
	return Cast<ADominoGameState>(GameState);
}

FDominoGameFlowResult ADominoGameMode::MakeFailure(
	EDominoGameFlowFailure Failure,
	EDominoTurnActionFailure TurnFailure) const
{
	FDominoGameFlowResult Result;
	Result.Failure = Failure;
	Result.TurnFailure = TurnFailure;
	return Result;
}

FDominoGameFlowResult ADominoGameMode::MakeSuccess(bool bStateChanged) const
{
	FDominoGameFlowResult Result;
	Result.bStateChanged = bStateChanged;
	return Result;
}

bool ADominoGameMode::IsGameplayInputPhase() const
{
	return GameplayPhase == EDominoGameplayPhase::WaitingForOpeningMove
		|| GameplayPhase == EDominoGameplayPhase::TurnInProgress;
}


void ADominoGameMode::OrchestrateTimers()
{
	if (IsGameplayInputPhase())
	{
		int32 CurrentPlayer = TurnState.GetCurrentPlayerIndex();
		if (ShouldBotActForCurrentTurn(CurrentPlayer))
		{
			ScheduleBotAction();
		}
		else
		{
			StartTurnTimer();
		}
	}
	else if (GameplayPhase != EDominoGameplayPhase::ExtensionVote)
	{
		ClearAllTimers();
	}
}

bool ADominoGameMode::IsSeatBotControlled(int32 PlayerIndex) const
{
	// Keep the existing four-human friend-room disconnect policy. A room the
	// host explicitly started with bots uses the normal intentional/disconnect
	// bot rules, preserving the human's seat for the trusted reconnect flow.
	if (UsesSeatSelectionLobby())
	{
		bool bMixedRoom = false;
		for (bool bBot : bIntentionalBotSeats) bMixedRoom |= bBot;
		if (!bMixedRoom) return false;
	}
	return FDominoConnectionRules::IsValidPlayerIndex(PlayerIndex)
		&& (bIntentionalBotSeats[PlayerIndex]
			|| ConnectionRules.IsBotControlled(PlayerIndex));
}

void ADominoGameMode::StartTurnTimer()
{
	if (!IsGameplayInputPhase()) return;

	ClearAllTimers();

	FDominoTurnTimerResult Decision = GetCurrentTurnTimerDecision();
	ADominoGameState* GS = ResolvePublicGameState();
	if (GS)
	{
		GS->CurrentTimerMode = (Decision.bPassTimerApplies ? EDominoPublicTimerMode::Pass : (Decision.bNormalTimerApplies ? EDominoPublicTimerMode::NormalMove : EDominoPublicTimerMode::None));
		GS->CurrentTimerDurationSeconds = Decision.DurationSeconds;
		GS->ServerTimerEndTime = GetWorld()->GetTimeSeconds() + Decision.DurationSeconds;
	}

	GetWorld()->GetTimerManager().SetTimer(
		TurnTimerHandle,
		this,
		&ADominoGameMode::HandleTurnTimeout,
		Decision.DurationSeconds,
		false);
}

void ADominoGameMode::ClearAllTimers()
{
	GetWorld()->GetTimerManager().ClearTimer(TurnTimerHandle);
	GetWorld()->GetTimerManager().ClearTimer(BotActionTimerHandle);
	GetWorld()->GetTimerManager().ClearTimer(ExtensionVoteTimerHandle);

	if (ADominoGameState* GS = ResolvePublicGameState())
	{
		GS->CurrentTimerMode = EDominoPublicTimerMode::None;
		GS->CurrentTimerDurationSeconds = 0;
		GS->ServerTimerEndTime = 0.0f;
	}
}

void ADominoGameMode::HandleTurnTimeout()
{
	int32 CurrentPlayer = TurnState.GetCurrentPlayerIndex();
	FDominoTurnTimerResult Decision = GetCurrentTurnTimerDecision();

	if ((Decision.bPassTimerApplies ? EDominoPublicTimerMode::Pass : (Decision.bNormalTimerApplies ? EDominoPublicTimerMode::NormalMove : EDominoPublicTimerMode::None)) == EDominoPublicTimerMode::Pass)
	{
		ResolvePassTimeout(CurrentPlayer, true);
	}
	else if ((Decision.bPassTimerApplies ? EDominoPublicTimerMode::Pass : (Decision.bNormalTimerApplies ? EDominoPublicTimerMode::NormalMove : EDominoPublicTimerMode::None)) == EDominoPublicTimerMode::NormalMove)
	{
		ResolveMoveTimeout(CurrentPlayer, true, DealRandomStream);
	}
}

void ADominoGameMode::ScheduleBotAction()
{
	ClearAllTimers();
	const float ThinkDelaySeconds = FMath::FRandRange(0.6f, 1.8f);
	GetWorld()->GetTimerManager().SetTimer(
		BotActionTimerHandle,
		this,
		&ADominoGameMode::ExecuteBotAction,
		ThinkDelaySeconds,
		false);
}

void ADominoGameMode::ExecuteBotAction()
{
	int32 CurrentPlayer = TurnState.GetCurrentPlayerIndex();
	if (!IsGameplayInputPhase() || !ShouldBotActForCurrentTurn(CurrentPlayer))
	{
		return;
	}

	FDominoTurnTimerResult Decision = GetCurrentTurnTimerDecision();
	if ((Decision.bPassTimerApplies ? EDominoPublicTimerMode::Pass : (Decision.bNormalTimerApplies ? EDominoPublicTimerMode::NormalMove : EDominoPublicTimerMode::None)) == EDominoPublicTimerMode::Pass)
	{
		ResolvePassTimeout(CurrentPlayer, true);
	}
	else if ((Decision.bPassTimerApplies ? EDominoPublicTimerMode::Pass : (Decision.bNormalTimerApplies ? EDominoPublicTimerMode::NormalMove : EDominoPublicTimerMode::None)) == EDominoPublicTimerMode::NormalMove)
	{
		// Only explicitly created practice bots receive heuristic decisions.
		// Disconnected human seats keep the existing authoritative timeout policy.
		if (CurrentPlayer >= 0 && CurrentPlayer < UE_ARRAY_COUNT(bIntentionalBotSeats) && bIntentionalBotSeats[CurrentPlayer] &&
			!(Board.IsEmpty() && ActiveHandStart.bMandatoryStartingDouble))
		{
			TArray<FDominoTile> OwnHand;
			if (GetServerHandForSeat(CurrentPlayer, OwnHand))
			{
				FDominoOfflineBotContext Context;
				Context.ActingSeat = CurrentPlayer;
				if (const ADominoGameState* PublicState = ResolvePublicGameState())
				{
					Context.PublicHandCounts = PublicState->PublicSeatHandCounts;
				}
				if (Board.IsEmpty() && ActiveHandStart.bMandatoryStartingDouble
					&& ActiveHandStart.RequiredStartingDouble.IsSet())
				{
					const FDominoTile& Double = ActiveHandStart.RequiredStartingDouble.GetValue();
					Context.RequiredOpeningDoubleId = FMath::Min(Double.Left, Double.Right) * 7 + FMath::Max(Double.Left, Double.Right);
				}
				Context.PublicPassedPipMasks.Append(PassedPipMasks, UE_ARRAY_COUNT(PassedPipMasks));
				// The seat opposite a human is that player's partner.
				const bool bHumanPartner = !bIntentionalBotSeats[(CurrentPlayer + 2) % FDominoConnectionRules::PlayerCount];
				const FDominoOfflineBotChoice Choice = FDominoOfflineBotRules::ChooseMove(
					Board, OwnHand, Context, bHumanPartner ? PartnerBotProfile : OpponentBotProfile, DealRandomStream);
				if (!Choice.bHasMove)
				{
					ResolvePassTimeout(CurrentPlayer, true);
					return;
				}
				const FDominoGameFlowResult BotMove = TryPlayTile(CurrentPlayer, Choice.HandTileIndex, Choice.Side);
				if (BotMove.IsSuccess()) return;
				// The authoritative tie-carry gate can reject a locally legal
				// candidate; the timeout resolver then selects an allowed move.
			}
		}
		ResolveMoveTimeout(CurrentPlayer, true, DealRandomStream);
	}
}

void ADominoGameMode::HandleVoteTimeoutTimer()
{
	ResolveExtensionVoteTimeout();
}

void ADominoGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorld()->GetTimerManager().ClearTimer(HandPresentationTimer);
	ClearAllTimers();
	Super::EndPlay(Reason);
}

FDominoGameFlowResult ADominoGameMode::ContinueAfterHandPresentation(EHandContinuation Continuation)
{
	PendingHandContinuation = Continuation;
	if (UsesHandEndPanelFlow())
	{
		if (auto* Public = ResolvePublicGameState(); Public && Public->LastHandResult.Summary.bValid)
		{
			ClearAllTimers();
			auto& Result = Public->LastHandResult;
			Result.bAwaitingContinue = true;
			Result.ReviewDeadline = GetWorld()->GetTimeSeconds() + 30.f;
			RefreshPublicGameState();
			Public->ForceNetUpdate();
			GetWorld()->GetTimerManager().SetTimer(HandPresentationTimer, this, &ADominoGameMode::BeginHandTransition, 30.f, false);
			MaybeFinishHandReview();
			return MakeSuccess();
		}
	}
	if (!GetWorld()->GetMapName().Contains(TEXT("CafeGameplay_V2")))
	{
		if (Continuation == EHandContinuation::NextSet) return StartPreparedNextSet();
		if (Continuation == EHandContinuation::ExtensionVote) return BeginExtensionVote();
		return StartHand();
	}
	ClearAllTimers();
	RefreshPublicGameState();
	const auto* Public = ResolvePublicGameState();
	const float Started = Public ? Public->LastHandResult.PresentationStartTime : GetWorld()->GetTimeSeconds();
	const float Remaining = FMath::Max(.01f, Started + DominoPresentationTiming::Transition + .08f - GetWorld()->GetTimeSeconds());
	GetWorld()->GetTimerManager().SetTimer(HandPresentationTimer,this,&ADominoGameMode::FinishHandPresentation,Remaining,false);
	UE_LOG(LogTemp,Display,TEXT("V2_HAND_HOLD Serial=%d FinalTiles=%d DealAfter=%.2f"),Public?Public->LastHandResult.Serial:0,Board.GetPlayedTileCount(),Remaining);
	return MakeSuccess();
}

void ADominoGameMode::FinishHandPresentation()
{
	if (!HasAuthority() || (GameplayPhase != EDominoGameplayPhase::ResolvingHand && GameplayPhase != EDominoGameplayPhase::SetComplete
		&& !(GameplayPhase == EDominoGameplayPhase::MatchComplete && PendingHandContinuation == EHandContinuation::MatchComplete))) return;
	if (auto* Public = ResolvePublicGameState(); Public && Public->LastHandResult.bAwaitingContinue) return;
	if (PendingHandContinuation == EHandContinuation::MatchComplete)
	{
		OnAuthoritativeMatchCompleted.Broadcast(this, MatchState);
		return;
	}
	FDominoGameFlowResult Result;
	if (PendingHandContinuation == EHandContinuation::NextSet) Result = StartPreparedNextSet();
	else if (PendingHandContinuation == EHandContinuation::ExtensionVote) Result = BeginExtensionVote();
	else Result = StartHand();
	UE_LOG(LogTemp,Display,TEXT("V2_HAND_CONTINUE Success=%d Phase=%d Tiles=%d"),Result.IsSuccess(),static_cast<int32>(GameplayPhase),Board.GetPlayedTileCount());
}

bool ADominoGameMode::UsesHandEndPanelFlow() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bHandEndPanelTestOverride) return true;
#endif
	return GetWorld() && (GetWorld()->WorldType == EWorldType::Game || GetWorld()->WorldType == EWorldType::PIE);
}

FDominoGameFlowResult ADominoGameMode::TryContinueHandForController(APlayerController* Controller, int32 Serial)
{
	if (!HasAuthority()) return MakeFailure(EDominoGameFlowFailure::NotAuthority);
	auto* Public = ResolvePublicGameState();
	if (!Public || !Public->LastHandResult.bAwaitingContinue || Public->LastHandResult.Serial != Serial)
		return MakeFailure(EDominoGameFlowFailure::InvalidPhase);
	const int32 Seat = ResolveSeatForController(Controller);
	if (!FDominoConnectionRules::IsValidPlayerIndex(Seat) || !IsSeatOwnedByConnectedController(Seat))
		return MakeFailure(EDominoGameFlowFailure::InvalidPlayerIndex);
	const bool bChanged = !Public->LastHandResult.ContinuedSeats.Contains(Seat);
	Public->LastHandResult.ContinuedSeats.AddUnique(Seat);
	Public->ForceNetUpdate();
	MaybeFinishHandReview();
	return MakeSuccess(bChanged);
}

void ADominoGameMode::MaybeFinishHandReview()
{
	auto* Public = ResolvePublicGameState();
	if (!HasAuthority() || !Public || !Public->LastHandResult.bAwaitingContinue) return;
	for (const auto& Pair : ControllerSeats)
		if (Pair.Key.IsValid() && !Public->LastHandResult.ContinuedSeats.Contains(Pair.Value))
		{
			GetWorld()->GetTimerManager().SetTimer(HandPresentationTimer, this, &ADominoGameMode::BeginHandTransition,
				FMath::Max(.01f, Public->LastHandResult.ReviewDeadline - GetWorld()->GetTimeSeconds()), false);
			return;
		}
	const float Remaining = Public->LastHandResult.PresentationStartTime + DominoPresentationTiming::ResultHold - GetWorld()->GetTimeSeconds();
	if (Remaining > 0.f)
		GetWorld()->GetTimerManager().SetTimer(HandPresentationTimer, this, &ADominoGameMode::MaybeFinishHandReview, Remaining, false);
	else BeginHandTransition();
}

void ADominoGameMode::BeginHandTransition()
{
	auto* Public = ResolvePublicGameState();
	if (!HasAuthority() || !Public || !Public->LastHandResult.bAwaitingContinue) return;
	Public->LastHandResult.bAwaitingContinue = false;
	// Start the existing result/shuffle clock only once the review gate is released.
	Public->LastHandResult.PresentationStartTime = GetWorld()->GetTimeSeconds();
	Public->ForceNetUpdate();
	GetWorld()->GetTimerManager().ClearTimer(HandPresentationTimer);
	if (PendingHandContinuation == EHandContinuation::MatchComplete) { FinishHandPresentation(); return; }
	GetWorld()->GetTimerManager().SetTimer(HandPresentationTimer, this, &ADominoGameMode::FinishHandPresentation,
		DominoPresentationTiming::Transition + .08f, false);
}
