// Test-only accessors reach private members, so the whole file is excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoGameMode.h"
#include "DominoGameState.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoPrototypeHUDWidget.h"
#include "Domino3DPrototype.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoPrototypeRuntimeTest,
	"Dominonline.DominoPrototypeRuntime",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

struct FDominoPrototypeRuntimeTestAccessor
{
	static void ProcessBotAction(ADominoGameMode* Mode)
	{
		Mode->ExecuteBotAction();
	}

	static FDominoGameFlowResult ProcessTurnTimeout(ADominoGameMode* Mode)
	{
		int32 CurrentPlayer = Mode->TurnState.GetCurrentPlayerIndex();
		FDominoTurnTimerResult Decision = Mode->GetCurrentTurnTimerDecision();
		if (Decision.bPassTimerApplies)
		{
			return Mode->ResolvePassTimeout(CurrentPlayer, true);
		}
		else if (Decision.bNormalTimerApplies)
		{
			return Mode->ResolveMoveTimeout(CurrentPlayer, true, Mode->DealRandomStream);
		}
		FDominoGameFlowResult Result;
		Result.Failure = EDominoGameFlowFailure::TurnActionFailed;
		return Result;
	}

		static FDominoGameFlowResult ProcessVoteTimeout(ADominoGameMode* Mode)
	{
		return Mode->ResolveExtensionVoteTimeout();
	}

	static FTimerHandle& GetTurnTimer(ADominoGameMode* Mode)
	{
		return Mode->TurnTimerHandle;
	}

	static FTimerHandle& GetBotTimer(ADominoGameMode* Mode)
	{
		return Mode->BotActionTimerHandle;
	}

	static FTimerHandle& GetVoteTimer(ADominoGameMode* Mode)
	{
		return Mode->ExtensionVoteTimerHandle;
	}

			static void SetToExtensionVote(ADominoGameMode* Mode)
	{
		Mode->GameplayPhase = EDominoGameplayPhase::SetComplete;
		Mode->MatchState.Reset(3);
		FDominoSetResult SetResultA;
		SetResultA.Failure = EDominoSetResultFailure::None;
		SetResultA.WinningTeam = EDominoTeam::TeamA;
		SetResultA.MatchWinsAwarded = 1;
		Mode->MatchState.ApplySetResult(SetResultA);
		Mode->MatchState.ApplySetResult(SetResultA);

		FDominoSetResult SetResultB;
		SetResultB.Failure = EDominoSetResultFailure::None;
		SetResultB.WinningTeam = EDominoTeam::TeamB;
		SetResultB.MatchWinsAwarded = 1;
		Mode->MatchState.ApplySetResult(SetResultB);
		Mode->MatchState.ApplySetResult(SetResultB);
	}

	static int32 FindLegalTileIndex(ADominoGameMode* Mode, int32 PlayerIndex)
	{
		if (Mode->ActiveHandStart.RequiredStartingDouble.IsSet())
		{
			FDominoTile Req = Mode->ActiveHandStart.RequiredStartingDouble.GetValue();
			return Mode->ServerHands[PlayerIndex].IndexOfByKey(Req);
		}
		for (int32 i = 0; i < Mode->ServerHands[PlayerIndex].Num(); ++i)
		{
			if (Mode->ServerHands[PlayerIndex][i].IsValid()) return i;
		}
		return 0;
	}

	static void JoinController(ADominoGameMode* Mode, APlayerController* PC)
	{
		Mode->HandleControllerJoined(PC);
		Mode->AssignSeatToController(PC);
	}

	static void StartSet(ADominoGameMode* Mode)
	{
		Mode->StartPreparedNextSet();
	}
};

bool FDominoPrototypeRuntimeTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("DominoRuntimeTestWorld"));
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(World);

	FURL URL;
	World->InitializeActorsForPlay(URL);
	World->BeginPlay();

	ADominoGameMode* Mode = World->SpawnActor<ADominoGameMode>();
	ADominoGameState* GameState = World->SpawnActor<ADominoGameState>();
	Mode->GameState = GameState;
	World->SetGameState(GameState);

	TArray<ADominoPlayerController*> PCs;
	for (int i = 0; i < 4; ++i)
	{
		ADominoPlayerController* PC = World->SpawnActor<ADominoPlayerController>();
		ADominoPlayerState* PS = World->SpawnActor<ADominoPlayerState>();
		PC->PlayerState = PS;
		PCs.Add(PC);

		FDominoPrototypeRuntimeTestAccessor::JoinController(Mode, PC);
	}

	// 1. match can start with four seated players
	FDominoPrototypeRuntimeTestAccessor::StartSet(Mode);
	TestEqual(TEXT("Match starts, phase is WaitingForOpeningMove"), GameState->GameplayPhase, EDominoGameplayPhase::WaitingForOpeningMove);

	// 2. first turn runtime timer is scheduled
	FTimerManager& TM = World->GetTimerManager();
	TestTrue(TEXT("Turn timer is active for first turn"), TM.IsTimerActive(FDominoPrototypeRuntimeTestAccessor::GetTurnTimer(Mode)));

	// 3. timer mode matches domain decision
	TestEqual(TEXT("First timer mode is NormalMove"), GameState->CurrentTimerMode, EDominoPublicTimerMode::NormalMove);

	// 4. valid manual move cancels old timer, next turn gets a fresh timer
	int32 FirstPlayer = GameState->CurrentPlayerIndex;
	ADominoPlayerController* FirstPC = PCs[FirstPlayer];
	int32 TileIndex = FDominoPrototypeRuntimeTestAccessor::FindLegalTileIndex(Mode, FirstPlayer);

	Mode->TryPlayTileForController(FirstPC, TileIndex, 0);
	TestEqual(TEXT("Turn advanced"), GameState->GameplayPhase, EDominoGameplayPhase::TurnInProgress);
	TestNotEqual(TEXT("Current player changed"), GameState->CurrentPlayerIndex, FirstPlayer);
	TestTrue(TEXT("Next turn has timer"), TM.IsTimerActive(FDominoPrototypeRuntimeTestAccessor::GetTurnTimer(Mode)));

	// 5. disconnect current player -> becomes bot-controlled, timer swapped
	int32 SecondPlayer = GameState->CurrentPlayerIndex;
	Mode->HandlePlayerDisconnected(SecondPlayer);
	TestFalse(TEXT("Turn timer cleared for bot"), TM.IsTimerActive(FDominoPrototypeRuntimeTestAccessor::GetTurnTimer(Mode)));
	TestTrue(TEXT("Bot action timer active"), TM.IsTimerActive(FDominoPrototypeRuntimeTestAccessor::GetBotTimer(Mode)));

	// 6. reconnect during own turn returns control to real player
	Mode->HandlePlayerReconnected(SecondPlayer);
	TestFalse(TEXT("Bot action timer cleared"), TM.IsTimerActive(FDominoPrototypeRuntimeTestAccessor::GetBotTimer(Mode)));
	TestTrue(TEXT("Turn timer restored"), TM.IsTimerActive(FDominoPrototypeRuntimeTestAccessor::GetTurnTimer(Mode)));

	// 7. timeout normal auto-moves a legal tile
	FDominoGameFlowResult Result = FDominoPrototypeRuntimeTestAccessor::ProcessTurnTimeout(Mode);
	if (!Result.IsSuccess())
	{
		UE_LOG(LogTemp, Error, TEXT("ProcessTurnTimeout FAILED! Reason: %d"), (int32)Result.Failure);
	}
	TestTrue(TEXT("ProcessTurnTimeout Success"), Result.IsSuccess());
	TestNotEqual(TEXT("Timeout auto-moved, turn advanced"), GameState->CurrentPlayerIndex, SecondPlayer);

			// Fast forward hand completion to test extension vote
	for(int i=0; i<4; ++i) Mode->HandlePlayerDisconnected(i);
	int32 StuckCounter = 0;
	while(GameState->GameplayPhase == EDominoGameplayPhase::TurnInProgress && StuckCounter < 100)
	{
		int32 PlayerBefore = GameState->CurrentPlayerIndex;
		FDominoTurnTimerResult Decision = Mode->GetCurrentTurnTimerDecision();
		if (!Decision.IsSuccess())
		{
			UE_LOG(LogTemp, Error, TEXT("ExecuteBotAction BLOCKED! Decision failed: %d"), (int32)Decision.Failure);
		}

		FDominoPrototypeRuntimeTestAccessor::ProcessBotAction(Mode);

		if (PlayerBefore == GameState->CurrentPlayerIndex && GameState->GameplayPhase == EDominoGameplayPhase::TurnInProgress)
		{
			UE_LOG(LogTemp, Error, TEXT("ExecuteBotAction did not advance turn! Current Player: %d, Phase: %d"), PlayerBefore, (int32)GameState->GameplayPhase);
		}

		StuckCounter++;
	}

	// Hand completes
	TestTrue(TEXT("Phase advanced past turn"), GameState->GameplayPhase != EDominoGameplayPhase::TurnInProgress);

		// Test extension vote timeout
	FDominoPrototypeRuntimeTestAccessor::SetToExtensionVote(Mode);
	Mode->BeginExtensionVote();
	TestEqual(TEXT("Phase is ExtensionVote"), GameState->GameplayPhase, EDominoGameplayPhase::ExtensionVote);
	TestTrue(TEXT("Vote timer active"), TM.IsTimerActive(FDominoPrototypeRuntimeTestAccessor::GetVoteTimer(Mode)));
	TestTrue(TEXT("Public vote deadline matches the actual server timer"),
		FMath::IsNearlyEqual(GameState->ServerTimerEndTime - GameState->GetServerWorldTimeSeconds(),
			TM.GetTimerRemaining(FDominoPrototypeRuntimeTestAccessor::GetVoteTimer(Mode)), 0.01f));
	TestTrue(TEXT("Public vote deadline is in the future"),
		GameState->ServerTimerEndTime > GameState->GetServerWorldTimeSeconds());

	FDominoGameFlowResult VoteRes = FDominoPrototypeRuntimeTestAccessor::ProcessVoteTimeout(Mode);
	if (!VoteRes.IsSuccess())
	{
		UE_LOG(LogTemp, Error, TEXT("VoteTimeout FAILED! GameFlowFailure: %d, VoteFailure: %d"), (int32)VoteRes.Failure, (int32)VoteRes.VoteFailure);
	}

	TestEqual(TEXT("Vote resolves to Yes on timeout"), GameState->GameplayPhase, EDominoGameplayPhase::WaitingForOpeningMove);

	// 3D UI Check
	ADominoBoardVisualizer* BoardVis = World->SpawnActor<ADominoBoardVisualizer>();
	TestTrue(TEXT("3D visualizer spawned safely"), BoardVis != nullptr);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
