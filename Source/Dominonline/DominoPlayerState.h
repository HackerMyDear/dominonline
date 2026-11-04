// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoTile.h"
#include "DominoReconnect.h"
#include "DominoSeatCosmetics.h"
#include "GameFramework/PlayerState.h"
#include "UObject/CoreNetTypes.h"
#include "DominoPlayerState.generated.h"

/** Per-seat replicated state. Exact hand contents are owner-only. */
UCLASS()
class DOMINONLINE_API ADominoPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	UPROPERTY(Replicated) FDominoOwnerRevision OwnerRevision;
	FString BackendUserId; // Server-only; assigned after verified PreLogin, never client-selected.
	static constexpr ELifetimeCondition PrivateHandReplicationCondition = COND_OwnerOnly;

	ADominoPlayerState();

	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_PrivateHand();

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Seat")
	int32 SeatIndex = INDEX_NONE;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Domino|Lobby") bool bLobbyReady = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category="Domino|Lobby") bool bLobbyHost = false;

	/** Team A = 0, Team B = 1, INDEX_NONE while unseated. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Seat")
	int32 DominoTeamIndex = INDEX_NONE;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Seat")
	bool bSeatConnected = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Seat")
	bool bBotControlled = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Domino|Hand")
	int32 PublicHandCount = 0;

	UPROPERTY(ReplicatedUsing = OnRep_PrivateHand, BlueprintReadOnly, Category = "Domino|Hand")
	TArray<FDominoTile> PrivateHand;

	void SetSeatPublicState(
		int32 InSeatIndex,
		int32 InTeamIndex,
		bool bInSeatConnected,
		bool bInBotControlled,
		int32 InPublicHandCount);
	void SetPrivateHand(const TArray<FDominoTile>& InPrivateHand);
	void ClearPrivateHand();

	bool HasValidSeat() const;

	FDominoTablePropLoadout GetTableProps() const { return TableProps.ToLoadout(); }
	void SetTableProps(const FDominoTablePropLoadout& Loadout);
	/** Server-side body of ServerSetTableProps; callable directly where RPCs do not dispatch (tests). */
	bool TrySetClientTableProps(int32 ExpectedSeat, const FDominoTablePropLoadout& Loadout);
	void SubmitLocalTableProps(const FDominoTablePropLoadout& Loadout);

	UFUNCTION(Server, Reliable)
	void ServerSetTableProps(int32 ExpectedSeat, const FString& Drink, const FString& Snack, const FString& Hookah);
	UFUNCTION(Server, Reliable) void ServerSendQuickReaction(int32 ExpectedSeat, uint8 ReactionId);
	UFUNCTION(Server, Reliable) void ServerSendTableGift(int32 ToSeat, const FString& Item, const FString& ReceiptId);
	UFUNCTION(Server, Reliable) void ServerFillLobbyBots();

private:
	UPROPERTY(Replicated) FDominoSeatCosmetics TableProps;
	int32 LastTablePropsSeat = INDEX_NONE;
	FDominoTablePropLoadout LastSubmittedTableProps;
};
