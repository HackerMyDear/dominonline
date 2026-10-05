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
	PublicSeatOccupied.Init(false, FDominoConnectionRules::PlayerCount);
	PublicSeatTeamIndices.SetNum(FDominoConnectionRules::PlayerCount);
	for (int32 SeatIndex = 0; SeatIndex < FDominoConnectionRules::PlayerCount; ++SeatIndex)
	{
		PublicSeatTeamIndices[SeatIndex] = SeatIndex % 2;
	}
}

void ADominoGameState::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ADominoGameState, PublicPlayedTiles);
	DOREPLIFETIME(ADominoGameState, LastHandResult);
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
	DOREPLIFETIME(ADominoGameState, LobbyPlayerCount);
	DOREPLIFETIME(ADominoGameState, PublicSeatOccupied);
	DOREPLIFETIME(ADominoGameState, PublicSeatTeamIndices);
	DOREPLIFETIME(ADominoGameState, bCanStartMatch);
	DOREPLIFETIME(ADominoGameState, bCanStartVsComputer);
	DOREPLIFETIME(ADominoGameState, CurrentTimerMode);
	DOREPLIFETIME(ADominoGameState, CurrentTimerDurationSeconds);
	DOREPLIFETIME(ADominoGameState, ServerTimerEndTime);
}
