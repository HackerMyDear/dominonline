// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPrototypeHUDWidget.h"

#include "DominoGameMode.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoPrototypeHUDTest,
	"Dominonline.DominoPrototypeHUD",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace DominoPrototypeHUDTestPrivate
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
}

bool FDominoPrototypeHUDTest::RunTest(const FString& Parameters)
{
	using namespace DominoPrototypeHUDTestPrivate;

	UWorld* World = CreateTestWorld();
	ADominoGameMode* Mode = World->SpawnActor<ADominoGameMode>();
	ADominoGameState* GameState = World->SpawnActor<ADominoGameState>();
	ADominoPlayerController* Controller =
		World->SpawnActor<ADominoPlayerController>();
	ADominoPlayerState* PlayerState = World->SpawnActor<ADominoPlayerState>();
	ADominoPlayerState* OpponentState = World->SpawnActor<ADominoPlayerState>();
	UDominoPrototypeHUDWidget* Widget =
		NewObject<UDominoPrototypeHUDWidget>(World);
	if (!TestNotNull(TEXT("Fixture: GameMode spawned"), Mode)
		|| !TestNotNull(TEXT("Fixture: GameState spawned"), GameState)
		|| !TestNotNull(TEXT("Fixture: controller spawned"), Controller)
		|| !TestNotNull(TEXT("Fixture: owning PlayerState spawned"), PlayerState)
		|| !TestNotNull(TEXT("Fixture: widget constructed safely"), Widget))
	{
		DestroyTestWorld(World);
		return false;
	}

	Controller->SetAsLocalPlayerController();
	Controller->SetPlayerState(PlayerState);
	PlayerState->SeatIndex = 0;
	PlayerState->DominoTeamIndex = 0;
	PlayerState->PrivateHand = {
		FDominoTile(6, 4),
		FDominoTile(5, 3),
		FDominoTile(2, 1),
		FDominoTile(6, 6),
		FDominoTile(4, 2),
		FDominoTile(3, 1),
		FDominoTile(5, 0),
	};
	OpponentState->SeatIndex = 1;
	OpponentState->PrivateHand = { FDominoTile(0, 0), FDominoTile(1, 1) };

	GameState->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
	GameState->CurrentPlayerIndex = 0;
	GameState->TeamASetScore = 42;
	GameState->TeamBSetScore = 37;
	GameState->TeamAMatchWins = 2;
	GameState->TeamBMatchWins = 1;
	GameState->MatchTarget = 3;
	GameState->LeftOpenPip = 6;
	GameState->RightOpenPip = 4;
	GameState->PlayedTileCount = 9;
	GameState->CurrentTimerMode = EDominoPublicTimerMode::NormalMove;
	GameState->CurrentTimerDurationSeconds = 30;
	GameState->LobbyPlayerCount = 4;
	GameState->bCanStartMatch = false;
	GameState->PublicSeatOccupied = { true, true, true, true };
	GameState->PublicSeatConnected = { true, true, true, true };
	GameState->PublicSeatBotControlled = { false, false, false, false };
	GameState->PublicSeatTeamIndices = { 0, 1, 0, 1 };
	GameState->PublicSeatHandCounts = { 7, 6, 5, 4 };

	Widget->InitializeWithState(Controller, GameState, PlayerState);
	TestTrue(TEXT("1 Widget initializes with GameState and PlayerState"),
		Widget->IsInitializedForPlayer());
	TestEqual(TEXT("2 Own private hand is represented"),
		Widget->GetDisplayedPrivateHand().Num(), 7);
	TestTrue(TEXT("2 Own tile labels contain pip identities"),
		Widget->GetPrivateHandSummaryText().Contains(TEXT("6 | 4")));
	TestEqual(TEXT("3 HUD consumes only owning PlayerState private hand"),
		Widget->GetDisplayedPrivateHand(), PlayerState->PrivateHand);
	TestFalse(TEXT("3 Opponent private tile is absent from own-hand display"),
		Widget->GetPrivateHandSummaryText().Contains(TEXT("0 | 0")));
	TestEqual(TEXT("4 Opponent display uses public hand count"),
		Widget->GetDisplayedPublicHandCount(1), 6);
	TestTrue(TEXT("4 Seat display includes only public opponent count"),
		Widget->GetSeatSummaryText().Contains(TEXT("Seat 1 | Team B"))
			&& Widget->GetSeatSummaryText().Contains(TEXT("Tiles 6")));

	TestTrue(TEXT("5 Valid selected hand index is stored"),
		Widget->TrySelectHandIndex(2));
	TestEqual(TEXT("5 Selected hand index remains stable"),
		Widget->GetSelectedHandIndex(), 2);
	TestFalse(TEXT("6 Invalid selection is rejected"),
		Widget->TrySelectHandIndex(99));
	TestEqual(TEXT("6 Invalid selection clears selection"),
		Widget->GetSelectedHandIndex(), INDEX_NONE);

	TestTrue(TEXT("Select fixture tile for play routing"),
		Widget->TrySelectHandIndex(0));
	int32 RequestRevision = Controller->GetHUDRequestRevision();
	const int32 BoardCountBeforeInput =
		Mode->GetAuthoritativeBoard().GetPlayedTileCount();
	TestTrue(TEXT("7 Play Left routes to PlayerController"),
		Widget->RequestPlayLeft());
	TestEqual(TEXT("7 Play Left route records correct action"),
		Widget->GetLastRoutedAction(), EDominoPrototypeHUDAction::PlayLeft);
	TestTrue(TEXT("7 Controller received Play Left routing"),
		Controller->GetHUDRequestRevision() > RequestRevision);
	TestEqual(TEXT("7 Play Left forwards selected hand index"),
		Controller->GetLastHUDHandTileIndex(), 0);
	TestEqual(TEXT("7 Play Left forwards left board side"),
		Controller->GetLastHUDBoardSide(), static_cast<int32>(EDominoBoardSide::Left));

	RequestRevision = Controller->GetHUDRequestRevision();
	TestTrue(TEXT("8 Play Right routes to PlayerController"),
		Widget->RequestPlayRight());
	TestEqual(TEXT("8 Play Right route records correct action"),
		Widget->GetLastRoutedAction(), EDominoPrototypeHUDAction::PlayRight);
	TestTrue(TEXT("8 Controller received Play Right routing"),
		Controller->GetHUDRequestRevision() > RequestRevision);
	TestEqual(TEXT("8 Play Right forwards right board side"),
		Controller->GetLastHUDBoardSide(), static_cast<int32>(EDominoBoardSide::Right));

	RequestRevision = Controller->GetHUDRequestRevision();
	TestTrue(TEXT("9 Pass routes to PlayerController"), Widget->RequestPass());
	TestEqual(TEXT("9 Pass route records correct action"),
		Widget->GetLastRoutedAction(), EDominoPrototypeHUDAction::Pass);
	TestTrue(TEXT("9 Controller received Pass routing"),
		Controller->GetHUDRequestRevision() > RequestRevision);
	TestEqual(TEXT("10 UI never mutates authoritative board directly"),
		Mode->GetAuthoritativeBoard().GetPlayedTileCount(), BoardCountBeforeInput);

	TestTrue(TEXT("11 Turn display follows replicated GameState"),
		Widget->GetGameSummaryText().Contains(TEXT("Current Player: Seat 0")));
	TestTrue(TEXT("12 Scores display correctly"),
		Widget->GetGameSummaryText().Contains(TEXT("Team A 101 score: 42"))
			&& Widget->GetGameSummaryText().Contains(TEXT("Team B 101 score: 37"))
			&& Widget->GetGameSummaryText().Contains(TEXT("Team A match wins: 2"))
			&& Widget->GetGameSummaryText().Contains(TEXT("Team B match wins: 1")));
	TestTrue(TEXT("13 Match target displays correctly"),
		Widget->GetGameSummaryText().Contains(TEXT("Target: 3")));
	TestTrue(TEXT("14 Lobby occupied state displays correctly"),
		Widget->GetLobbySummaryText().Contains(TEXT("4 / 4"))
			&& Widget->GetSeatSummaryText().Contains(TEXT("Seat 3 | Team B | Occupied")));

	TestFalse(TEXT("15 Vote panel hidden outside ExtensionVote"),
		Widget->IsVotePanelVisible());
	GameState->GameplayPhase = EDominoGameplayPhase::ExtensionVote;
	GameState->bExtensionVoteActive = true;
	GameState->ProposedMatchTarget = 5;
	Widget->RefreshFromReplicatedState();
	TestTrue(TEXT("15 Vote panel appears only during active ExtensionVote"),
		Widget->IsVotePanelVisible());

	RequestRevision = Controller->GetHUDRequestRevision();
	TestTrue(TEXT("16 Yes vote routes through PlayerController"),
		Widget->RequestVoteYes());
	TestEqual(TEXT("16 Yes route records correct action"),
		Widget->GetLastRoutedAction(), EDominoPrototypeHUDAction::VoteYes);
	TestTrue(TEXT("16 Controller received Yes vote routing"),
		Controller->GetHUDRequestRevision() > RequestRevision);
	TestEqual(TEXT("16 Yes vote forwards Yes value"),
		Controller->GetLastHUDVote(), static_cast<int32>(EDominoExtensionVote::Yes));

	RequestRevision = Controller->GetHUDRequestRevision();
	TestTrue(TEXT("17 No vote routes through PlayerController"),
		Widget->RequestVoteNo());
	TestEqual(TEXT("17 No route records correct action"),
		Widget->GetLastRoutedAction(), EDominoPrototypeHUDAction::VoteNo);
	TestTrue(TEXT("17 Controller received No vote routing"),
		Controller->GetHUDRequestRevision() > RequestRevision);
	TestEqual(TEXT("17 No vote forwards No value"),
		Controller->GetLastHUDVote(), static_cast<int32>(EDominoExtensionVote::No));

	TestNull(TEXT("18 GameState never exposes opponent private tile identities"),
		FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("PrivateHand")));
	TestNull(TEXT("18 HUD requires no opponent private-hands property"),
		FindFProperty<FProperty>(UDominoPrototypeHUDWidget::StaticClass(),
			TEXT("OpponentHands")));

	GameState->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
	GameState->bExtensionVoteActive = false;
	TestTrue(TEXT("Select last tile before own hand changes"),
		Widget->TrySelectHandIndex(6));
	PlayerState->PrivateHand.RemoveAt(6);
	GameState->PublicSeatHandCounts[0] = 6;
	Widget->RefreshFromReplicatedState();
	TestEqual(TEXT("19 HUD refresh handles own hand changing 7 to 6"),
		Widget->GetDisplayedPrivateHand().Num(), 6);
	TestEqual(TEXT("19 Hand change clears stale selection"),
		Widget->GetSelectedHandIndex(), INDEX_NONE);

	GameState->GameplayPhase = EDominoGameplayPhase::MatchComplete;
	GameState->bMatchComplete = true;
	Widget->RefreshFromReplicatedState();
	TestFalse(TEXT("20 Match-complete phase disables gameplay input"),
		Widget->IsGameplayInputEnabled());
	TestFalse(TEXT("20 Match-complete phase rejects pass request"),
		Widget->RequestPass());
	TestFalse(TEXT("20 Match-complete phase rejects play request"),
		Widget->RequestPlayLeft());

	DestroyTestWorld(World);
	return true;
}
