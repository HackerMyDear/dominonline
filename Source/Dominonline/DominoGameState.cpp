// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoGameState.h"

#include "DominoConnectionRules.h"
#include "Net/UnrealNetwork.h"

ADominoGameState::ADominoGameState()
{
	bReplicates = true;
	PublicSeatHandCounts.Init(0, FDominoConnectionRules::PlayerCount);
	PublicSeatConnected.Init(false, FDominoConnectionRules::PlayerCount);
	PublicSeatBotControlled.Init(false, FDominoConnectionRules::PlayerCount);
}

void ADominoGameState::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ADominoGameState, GameplayPhase);
	DOREPLIFETIME(ADominoGameState, CurrentPlayerIndex);
	DOREPLIFETIME(ADominoGameState, LeftOpenPip);
	DOREPLIFETIME(ADominoGameState, RightOpenPip);
	DOREPLIFETIME(ADominoGameState, PlayedTileCount);
	DOREPLIFETIME(ADominoGameState, TeamASetScore);
	DOREPLIFETIME(ADominoGameState, TeamBSetScore);
	DOREPLIFETIME(ADominoGameState, TeamAMatchWins);
	DOREPLIFETIME(ADominoGameState, TeamBMatchWins);
	DOREPLIFETIME(ADominoGameState, MatchTarget);
	DOREPLIFETIME(ADominoGameState, RequiredStartingDoublePip);
	DOREPLIFETIME(ADominoGameState, bHandActive);
	DOREPLIFETIME(ADominoGameState, bSetComplete);
	DOREPLIFETIME(ADominoGameState, bMatchComplete);
	DOREPLIFETIME(ADominoGameState, WinningTeamIndex);
	DOREPLIFETIME(ADominoGameState, bExtensionVoteActive);
	DOREPLIFETIME(ADominoGameState, ProposedMatchTarget);
	DOREPLIFETIME(ADominoGameState, bCurrentPlayerBotControlled);
	DOREPLIFETIME(ADominoGameState, PublicSeatHandCounts);
	DOREPLIFETIME(ADominoGameState, PublicSeatConnected);
	DOREPLIFETIME(ADominoGameState, PublicSeatBotControlled);
	DOREPLIFETIME(ADominoGameState, CurrentTimerMode);
	DOREPLIFETIME(ADominoGameState, CurrentTimerDurationSeconds);
}
