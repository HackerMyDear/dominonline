// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoPrototypeHUDWidget.h"

#include "DominoGameMode.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "DominoText.h"
#include "Misc/ScopeExit.h"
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

	// ---- UX state tests (cleanup pass additions) ----

	// Restore to a live TurnInProgress state for UX tests.
	GameState->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
	GameState->CurrentPlayerIndex = 0;
	GameState->bExtensionVoteActive = false;
	GameState->bMatchComplete = false;
	PlayerState->PrivateHand = {
		FDominoTile(6, 4),
		FDominoTile(5, 3),
		FDominoTile(2, 1),
		FDominoTile(6, 6),
	};
	GameState->LeftOpenPip = 6;
	GameState->RightOpenPip = 4;
	GameState->CurrentTimerMode = EDominoPublicTimerMode::NormalMove;
	Widget->RefreshFromReplicatedState();

	// 21 Turn indicator — local player's turn.
	TestTrue(TEXT("21 Turn indicator shows YOUR TURN for local player"),
		Widget->GetTurnIndicatorText().Contains(TEXT("YOUR TURN")));
	TestTrue(TEXT("21 IsLocalPlayerTurn true when seat == CurrentPlayerIndex"),
		Widget->IsLocalPlayerTurn());

	// 22 Turn indicator — other player's turn.
	GameState->CurrentPlayerIndex = 2;
	Widget->RefreshFromReplicatedState();
	TestFalse(TEXT("22 IsLocalPlayerTurn false when it is another seat's turn"),
		Widget->IsLocalPlayerTurn());
	TestTrue(TEXT("22 Turn indicator shows whose seat it is"),
		Widget->GetTurnIndicatorText().Contains(TEXT("Seat 2")));

	// Restore to local player's turn for remaining tests.
	GameState->CurrentPlayerIndex = 0;
	Widget->RefreshFromReplicatedState();

	// 23 Legal move feedback — tile that matches left open pip (6).
	// Hand: [6|4] is at index 0.  Left open pip = 6 → Left is legal.
	Widget->TrySelectHandIndex(0);
	TestTrue(TEXT("23 Play Left legal when tile matches left open pip"),
		Widget->IsPlayLeftLegal());
	// Right open pip = 4 → [6|4] also matches right.
	TestTrue(TEXT("23 Play Right legal when tile also matches right open pip"),
		Widget->IsPlayRightLegal());

	// 24 Legal move feedback — tile that cannot match either pip.
	// [2|1]: left=6, right=4 → neither matches.
	Widget->TrySelectHandIndex(2);
	TestFalse(TEXT("24 Play Left illegal when tile does not match left open pip"),
		Widget->IsPlayLeftLegal());
	TestFalse(TEXT("24 Play Right illegal when tile does not match right open pip"),
		Widget->IsPlayRightLegal());

	// Clear selection from a legal tile to catch stale legality.
	Widget->TrySelectHandIndex(0);
	// 25 Legal move feedback — no tile selected means neither direction legal.
	Widget->TrySelectHandIndex(99); // invalid → clears selection
	TestFalse(TEXT("25 Play Left not legal when no tile selected"),
		Widget->IsPlayLeftLegal());
	TestFalse(TEXT("25 Play Right not legal when no tile selected"),
		Widget->IsPlayRightLegal());

	// 26 Pass state — pass timer active means pass is required.
	PlayerState->PrivateHand = { FDominoTile(2, 1), FDominoTile(5, 3) };
	GameState->CurrentTimerMode = EDominoPublicTimerMode::Pass;
	Widget->RefreshFromReplicatedState();
	TestTrue(TEXT("26 IsPassRequired true when pass timer is active"),
		Widget->IsPassRequired());
	TestEqual(TEXT("26 Timer mode label is Pass"),
		Widget->GetTimerModeLabel(), FString(TEXT("Pass")));

	// Normal move timer should not set pass required.
	GameState->CurrentTimerMode = EDominoPublicTimerMode::NormalMove;
	Widget->RefreshFromReplicatedState();
	TestFalse(TEXT("26 IsPassRequired false with normal move timer"),
		Widget->IsPassRequired());
	TestEqual(TEXT("26 Timer mode label is Turn"),
		Widget->GetTimerModeLabel(), FString(TEXT("Turn")));

	// 27 Vote panel UX — hidden outside vote, visible during vote.
	GameState->CurrentTimerMode = EDominoPublicTimerMode::None;
	GameState->GameplayPhase = EDominoGameplayPhase::SetComplete;
	GameState->bExtensionVoteActive = false;
	Widget->RefreshFromReplicatedState();
	TestFalse(TEXT("27 Vote panel hidden when vote is not active"),
		Widget->IsVotePanelVisible());

	GameState->GameplayPhase = EDominoGameplayPhase::ExtensionVote;
	GameState->bExtensionVoteActive = true;
	Widget->RefreshFromReplicatedState();
	TestTrue(TEXT("27 Vote panel visible during active extension vote"),
		Widget->IsVotePanelVisible());
	TestEqual(TEXT("27 Timer mode label is Vote during extension vote"),
		Widget->GetTimerModeLabel(), FString(TEXT("Vote")));

	// 28 Score panel text contains team scores and target.
	GameState->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
	GameState->CurrentPlayerIndex = 0;
	GameState->bExtensionVoteActive = false;
	GameState->TeamASetScore = 42;
	GameState->TeamBSetScore = 37;
	GameState->TeamAMatchWins = 2;
	GameState->TeamBMatchWins = 1;
	GameState->MatchTarget = 3;
	Widget->RefreshFromReplicatedState();
	TestTrue(TEXT("28 Score panel contains Team A score"),
		Widget->GetScorePanelText().Contains(TEXT("42")));
	TestTrue(TEXT("28 Score panel contains Team B score"),
		Widget->GetScorePanelText().Contains(TEXT("37")));
	TestTrue(TEXT("28 Score panel contains match target"),
		Widget->GetScorePanelText().Contains(TEXT("Target: 3")));

	DestroyTestWorld(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoPrototypeHUDUXTest,
	"Dominonline.DominoPrototypeHUDUX",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDominoPrototypeHUDUXTest::RunTest(const FString& Parameters)
{
	const FString PreviousLanguage=DominoText::GetLanguage();
	ON_SCOPE_EXIT {DominoText::SetLanguage(PreviousLanguage,FString());};
	DominoText::SetLanguage(TEXT("en"),FString());
	using namespace DominoPrototypeHUDTestPrivate;
	UWorld* World = CreateTestWorld();
	ADominoGameState* State = World->SpawnActor<ADominoGameState>();
	ADominoPlayerState* Player = World->SpawnActor<ADominoPlayerState>();
	UDominoPrototypeHUDWidget* Widget = NewObject<UDominoPrototypeHUDWidget>(World);
	Player->SeatIndex = 0;
	Player->PrivateHand = { FDominoTile(6, 6), FDominoTile(4, 2), FDominoTile(3, 1) };
	State->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
	State->CurrentPlayerIndex = 0;
	State->LeftOpenPip = 6;
	State->RightOpenPip = 4;
	State->PlayedTileCount = 2;
	State->CurrentTimerMode = EDominoPublicTimerMode::NormalMove;
	State->ServerTimerEndTime = State->GetServerWorldTimeSeconds() + 12.0f;
	State->PublicSeatOccupied = { true, true, true, true };
	State->PublicSeatConnected = { true, false, true, false };
	State->PublicSeatBotControlled = { false, true, false, true };
	State->PublicSeatHandCounts = { 3, 7, 6, 5 };
	State->PublicSeatTeamIndices = { 0, 1, 0, 1 };
	Widget->Initialize();
	Widget->InitializeWithState(nullptr, State, Player);
	Widget->TakeWidget();
	UButton* Left = Cast<UButton>(Widget->GetWidgetFromName(TEXT("PlayLeft")));
	UButton* Right = Cast<UButton>(Widget->GetWidgetFromName(TEXT("PlayRight")));
	UButton* Pass = Cast<UButton>(Widget->GetWidgetFromName(TEXT("Pass")));
	UWidget* Vote = Widget->GetWidgetFromName(TEXT("ExtensionVotePanel"));
	UTextBlock* PassText = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("PassState")));
	if (!TestNotNull(TEXT("Left button constructed"), Left)
		|| !TestNotNull(TEXT("Right button constructed"), Right)
		|| !TestNotNull(TEXT("Pass button constructed"), Pass)
		|| !TestNotNull(TEXT("Vote panel constructed"), Vote)
		|| !TestNotNull(TEXT("Pass label constructed"), PassText))
	{
		DestroyTestWorld(World);
		return false;
	}
	TestFalse(TEXT("No selection disables Left"), Left->GetIsEnabled());
	TestFalse(TEXT("No selection disables Right"), Right->GetIsEnabled());
	TestTrue(TEXT("Classic opponent panel binds public BOT identity and tile count"),
		Widget->GetDisplayedSeatPanelText(1).Contains(TEXT("BOT"))
		&& Widget->GetDisplayedSeatPanelText(1).Contains(TEXT("Tiles 7")));
	TestFalse(TEXT("Classic opponent panel does not expose tile identities"),
		Widget->GetDisplayedSeatPanelText(1).Contains(TEXT("| 6 |")));
	Widget->TrySelectHandIndex(0);
	TestTrue(TEXT("Left-only tile enables Left immediately"), Left->GetIsEnabled());
	TestFalse(TEXT("Left-only tile disables Right"), Right->GetIsEnabled());
	Widget->TrySelectHandIndex(1);
	TestFalse(TEXT("Right-only tile disables Left"), Left->GetIsEnabled());
	TestTrue(TEXT("Right-only tile enables Right immediately"), Right->GetIsEnabled());
	Widget->TrySelectHandIndex(99);
	TestFalse(TEXT("Invalid selection clears enabled direction immediately"), Right->GetIsEnabled());
	Widget->TrySelectHandIndex(0);
	State->CurrentPlayerIndex = 1;
	Widget->RefreshFromReplicatedState();
	TestFalse(TEXT("Other turn disables matching tile"), Left->GetIsEnabled());
	TestFalse(TEXT("Other turn clears local legality"), Widget->IsPlayLeftLegal());
	TestEqual(TEXT("Turn countdown uses replicated server deadline"),
		Widget->GetTimerSummaryText(), FString(TEXT("[Turn] 12.0 s")));
	State->ServerTimerEndTime = State->GetServerWorldTimeSeconds() - 2.0f;
	Widget->RefreshFromReplicatedState();
	TestEqual(TEXT("Expired countdown clamps to zero"),
		Widget->GetTimerSummaryText(), FString(TEXT("[Turn] 0.0 s")));

	State->CurrentPlayerIndex = 0;
	State->GameplayPhase = EDominoGameplayPhase::WaitingForOpeningMove;
	State->LeftOpenPip = State->RightOpenPip = INDEX_NONE;
	State->PlayedTileCount = 0;
	State->RequiredStartingDoublePip = 6;
	Widget->RefreshFromReplicatedState();
	Widget->TrySelectHandIndex(1);
	TestFalse(TEXT("Wrong opening tile disabled"), Left->GetIsEnabled());
	Widget->TrySelectHandIndex(0);
	TestTrue(TEXT("Required opening double enables Left"), Left->GetIsEnabled());
	TestTrue(TEXT("Required opening double enables Right"), Right->GetIsEnabled());

	State->GameplayPhase = EDominoGameplayPhase::TurnInProgress;
	State->LeftOpenPip = 6;
	State->RightOpenPip = 4;
	State->PlayedTileCount = 2;
	Player->PrivateHand = { FDominoTile(3, 1) };
	State->CurrentTimerMode = EDominoPublicTimerMode::Pass;
	State->ServerTimerEndTime = State->GetServerWorldTimeSeconds() + 3.0f;
	Widget->RefreshFromReplicatedState();
	Widget->TrySelectHandIndex(0);
	TestTrue(TEXT("Forced pass communicates waiting"),
		PassText->GetText().ToString().Contains(TEXT("waiting for auto-pass")));
	DominoText::SetLanguage(TEXT("az"),FString());Widget->RefreshFromReplicatedState();
	TestTrue(TEXT("Forced pass communicates waiting in Azerbaijani"),PassText->GetText().ToString().Contains(TEXT("avtomatik keçid")));
	DominoText::SetLanguage(TEXT("en"),FString());Widget->RefreshFromReplicatedState();
	TestFalse(TEXT("Forced pass disables Left"), Left->GetIsEnabled());
	TestFalse(TEXT("Forced pass disables Right"), Right->GetIsEnabled());
	TestTrue(TEXT("Legal manual pass is enabled as an accessible alternative"), Pass->GetIsEnabled());
	TestEqual(TEXT("Manual pass is visible during an active turn"), Pass->GetVisibility(), ESlateVisibility::Visible);
	TestEqual(TEXT("Pass countdown uses server deadline"), Widget->GetTimerSummaryText(), FString(TEXT("[Pass] 3.0 s")));

	State->GameplayPhase = EDominoGameplayPhase::ExtensionVote;
	State->CurrentTimerMode = EDominoPublicTimerMode::None;
	State->bExtensionVoteActive = true;
	State->ProposedMatchTarget = 5;
	State->ServerTimerEndTime = State->GetServerWorldTimeSeconds() + 15.0f;
	Widget->RefreshFromReplicatedState();
	TestEqual(TEXT("Vote panel is actually visible"), Vote->GetVisibility(), ESlateVisibility::Visible);
	TestEqual(TEXT("Vote countdown uses server deadline"), Widget->GetTimerSummaryText(), FString(TEXT("[Vote] 15.0 s")));
	TestFalse(TEXT("Vote phase disables placement"), Left->GetIsEnabled());
	State->bExtensionVoteActive = false;
	State->GameplayPhase = EDominoGameplayPhase::MatchComplete;
	Widget->RefreshFromReplicatedState();
	TestEqual(TEXT("Inactive vote panel is collapsed"), Vote->GetVisibility(), ESlateVisibility::Collapsed);
	TestTrue(TEXT("Inactive timer text is cleared"), Widget->GetTimerSummaryText().IsEmpty());

	Widget->InitializeWithState(nullptr, nullptr, nullptr);
	TestFalse(TEXT("Missing state disables Left"), Left->GetIsEnabled());
	TestFalse(TEXT("Missing state disables Right"), Right->GetIsEnabled());
	TestTrue(TEXT("Missing state clears pass message"), PassText->GetText().IsEmpty());
	TestEqual(TEXT("Missing state shows connection status"), Widget->GetTurnIndicatorText(), FString(TEXT("Connecting...")));
	DestroyTestWorld(World);
	return true;
}
#endif
