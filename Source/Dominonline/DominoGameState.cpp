// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoGameState.h"

#include "DominoConnectionRules.h"
#include "DominoPlayerState.h"
#include "DominonlineSocialSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Dom/JsonObject.h"
#include "DominoGameMode.h"
#include "DominonlineMatchServerRuntime.h"
#include "DominonlineMatchSessionTypes.h"
#include "DominonlineSocialTypes.h"
#include "Misc/CommandLine.h"
#include "Net/UnrealNetwork.h"

ADominoGameState::ADominoGameState()
{
	bReplicates = true;
	PublicSeatHandCounts.Init(0, FDominoConnectionRules::PlayerCount);
	PublicSeatConnected.Init(false, FDominoConnectionRules::PlayerCount);
	PublicSeatBotControlled.Init(false, FDominoConnectionRules::PlayerCount);
	PublicSeatOccupied.Init(false, FDominoConnectionRules::PlayerCount);
	PublicSeatTeamIndices.SetNum(FDominoConnectionRules::PlayerCount);
	SocialSeatUsers.Init(FString(), 4); GiftedDrinkKeys.Init(FString(), 4);
	for (int32 SeatIndex = 0; SeatIndex < FDominoConnectionRules::PlayerCount; ++SeatIndex)
	{
		PublicSeatTeamIndices[SeatIndex] = SeatIndex % 2;
	}
}

bool ADominoGameState::TryPublishQuickReaction(ADominoPlayerState* Sender, int32 ExpectedSeat, uint8 Id)
{
	if (!HasAuthority() || !Sender || !PlayerArray.Contains(Sender) || !Sender->HasValidSeat() ||
		Sender->SeatIndex != ExpectedSeat || !Sender->bSeatConnected || Sender->bBotControlled ||
		!DominoQuickReaction::IsValidId(Id) || bMatchComplete || !GetWorld() ||
		!SocialReactionLimit.TryAccept(ExpectedSeat, GetWorld()->GetRealTimeSeconds())) return false;
	MulticastQuickReaction(ExpectedSeat, Id);
	return true;
}

void ADominoGameState::MulticastQuickReaction_Implementation(int32 Seat, uint8 Id)
{
	if (auto* GI = GetGameInstance())
		if (auto* Social = GI->GetSubsystem<UDominonlineSocialSubsystem>()) Social->ReceiveReaction(Seat, Id);
}

void ADominoGameState::RefreshSocialRoster()
{
	if (!HasAuthority()) return;
	SocialSeatUsers.Init(FString(), 4);
	const auto* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ADominoGameMode>() : nullptr;
	const auto* Runtime = Mode ? Mode->GetMatchServerRuntime() : nullptr;
	FDomServerStartup Startup;
	if (!Runtime || !Runtime->IsManaged() || !Runtime->IsReady() || !DomSessionProtocol::Startup(FCommandLine::Get(), Startup)) return;
	SocialMatchId = Startup.SessionId;
	for (const auto& Player : PlayerArray)
		if (auto* PS = Cast<ADominoPlayerState>(Player); PS && PS->HasValidSeat() && PS->bSeatConnected && !PS->bBotControlled && DominonlineSocialProtocol::ValidId(PS->BackendUserId))
			SocialSeatUsers[PS->SeatIndex] = PS->BackendUserId;
}

bool ADominoGameState::TryPublishTableGift(ADominoPlayerState* Sender, int32 ToSeat, const FString& Item, const FString& Receipt)
{
	if (!HasAuthority() || !Sender || !PlayerArray.Contains(Sender) || !Sender->HasValidSeat() || !Sender->bSeatConnected || Sender->bBotControlled ||
		ToSeat < 0 || ToSeat > 3 || Sender->SeatIndex == ToSeat || !DominonlineSocialProtocol::GiftCost(Item) || !DominonlineSocialProtocol::ValidId(Receipt) ||
		bMatchComplete || SocialMatchId.IsEmpty() ||
		!SocialSeatUsers.IsValidIndex(Sender->SeatIndex) || SocialSeatUsers[Sender->SeatIndex] != Sender->BackendUserId) return false;
	if (const auto* Prior = SocialGiftReceipts.Find(Receipt))
	{
		if (Prior->From != Sender->SeatIndex || Prior->To != ToSeat || Prior->Item != Item) return false;
		MulticastTableGift(Prior->From, Prior->To, Prior->Item, Receipt); return true;
	}
	if (!SocialSeatUsers.IsValidIndex(ToSeat) || SocialSeatUsers[ToSeat].IsEmpty()) return false;
	if (SocialGiftReceipts.Num() >= 256) return false;
	SocialGiftReceipts.Add(Receipt, {Sender->SeatIndex, ToSeat, Item}); GiftedDrinkKeys.SetNum(4); GiftedDrinkKeys[ToSeat] = Item; ForceNetUpdate();
	// Cosmetic V1: membership/shape checked; payment verification lives in Supabase.
	MulticastTableGift(Sender->SeatIndex, ToSeat, Item, Receipt);
	return true;
}

void ADominoGameState::MulticastTableGift_Implementation(int32 From, int32 To, const FString& Item, const FString& Receipt)
{
	if (auto* GI = GetGameInstance())
		if (auto* Social = GI->GetSubsystem<UDominonlineSocialSubsystem>()) Social->ReceiveTableGift(From, To, Item, Receipt);
}

void ADominoGameState::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADominoGameState, ReconnectRoomId);
	DOREPLIFETIME(ADominoGameState, AuthoritativeMatchId);
	DOREPLIFETIME(ADominoGameState, AuthoritativeRevision);
	DOREPLIFETIME(ADominoGameState, SocialSeatUsers);
	DOREPLIFETIME(ADominoGameState, GiftedDrinkKeys);
	DOREPLIFETIME(ADominoGameState, SocialMatchId);

	DOREPLIFETIME(ADominoGameState, PublicPlayedTiles);
	DOREPLIFETIME(ADominoGameState, LastHandResult);
	DOREPLIFETIME(ADominoGameState, Initial13);
	DOREPLIFETIME(ADominoGameState, GameplayPhase);
	DOREPLIFETIME(ADominoGameState, CurrentPlayerIndex);
	DOREPLIFETIME(ADominoGameState, LeftOpenPip);
	DOREPLIFETIME(ADominoGameState, RightOpenPip);
	DOREPLIFETIME(ADominoGameState, PlayedTileCount);
	DOREPLIFETIME(ADominoGameState, ConfirmedPassSerial);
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
	DOREPLIFETIME(ADominoGameState, bSeatSelectionLobby);
	DOREPLIFETIME(ADominoGameState, LobbySeatNames);
	DOREPLIFETIME(ADominoGameState, LobbySeatReady);
	DOREPLIFETIME(ADominoGameState, PublicSeatOccupied);
	DOREPLIFETIME(ADominoGameState, PublicSeatTeamIndices);
	DOREPLIFETIME(ADominoGameState, bCanStartMatch);
	DOREPLIFETIME(ADominoGameState, bCanStartVsComputer);
	DOREPLIFETIME(ADominoGameState, CurrentTimerMode);
	DOREPLIFETIME(ADominoGameState, CurrentTimerDurationSeconds);
	DOREPLIFETIME(ADominoGameState, ServerTimerEndTime);
}
