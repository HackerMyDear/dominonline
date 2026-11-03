// Automation tests only; excluded from Shipping.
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
	FDominoReplicationTest,
	"Dominonline.DominoReplication",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

struct FDominoReplicationTestAccessor
{
	static void AttachPublicState(ADominoGameMode& Mode, ADominoGameState& State)
	{
		Mode.TestGameStateOverride = &State;
		Mode.RefreshPublicGameState();
	}

	static const TArray<TArray<FDominoTile>>& Hands(const ADominoGameMode& Mode)
	{
		return Mode.ServerHands;
	}

	static void Associate(
		ADominoGameMode& Mode,
		APlayerController& Controller,
		ADominoPlayerState& PlayerState,
		int32 SeatIndex)
	{
		Mode.ControllerSeats.Add(&Controller, SeatIndex);
		PlayerState.SeatIndex = SeatIndex;
		Mode.SyncPlayerStateFromServerHands(PlayerState);
		Mode.RefreshPublicGameState();
	}

	static void SpoofMirroredSeat(ADominoPlayerState& PlayerState, int32 SeatIndex)
	{
		PlayerState.SeatIndex = SeatIndex;
	}

	static void Leave(ADominoGameMode& Mode, APlayerController& Controller)
	{
		Mode.HandleControllerLeaving(&Controller);
	}

	static FDominoGameFlowResult ForceRedeal(ADominoGameMode& Mode)
	{
		Mode.HandStartState.PrepareRedeal();
		return Mode.StartHand();
	}

	static FDominoGameFlowResult ForceNewHand(ADominoGameMode& Mode, int32 StartingPlayer)
	{
		Mode.HandStartState.PrepareNextHand(StartingPlayer);
		return Mode.StartHand();
	}

	static void ConfigureTurn(
		ADominoGameMode& Mode,
		const FDominoTile& FirstBoardTile,
		const TArray<TArray<FDominoTile>>& Hands,
		int32 CurrentPlayer)
	{
		Mode.Board = FDominoBoard{};
		Mode.Board.PlaceFirstTile(FirstBoardTile);
		Mode.ServerHands = Hands;
		Mode.TurnState = FDominoTurnState{};
		Mode.TurnState.Initialize(CurrentPlayer);
		Mode.GameplayPhase = EDominoGameplayPhase::TurnInProgress;
		Mode.RefreshPublicGameState();
	}
};

