// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoConnectionRules.h"

FDominoConnectionResult FDominoConnectionRules::DisconnectPlayer(int32 PlayerIndex)
{
	FDominoConnectionResult Result;
	if (!IsValidPlayerIndex(PlayerIndex))
	{
		Result.Failure = EDominoConnectionFailure::InvalidPlayerIndex;
		return Result;
	}

	Result.bStateChanged = !bDisconnectedPlayers[PlayerIndex];
	bDisconnectedPlayers[PlayerIndex] = true;
	return Result;
}

FDominoConnectionResult FDominoConnectionRules::ReconnectPlayer(int32 PlayerIndex)
{
	FDominoConnectionResult Result;
	if (!IsValidPlayerIndex(PlayerIndex))
	{
		Result.Failure = EDominoConnectionFailure::InvalidPlayerIndex;
		return Result;
	}

	Result.bStateChanged = bDisconnectedPlayers[PlayerIndex];
	bDisconnectedPlayers[PlayerIndex] = false;
	return Result;
}

bool FDominoConnectionRules::IsDisconnected(int32 PlayerIndex) const
{
	return IsValidPlayerIndex(PlayerIndex) && bDisconnectedPlayers[PlayerIndex];
}

bool FDominoConnectionRules::IsBotControlled(int32 PlayerIndex) const
{
	return IsDisconnected(PlayerIndex);
}

bool FDominoConnectionRules::ShouldBotAct(
	int32 PlayerIndex,
	int32 CurrentTurnPlayer) const
{
	return IsValidPlayerIndex(PlayerIndex)
		&& IsValidPlayerIndex(CurrentTurnPlayer)
		&& PlayerIndex == CurrentTurnPlayer
		&& bDisconnectedPlayers[PlayerIndex];
}

bool FDominoConnectionRules::IsValidPlayerIndex(int32 PlayerIndex)
{
	return PlayerIndex >= 0 && PlayerIndex < PlayerCount;
}
