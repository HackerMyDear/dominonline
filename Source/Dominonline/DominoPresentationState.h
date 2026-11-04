#pragma once
#include "CoreMinimal.h"
#include "DominoGameState.h"
#include "DominoTableProps.h"
#include "DominoTile.h"

class ADominoPlayerState;
struct FDominoRemoteMatchView;

/** Immutable-by-consumer presentation values. Neither variant is a gameplay authority.
 * UDP copies replicated actors; online copies the authenticated Worker projection.
 * This deliberately is not an Actor and cannot replicate or call GameMode rules. */
struct DOMINONLINE_API FDominoPresentationState
{
	FString ReconnectRoomId;
	FString AuthoritativeMatchId;
	int64 AuthoritativeRevision = 0;
	FDominoPublicHandResult LastHandResult;
	FDominoInitial13PublicState Initial13;
	TArray<FDominoPublicBoardTile> PublicPlayedTiles;
	EDominoGameplayPhase GameplayPhase = EDominoGameplayPhase::WaitingForPlayers;
	int32 CurrentPlayerIndex = INDEX_NONE;
	int32 LeftOpenPip = INDEX_NONE;
	int32 RightOpenPip = INDEX_NONE;
	int32 PlayedTileCount = 0;
	int32 ConfirmedPassSerial = 0;
	int32 TeamASetScore = 0;
	int32 TeamBSetScore = 0;
	int32 TeamAMatchWins = 0;
	int32 TeamBMatchWins = 0;
	int32 MatchTarget = 0;
	int32 RequiredStartingDoublePip = INDEX_NONE;
	bool bHandActive = false;
	bool bSetComplete = false;
	bool bMatchComplete = false;
	int32 WinningTeamIndex = INDEX_NONE;
	bool bExtensionVoteActive = false;
	int32 ProposedMatchTarget = 0;
	bool bCurrentPlayerBotControlled = false;
	TArray<int32> PublicSeatHandCounts;
	TArray<bool> PublicSeatConnected;
	TArray<bool> PublicSeatBotControlled;
	FDominoTablePropLoadout PublicSeatTableProps[4];
	FString GiftedDrinkKey[4];
	FString SocialSeatUserIds[4];
	FString SocialMatchId;
	bool bTableGiftsAvailable = false;
	void ApplySocial(const class UGameInstance* GameInstance);
	int32 LobbyPlayerCount = 0;
	bool bSeatSelectionLobby = false;
	TArray<FString> LobbySeatNames;
	TArray<bool> LobbySeatReady;
	TArray<bool> PublicSeatOccupied;
	TArray<int32> PublicSeatTeamIndices;
	bool bCanStartMatch = false;
	bool bCanStartVsComputer = false;
	EDominoPublicTimerMode CurrentTimerMode = EDominoPublicTimerMode::None;
	int32 CurrentTimerDurationSeconds = 0;
	float ServerTimerEndTime = 0.0f;

    double ClockSeconds = 0;
    double SampleSeconds = 0;
    bool bCloudflare = false;
    bool bInputSynchronized = true;
    float GetServerWorldTimeSeconds() const { return float(ClockSeconds + FPlatformTime::Seconds() - SampleSeconds); }
    void FromUdp(const ADominoGameState& State);
    void FromWorker(const FDominoRemoteMatchView& View, bool bCanInput);
};

struct DOMINONLINE_API FDominoPresentationPlayer
{
    int32 SeatIndex = INDEX_NONE;
    int32 DominoTeamIndex = INDEX_NONE;
    bool bLobbyReady = false;
    bool bLobbyHost = false;
    bool bSeatConnected = false;
    bool bBotControlled = false;
    int32 PublicHandCount = 0;
    TArray<FDominoTile> PrivateHand;
    bool HasValidSeat() const { return SeatIndex >= 0 && SeatIndex < 4; }
    void FromUdp(const ADominoPlayerState& State);
    void FromWorker(const FDominoRemoteMatchView& View);
};