namespace DominoReplicationTestPrivate
{
	TArray<TArray<FDominoTile>> MakeHands(
		std::initializer_list<std::initializer_list<FDominoTile>> Values)
	{
		TArray<TArray<FDominoTile>> Hands;
		for (const std::initializer_list<FDominoTile>& HandValues : Values)
		{
			TArray<FDominoTile>& Hand = Hands.AddDefaulted_GetRef();
			for (const FDominoTile& Tile : HandValues)
			{
				Hand.Add(Tile);
			}
		}
		return Hands;
	}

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

bool FDominoReplicationTest::RunTest(const FString& Parameters)
{
	using namespace DominoReplicationTestPrivate;

	UWorld* World = CreateTestWorld();
	ADominoGameMode* Mode = World->SpawnActor<ADominoGameMode>();
	ADominoGameState* PublicState = World->SpawnActor<ADominoGameState>();
	if (!TestNotNull(TEXT("Fixture: authoritative GameMode spawned"), Mode)
		|| !TestNotNull(TEXT("Fixture: public GameState spawned"), PublicState))
	{
		DestroyTestWorld(World);
		return false;
	}
	FDominoReplicationTestAccessor::AttachPublicState(*Mode, *PublicState);

	TArray<ADominoPlayerController*> Controllers;
	TArray<ADominoPlayerState*> PlayerStates;
	for (int32 SeatIndex = 0; SeatIndex < FDominoConnectionRules::PlayerCount; ++SeatIndex)
	{
		ADominoPlayerController* Controller = World->SpawnActor<ADominoPlayerController>();
		ADominoPlayerState* PlayerState = World->SpawnActor<ADominoPlayerState>();
		TestNotNull(TEXT("1 Custom PlayerController exists"), Controller);
		TestNotNull(TEXT("1 Custom PlayerState exists"), PlayerState);
		PublicState->AddPlayerState(PlayerState);
		Controllers.Add(Controller);
		PlayerStates.Add(PlayerState);
		FDominoReplicationTestAccessor::Associate(*Mode, *Controller, *PlayerState, SeatIndex);
	}

	TestEqual(TEXT("1 Exactly four supported seat indices"), FDominoConnectionRules::PlayerCount, 4);
	TestEqual(TEXT("2 Seat 0 maps to Team A"), ADominoGameMode::GetTeamIndexForPlayer(0), 0);
	TestEqual(TEXT("2 Seat 1 maps to Team B"), ADominoGameMode::GetTeamIndexForPlayer(1), 1);
	TestEqual(TEXT("2 Seat 2 maps to Team A"), ADominoGameMode::GetTeamIndexForPlayer(2), 0);
	TestEqual(TEXT("2 Seat 3 maps to Team B"), ADominoGameMode::GetTeamIndexForPlayer(3), 1);
	TestEqual(TEXT("2 Invalid seat maps to no team"), ADominoGameMode::GetTeamIndexForPlayer(4), INDEX_NONE);

	TestNull(TEXT("4 GameState exposes no ServerHands property"),
		FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("ServerHands")));
	TestNull(TEXT("4 GameState exposes no full-hand AllHands property"),
		FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("AllHands")));
	TestNotNull(TEXT("5 PlayerState exposes public hand count"),
		FindFProperty<FProperty>(ADominoPlayerState::StaticClass(), TEXT("PublicHandCount")));
	TestTrue(TEXT("6 Private hand is a replicated property"),
		IsNetProperty(ADominoPlayerState::StaticClass(), TEXT("PrivateHand")));
	TestEqual(TEXT("6 Private hand uses owner-only lifetime replication"),
		ADominoPlayerState::PrivateHandReplicationCondition,
		COND_OwnerOnly);

	for (ADominoPlayerState* PlayerState : PlayerStates)
	{
		TestEqual(TEXT("7 Private hand starts empty before synchronization"),
			PlayerState->PrivateHand.Num(), 0);
	}

	TestTrue(TEXT("Start match succeeds for replication fixture"),
		Mode->StartDominoMatch(3, FRandomStream(9001)).IsSuccess());
	TestEqual(TEXT("3 Server can see all four authoritative hands"), Mode->GetServerHandCount(), 4);
	for (int32 SeatIndex = 0; SeatIndex < FDominoConnectionRules::PlayerCount; ++SeatIndex)
	{
		TestEqual(TEXT("8 After deal each seat has 7 authoritative tiles"),
			Mode->GetServerHandTileCount(SeatIndex), 7);
		TestEqual(TEXT("9 Each PlayerState receives its own 7-tile private hand"),
			PlayerStates[SeatIndex]->PrivateHand.Num(), 7);
		TestEqual(TEXT("12 Public hand counts are 7/7/7/7 after deal"),
			PublicState->PublicSeatHandCounts[SeatIndex], 7);
		TestEqual(TEXT("12 PlayerState public hand count is 7 after deal"),
			PlayerStates[SeatIndex]->PublicHandCount, 7);
	}
	TestEqual(TEXT("10 Seat 0 private hand matches authoritative Seat 0 hand"),
		PlayerStates[0]->PrivateHand, FDominoReplicationTestAccessor::Hands(*Mode)[0]);
	TestEqual(TEXT("11 Seat 1 private hand matches authoritative Seat 1 hand"),
		PlayerStates[1]->PrivateHand, FDominoReplicationTestAccessor::Hands(*Mode)[1]);

	const int32 OpeningPlayer = Mode->GetCurrentPlayerIndex();
	const int32 WrongOwner = (OpeningPlayer + 1) % FDominoConnectionRules::PlayerCount;
	const int32 RequiredIndex =
		FDominoReplicationTestAccessor::Hands(*Mode)[OpeningPlayer].IndexOfByKey(FDominoTile(1, 1));
	const int32 BoardCountBeforeWrongOwner = Mode->GetAuthoritativeBoard().GetPlayedTileCount();
	TestFalse(TEXT("22 Wrong-owner move request is rejected without mutation"),
		Mode->TryPlayTileForController(
			Controllers[WrongOwner],
			RequiredIndex,
			static_cast<int32>(EDominoBoardSide::Left)).IsSuccess());
	TestEqual(TEXT("22 Wrong-owner rejection preserves board"),
		Mode->GetAuthoritativeBoard().GetPlayedTileCount(),
		BoardCountBeforeWrongOwner);

	TestTrue(TEXT("Visual metadata travels in replicated public tile array"),
		IsNetProperty(ADominoGameState::StaticClass(), TEXT("PublicPlayedTiles")));

	const TArray<FDominoTile> Seat0BeforeMove = PlayerStates[0]->PrivateHand;
	const TArray<FDominoTile> Seat1BeforeMove = PlayerStates[1]->PrivateHand;
	const TArray<FDominoTile> Seat2BeforeMove = PlayerStates[2]->PrivateHand;
	const TArray<FDominoTile> Seat3BeforeMove = PlayerStates[3]->PrivateHand;
	TestTrue(TEXT("21 Server RPC path derives the seat from connection ownership"),
		Mode->TryPlayTileForController(
			Controllers[OpeningPlayer],
			RequiredIndex,
			static_cast<int32>(EDominoBoardSide::Left)).IsSuccess());
	TestEqual(TEXT("23 Correct-owner legal move succeeds through GameMode"),
		Mode->GetAuthoritativeBoard().GetPlayedTileCount(), 1);
	TestEqual(TEXT("Opening visual sequence projected by server"), PublicState->PublicPlayedTiles[0].PlacementSequence, 0);
	TestEqual(TEXT("Opening visual side projected by server"), PublicState->PublicPlayedTiles[0].PlacementSide, INDEX_NONE);
	TestEqual(TEXT("13 Opening seat public count becomes 6"),
		PublicState->PublicSeatHandCounts[OpeningPlayer], 6);
	TestEqual(TEXT("14 Opening seat private hand becomes 6 tiles"),
		PlayerStates[OpeningPlayer]->PrivateHand.Num(), 6);
	for (int32 SeatIndex = 0; SeatIndex < FDominoConnectionRules::PlayerCount; ++SeatIndex)
	{
		if (SeatIndex != OpeningPlayer)
		{
			const TArray<FDominoTile>& Before = SeatIndex == 0
				? Seat0BeforeMove
				: SeatIndex == 1
					? Seat1BeforeMove
					: SeatIndex == 2
						? Seat2BeforeMove
						: Seat3BeforeMove;
			TestEqual(TEXT("15 Other seat private hands remain unchanged"),
				PlayerStates[SeatIndex]->PrivateHand, Before);
		}
	}

	TestTrue(TEXT("16 Redeal refreshes owner private hand correctly"),
		FDominoReplicationTestAccessor::ForceRedeal(*Mode).IsSuccess());
	TestTrue(TEXT("Redeal clears public visual history"), PublicState->PublicPlayedTiles.IsEmpty());
	for (int32 SeatIndex = 0; SeatIndex < FDominoConnectionRules::PlayerCount; ++SeatIndex)
	{
		TestEqual(TEXT("16 Redeal gives each owner seven private tiles"),
			PlayerStates[SeatIndex]->PrivateHand.Num(), 7);
		TestEqual(TEXT("16 Redeal keeps public counts synchronized"),
			PublicState->PublicSeatHandCounts[SeatIndex], 7);
	}

	TestTrue(TEXT("17 New hand refreshes all four counts and owner hands"),
		FDominoReplicationTestAccessor::ForceNewHand(*Mode, 0).IsSuccess());
	for (int32 SeatIndex = 0; SeatIndex < FDominoConnectionRules::PlayerCount; ++SeatIndex)
	{
		TestEqual(TEXT("17 New hand private tile count"),
			PlayerStates[SeatIndex]->PrivateHand.Num(), 7);
		TestEqual(TEXT("17 New hand public tile count"),
			PlayerStates[SeatIndex]->PublicHandCount, 7);
	}

	TestTrue(TEXT("Disconnect succeeds for reconnect replication fixture"),
		Mode->HandlePlayerDisconnected(2).IsSuccess());
	TestTrue(TEXT("Disconnect exposes bot control publicly"),
		PublicState->PublicSeatBotControlled[2]);
	TestTrue(TEXT("18 Reconnect succeeds for same seat"),
		Mode->HandlePlayerReconnected(2).IsSuccess());
	TestFalse(TEXT("18 Reconnect clears bot control publicly"),
		PublicState->PublicSeatBotControlled[2]);
	TestEqual(TEXT("18 Reconnect resynchronizes private hand"),
		PlayerStates[2]->PrivateHand,
		FDominoReplicationTestAccessor::Hands(*Mode)[2]);

	TArray<FDominoTile> InvalidHand;
	TestFalse(TEXT("19 Invalid seat cannot access a server hand"),
		Mode->GetServerHandForSeat(99, InvalidHand));
	TestEqual(TEXT("19 Invalid seat receives no hand data"), InvalidHand.Num(), 0);

	FDominoReplicationTestAccessor::ConfigureTurn(
		*Mode,
		FDominoTile(5, 5),
		MakeHands({
			{FDominoTile(5, 3)},
			{FDominoTile(5, 4)},
			{FDominoTile(2, 4)},
			{FDominoTile(2, 4)}}),
		1); // It is Player 1's turn

	FDominoReplicationTestAccessor::SpoofMirroredSeat(*PlayerStates[0], 1);
	const int32 SpoofBoardBefore = Mode->GetAuthoritativeBoard().GetPlayedTileCount();
	TestFalse(TEXT("20 Client command ownership cannot spoof another seat"),
		Mode->TryPlayTileForController(
			Controllers[0],
			0,
			static_cast<int32>(EDominoBoardSide::Left)).IsSuccess());
	TestEqual(TEXT("20 Spoof attempt does not mutate board"),
		Mode->GetAuthoritativeBoard().GetPlayedTileCount(), SpoofBoardBefore);
	FDominoReplicationTestAccessor::SpoofMirroredSeat(*PlayerStates[0], 0);

	FDominoReplicationTestAccessor::ConfigureTurn(
		*Mode,
		FDominoTile(6, 6),
		MakeHands({
			{FDominoTile(6, 5), FDominoTile(1, 2)},
			{FDominoTile(0, 1)},
			{FDominoTile(0, 2)},
			{FDominoTile(0, 3)}}),
		0);
	TestFalse(TEXT("24 Correct-owner illegal pass is rejected"),
		Mode->TryPassForController(Controllers[0]).IsSuccess());

	TestNull(TEXT("25 Public GameState still contains no PrivateHand property"),
		FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("PrivateHand")));
	TestNull(TEXT("25 Public GameState still contains no hidden hand identities"),
		FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("Hands")));

	TestTrue(TEXT("Table props are replicated"), IsNetProperty(ADominoPlayerState::StaticClass(), TEXT("TableProps")));
	const FDominoTablePropLoadout Equipped{TEXT("drink_cola"), TEXT("snack_nuts"), TEXT("prop_hookah_gold")};
	Controllers[1]->SetPlayerState(PlayerStates[1]);
	// RPCs do not dispatch in this net-driver-less world; exercise the server body directly.
	TestFalse(TEXT("Table props request for a different seat is rejected"), PlayerStates[1]->TrySetClientTableProps(2, Equipped));
	TestTrue(TEXT("Table props RPC rejects a different seat"), PlayerStates[1]->GetTableProps() == FDominoTablePropLoadout{});
	TestTrue(TEXT("Table props request for own seat is accepted"), PlayerStates[1]->TrySetClientTableProps(1, Equipped));
	FDominoPresentationState Presentation;
	Presentation.FromUdp(*PublicState);
	TestTrue(TEXT("Human seat presents public loadout"), Presentation.PublicSeatTableProps[1] == Equipped);

	FDominoReplicationTestAccessor::Leave(*Mode, *Controllers[1]);
	PublicState->RemovePlayerState(PlayerStates[1]);
	Presentation.FromUdp(*PublicState);
	TestTrue(TEXT("Disconnected seat becomes a bot"), Presentation.PublicSeatBotControlled[1]);
	TestTrue(TEXT("Bot seat drops the human projection"), Presentation.PublicSeatTableProps[1] == FDominoTablePropLoadout{});

	auto* RejoiningController = World->SpawnActor<ADominoPlayerController>();
	auto* RejoiningState = World->SpawnActor<ADominoPlayerState>();
	RejoiningController->SetPlayerState(RejoiningState);
	PublicState->AddPlayerState(RejoiningState);
	TestTrue(TEXT("Server restores the reconnecting seat"), Mode->TryRestoreDisconnectedSeat(RejoiningController, 1));
	Presentation.FromUdp(*PublicState);
	TestFalse(TEXT("Rejoined human clears bot control"), Presentation.PublicSeatBotControlled[1]);
	TestTrue(TEXT("Rejoined human restores loadout before another submission"), Presentation.PublicSeatTableProps[1] == Equipped);

	DestroyTestWorld(World);
	return true;
}
#endif
