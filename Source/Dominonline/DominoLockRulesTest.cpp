// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoLockRules.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoLockRulesTest,
	"Dominonline.DominoLock",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace
{
	TArray<TArray<FDominoTile>> MakeFourHands_Lock()
	{
		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(FDominoLockRules::PlayerCount);
		return Hands;
	}

	FDominoBoard MakeSixEndedBoard_Lock()
	{
		FDominoBoard Board;
		Board.PlaceFirstTile(FDominoTile(6, 6));
		return Board;
	}
}

bool FDominoLockRulesTest::RunTest(const FString& Parameters)
{
	const FDominoResidualScoreResult NormalScore = FDominoLockRules::CalculateHandScore(
		{FDominoTile(1, 2), FDominoTile(3, 4)});
	TestTrue(TEXT("Normal hand score calculation succeeds"), NormalScore.IsSuccess());
	TestEqual(TEXT("Normal tiles score Left + Right"), NormalScore.Score, 10);

	const FDominoResidualScoreResult LoneBlank =
		FDominoLockRules::CalculateHandScore({FDominoTile(0, 0)});
	TestEqual(TEXT("Lone 0|0 scores 10"), LoneBlank.Score, 10);

	const FDominoResidualScoreResult BlankAndOne = FDominoLockRules::CalculateHandScore(
		{FDominoTile(0, 0), FDominoTile(0, 1)});
	TestEqual(TEXT("0|0 with 0|1 scores 1"), BlankAndOne.Score, 1);

	const FDominoResidualScoreResult BlankAndDoubleSix = FDominoLockRules::CalculateHandScore(
		{FDominoTile(0, 0), FDominoTile(6, 6)});
	TestEqual(TEXT("0|0 with 6|6 scores 12"), BlankAndDoubleSix.Score, 12);

	const FDominoResidualScoreResult EmptyScore = FDominoLockRules::CalculateHandScore({});
	TestEqual(TEXT("Empty hand scores 0"), EmptyScore.Score, 0);

	TArray<TArray<FDominoTile>> MappingHands = MakeFourHands_Lock();
	MappingHands[0] = {FDominoTile(0, 1)}; // 1
	MappingHands[1] = {FDominoTile(0, 2)}; // 2
	MappingHands[2] = {FDominoTile(1, 2)}; // 3
	MappingHands[3] = {FDominoTile(1, 3)}; // 4
	const FDominoResidualScoreResult TeamAMapping =
		FDominoLockRules::CalculateTeamScore(MappingHands, EDominoTeam::TeamA);
	const FDominoResidualScoreResult TeamBMapping =
		FDominoLockRules::CalculateTeamScore(MappingHands, EDominoTeam::TeamB);
	TestEqual(TEXT("Team A score uses players 0 + 2"), TeamAMapping.Score, 4);
	TestEqual(TEXT("Team B score uses players 1 + 3"), TeamBMapping.Score, 6);

	FDominoBoard OpenBoard;
	OpenBoard.PlaceFirstTile(FDominoTile(2, 5));
	TArray<TArray<FDominoTile>> OpenHands = MakeFourHands_Lock();
	OpenHands[0] = {FDominoTile(0, 1)};
	OpenHands[1] = {FDominoTile(3, 4)};
	OpenHands[2] = {FDominoTile(5, 6)};
	OpenHands[3] = {FDominoTile(0, 0)};
	const FDominoLockResult OpenResult = FDominoLockRules::EvaluateLock(OpenBoard, OpenHands);
	TestTrue(TEXT("Open-board evaluation succeeds"), OpenResult.IsSuccess());
	TestFalse(TEXT("A legal move for one player means board is not locked"), OpenResult.bIsLocked);
	TestEqual(TEXT("Non-locked board has no winner"),
		OpenResult.Outcome, EDominoLockOutcome::NotLocked);
	TestEqual(TEXT("Non-locked board awards no points"), OpenResult.AwardedPoints, 0);
	TestEqual(TEXT("Non-locked board has no tie candidate"), OpenResult.TiePoolCandidate, 0);

	TArray<TArray<FDominoTile>> AWinsHands = MakeFourHands_Lock();
	AWinsHands[0] = {FDominoTile(4, 5)}; // Team A = 9
	AWinsHands[1] = {FDominoTile(5, 5)}; // Team B = 10 + 1
	AWinsHands[3] = {FDominoTile(0, 1)};
	const FDominoBoard AWinsBoard = MakeSixEndedBoard_Lock();
	const FDominoLockResult AWinsResult =
		FDominoLockRules::EvaluateLock(AWinsBoard, AWinsHands);
	TestTrue(TEXT("No player legal move means board is locked"), AWinsResult.bIsLocked);
	TestEqual(TEXT("Locked Team A residual score is 9"), AWinsResult.TeamAScore, 9);
	TestEqual(TEXT("Locked Team B residual score is 11"), AWinsResult.TeamBScore, 11);
	TestEqual(TEXT("Lower Team A score wins lock"),
		AWinsResult.Outcome, EDominoLockOutcome::TeamAWins);
	TestEqual(TEXT("Team A award equals losing Team B score"), AWinsResult.AwardedPoints, 11);

	TArray<TArray<FDominoTile>> BWinsHands = MakeFourHands_Lock();
	BWinsHands[0] = {FDominoTile(5, 5)}; // Team A = 10 + 1
	BWinsHands[2] = {FDominoTile(0, 1)};
	BWinsHands[1] = {FDominoTile(4, 5)}; // Team B = 9
	const FDominoBoard BWinsBoard = MakeSixEndedBoard_Lock();
	const FDominoLockResult BWinsResult =
		FDominoLockRules::EvaluateLock(BWinsBoard, BWinsHands);
	TestEqual(TEXT("Locked Team A residual score is 11"), BWinsResult.TeamAScore, 11);
	TestEqual(TEXT("Locked Team B residual score is 9"), BWinsResult.TeamBScore, 9);
	TestEqual(TEXT("Lower Team B score wins lock"),
		BWinsResult.Outcome, EDominoLockOutcome::TeamBWins);
	TestEqual(TEXT("Team B award equals losing Team A score"), BWinsResult.AwardedPoints, 11);

	TArray<TArray<FDominoTile>> TieHands = MakeFourHands_Lock();
	TieHands[0] = {FDominoTile(5, 5)}; // Team A = 10 + 2
	TieHands[2] = {FDominoTile(0, 2)};
	TieHands[1] = {FDominoTile(4, 4)}; // Team B = 8 + 4
	TieHands[3] = {FDominoTile(1, 3)};
	const FDominoBoard TieBoard = MakeSixEndedBoard_Lock();
	const TArray<TArray<FDominoTile>> TieHandsBefore = TieHands;
	const int32 TieBoardCountBefore = TieBoard.GetPlayedTileCount();
	const int32 TieLeftBefore = TieBoard.GetLeftOpenPip();
	const int32 TieRightBefore = TieBoard.GetRightOpenPip();
	const FDominoLockResult TieResult = FDominoLockRules::EvaluateLock(TieBoard, TieHands);
	TestTrue(TEXT("Equal residual scores are locked"), TieResult.bIsLocked);
	TestEqual(TEXT("Equal locked scores produce tie outcome"),
		TieResult.Outcome, EDominoLockOutcome::Tie);
	TestEqual(TEXT("Tie exposes Team A score 12"), TieResult.TeamAScore, 12);
	TestEqual(TEXT("Tie exposes Team B score 12"), TieResult.TeamBScore, 12);
	TestEqual(TEXT("12/12 tie pool candidate is 24"), TieResult.TiePoolCandidate, 24);
	TestEqual(TEXT("Tie awards no immediate winner points"), TieResult.AwardedPoints, 0);
	TestTrue(TEXT("Evaluation does not mutate hands"), TieHands == TieHandsBefore);
	TestEqual(TEXT("Evaluation does not mutate board tile count"),
		TieBoard.GetPlayedTileCount(), TieBoardCountBefore);
	TestEqual(TEXT("Evaluation does not mutate board left end"),
		TieBoard.GetLeftOpenPip(), TieLeftBefore);
	TestEqual(TEXT("Evaluation does not mutate board right end"),
		TieBoard.GetRightOpenPip(), TieRightBefore);

	TArray<TArray<FDominoTile>> TooFewHands;
	TooFewHands.SetNum(3);
	const FDominoLockResult BadCountResult =
		FDominoLockRules::EvaluateLock(TieBoard, TooFewHands);
	TestFalse(TEXT("Malformed player-hand count fails explicitly"), BadCountResult.IsSuccess());
	TestEqual(TEXT("Malformed count reports InvalidPlayerHandCount"),
		BadCountResult.Failure, EDominoLockEvaluationFailure::InvalidPlayerHandCount);

	FDominoTile InvalidTile;
	InvalidTile.Right = FDominoTile::MaxPipValue + 1;
	const FDominoResidualScoreResult InvalidHandScore =
		FDominoLockRules::CalculateHandScore({InvalidTile});
	TestFalse(TEXT("Invalid tile hand score fails explicitly"), InvalidHandScore.IsSuccess());
	TestEqual(TEXT("Invalid tile hand score reports InvalidTile"),
		InvalidHandScore.Failure, EDominoResidualScoreFailure::InvalidTile);
	TArray<TArray<FDominoTile>> InvalidHands = MakeFourHands_Lock();
	InvalidHands[0] = {InvalidTile};
	const FDominoLockResult InvalidLockResult =
		FDominoLockRules::EvaluateLock(TieBoard, InvalidHands);
	TestFalse(TEXT("Invalid tile lock evaluation fails explicitly"), InvalidLockResult.IsSuccess());
	TestEqual(TEXT("Invalid tile lock reports InvalidTile"),
		InvalidLockResult.Failure, EDominoLockEvaluationFailure::InvalidTile);

	FDominoBoard EmptyBoard;
	const FDominoLockResult EmptyBoardResult =
		FDominoLockRules::EvaluateLock(EmptyBoard, MakeFourHands_Lock());
	TestFalse(TEXT("Empty board lock evaluation fails explicitly"), EmptyBoardResult.IsSuccess());
	TestEqual(TEXT("Empty board reports BoardEmpty"),
		EmptyBoardResult.Failure, EDominoLockEvaluationFailure::BoardEmpty);

	return true;
}
#endif
