// Test-only accessors reach private members, so the whole file is excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoGameMode.h"

#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoLobbyTest,
	"Dominonline.DominoLobby",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

struct FDominoLobbyTestAccessor
{
	static void AttachPublicState(ADominoGameMode& Mode, ADominoGameState& State)
	{
		Mode.TestGameStateOverride = &State;
		Mode.RefreshPublicGameState();
	}

	static int32 Join(
		ADominoGameMode& Mode,
		ADominoGameState& State,
		ADominoPlayerController& Controller,
		ADominoPlayerState& PlayerState)
	{
		Controller.SetPlayerState(&PlayerState);
		State.AddPlayerState(&PlayerState);
		return Mode.HandleControllerJoined(&Controller);
	}

	static void Leave(
		ADominoGameMode& Mode,
		ADominoGameState& State,
		ADominoPlayerController& Controller,
		ADominoPlayerState& PlayerState)
	{
		Mode.HandleControllerLeaving(&Controller);
		State.RemovePlayerState(&PlayerState);
	}

	static int32 ResolveSeat(
		const ADominoGameMode& Mode,
		const ADominoPlayerController& Controller)
	{
		return Mode.ResolveSeatForController(&Controller);
	}
};

namespace DominoLobbyTestPrivate
{
	UWorld* CreateTestWorld()
	{
		UWorld* World = NewObject<UWorld>(GetTransientPackage());
		World->WorldType = EWorldType::GamePreview;
		FWorldContext& Context = GEngine->CreateNewWorldContext(World->WorldType);
		Context.SetCurrentWorld(World);
		World->InitializeNewWorld(UWorld::InitializationValues()
			.AllowAudioPlayback(false)
			.CreatePhysicsScene(false)
			.RequiresHitProxies(false)
			.CreateNavigation(false)
			.CreateAISystem(false)
			.ShouldSimulatePhysics(false)
			.SetTransactional(false));
		return World;
	}

	void DestroyTestWorld(UWorld* World)
	{
		if (World)
		{
			World->CleanupWorld();
			GEngine->DestroyWorldContext(World);
			World->ReleasePhysicsScene();
		}
	}

	bool IsNetProperty(UClass* Class, const FName PropertyName)
	{
		const FProperty* Property = FindFProperty<FProperty>(Class, PropertyName);
		return Property && Property->HasAnyPropertyFlags(CPF_Net);
	}
}

