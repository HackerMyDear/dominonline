// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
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

/** Replicated public projection of the server-authoritative domino flow. */
UCLASS()
class DOMINONLINE_API ADominoGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ADominoGameState();

	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps) const override;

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

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Timer")
	EDominoPublicTimerMode CurrentTimerMode = EDominoPublicTimerMode::None;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Timer")
	int32 CurrentTimerDurationSeconds = 0;
};
