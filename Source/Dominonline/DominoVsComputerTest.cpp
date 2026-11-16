// Test-only accessors reach private members, so the whole file is excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoMatchOptions.h"
#include "DominoGameMode.h"

#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoVsComputerTest,
	"Dominonline.DominoVsComputer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

struct FDominoVsComputerTestAccessor
{
	static void Join(ADominoGameMode& Mode, ADominoPlayerState& PlayerState,
		ADominoPlayerController& Controller)
	{
		Controller.SetPlayerState(&PlayerState);
		Mode.HandleControllerJoined(&Controller);
	}

	static void ConfigureTurn(ADominoGameMode& Mode, const FDominoTile& BoardTile,
		const TArray<TArray<FDominoTile>>& Hands, int32 CurrentPlayer)
	{
		Mode.Board = FDominoBoard{};
		Mode.Board.PlaceFirstTile(BoardTile);
		Mode.ServerHands = Hands;
		Mode.TurnState = FDominoTurnState{};
		Mode.TurnState.Initialize(CurrentPlayer);
		Mode.GameplayPhase = EDominoGameplayPhase::TurnInProgress;
		Mode.RefreshPublicGameState();
	}

	static void ProcessBotAction(ADominoGameMode& Mode)
	{
		Mode.ExecuteBotAction();
	}
};