bool FDominoLobbyTest::RunTest(const FString& Parameters)
{
	using namespace DominoLobbyTestPrivate;

	UWorld* World = CreateTestWorld();
	ADominoGameMode* Mode = World->SpawnActor<ADominoGameMode>();
	ADominoGameState* PublicState = World->SpawnActor<ADominoGameState>();
	if (!TestNotNull(TEXT("Fixture: authoritative GameMode spawned"), Mode)
		|| !TestNotNull(TEXT("Fixture: public GameState spawned"), PublicState))
	{
		DestroyTestWorld(World);
		return false;
	}
	FDominoLobbyTestAccessor::AttachPublicState(*Mode, *PublicState);

	TestEqual(TEXT("1 Lobby starts with 0 occupied seats"), Mode->GetLobbyPlayerCount(), 0);
	TestEqual(TEXT("1 Public lobby count starts at 0"), PublicState->LobbyPlayerCount, 0);
	for (bool bOccupied : PublicState->PublicSeatOccupied)
	{
		TestFalse(TEXT("1 Every initial lobby seat is free"), bOccupied);
	}

	TArray<ADominoPlayerController*> Controllers;
	TArray<ADominoPlayerState*> PlayerStates;
	for (int32 PlayerIndex = 0; PlayerIndex < 6; ++PlayerIndex)
	{
		Controllers.Add(World->SpawnActor<ADominoPlayerController>());
		PlayerStates.Add(World->SpawnActor<ADominoPlayerState>());
	}

	// A mirrored value supplied before joining is ignored; the server still selects Seat 0.
	PlayerStates[0]->SeatIndex = 3;
	TestEqual(TEXT("2 First player gets Seat 0"),
		FDominoLobbyTestAccessor::Join(
			*Mode, *PublicState, *Controllers[0], *PlayerStates[0]), 0);
	TestFalse(TEXT("11 One player cannot start match"),
		Mode->TryStartMatchFromLobby(3, FRandomStream(1001)).IsSuccess());
	TestEqual(TEXT("11 One-player start fails because lobby is not full"),
		Mode->TryStartMatchFromLobby(3, FRandomStream(1001)).Failure,
		EDominoGameFlowFailure::LobbyNotFull);

	TestEqual(TEXT("3 Second player gets Seat 1"),
		FDominoLobbyTestAccessor::Join(
			*Mode, *PublicState, *Controllers[1], *PlayerStates[1]), 1);
	TestFalse(TEXT("11 Two players cannot start match"),
		Mode->TryStartMatchFromLobby(3, FRandomStream(1002)).IsSuccess());

	TestEqual(TEXT("4 Third player gets Seat 2"),
		FDominoLobbyTestAccessor::Join(
			*Mode, *PublicState, *Controllers[2], *PlayerStates[2]), 2);
	TestFalse(TEXT("11 Three players cannot start match"),
		Mode->TryStartMatchFromLobby(3, FRandomStream(1003)).IsSuccess());

	TestEqual(TEXT("5 Fourth player gets Seat 3"),
		FDominoLobbyTestAccessor::Join(
			*Mode, *PublicState, *Controllers[3], *PlayerStates[3]), 3);
	TestTrue(TEXT("12 Exactly four players make lobby startable"),
		Mode->CanStartMatchFromLobby());

	for (int32 SeatIndex = 0; SeatIndex < FDominoConnectionRules::PlayerCount; ++SeatIndex)
	{
		TestEqual(TEXT("6 Team mapping remains A/B/A/B"),
			PublicState->PublicSeatTeamIndices[SeatIndex], SeatIndex % 2);
		TestEqual(TEXT("16 PlayerState seat mirrors server assignment"),
			PlayerStates[SeatIndex]->SeatIndex, SeatIndex);
		TestEqual(TEXT("16 PlayerState team mirrors server assignment"),
			PlayerStates[SeatIndex]->DominoTeamIndex, SeatIndex % 2);
		TestTrue(TEXT("17 Every assigned public lobby seat is occupied"),
			PublicState->PublicSeatOccupied[SeatIndex]);
	}
	TestEqual(TEXT("17 Public lobby count synchronizes to four"),
		PublicState->LobbyPlayerCount, 4);
	TestTrue(TEXT("17 Public match-start availability synchronizes"),
		PublicState->bCanStartMatch);

	TestEqual(TEXT("7 Fifth player cannot obtain gameplay seat"),
		FDominoLobbyTestAccessor::Join(
			*Mode, *PublicState, *Controllers[4], *PlayerStates[4]), INDEX_NONE);
	TestEqual(TEXT("7 Fifth PlayerState remains unseated"),
		PlayerStates[4]->SeatIndex, INDEX_NONE);
	TestEqual(TEXT("7 Full lobby count remains four"), Mode->GetLobbyPlayerCount(), 4);
	TestEqual(TEXT("8 Client cannot spoof requested seat"),
		PlayerStates[0]->SeatIndex, 0);
	TestEqual(TEXT("15 Controller-seat map remains authoritative"),
		FDominoLobbyTestAccessor::ResolveSeat(*Mode, *Controllers[0]), 0);

	FDominoLobbyTestAccessor::Leave(
		*Mode, *PublicState, *Controllers[1], *PlayerStates[1]);
	TestFalse(TEXT("9 Pre-match leave frees the correct seat"),
		Mode->IsLobbySeatOccupied(1));
	TestTrue(TEXT("9 Pre-match leave preserves other occupied seats"),
		Mode->IsLobbySeatOccupied(0) && Mode->IsLobbySeatOccupied(2)
			&& Mode->IsLobbySeatOccupied(3));
	TestEqual(TEXT("9 Pre-match leave decrements lobby count"),
		PublicState->LobbyPlayerCount, 3);

	TestEqual(TEXT("10 Next join reuses first freed seat"),
		FDominoLobbyTestAccessor::Join(
			*Mode, *PublicState, *Controllers[5], *PlayerStates[5]), 1);
	TestEqual(TEXT("10 Replacement mirrors Seat 1 team"),
		PlayerStates[5]->DominoTeamIndex, 1);
	TestEqual(TEXT("17 Public lobby count returns to four"),
		PublicState->LobbyPlayerCount, 4);

	const FDominoGameFlowResult StartResult =
		Mode->TryStartMatchFromLobby(3, FRandomStream(2001));
	TestTrue(TEXT("12 Exactly four players can start"), StartResult.IsSuccess());
	TestFalse(TEXT("13 Duplicate lobby start is rejected"),
		Mode->TryStartMatchFromLobby(3, FRandomStream(2002)).IsSuccess());
	TestEqual(TEXT("13 Duplicate start reports already started"),
		Mode->TryStartMatchFromLobby(3, FRandomStream(2002)).Failure,
		EDominoGameFlowFailure::MatchAlreadyStarted);
	TestTrue(TEXT("14 Lobby start delegates to existing match flow"),
		Mode->GetGameplayPhase() == EDominoGameplayPhase::WaitingForOpeningMove);
	TestEqual(TEXT("14 Existing match flow dealt four hands"),
		Mode->GetServerHandCount(), FDominoConnectionRules::PlayerCount);
	TestEqual(TEXT("14 Existing match flow dealt a full set"),
		Mode->GetTotalServerTileCount(), 28);

	TestTrue(TEXT("18 Private hand remains a replicated property"),
		IsNetProperty(ADominoPlayerState::StaticClass(), TEXT("PrivateHand")));
	TestEqual(TEXT("18 Private hand remains owner-only"),
		ADominoPlayerState::PrivateHandReplicationCondition, COND_OwnerOnly);
	TestNull(TEXT("18 Public GameState exposes no private hand"),
		FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("PrivateHand")));

	FDominoLobbyTestAccessor::Leave(
		*Mode, *PublicState, *Controllers[2], *PlayerStates[2]);
	TestTrue(TEXT("19 In-match disconnect enables existing bot control"),
		PublicState->PublicSeatBotControlled[2]);
	TestTrue(TEXT("19 Disconnected gameplay seat remains occupied"),
		PublicState->PublicSeatOccupied[2]);
	TestEqual(TEXT("19 Connected lobby count drops after disconnect"),
		PublicState->LobbyPlayerCount, 3);

	ADominoPlayerController* ReconnectController =
		World->SpawnActor<ADominoPlayerController>();
	ADominoPlayerState* ReconnectState = World->SpawnActor<ADominoPlayerState>();
	ReconnectState->SeatIndex = 2; // Server-restored prototype association; no client RPC exists.
	TestEqual(TEXT("20 Reconnect restores the same gameplay seat"),
		FDominoLobbyTestAccessor::Join(
			*Mode, *PublicState, *ReconnectController, *ReconnectState), 2);
	TestEqual(TEXT("20 Reconnected controller owns the restored seat"),
		FDominoLobbyTestAccessor::ResolveSeat(*Mode, *ReconnectController), 2);
	TestFalse(TEXT("20 Reconnect clears bot control"),
		PublicState->PublicSeatBotControlled[2]);
	TestEqual(TEXT("20 Reconnect restores PlayerState team"),
		ReconnectState->DominoTeamIndex, 0);
	TestEqual(TEXT("20 Reconnect restores owner private hand"),
		ReconnectState->PrivateHand.Num(), 7);

	PlayerStates[0]->SeatIndex = 3;
	TestEqual(TEXT("15 Mirrored PlayerState cannot change authoritative ownership"),
		FDominoLobbyTestAccessor::ResolveSeat(*Mode, *Controllers[0]), 0);

	DestroyTestWorld(World);
	return true;
}
#endif
