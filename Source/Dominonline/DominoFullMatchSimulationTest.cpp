#if WITH_DEV_AUTOMATION_TESTS
#include "DominoGameMode.h"
#include "DominoGameState.h"
#include "DominoImmediateLockRules.h"
#include "DominoOfflineBotRules.h"
#include "DominoSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/UnrealType.h"

struct FDominoFullMatchSimulationTestAccessor
{
	static void Attach(ADominoGameMode& Mode, ADominoGameState& State)
	{
		Mode.TestGameStateOverride = &State;
	}

	static void ConfigureIntentionalBots(ADominoGameMode& Mode, bool bEnabled)
	{
		for (int32 Seat = 0; Seat < FDominoConnectionRules::PlayerCount; ++Seat)
			Mode.bIntentionalBotSeats[Seat] = bEnabled;
		if (bEnabled) Mode.SetOfflineBotDifficulty(EDominoOfflineBotDifficulty::Hard);
		Mode.RefreshPublicGameState();
	}

	static bool SeedNearMatchThreshold(ADominoGameMode& Mode)
	{
		FDominoHandOutcome NearThreshold;
		NearThreshold.Type = EDominoHandOutcomeType::NormalWin;
		NearThreshold.WinningTeam = EDominoTeam::TeamA;
		NearThreshold.BaseAward = 100;
		NearThreshold.FinalAwardedPoints = 100;
		const auto Result = Mode.SetScoreState.ApplyHandOutcome(NearThreshold);
		Mode.RefreshPublicGameState();
		return Result.IsSuccess() && Mode.GetAuthoritativeSetScore().GetTeamAScore() == 100;
	}
};

namespace DominoFullMatchSimulation
{
	struct FMatchMetrics
	{
		int32 Actions = 0;
		int32 AcceptedMoves = 0;
		int32 Passes = 0;
		int32 DoublesPlayed = 0;
		int32 BlockedHands = 0;
		int32 CompletedHands = 0;
		int32 RejectedBotCandidates = 0;
		int32 InjectedRejections = 0;
		int32 Reconnects = 0;
		int32 BotDecisions = 0;
		int32 Winner = INDEX_NONE;
		double DecisionMilliseconds = 0.0;
		double MaxDecisionMilliseconds = 0.0;
		FString Trace;
	};

	UWorld* CreateWorld()
	{
		UWorld* World = NewObject<UWorld>(GetTransientPackage());
		World->WorldType = EWorldType::GamePreview;
		GEngine->CreateNewWorldContext(World->WorldType).SetCurrentWorld(World);
		World->InitializeNewWorld(UWorld::InitializationValues()
			.AllowAudioPlayback(false)
			.CreatePhysicsScene(false)
			.RequiresHitProxies(false)
			.CreateNavigation(false)
			.CreateAISystem(false)
			.ShouldSimulatePhysics(false)
			.SetTransactional(false));
		World->GetTimerManager().Tick(.001f);
		return World;
	}

	void DestroyWorld(UWorld* World)
	{
		if (!World) return;
		World->CleanupWorld();
		GEngine->DestroyWorldContext(World);
		World->ReleasePhysicsScene();
	}

	int32 TileKey(const FDominoTile& Tile)
	{
		return FMath::Min(Tile.Left, Tile.Right) * 7 + FMath::Max(Tile.Left, Tile.Right);
	}