bool FDominoVsComputerTest::RunTest(const FString& Parameters)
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

	ADominoGameMode* Mode = World->SpawnActor<ADominoGameMode>();
	ADominoGameState* GameState = World->SpawnActor<ADominoGameState>();
	ADominoPlayerController* HumanController = World->SpawnActor<ADominoPlayerController>();
	ADominoPlayerState* HumanPlayerState = World->SpawnActor<ADominoPlayerState>();
	if (!TestNotNull(TEXT("GameMode exists"), Mode)
		|| !TestNotNull(TEXT("GameState exists"), GameState)
		|| !TestNotNull(TEXT("One human controller exists"), HumanController)
		|| !TestNotNull(TEXT("Human PlayerState exists"), HumanPlayerState))
	{
		World->CleanupWorld();
		GEngine->DestroyWorldContext(World);
		World->ReleasePhysicsScene();
		return false;
	}

	Mode->GameState = GameState;
	GameState->AddPlayerState(HumanPlayerState);
	FDominoVsComputerTestAccessor::Join(*Mode, *HumanPlayerState, *HumanController);

	TestEqual(TEXT("One human receives Seat 0"), HumanPlayerState->SeatIndex, 0);
	TestEqual(TEXT("Lobby has one real player"), Mode->GetLobbyPlayerCount(), 1);
	TestTrue(TEXT("VS COMPUTER is available for a one-human lobby"),
		Mode->CanStartVsComputerFromLobby());
	TestFalse(TEXT("Normal match is not startable before filling seats"),
		Mode->CanStartMatchFromLobby());

	const FDominoGameFlowResult StartResult = Mode->TryStartVsComputerFromLobby(
		HumanController, DominoMatchOptions::QuickSetTarget, FRandomStream(70123));
	TestTrue(TEXT("VS COMPUTER fills the lobby and starts through normal match flow"),
		StartResult.IsSuccess());
	TestEqual(TEXT("The quick one-set match is the published target"), GameState->MatchTarget, DominoMatchOptions::QuickSetTarget);
	TestEqual(TEXT("Match enters opening move phase"), Mode->GetGameplayPhase(),
		EDominoGameplayPhase::WaitingForOpeningMove);
	TestEqual(TEXT("Only one player controller owns a gameplay seat"),
		Mode->GetLobbyPlayerCount(), 1);
	TestEqual(TEXT("No fake bot PlayerStates are created"), GameState->PlayerArray.Num(), 1);
	TestEqual(TEXT("Normal A/B/A/B team mapping is preserved"),
		GameState->PublicSeatTeamIndices, TArray<int32>({0, 1, 0, 1}));

	int32 BotSeatCount = 0;
	for (int32 Seat = 0; Seat < FDominoConnectionRules::PlayerCount; ++Seat)
	{
		TestTrue(FString::Printf(TEXT("Seat %d is occupied for gameplay"), Seat),
			GameState->PublicSeatOccupied[Seat]);
		TestEqual(FString::Printf(TEXT("Seat %d public hand count is seven"), Seat),
			GameState->PublicSeatHandCounts[Seat], 7);
		if (Seat == 0)
		{
			TestFalse(TEXT("Seat 0 remains human-controlled"),
				GameState->PublicSeatBotControlled[Seat]);
			TestTrue(TEXT("Seat 0 remains connected"), GameState->PublicSeatConnected[Seat]);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("Seat %d is bot-controlled"), Seat),
				GameState->PublicSeatBotControlled[Seat]);
			TestFalse(FString::Printf(TEXT("Bot seat %d has no connected controller"), Seat),
				GameState->PublicSeatConnected[Seat]);
			++BotSeatCount;
		}
	}
	TestEqual(TEXT("Exactly three seats are bots"), BotSeatCount, 3);
	TestEqual(TEXT("Four normal hands are dealt"), Mode->GetServerHandCount(), 4);
	TestEqual(TEXT("All twenty-eight dominoes remain accounted for"),
		Mode->GetTotalServerTileCount(), 28);
	TestEqual(TEXT("Human receives exactly its own seven-tile hand"),
		HumanPlayerState->PrivateHand.Num(), 7);
	TestNull(TEXT("Public GameState has no opponent hand property"),
		FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("PrivateHand")));
	TestEqual(TEXT("Private hand remains owner-only"),
		ADominoPlayerState::PrivateHandReplicationCondition, COND_OwnerOnly);

	TArray<TArray<FDominoTile>> BotMoveHands = {
		{ FDominoTile(0, 1), FDominoTile(1, 2) },
		{ FDominoTile(3, 4), FDominoTile(4, 5) },
		{ FDominoTile(5, 6), FDominoTile(6, 0) },
		{ FDominoTile(0, 2), FDominoTile(2, 4) },
	};
	FDominoVsComputerTestAccessor::ConfigureTurn(
		*Mode, FDominoTile(3, 3), BotMoveHands, 1);
	TestTrue(TEXT("A bot on turn is eligible to act"), Mode->ShouldBotActForCurrentTurn(1));
	FDominoVsComputerTestAccessor::ProcessBotAction(*Mode);
	TestEqual(TEXT("Weak bot selects and plays a legal move"),
		Mode->GetAuthoritativeBoard().GetPlayedTileCount(), 2);
	TestEqual(TEXT("Bot move advances the authoritative turn"),
		Mode->GetCurrentPlayerIndex(), 2);

	TArray<TArray<FDominoTile>> BotPassHands = {
		{ FDominoTile(0, 1), FDominoTile(1, 2) },
		{ FDominoTile(3, 4), FDominoTile(4, 5) },
		{ FDominoTile(0, 1), FDominoTile(5, 6) },
		{ FDominoTile(0, 2), FDominoTile(2, 4) },
	};
	FDominoVsComputerTestAccessor::ConfigureTurn(
		*Mode, FDominoTile(3, 3), BotPassHands, 2);
	const FDominoTurnTimerResult PassDecision = Mode->GetCurrentTurnTimerDecision();
	TestTrue(TEXT("Bot with no legal move receives the pass timer"),
		PassDecision.IsSuccess() && PassDecision.bPassTimerApplies);
	FDominoVsComputerTestAccessor::ProcessBotAction(*Mode);
	TestEqual(TEXT("Bot auto-pass advances the authoritative turn"),
		Mode->GetCurrentPlayerIndex(), 3);
	TestEqual(TEXT("Auto-pass does not mutate the board"),
		Mode->GetAuthoritativeBoard().GetPlayedTileCount(), 1);

	World->CleanupWorld();
	GEngine->DestroyWorldContext(World);
	World->ReleasePhysicsScene();
	return true;
}
#endif
