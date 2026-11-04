// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPlayerState.h"

#include "DominoConnectionRules.h"
#include "DominoGameState.h"
#include "DominoGameMode.h"
#include "Engine/World.h"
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
	DOREPLIFETIME(ADominoPlayerState, TableProps);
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

void ADominoPlayerState::ServerSendQuickReaction_Implementation(int32 ExpectedSeat, uint8 Id)
{
	if (auto* State = GetWorld()->GetGameState<ADominoGameState>()) State->TryPublishQuickReaction(this, ExpectedSeat, Id);
}

void ADominoPlayerState::ServerSendTableGift_Implementation(int32 ToSeat, const FString& Item, const FString& Receipt)
{
	if (auto* State = GetWorld()->GetGameState<ADominoGameState>()) State->TryPublishTableGift(this, ToSeat, Item, Receipt);
}
void ADominoPlayerState::ServerFillLobbyBots_Implementation()
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<ADominoGameMode>()) Mode->TryStartLobbyWithBots(Cast<APlayerController>(GetOwner()));
}

void ADominoPlayerState::SubmitLocalTableProps(const FDominoTablePropLoadout& Loadout)
{
	if (!HasValidSeat() || !bSeatConnected || bBotControlled)
	{
		LastTablePropsSeat = INDEX_NONE;
		return;
	}
	if (LastTablePropsSeat == SeatIndex && LastSubmittedTableProps == Loadout) return;
	LastTablePropsSeat = SeatIndex;
	LastSubmittedTableProps = Loadout;
	ServerSetTableProps(SeatIndex, Loadout.Drink, Loadout.Snack, Loadout.Hookah);
}

void ADominoPlayerState::ServerSetTableProps_Implementation(
	int32 ExpectedSeat, const FString& Drink, const FString& Snack, const FString& Hookah)
{
	TrySetClientTableProps(ExpectedSeat, {Drink, Snack, Hookah});
}

bool ADominoPlayerState::TrySetClientTableProps(int32 ExpectedSeat, const FDominoTablePropLoadout& Loadout)
{
	// Only the connected human in the seat the client believes it holds may change it.
	if (!HasValidSeat() || SeatIndex != ExpectedSeat || !bSeatConnected || bBotControlled) return false;
	SetTableProps(Loadout);
	return true;
}

void ADominoPlayerState::SetTableProps(const FDominoTablePropLoadout& Loadout)
{
	if (!HasAuthority()) return;
	const FDominoTablePropLoadout Clean = SanitizeDominoTableProps(Loadout);
	if (GetTableProps() == Clean) return;
	TableProps.Drink = Clean.Drink;
	TableProps.Snack = Clean.Snack;
	TableProps.Hookah = Clean.Hookah;
	ForceNetUpdate();
}
