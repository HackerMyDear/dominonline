// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoBoard.h"
#include "DominoInitial13PointRule.h"
#include "DominoLockRules.h"
#include "DominoSetResultRules.h"
#include "DominoSetScoreState.h"
#include "DominoTile.h"

/** Six deterministic scripted steps teaching the real code-backed Dominonline rules. */
enum class EDominoTutorialStep : uint8
{
	PlaceOpeningTile = 0,
	MatchOpenEnd = 1,
	PassNoBoneyard = 2,
	ScoringAndInitial13 = 3,
	LockedHandFish = 4,
	MatchEnd101 = 5,
	Completed = 6,
};

enum class EDominoTutorialArrowTarget : uint8
{
	None = 0,
	BoardCenter,
	BoardLeftEnd,
	PassButton,
	ContinueButton,
	FinishButton,
};

struct DOMINONLINE_API FDominoTutorialStepView
{
	EDominoTutorialStep Step = EDominoTutorialStep::PlaceOpeningTile;
	int32 StepNumber = 1; // 1-based (1..6)
	int32 TotalSteps = 6;
	FString TitleKey;
	FString BodyKey;
	FString ActionLabelKey;
	TArray<FDominoTile> BoardTiles;
	TArray<FDominoTile> PlayerHand;
	int32 HighlightedHandIndex = INDEX_NONE;
	EDominoBoardSide ExpectedSide = EDominoBoardSide::Left;
	EDominoTutorialArrowTarget ArrowTarget = EDominoTutorialArrowTarget::None;
	int32 TeamAScore = 0;
	int32 TeamBScore = 0;
	int32 LastHandAward = 0;
	bool bRequiresTilePlay = false;
	bool bRequiresPass = false;
	bool bRequiresContinue = false;
};

namespace DominoTutorial
{
	DOMINONLINE_API bool IsFeatureEnabled();
	DOMINONLINE_API bool IsCompleted(const FString& ConfigPath);
	DOMINONLINE_API void MarkCompleted(const FString& ConfigPath);
	DOMINONLINE_API bool ShouldAutoOpenOnFirstLaunch(const FString& ConfigPath);
}

/**
 * Pure-domain deterministic scripted tutorial session.
 * Never starts an offline coin match (begin_offline_match) and never awards coins.
 */
class DOMINONLINE_API FDominoTutorialSession
{
public:
	static constexpr int32 TotalStepCount = 6;

	void Start(const FString& InConfigPath);
	bool TryPlayTile(int32 HandIndex, EDominoBoardSide Side);
	bool TryPass();
	bool TryContinue();
	void Skip();

	EDominoTutorialStep GetCurrentStep() const { return CurrentStep; }
	FDominoTutorialStepView GetCurrentStepView() const;
	const FDominoBoard& GetBoard() const { return Board; }
	const TArray<FDominoTile>& GetPlayerHand() const { return PlayerHand; }
	int32 GetTeamAScore() const { return OfficialScores.GetTeamAScore(); }
	int32 GetTeamBScore() const { return OfficialScores.GetTeamBScore(); }
	int32 GetLastHandAward() const { return LastHandAward; }
	bool IsFinished() const { return bFinished; }
	bool WasSkipped() const { return bSkipped; }
	bool WasCompleted() const { return bCompleted; }
	bool AwardsCoins() const { return false; }

private:
	FString ConfigPath;
	EDominoTutorialStep CurrentStep = EDominoTutorialStep::PlaceOpeningTile;
	FDominoBoard Board;
	TArray<FDominoTile> PlayerHand;
	FDominoSetScoreState OfficialScores;
	FDominoInitial13PointRule Initial13Rule;
	int32 LastHandAward = 0;
	bool bFinished = false;
	bool bSkipped = false;
	bool bCompleted = false;

	void SetupStep(EDominoTutorialStep Step);
	void AdvanceTo(EDominoTutorialStep NextStep);
};
