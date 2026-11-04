// Test-only accessors reach private members, so the whole file is excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoGameMode.h"

#include "DominoSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoGameFlowTest,
	"Dominonline.DominoGameFlow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

struct FDominoGameFlowTestAccessor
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

	static void ResetSetAndTie(ADominoGameMode& Mode)
	{
		Mode.SetScoreState.Reset();
		Mode.TieCarryState.Reset();
	}

	static void ApplySetPoints(ADominoGameMode& Mode, EDominoTeam Team, int32 Points)
	{
		// This legacy flow suite injects completed physical-set scores directly.
		// Mark that synthetic fixture as already beyond the new match's first
		// official score so these assertions continue testing the normal set loop.
		if (Points > 0 && Mode.Initial13PointRule.IsActive())
		{
			Mode.Initial13PointRule.ResetForNewMatch(1, 0);
		}
		FDominoHandOutcome Outcome;
		Outcome.Type = EDominoHandOutcomeType::NormalWin;
		Outcome.WinningTeam = Team;
		Outcome.BaseAward = Points;
		Outcome.FinalAwardedPoints = Points;
		Mode.SetScoreState.ApplyHandOutcome(Outcome);
	}

	static void ApplyMatchWins(ADominoGameMode& Mode, EDominoTeam Team, int32 Wins)
	{
		FDominoSetResult Result;
		Result.bIsSetComplete = true;
		Result.WinningTeam = Team;
		Result.TeamAScore = Team == EDominoTeam::TeamA ? 101 : 1;
		Result.TeamBScore = Team == EDominoTeam::TeamB ? 101 : 1;
		Result.MatchWinsAwarded = Wins;
		Result.bIsSpecial101To0 = Wins == 2;
		Mode.MatchState.ApplySetResult(Result);
	}

	static FDominoGameFlowResult CompletePhysicalSet(ADominoGameMode& Mode)
	{
		return Mode.CompletePhysicalSet();
	}

	static FDominoGameFlowResult ResolvePreparedAction(
		ADominoGameMode& Mode,
		int32 ActingPlayer,
		FDominoBoard Board,
		TArray<TArray<FDominoTile>> Hands,
		FDominoTurnState TurnState)
	{
		return Mode.CompleteSuccessfulAction(
			ActingPlayer,
			false,
			MoveTemp(Board),
			MoveTemp(Hands),
			MoveTemp(TurnState));
	}
};

namespace DominoGameFlowTestPrivate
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

	int32 FindTileIndex(const TArray<FDominoTile>& Hand, const FDominoTile& Tile)
	{
		return Hand.IndexOfByKey(Tile);
	}

	bool FindLegalMove(
		const FDominoBoard& Board,
		const TArray<FDominoTile>& Hand,
		int32& OutTileIndex,
		EDominoBoardSide& OutSide)
	{
		for (int32 TileIndex = 0; TileIndex < Hand.Num(); ++TileIndex)
		{
			for (const EDominoBoardSide Side : {EDominoBoardSide::Left, EDominoBoardSide::Right})
			{
				if (Board.CanPlace(Hand[TileIndex], Side))
				{
					OutTileIndex = TileIndex;
					OutSide = Side;
					return true;
				}
			}
		}
		return false;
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
}

