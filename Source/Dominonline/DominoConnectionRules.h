// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** Why a player connection-state mutation was rejected. */
enum class EDominoConnectionFailure : uint8
{
	None = 0,
	InvalidPlayerIndex,
};

/** Result of a disconnect or reconnect operation. */
struct DOMINONLINE_API FDominoConnectionResult
{
	EDominoConnectionFailure Failure = EDominoConnectionFailure::None;
	bool bStateChanged = false;

	bool IsSuccess() const
	{
		return Failure == EDominoConnectionFailure::None;
	}
};

/**
 * Pure-domain connection and temporary bot-control state for exactly four seats.
 *
 * A disconnected seat is always bot-controlled. Reconnecting immediately clears
 * bot control, including when that seat currently owns the turn. Repeated valid
 * disconnect/reconnect operations are successful and idempotent.
 */
struct DOMINONLINE_API FDominoConnectionRules
{
	static constexpr int32 PlayerCount = 4;

	FDominoConnectionResult DisconnectPlayer(int32 PlayerIndex);
	FDominoConnectionResult ReconnectPlayer(int32 PlayerIndex);

	bool IsDisconnected(int32 PlayerIndex) const;
	bool IsBotControlled(int32 PlayerIndex) const;
	bool ShouldBotAct(int32 PlayerIndex, int32 CurrentTurnPlayer) const;

	static bool IsValidPlayerIndex(int32 PlayerIndex);

private:
	bool bDisconnectedPlayers[PlayerCount] = {};
};