	bool CheckOwnershipAndPublicState(
		FAutomationTestBase& Test,
		const ADominoGameMode& Mode,
		const ADominoGameState& State,
		int32 Seed,
		int32 Action,
		FString& OutFailure)
	{
		TSet<int32> SeenTiles;
		const FDominoBoard& Board = Mode.GetAuthoritativeBoard();
		for (const FDominoBoardTile& Played : Board.GetPlayedTiles())
		{
			if (!Played.PhysicalTile.IsValid())
			{
				OutFailure = FString::Printf(TEXT("seed %d action %d: invalid physical tile on board"), Seed, Action);
				return false;
			}
			const int32 Key = TileKey(Played.PhysicalTile);
			if (SeenTiles.Contains(Key))
			{
				OutFailure = FString::Printf(TEXT("seed %d action %d: duplicate board tile key %d"), Seed, Action, Key);
				return false;
			}
			SeenTiles.Add(Key);
		}
		for (int32 Seat = 0; Seat < 4; ++Seat)
		{
			TArray<FDominoTile> Hand;
			if (!Mode.GetServerHandForSeat(Seat, Hand))
			{
				OutFailure = FString::Printf(TEXT("seed %d action %d: missing hand owner %d"), Seed, Action, Seat);
				return false;
			}
			for (const FDominoTile& Tile : Hand)
			{
				if (!Tile.IsValid())
				{
					OutFailure = FString::Printf(TEXT("seed %d action %d: invalid tile in hand %d"), Seed, Action, Seat);
					return false;
				}
				const int32 Key = TileKey(Tile);
				if (SeenTiles.Contains(Key))
				{
					OutFailure = FString::Printf(TEXT("seed %d action %d: duplicate tile ownership key %d"), Seed, Action, Key);
					return false;
				}
				SeenTiles.Add(Key);
			}
		}
		if (SeenTiles.Num() != 28 || Mode.GetTotalServerTileCount() != 28)
		{
			OutFailure = FString::Printf(TEXT("seed %d action %d: inventory is %d unique / %d authoritative, expected 28"),
				Seed, Action, SeenTiles.Num(), Mode.GetTotalServerTileCount());
			return false;
		}
		if (!Board.IsEmpty() && (Board.GetLeftOpenPip() < 0 || Board.GetLeftOpenPip() > 6
			|| Board.GetRightOpenPip() < 0 || Board.GetRightOpenPip() > 6))
		{
			OutFailure = FString::Printf(TEXT("seed %d action %d: impossible board endpoint"), Seed, Action);
			return false;
		}
		if (Mode.GetAuthoritativeSetScore().GetTeamAScore() < 0
			|| Mode.GetAuthoritativeSetScore().GetTeamBScore() < 0
			|| State.TeamASetScore < 0 || State.TeamBSetScore < 0)
		{
			OutFailure = FString::Printf(TEXT("seed %d action %d: negative team score"), Seed, Action);
			return false;
		}
		if (Mode.GetGameplayPhase() != EDominoGameplayPhase::MatchComplete
			&& (Mode.GetCurrentPlayerIndex() < 0 || Mode.GetCurrentPlayerIndex() >= 4))
		{
			OutFailure = FString::Printf(TEXT("seed %d action %d: live match has no valid turn owner"), Seed, Action);
			return false;
		}
		if (!Mode.GetAuthoritativeMatchState().IsMatchComplete()
			&& (FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("ServerHands"))
				|| FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("AllHands"))))
		{
			OutFailure = TEXT("public GameState exposes a private hand property");
			return false;
		}
		return true;
	}

	bool SimulateMatch(
		FAutomationTestBase& Test,
		ADominoGameMode& Mode,
		ADominoGameState& State,
		int32 Seed,
		int32 MatchIndex,
		bool bAllBotSeats,
		bool bInjectReconnect,
		bool bInjectRejectedAction,
		bool bSeedNearThreshold,
		FMatchMetrics& OutMetrics,
		FString& OutFailure)
	{
		FDominoFullMatchSimulationTestAccessor::ConfigureIntentionalBots(Mode, bAllBotSeats);
		const FDominoGameFlowResult Start = Mode.StartDominoMatch(3, FRandomStream(Seed));
		if (!Start.IsSuccess())
		{
			OutFailure = FString::Printf(TEXT("seed %d: StartDominoMatch failed (%d)"), Seed, static_cast<int32>(Start.Failure));
			return false;
		}
		if (bSeedNearThreshold && !FDominoFullMatchSimulationTestAccessor::SeedNearMatchThreshold(Mode))
		{
			OutFailure = FString::Printf(TEXT("seed %d: could not seed the existing score state to 100"), Seed);
			return false;
		}

		FRandomStream ChoiceRandom(Seed ^ 0x51A7);
		int32 PreviousHandSerial = State.LastHandResult.Serial;
		OutMetrics.Trace = FString::Printf(TEXT("seed=%d;target=3;"), Seed);
		for (int32 Action = 0; Action < 10000 && Mode.GetGameplayPhase() != EDominoGameplayPhase::MatchComplete; ++Action)
		{
			if (Mode.GetGameplayPhase() == EDominoGameplayPhase::ExtensionVote)
			{
				for (int32 VoteSeat = 0; VoteSeat < FDominoConnectionRules::PlayerCount; ++VoteSeat)
				{
					const FDominoGameFlowResult Vote = Mode.SubmitExtensionVote(VoteSeat, EDominoExtensionVote::Yes);
					if (!Vote.IsSuccess())
					{
						OutFailure = FString::Printf(TEXT("seed %d action %d: extension vote for seat %d failed (%d)"),
							Seed, Action, VoteSeat, static_cast<int32>(Vote.Failure));
						break;
					}
					OutMetrics.Trace += FString::Printf(TEXT("extension-yes-seat-%d-target-%d;"),
						VoteSeat, Mode.GetAuthoritativeMatchState().GetTargetMatchWins());
					++OutMetrics.Actions;
					if (!CheckOwnershipAndPublicState(Test, Mode, State, Seed, Action, OutFailure)) break;
					if (Mode.GetGameplayPhase() != EDominoGameplayPhase::ExtensionVote) break;
				}
				if (!OutFailure.IsEmpty()) break;
				if (Mode.GetGameplayPhase() == EDominoGameplayPhase::ExtensionVote)
				{
					OutFailure = FString::Printf(TEXT("seed %d action %d: four unanimous extension votes did not resolve"), Seed, Action);
					break;
				}
				continue;
			}

			const int32 Seat = Mode.GetCurrentPlayerIndex();
			if (Seat < 0 || Seat >= 4)
			{
				OutFailure = FString::Printf(TEXT("seed %d action %d: invalid current seat %d"), Seed, Action, Seat);
				break;
			}

			if (bInjectRejectedAction && OutMetrics.InjectedRejections == 0)
			{
				const int32 BoardBefore = Mode.GetAuthoritativeBoard().GetPlayedTileCount();
				const int32 TurnBefore = Mode.GetCurrentPlayerIndex();
				const int32 TotalBefore = Mode.GetTotalServerTileCount();
				const FDominoGameFlowResult Rejected = Mode.TryPlayTile((Seat + 1) % 4, 0, EDominoBoardSide::Left);
				if (Rejected.IsSuccess() || Mode.GetAuthoritativeBoard().GetPlayedTileCount() != BoardBefore
					|| Mode.GetCurrentPlayerIndex() != TurnBefore || Mode.GetTotalServerTileCount() != TotalBefore)
				{
					OutFailure = FString::Printf(TEXT("seed %d: out-of-turn rejection mutated authoritative match state"), Seed);
					break;
				}
				++OutMetrics.InjectedRejections;
				OutMetrics.Trace += TEXT("reject-out-of-turn;");
			}

			if (bInjectReconnect && OutMetrics.Reconnects < 3 && Action >= 4 + OutMetrics.Reconnects * 16)
			{
				if (!Mode.HandlePlayerDisconnected(Seat).IsSuccess() || !Mode.ShouldBotActForCurrentTurn(Seat)
					|| !Mode.HandlePlayerReconnected(Seat).IsSuccess() || Mode.ShouldBotActForCurrentTurn(Seat))
				{
					OutFailure = FString::Printf(TEXT("seed %d: disconnect/reconnect did not restore the current seat cleanly"), Seed);
					break;
				}
				++OutMetrics.Reconnects;
				OutMetrics.Trace += FString::Printf(TEXT("reconnect-seat-%d;"), Seat);
			}

			TArray<FDominoTile> OwnHand;
			if (!Mode.GetServerHandForSeat(Seat, OwnHand))
			{
				OutFailure = FString::Printf(TEXT("seed %d action %d: current seat hand missing"), Seed, Action);
				break;
			}
			const FDominoBoard& Board = Mode.GetAuthoritativeBoard();
			FDominoOfflineBotContext Context;
			Context.ActingSeat = Seat;
			for (int32 PublicSeat = 0; PublicSeat < 4; ++PublicSeat)
				Context.PublicHandCounts.Add(Mode.GetServerHandTileCount(PublicSeat));
			if (Board.IsEmpty() && Mode.GetActiveHandStart().bMandatoryStartingDouble
				&& Mode.GetActiveHandStart().RequiredStartingDouble.IsSet())
			{
				const FDominoTile& Required = Mode.GetActiveHandStart().RequiredStartingDouble.GetValue();
				Context.RequiredOpeningDoubleId = TileKey(Required);
			}

			const double DecisionStart = FPlatformTime::Seconds();
			const FDominoOfflineBotChoice Choice = FDominoOfflineBotRules::ChooseMove(
				Board, OwnHand, Context,
				static_cast<EDominoOfflineBotDifficulty>((MatchIndex + Seed) % 3), ChoiceRandom);
			++OutMetrics.BotDecisions;
			const double DecisionMs = (FPlatformTime::Seconds() - DecisionStart) * 1000.0;
			OutMetrics.DecisionMilliseconds += DecisionMs;
			OutMetrics.MaxDecisionMilliseconds = FMath::Max(OutMetrics.MaxDecisionMilliseconds, DecisionMs);

			if (!Choice.bHasMove)
			{
				if (Board.HasAnyLegalMove(OwnHand))
				{
					OutFailure = FString::Printf(TEXT("seed %d action %d: bot passed despite a legal board move"), Seed, Action);
					break;
				}
				const FDominoGameFlowResult Pass = Mode.TryPass(Seat);
				if (!Pass.IsSuccess())
				{
					OutFailure = FString::Printf(TEXT("seed %d action %d: legal pass was rejected (%d)"), Seed, Action, static_cast<int32>(Pass.Failure));
					break;
				}
				++OutMetrics.Passes;
				OutMetrics.Trace += FString::Printf(TEXT("pass-seat-%d;"), Seat);
			}
			else
			{
				const bool bLegalChoice = OwnHand.IsValidIndex(Choice.HandTileIndex)
					&& (Board.IsEmpty()
						? (Context.RequiredOpeningDoubleId == INDEX_NONE
							|| TileKey(OwnHand[Choice.HandTileIndex]) == Context.RequiredOpeningDoubleId)
						: Board.CanPlace(OwnHand[Choice.HandTileIndex], Choice.Side));
				if (!bLegalChoice)
				{
					OutFailure = FString::Printf(TEXT("seed %d action %d: bot returned an illegal tile/side"), Seed, Action);
					break;
				}
				const FDominoTile ChosenTile = OwnHand[Choice.HandTileIndex];
				const int32 BoardCountBeforeMove = Board.GetPlayedTileCount();
				const int32 HandSerialBeforeMove = State.LastHandResult.Serial;
				const FDominoGameFlowResult Move = Mode.TryPlayTile(Seat, Choice.HandTileIndex, Choice.Side);
				if (Move.IsSuccess())
				{
					const FDominoTile Played = ChosenTile;
					++OutMetrics.AcceptedMoves;
					if (Played.Left == Played.Right) ++OutMetrics.DoublesPlayed;
					OutMetrics.Trace += FString::Printf(TEXT("play-seat-%d-tile-%d-%d-side-%d;"),
						Seat, Played.Left, Played.Right, static_cast<int32>(Choice.Side));
				}
				else
				{
					// The existing tie-carry authority may reject a locally legal immediate lock.
					// Use its timeout resolver for the same seat; never accept a local override.
					++OutMetrics.RejectedBotCandidates;
					const FDominoGameFlowResult Fallback = Mode.ResolveMoveTimeout(Seat, true, ChoiceRandom);
					if (!Fallback.IsSuccess())
					{
						OutFailure = FString::Printf(TEXT("seed %d action %d: rejected bot candidate had no authoritative fallback (seat=%d tileIndex=%d side=%d moveFailure=%d turnFailure=%d fallbackFailure=%d phase=%d currentSeat=%d)"),
							Seed, Action, Seat, Choice.HandTileIndex, static_cast<int32>(Choice.Side),
							static_cast<int32>(Move.Failure), static_cast<int32>(Move.TurnFailure),
							static_cast<int32>(Fallback.Failure), static_cast<int32>(Mode.GetGameplayPhase()),
							Mode.GetCurrentPlayerIndex());
						break;
					}
					FDominoTile Played;
					const FDominoBoard& BoardAfterFallback = Mode.GetAuthoritativeBoard();
					if (BoardAfterFallback.GetPlayedTileCount() > BoardCountBeforeMove)
					{
						Played = BoardAfterFallback.GetPlayedTiles().Last().PhysicalTile;
					}
					else if (State.LastHandResult.Serial > HandSerialBeforeMove
						&& !State.LastHandResult.FinalBoard.IsEmpty())
					{
						const FDominoPublicBoardTile& Last = State.LastHandResult.FinalBoard.Last();
						Played = FDominoTile(Last.LeftPip, Last.RightPip);
					}
					++OutMetrics.AcceptedMoves;
					if (Played.IsValid() && Played.Left == Played.Right) ++OutMetrics.DoublesPlayed;
					OutMetrics.Trace += FString::Printf(TEXT("fallback-seat-%d-tile-%d-%d;"), Seat, Played.Left, Played.Right);
				}
			}

			++OutMetrics.Actions;
			if (!CheckOwnershipAndPublicState(Test, Mode, State, Seed, Action, OutFailure)) break;
			if (State.LastHandResult.Serial > PreviousHandSerial)
			{
				PreviousHandSerial = State.LastHandResult.Serial;
				++OutMetrics.CompletedHands;
				if (State.LastHandResult.Summary.Reason == EDominoHandEndReason::BlockedWin
					|| State.LastHandResult.Summary.Reason == EDominoHandEndReason::EqualityCarry)
					++OutMetrics.BlockedHands;
				OutMetrics.Trace += FString::Printf(TEXT("hand-%d-reason-%d-score-%d-%d;"), OutMetrics.CompletedHands,
					static_cast<int32>(State.LastHandResult.Summary.Reason),
					Mode.GetAuthoritativeSetScore().GetTeamAScore(), Mode.GetAuthoritativeSetScore().GetTeamBScore());
			}
		}

		if (OutFailure.IsEmpty() && Mode.GetGameplayPhase() != EDominoGameplayPhase::MatchComplete)
			OutFailure = FString::Printf(TEXT("seed %d: exceeded 10000 actions without match completion"), Seed);
		if (!OutFailure.IsEmpty()) return false;
		const TOptional<EDominoTeam> Winner = Mode.GetAuthoritativeMatchState().GetWinningTeam();
		if (!Winner.IsSet() || !Mode.GetAuthoritativeMatchState().IsMatchComplete())
		{
			OutFailure = FString::Printf(TEXT("seed %d: completed phase without an authoritative winner"), Seed);
			return false;
		}
		OutMetrics.Winner = static_cast<int32>(Winner.GetValue());
		OutMetrics.Trace += FString::Printf(TEXT("winner=%d;matchwins=%d-%d;"), OutMetrics.Winner,
			Mode.GetAuthoritativeMatchState().GetTeamAMatchWins(), Mode.GetAuthoritativeMatchState().GetTeamBMatchWins());
		return true;
	}

	void SaveSanitizedFailureTrace(int32 Seed, const FString& Trace, const FString& Failure)
	{
		const FString Directory = FPaths::ProjectSavedDir() / TEXT("Phase9");
		IFileManager::Get().MakeDirectory(*Directory, true);
		const FString Name = FString::Printf(TEXT("FailedMatchSeed_%d_%s.txt"), Seed, *FDateTime::Now().ToString(TEXT("%H%M%S")));
		FFileHelper::SaveStringToFile(FString::Printf(TEXT("seed=%d\nfailure=%s\npublic_trace=%s\n"), Seed, *Failure, *Trace),
			*(Directory / Name));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFullMatchSimulationTest,
	"Dominonline.Simulation.FullMatchBatch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoFullMatchSimulationTest::RunTest(const FString&)
{
	using namespace DominoFullMatchSimulation;
	int32 RequestedMatches = 10;
	FParse::Value(FCommandLine::Get(), TEXT("Phase9Matches="), RequestedMatches);
	RequestedMatches = FMath::Clamp(RequestedMatches, 1, 100);
	const double BatchStart = FPlatformTime::Seconds();
	UWorld* World = CreateWorld();
	auto* Mode = World ? World->SpawnActor<ADominoGameMode>() : nullptr;
	auto* State = World ? World->SpawnActor<ADominoGameState>() : nullptr;
	if (!TestNotNull(TEXT("Simulation world exists"), World)
		|| !TestNotNull(TEXT("Authoritative GameMode exists"), Mode)
		|| !TestNotNull(TEXT("Public GameState exists"), State))
	{
		DestroyWorld(World);
		return false;
	}
	FDominoFullMatchSimulationTestAccessor::Attach(*Mode, *State);
	TestNull(TEXT("Public state has no replicated hidden-hand collection"),
		FindFProperty<FProperty>(ADominoGameState::StaticClass(), TEXT("ServerHands")));

	int32 Completed = 0, TotalActions = 0, TotalPasses = 0, Doubles = 0, Blocked = 0;
	int32 RejectedCandidates = 0, InjectedRejections = 0, Reconnects = 0, BotDecisions = 0;
	int32 TeamAWins = 0, TeamBWins = 0;
	double TotalDecisionMs = 0.0, MaxDecisionMs = 0.0;
	FString DeterministicReference;
	bool bAllStable = true;
	for (int32 Index = 0; Index < RequestedMatches; ++Index)
	{
		const int32 Seed = 900001 + Index;
		const bool bBotSeats = Index == 6;
		const bool bReconnect = Index == 4;
		const bool bRejectedAction = Index == 5;
		const bool bNearThreshold = Index == 7;
		FMatchMetrics Metrics;
		FString Failure;
		if (!SimulateMatch(*this, *Mode, *State, Seed, Index, bBotSeats, bReconnect,
			bRejectedAction, bNearThreshold, Metrics, Failure))
		{
			AddError(Failure);
			SaveSanitizedFailureTrace(Seed, Metrics.Trace, Failure);
			bAllStable = false;
			break;
		}
		++Completed;
		TotalActions += Metrics.Actions;
		TotalPasses += Metrics.Passes;
		Doubles += Metrics.DoublesPlayed;
		Blocked += Metrics.BlockedHands;
		RejectedCandidates += Metrics.RejectedBotCandidates;
		InjectedRejections += Metrics.InjectedRejections;
		Reconnects += Metrics.Reconnects;
		BotDecisions += Metrics.BotDecisions;
		TeamAWins += Metrics.Winner == 0 ? 1 : 0;
		TeamBWins += Metrics.Winner == 1 ? 1 : 0;
		TotalDecisionMs += Metrics.DecisionMilliseconds;
		MaxDecisionMs = FMath::Max(MaxDecisionMs, Metrics.MaxDecisionMilliseconds);
		if (Index == 0) DeterministicReference = Metrics.Trace;
	}

	if (bAllStable && Completed > 0)
	{
		FMatchMetrics Replay;
		FString Failure;
		if (!SimulateMatch(*this, *Mode, *State, 900001, 0, false, false, false, false, Replay, Failure))
		{
			AddError(Failure);
			SaveSanitizedFailureTrace(900001, Replay.Trace, Failure);
			bAllStable = false;
		}
		else
		{
			TestEqual(TEXT("Seed 900001 complete-match replay is identical"), Replay.Trace, DeterministicReference);
		}
	}
	const double ElapsedSeconds = FPlatformTime::Seconds() - BatchStart;
	const double AverageDecisionMs = BotDecisions > 0 ? TotalDecisionMs / BotDecisions : 0.0;
	AddInfo(FString::Printf(TEXT("matches=%d/%d actions=%d passes=%d doubles=%d blocked_hands=%d rejected_bot_candidates=%d injected_rejections=%d reconnects=%d bot_decisions=%d wins=%d-%d bot_decision_ms_total=%.3f bot_decision_ms_avg=%.6f bot_decision_ms_max=%.4f elapsed_s=%.3f"),
		Completed, RequestedMatches, TotalActions, TotalPasses, Doubles, Blocked, RejectedCandidates,
		InjectedRejections, Reconnects, BotDecisions, TeamAWins, TeamBWins, TotalDecisionMs, AverageDecisionMs,
		MaxDecisionMs, ElapsedSeconds));
	TestEqual(TEXT("Every requested seeded match reached an authoritative match winner"), Completed, RequestedMatches);
	if (bAllStable && Completed == RequestedMatches && RequestedMatches >= 10)
	{
		TestTrue(TEXT("Multi-PASS scenario occurred in the seeded batch"), TotalPasses >= 2);
		TestTrue(TEXT("At least one blocked round occurred in the seeded batch"), Blocked > 0);
		TestTrue(TEXT("Doubles were played across the seeded match batch"), Doubles > 0);
		TestEqual(TEXT("Rejected-action scenario preserved state"), InjectedRejections, 1);
		TestEqual(TEXT("Three repeated reconnect cycles restored control"), Reconnects, 3);
	}
	TestTrue(TEXT("Simulation stayed inside the 60 second resource budget"), ElapsedSeconds < 60.0);
	DestroyWorld(World);
	return bAllStable;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoFastMatchIsolatedCompletionTest,
	"Dominonline.FastMatch.Isolated.GameModeCompletion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoFastMatchIsolatedCompletionTest::RunTest(const FString&)
{
	using namespace DominoFullMatchSimulation;
	UWorld* World = CreateWorld();
	ADominoGameMode* Mode = World ? World->SpawnActor<ADominoGameMode>() : nullptr;
	ADominoGameState* State = World ? World->SpawnActor<ADominoGameState>() : nullptr;
	if (!TestNotNull(TEXT("Transient fast-match world exists"), World)
		|| !TestNotNull(TEXT("Authoritative GameMode exists"), Mode)
		|| !TestNotNull(TEXT("Public GameState exists"), State))
	{
		DestroyWorld(World);
		return false;
	}

	TestTrue(TEXT("Harness uses a non-PIE transient world"), World->WorldType == EWorldType::GamePreview);
	TestNull(TEXT("Harness has no GameInstance for account/reward persistence"), World->GetGameInstance());
	TestNull(TEXT("Harness creates no real local player controller"), World->GetFirstPlayerController());
	FDominoFullMatchSimulationTestAccessor::Attach(*Mode, *State);

	FMatchMetrics Metrics;
	FString Failure;
	const bool bCompleted = SimulateMatch(*this, *Mode, *State, 920001, 0,
		true, false, false, false, Metrics, Failure);
	if (!bCompleted) AddError(Failure);
	TestTrue(TEXT("Real authoritative rules reach match complete in the isolated harness"),
		bCompleted && Mode->GetAuthoritativeMatchState().IsMatchComplete()
		&& Mode->GetGameplayPhase() == EDominoGameplayPhase::MatchComplete);
	TestTrue(TEXT("A valid authoritative winner is recorded"), Metrics.Winner == 0 || Metrics.Winner == 1);
	AddInfo(TEXT("This harness verifies GameMode completion only; the project has no local persistent reward pipeline to exercise."));
	DestroyWorld(World);
	return bCompleted;
}
#endif