bool FDominoGameFlowTest::RunTest(const FString& Parameters)
{
	using namespace DominoGameFlowTestPrivate;

	UWorld* World = CreateTestWorld();
	ADominoGameMode* Mode = World->SpawnActor<ADominoGameMode>();
	ADominoGameState* PublicState = World->SpawnActor<ADominoGameState>();
	if (!TestNotNull(TEXT("Fixture: authoritative GameMode spawned"), Mode)
		|| !TestNotNull(TEXT("Fixture: public GameState spawned"), PublicState))
	{
		DestroyTestWorld(World);
		return false;
	}
	FDominoGameFlowTestAccessor::AttachPublicState(*Mode, *PublicState);

	// Deterministic authoritative initialization and mandatory first opening.
	{
		const FDominoGameFlowResult Start = Mode->StartDominoMatch(3, FRandomStream(1337));
		TestTrue(TEXT("1 Match initializes authoritatively"), Start.IsSuccess());
		TestTrue(TEXT("1 New 0:0 match activates initial-13 phase"), Mode->GetInitial13PointRule().IsActive());
		TestTrue(TEXT("1 Initial-13 diagnostic is replicated to public state"), PublicState->Initial13.bAvailable && PublicState->Initial13.bActive);
		TestEqual(TEXT("2 Exactly four server-only hands exist"), Mode->GetServerHandCount(), 4);
		for (int32 PlayerIndex = 0; PlayerIndex < 4; ++PlayerIndex)
		{
			TestEqual(TEXT("3 Every dealt hand has seven tiles"),
				Mode->GetServerHandTileCount(PlayerIndex), 7);
		}
		TestEqual(TEXT("4 All 28 tiles are accounted for"), Mode->GetTotalServerTileCount(), 28);
		TestTrue(TEXT("5 First physical set requires mandatory double"),
			Mode->GetActiveHandStart().bMandatoryStartingDouble);
		TestTrue(TEXT("5 Required opening is 1-1"),
			Mode->GetActiveHandStart().RequiredStartingDouble.IsSet()
			&& Mode->GetActiveHandStart().RequiredStartingDouble.GetValue() == FDominoTile(1, 1));

		const int32 OpeningPlayer = Mode->GetActiveHandStart().StartingPlayerIndex;
		TestEqual(TEXT("6 Mandatory-double owner owns first turn"),
			Mode->GetCurrentPlayerIndex(), OpeningPlayer);
		const int32 WrongPlayer = (OpeningPlayer + 1) % 4;
		const int32 BoardCountBeforeWrongMove = Mode->GetAuthoritativeBoard().GetPlayedTileCount();
		TestFalse(TEXT("7 Wrong player cannot move"),
			Mode->TryPlayTile(WrongPlayer, 0, EDominoBoardSide::Left).IsSuccess());
		TestEqual(TEXT("7 Wrong-player rejection does not mutate board"),
			Mode->GetAuthoritativeBoard().GetPlayedTileCount(), BoardCountBeforeWrongMove);

		const TArray<FDominoTile>& OpeningHand =
			FDominoGameFlowTestAccessor::Hands(*Mode)[OpeningPlayer];
		const int32 RequiredIndex = FindTileIndex(OpeningHand, FDominoTile(1, 1));
		TestTrue(TEXT("8 Legal mandatory first move succeeds"),
			Mode->TryPlayTile(OpeningPlayer, RequiredIndex, EDominoBoardSide::Left).IsSuccess());
		TestEqual(TEXT("8 Opening tile reaches board"),
			Mode->GetAuthoritativeBoard().GetPlayedTileCount(), 1);
		TestEqual(TEXT("10 Successful opening advances turn"),
			Mode->GetCurrentPlayerIndex(), (OpeningPlayer + 1) % 4);

		const int32 CountBeforeIllegal = Mode->GetAuthoritativeBoard().GetPlayedTileCount();
		const int32 CurrentBeforeIllegal = Mode->GetCurrentPlayerIndex();
		TestFalse(TEXT("9 Invalid tile move is rejected"),
			Mode->TryPlayTile(CurrentBeforeIllegal, 99, EDominoBoardSide::Left).IsSuccess());
		TestEqual(TEXT("9 Invalid move does not mutate board"),
			Mode->GetAuthoritativeBoard().GetPlayedTileCount(), CountBeforeIllegal);
		TestEqual(TEXT("9 Invalid move does not advance turn"),
			Mode->GetCurrentPlayerIndex(), CurrentBeforeIllegal);

		// Pass blocked seats until a legal mover is current, then verify pass rejection and play.
		for (int32 Attempt = 0; Attempt < 4
			&& !Mode->GetAuthoritativeBoard().HasAnyLegalMove(
				FDominoGameFlowTestAccessor::Hands(*Mode)[Mode->GetCurrentPlayerIndex()]); ++Attempt)
		{
			Mode->TryPass(Mode->GetCurrentPlayerIndex());
		}
		const int32 LegalPlayer = Mode->GetCurrentPlayerIndex();
		TestFalse(TEXT("11 Player with legal tile cannot pass"), Mode->TryPass(LegalPlayer).IsSuccess());
		int32 LegalIndex = INDEX_NONE;
		EDominoBoardSide LegalSide = EDominoBoardSide::Left;
		TestTrue(TEXT("10 Fixture finds legal response"), FindLegalMove(
			Mode->GetAuthoritativeBoard(),
			FDominoGameFlowTestAccessor::Hands(*Mode)[LegalPlayer],
			LegalIndex,
			LegalSide));
		const int32 PlayedBefore = Mode->GetAuthoritativeBoard().GetPlayedTileCount();
		TestTrue(TEXT("10 Legal response succeeds"),
			Mode->TryPlayTile(LegalPlayer, LegalIndex, LegalSide).IsSuccess());
		TestEqual(TEXT("10 Legal response adds one board tile"),
			Mode->GetAuthoritativeBoard().GetPlayedTileCount(), PlayedBefore + 1);
	}

	// Explicit and timeout pass behavior when only later players can move.
	{
		TArray<TArray<FDominoTile>> Hands = MakeHands({
			{FDominoTile(1, 2), FDominoTile(2, 3)},
			{FDominoTile(6, 4), FDominoTile(0, 1)},
			{FDominoTile(6, 3)},
			{FDominoTile(5, 6)}});
		FDominoGameFlowTestAccessor::ConfigureTurn(*Mode, FDominoTile(6, 6), Hands, 0);
		TestTrue(TEXT("12 Player without legal tile can pass"), Mode->TryPass(0).IsSuccess());
		TestEqual(TEXT("12 Pass advances to next player"), Mode->GetCurrentPlayerIndex(), 1);

		FDominoGameFlowTestAccessor::ConfigureTurn(*Mode, FDominoTile(6, 6), Hands, 0);
		TestTrue(TEXT("28 Timeout auto-pass hook succeeds"),
			Mode->ResolvePassTimeout(0, true).IsSuccess());
		TestEqual(TEXT("28 Timeout auto-pass advances turn"), Mode->GetCurrentPlayerIndex(), 1);
	}

	// Deterministic timeout auto-move delegates selection/execution to domain rules.
	{
		TArray<TArray<FDominoTile>> Hands = MakeHands({
			{FDominoTile(6, 5), FDominoTile(6, 4)},
			{FDominoTile(5, 2)},
			{FDominoTile(4, 3)},
			{FDominoTile(3, 6)}});
		FDominoGameFlowTestAccessor::ConfigureTurn(*Mode, FDominoTile(6, 6), Hands, 0);
		const int32 Before = Mode->GetAuthoritativeBoard().GetPlayedTileCount();
		TestTrue(TEXT("29 Timeout auto-move performs legal deterministic move"),
			Mode->ResolveMoveTimeout(0, true, FRandomStream(77)).IsSuccess());
		TestEqual(TEXT("29 Timeout auto-move adds a tile"),
			Mode->GetAuthoritativeBoard().GetPlayedTileCount(), Before + 1);
	}

	// Normal hand completion scores, then the same-set winner opens without a mandatory double.
	{
		Mode->StartDominoMatch(5, FRandomStream(200));
		FDominoGameFlowTestAccessor::ResetSetAndTie(*Mode);
		TArray<TArray<FDominoTile>> Hands = MakeHands({
			{FDominoTile(6, 5)},
			{FDominoTile(1, 2), FDominoTile(2, 3)},
			{FDominoTile(0, 4)},
			{FDominoTile(3, 4)}});
		FDominoGameFlowTestAccessor::ConfigureTurn(*Mode, FDominoTile(6, 6), Hands, 0);
		const int32 ResultSerialBefore = PublicState->LastHandResult.Serial;
		TestTrue(TEXT("13 Normal final-tile play succeeds"),
			Mode->TryPlayTile(0, 0, EDominoBoardSide::Left).IsSuccess());
		TestTrue(TEXT("13 Normal hand completion updates Team A set score"),
			Mode->GetAuthoritativeSetScore().GetTeamAScore() > 0);
		TestEqual(TEXT("17 Previous hand winner opens the next hand"),
			Mode->GetCurrentPlayerIndex(), 0);
		TestFalse(TEXT("18 Mandatory double is not reapplied within same set"),
			Mode->GetActiveHandStart().bMandatoryStartingDouble);
		TestEqual(TEXT("Completed-hand projection increments once after a real resolved move"), PublicState->LastHandResult.Serial, ResultSerialBefore + 1);
		TestEqual(TEXT("Completed-hand projection records authoritative winning team"), PublicState->LastHandResult.WinningTeam, 0);
		TestFalse(TEXT("First qualifying official hand ends initial-13 phase"), Mode->GetInitial13PointRule().IsActive());
		TestTrue(TEXT("Public diagnostic records first committed score"), PublicState->Initial13.bFirstOfficialScoreCommitted && !PublicState->Initial13.bActive);
		TestEqual(TEXT("Completed-hand projection retains winning tile before redeal"), PublicState->LastHandResult.FinalBoard.Num(), 2);
		TestEqual(TEXT("Completed-hand points match authoritative award"), PublicState->LastHandResult.Points, Mode->GetAuthoritativeSetScore().GetTeamAScore());
		TestEqual(TEXT("Authoritative next hand still immediately clears live board"), PublicState->PlayedTileCount, 0);
	}

	// Locked win and locked tie both resolve through the existing outcome pipeline.
	{
		Mode->StartDominoMatch(5, FRandomStream(201));
		FDominoGameFlowTestAccessor::ResetSetAndTie(*Mode);
		TArray<TArray<FDominoTile>> LockedWinHands = MakeHands({
			{FDominoTile(0, 1)},
			{FDominoTile(4, 5)},
			{FDominoTile(1, 1)},
			{FDominoTile(3, 5)}});
		FDominoGameFlowTestAccessor::ConfigureTurn(
			*Mode, FDominoTile(6, 6), LockedWinHands, 0);
		TestTrue(TEXT("14 Locked hand pass resolves successfully"), Mode->TryPass(0).IsSuccess());
		TestTrue(TEXT("14 Locked outcome updates winning set score"),
			Mode->GetAuthoritativeSetScore().GetTeamAScore() > 0);

		FDominoGameFlowTestAccessor::ResetSetAndTie(*Mode);
		TArray<TArray<FDominoTile>> LockedTieHands = MakeHands({
			{FDominoTile(0, 1)},
			{FDominoTile(0, 1)},
			{FDominoTile(2, 2)},
			{FDominoTile(2, 2)}});
		FDominoGameFlowTestAccessor::ConfigureTurn(
			*Mode, FDominoTile(6, 6), LockedTieHands, 0);
		TestTrue(TEXT("15 Locked tie resolves successfully"), Mode->TryPass(0).IsSuccess());
		const int32 PendingCarry = Mode->GetAuthoritativeTieCarry().GetPendingTiePoints();
		TestTrue(TEXT("15 Locked tie creates pending carry"), PendingCarry > 0);

		TArray<TArray<FDominoTile>> CarryWinHands = MakeHands({
			{FDominoTile(6, 5)},
			{FDominoTile(1, 2)},
			{FDominoTile(0, 4)},
			{FDominoTile(3, 4)}});
		FDominoGameFlowTestAccessor::ConfigureTurn(
			*Mode, FDominoTile(6, 6), CarryWinHands, 0);
		TestTrue(TEXT("16 Later normal winner resolves carried tie"),
			Mode->TryPlayTile(0, 0, EDominoBoardSide::Left).IsSuccess());
		TestEqual(TEXT("16 Later winner consumes pending carry"),
			Mode->GetAuthoritativeTieCarry().GetPendingTiePoints(), 0);
		TestTrue(TEXT("16 Award includes more than the pending carry alone"),
			Mode->GetAuthoritativeSetScore().GetTeamAScore() > PendingCarry);
	}

	// Normal and 101-to-0 physical set settlement, including one-cycle advancement.
	{
		Mode->StartDominoMatch(5, FRandomStream(300));
		FDominoGameFlowTestAccessor::ApplySetPoints(*Mode, EDominoTeam::TeamB, 1);
		FDominoGameFlowTestAccessor::ApplySetPoints(*Mode, EDominoTeam::TeamA, 101);
		TestTrue(TEXT("19 Normal completed set classifies/applies"),
			FDominoGameFlowTestAccessor::CompletePhysicalSet(*Mode).IsSuccess());
		TestEqual(TEXT("19 Normal set awards one match win"),
			Mode->GetAuthoritativeMatchState().GetTeamAMatchWins(), 1);
		TestTrue(TEXT("22 Next physical set requires 2-2"),
			Mode->GetActiveHandStart().RequiredStartingDouble.GetValue() == FDominoTile(2, 2));

		Mode->StartDominoMatch(5, FRandomStream(301));
		FDominoGameFlowTestAccessor::ApplySetPoints(*Mode, EDominoTeam::TeamA, 101);
		TestTrue(TEXT("20 Completed 101-0 set applies"),
			FDominoGameFlowTestAccessor::CompletePhysicalSet(*Mode).IsSuccess());
		TestEqual(TEXT("20 101-0 awards two match wins"),
			Mode->GetAuthoritativeMatchState().GetTeamAMatchWins(), 2);
		TestEqual(TEXT("21 101-0 counts as one physical set"),
			Mode->GetCompletedPhysicalSetCount(), 1);
		TestTrue(TEXT("21 101-0 advances required double once"),
			Mode->GetActiveHandStart().RequiredStartingDouble.GetValue() == FDominoTile(2, 2));
	}

	// Match completion rejects all subsequent gameplay commands.
	{
		Mode->StartDominoMatch(3, FRandomStream(400));
		FDominoGameFlowTestAccessor::ApplyMatchWins(*Mode, EDominoTeam::TeamA, 2);
		FDominoGameFlowTestAccessor::ApplySetPoints(*Mode, EDominoTeam::TeamB, 1);
		FDominoGameFlowTestAccessor::ApplySetPoints(*Mode, EDominoTeam::TeamA, 101);
		TestTrue(TEXT("23 Final set completes match"),
			FDominoGameFlowTestAccessor::CompletePhysicalSet(*Mode).IsSuccess());
		TestEqual(TEXT("23 Match enters complete phase"),
			Mode->GetGameplayPhase(), EDominoGameplayPhase::MatchComplete);
		TestFalse(TEXT("23 Completed match rejects tile input"),
			Mode->TryPlayTile(0, 0, EDominoBoardSide::Left).IsSuccess());
		TestFalse(TEXT("23 Completed match rejects pass input"), Mode->TryPass(0).IsSuccess());
	}

	// Near-target tie enters voting; accepted extension preserves wins and resumes.
	{
		Mode->StartDominoMatch(3, FRandomStream(500));
		FDominoGameFlowTestAccessor::ApplyMatchWins(*Mode, EDominoTeam::TeamA, 2);
		FDominoGameFlowTestAccessor::ApplyMatchWins(*Mode, EDominoTeam::TeamB, 1);
		FDominoGameFlowTestAccessor::ApplySetPoints(*Mode, EDominoTeam::TeamA, 1);
		FDominoGameFlowTestAccessor::ApplySetPoints(*Mode, EDominoTeam::TeamB, 101);
		TestTrue(TEXT("24 Tying set completes through coordinator"),
			FDominoGameFlowTestAccessor::CompletePhysicalSet(*Mode).IsSuccess());
		TestEqual(TEXT("24 Eligible 2-2 state enters extension vote"),
			Mode->GetGameplayPhase(), EDominoGameplayPhase::ExtensionVote);
		for (int32 PlayerIndex = 0; PlayerIndex < 4; ++PlayerIndex)
		{
			TestTrue(TEXT("25 Extension Yes submission succeeds"),
				Mode->SubmitExtensionVote(PlayerIndex, EDominoExtensionVote::Yes).IsSuccess());
		}
		TestEqual(TEXT("25 Accepted extension changes target to 4"),
			Mode->GetAuthoritativeMatchState().GetTargetMatchWins(), 4);
		TestEqual(TEXT("25 Accepted extension preserves Team A wins"),
			Mode->GetAuthoritativeMatchState().GetTeamAMatchWins(), 2);
		TestEqual(TEXT("25 Accepted extension preserves Team B wins"),
			Mode->GetAuthoritativeMatchState().GetTeamBMatchWins(), 2);
		TestEqual(TEXT("25 Accepted extension resumes next-set opening"),
			Mode->GetGameplayPhase(), EDominoGameplayPhase::WaitingForOpeningMove);
		TestFalse(TEXT("25 Duplicate resolved vote cannot modify resumed flow"),
			Mode->SubmitExtensionVote(3, EDominoExtensionVote::No).IsSuccess());
	}

	// Authoritative connection state immediately gates current-seat bot eligibility.
	{
		const int32 CurrentPlayer = Mode->GetCurrentPlayerIndex();
		TestTrue(TEXT("26 Current player disconnect succeeds"),
			Mode->HandlePlayerDisconnected(CurrentPlayer).IsSuccess());
		TestTrue(TEXT("26 Disconnected current player exposes bot eligibility"),
			Mode->ShouldBotActForCurrentTurn(CurrentPlayer));
		TestTrue(TEXT("27 Current player reconnect succeeds"),
			Mode->HandlePlayerReconnected(CurrentPlayer).IsSuccess());
		TestFalse(TEXT("27 Reconnect immediately removes bot eligibility"),
			Mode->ShouldBotActForCurrentTurn(CurrentPlayer));
	}

	// Public state projection is synchronized and structurally cannot replicate hands.
	{
		TestEqual(TEXT("Public state mirrors phase"),
			PublicState->GameplayPhase, Mode->GetGameplayPhase());
		TestEqual(TEXT("Public state mirrors match target"),
			PublicState->MatchTarget, Mode->GetAuthoritativeMatchState().GetTargetMatchWins());
		TestNull(TEXT("30 Public GameState has no ServerHands property"),
			FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("ServerHands")));
		TestNull(TEXT("30 Public GameState has no AllHands property"),
			FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("AllHands")));
	}

	DestroyTestWorld(World);
	return true;
}
#endif
