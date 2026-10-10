// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "DominoHandEndSummary.h"
#include "DominoGameState.generated.h"

UENUM(BlueprintType)
enum class EDominoGameplayPhase : uint8
{
	WaitingForPlayers = 0,
	PreparingSet,
	Dealing,
	WaitingForOpeningMove,
	TurnInProgress,
	ResolvingHand,
	SetComplete,
	ExtensionVote,
	MatchComplete,
};

UENUM(BlueprintType)
enum class EDominoPublicTimerMode : uint8
{
	None = 0,
	NormalMove,
	Pass,
};

USTRUCT(BlueprintType)
struct FDominoPublicBoardTile
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Domino")
	int32 LeftPip = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Domino")
	int32 RightPip = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Domino")
	int32 OrientedLeft = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Domino")
	int32 OrientedRight = INDEX_NONE;

	/** Chronological index within this hand; zero identifies the opening tile. */
	UPROPERTY(BlueprintReadOnly, Category = "Domino")
	int32 PlacementSequence = INDEX_NONE;

	/** -1 opening, 0 left, 1 right. Written only by the authoritative board. */
	UPROPERTY(BlueprintReadOnly, Category = "Domino")
	int32 PlacementSide = INDEX_NONE;

	bool operator==(const FDominoPublicBoardTile& Other) const
	{
		return LeftPip == Other.LeftPip && RightPip == Other.RightPip &&
			OrientedLeft == Other.OrientedLeft && OrientedRight == Other.OrientedRight &&
			PlacementSequence == Other.PlacementSequence && PlacementSide == Other.PlacementSide;
	}
};

/** Completed-hand projection. Revealed tiles belong only to the resolved hand. */
USTRUCT(BlueprintType)
struct FDominoPublicHandResult
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) int32 Serial = 0;
	UPROPERTY(BlueprintReadOnly) int32 WinningTeam = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly) int32 Points = 0;
	/** Shared server clock; clients catch up to the result/shuffle transition. */
	UPROPERTY(BlueprintReadOnly) float PresentationStartTime = 0.f;
	UPROPERTY(BlueprintReadOnly) TArray<FDominoPublicBoardTile> FinalBoard;
	UPROPERTY(BlueprintReadOnly) TArray<int32> RemainingCounts;
	UPROPERTY(BlueprintReadOnly) FDominoHandEndSummary Summary;
	UPROPERTY(BlueprintReadOnly) bool bAwaitingContinue = false;
	UPROPERTY(BlueprintReadOnly) float ReviewDeadline = 0.f;
	UPROPERTY(BlueprintReadOnly) TArray<int32> ContinuedSeats;
};

/** Replicated public projection of the server-authoritative domino flow. */
UCLASS()
class DOMINONLINE_API ADominoGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ADominoGameState();
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Domino|Presentation")
	FDominoPublicHandResult LastHandResult;

	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Board")
	TArray<FDominoPublicBoardTile> PublicPlayedTiles;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Flow")
	EDominoGameplayPhase GameplayPhase = EDominoGameplayPhase::WaitingForPlayers;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Flow")
	int32 CurrentPlayerIndex = INDEX_NONE;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Board")
	int32 LeftOpenPip = INDEX_NONE;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Board")
	int32 RightOpenPip = INDEX_NONE;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Board")
	int32 PlayedTileCount = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Score")
	int32 TeamASetScore = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Score")
	int32 TeamBSetScore = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Score")
	int32 TeamAMatchWins = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Score")
	int32 TeamBMatchWins = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Score")
	int32 MatchTarget = 0;

	/** Pip N for the public required [N|N] opening tile, or INDEX_NONE. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Flow")
	int32 RequiredStartingDoublePip = INDEX_NONE;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Flow")
	bool bHandActive = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Flow")
	bool bSetComplete = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Flow")
	bool bMatchComplete = false;

	/** Team A = 0, Team B = 1, and INDEX_NONE when no winner exists. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Score")
	int32 WinningTeamIndex = INDEX_NONE;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Vote")
	bool bExtensionVoteActive = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Vote")
	int32 ProposedMatchTarget = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Connection")
	bool bCurrentPlayerBotControlled = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Seat")
	TArray<int32> PublicSeatHandCounts;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Seat")
	TArray<bool> PublicSeatConnected;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Seat")
	TArray<bool> PublicSeatBotControlled;

	/** Number of currently connected controllers holding valid gameplay seats. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Lobby")
	int32 LobbyPlayerCount = 0;

	/** Four public occupancy flags. Active-match seats remain occupied while a bot substitutes. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Lobby")
	TArray<bool> PublicSeatOccupied;

	/** Stable public mapping: seats 0/2 are Team A, seats 1/3 are Team B. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Lobby")
	TArray<int32> PublicSeatTeamIndices;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Lobby")
	bool bCanStartMatch = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Lobby")
	bool bCanStartVsComputer = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Timer")
	EDominoPublicTimerMode CurrentTimerMode = EDominoPublicTimerMode::None;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Timer")
	int32 CurrentTimerDurationSeconds = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Timer")
	float ServerTimerEndTime = 0.0f;
};
