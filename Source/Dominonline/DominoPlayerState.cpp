// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPlayerState.h"

#include "DominoConnectionRules.h"
#include "Net/UnrealNetwork.h"

ADominoPlayerState::ADominoPlayerState()
{
	bReplicates = true;
}

void ADominoPlayerState::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ADominoPlayerState, OwnerRevision, COND_OwnerOnly);

	DOREPLIFETIME(ADominoPlayerState, SeatIndex);
	DOREPLIFETIME(ADominoPlayerState, bLobbyReady);
	DOREPLIFETIME(ADominoPlayerState, bLobbyHost);
	DOREPLIFETIME(ADominoPlayerState, DominoTeamIndex);
	DOREPLIFETIME(ADominoPlayerState, bSeatConnected);
	DOREPLIFETIME(ADominoPlayerState, bBotControlled);
	DOREPLIFETIME(ADominoPlayerState, PublicHandCount);
	DOREPLIFETIME_CONDITION(
		ADominoPlayerState,
		PrivateHand,
		ADominoPlayerState::PrivateHandReplicationCondition);
}

void ADominoPlayerState::OnRep_PrivateHand()
{
}

void ADominoPlayerState::SetSeatPublicState(
	int32 InSeatIndex,
	int32 InTeamIndex,
	bool bInSeatConnected,
	bool bInBotControlled,
	int32 InPublicHandCount)
{
	SeatIndex = InSeatIndex;
	DominoTeamIndex = InTeamIndex;
	bSeatConnected = bInSeatConnected;
	bBotControlled = bInBotControlled;
	PublicHandCount = InPublicHandCount;
	ForceNetUpdate();
}

void ADominoPlayerState::SetPrivateHand(const TArray<FDominoTile>& InPrivateHand)
{
	PrivateHand = InPrivateHand;
	ForceNetUpdate();
}

void ADominoPlayerState::ClearPrivateHand()
{
	PrivateHand.Reset();
	ForceNetUpdate();
}

bool ADominoPlayerState::HasValidSeat() const
{
	return FDominoConnectionRules::IsValidPlayerIndex(SeatIndex);
}
