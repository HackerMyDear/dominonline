// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoTutorial.h"

#include "DominoHandOutcomeRules.h"
#include "DominoStartRule.h"
#include "DominoTelemetry.h"
#include "DominoTieCarryState.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"

namespace
{
	TAutoConsoleVariable<int32> CVarDomTutorial(
		TEXT("dom.Tutorial"),
		1,
		TEXT("Enable interactive first-launch and menu tutorial (1=on, 0=off)."),
		ECVF_Default);

	const TCHAR* TutorialConfigSection = TEXT("Dominonline.Tutorial");
	const TCHAR* TutorialCompletedKey = TEXT("Completed");
}

namespace DominoTutorial
{
	bool IsFeatureEnabled()
	{
		return CVarDomTutorial.GetValueOnAnyThread() != 0;
	}

	bool IsCompleted(const FString& ConfigPath)
	{
		bool bDone = false;
		if (GConfig && !ConfigPath.IsEmpty())
		{
			const FString NormalizedPath = FConfigCacheIni::NormalizeConfigIniPath(ConfigPath);
			if (!GConfig->FindConfigFile(NormalizedPath) && IFileManager::Get().FileExists(*NormalizedPath))
			{
				GConfig->LoadFile(NormalizedPath);
			}
			GConfig->GetBool(TutorialConfigSection, TutorialCompletedKey, bDone, NormalizedPath);
		}
		return bDone;
	}

	void MarkCompleted(const FString& ConfigPath)
	{
		if (!GConfig || ConfigPath.IsEmpty())
		{
			return;
		}
		const FString NormalizedPath = FConfigCacheIni::NormalizeConfigIniPath(ConfigPath);
		if (!GConfig->FindConfigFile(NormalizedPath))
		{
			if (!IFileManager::Get().FileExists(*NormalizedPath))
			{
				FFileHelper::SaveStringToFile(TEXT(""), *NormalizedPath);
			}
			GConfig->LoadFile(NormalizedPath);
		}
		GConfig->SetBool(TutorialConfigSection, TutorialCompletedKey, true, NormalizedPath);
		GConfig->Flush(false, NormalizedPath);
	}

	bool ShouldAutoOpenOnFirstLaunch(const FString& ConfigPath)
	{
		return IsFeatureEnabled() && !IsCompleted(ConfigPath);
	}
}

void FDominoTutorialSession::Start(const FString& InConfigPath)
{
	ConfigPath = InConfigPath;
	bFinished = false;
	bSkipped = false;
	bCompleted = false;
	LastHandAward = 0;
	OfficialScores.Reset();
	Initial13Rule.ResetForNewMatch(0, 0);

	DominoTelemetry::LogTutorialStart();
	SetupStep(EDominoTutorialStep::PlaceOpeningTile);
	DominoTelemetry::LogTutorialStep(1);
}

void FDominoTutorialSession::SetupStep(EDominoTutorialStep Step)
{
	CurrentStep = Step;
	Board = FDominoBoard{};
	PlayerHand.Reset();

	switch (Step)
	{
	case EDominoTutorialStep::PlaceOpeningTile:
	{
		// Real FDominoStartRule: first hand opens with 1|1.
		FDominoStartRule StartRule;
		const FDominoTile Required = StartRule.GetRequiredTile(); // 1|1
		PlayerHand = { Required, FDominoTile(1, 4), FDominoTile(2, 5), FDominoTile(6, 6) };
		break;
	}
	case EDominoTutorialStep::MatchOpenEnd:
	{
		Board.PlaceFirstTile(FDominoTile(1, 1));
		Board.PlaceTile(FDominoTile(1, 6), EDominoBoardSide::Right);
		// Open ends are 1 (left) and 6 (right). Guide player to play 1|4 on left end (1).
		PlayerHand = { FDominoTile(1, 4), FDominoTile(2, 5), FDominoTile(6, 6) };
		break;
	}
	case EDominoTutorialStep::PassNoBoneyard:
	{
		Board.PlaceFirstTile(FDominoTile(3, 4));
		Board.PlaceTile(FDominoTile(4, 5), EDominoBoardSide::Right);
		// Open ends are 3 and 5. Hand has no 3 or 5 -> real Board.HasAnyLegalMove(Hand) == false.
		PlayerHand = { FDominoTile(0, 2), FDominoTile(4, 6) };
		break;
	}
	case EDominoTutorialStep::ScoringAndInitial13:
	{
		Board.PlaceFirstTile(FDominoTile(5, 6));
		Board.PlaceTile(FDominoTile(6, 2), EDominoBoardSide::Right);
		// Player plays final tile 5|2 on left end (5) to finish hand and score >= 13.
		PlayerHand = { FDominoTile(5, 2) };
		break;
	}
	case EDominoTutorialStep::LockedHandFish:
	{
		// Both open ends are 6; no remaining tile contains 6 -> locked ("balıq").
		Board.PlaceFirstTile(FDominoTile(6, 1));
		Board.PlaceTile(FDominoTile(1, 2), EDominoBoardSide::Right);
		Board.PlaceTile(FDominoTile(2, 6), EDominoBoardSide::Right);

		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(4);
		Hands[0] = { FDominoTile(0, 1), FDominoTile(2, 3) }; // Team A: 1 + 5 = 6
		Hands[1] = { FDominoTile(5, 5) };                    // Team B: 10
		Hands[2] = { FDominoTile(0, 2) };                    // Team A: 2 -> total 8
		Hands[3] = { FDominoTile(4, 4) };                    // Team B: 8 -> total 18
		PlayerHand = Hands[0];

		const FDominoLockResult LockResult = FDominoLockRules::EvaluateLock(Board, Hands);
		if (LockResult.IsSuccess() && LockResult.bIsLocked)
		{
			LastHandAward = LockResult.AwardedPoints; // 18
			FDominoTieCarryState TieCarry;
			const FDominoHandOutcome Outcome = FDominoHandOutcomeRules::Resolve(Board, Hands, 0, TieCarry);
			if (Outcome.IsSuccess() && Outcome.IsFinished())
			{
				Initial13Rule.ApplyCompletedHand(Outcome, 2, OfficialScores);
			}
		}
		break;
	}
	case EDominoTutorialStep::MatchEnd101:
	{
		Board.PlaceFirstTile(FDominoTile(6, 6));
		Board.PlaceTile(FDominoTile(6, 5), EDominoBoardSide::Right);
		PlayerHand.Reset();

		// Reach >= 101 points using real FDominoSetScoreState::TargetScore (101).
		const int32 Needed = FMath::Max(13, FDominoSetScoreState::TargetScore - OfficialScores.GetTeamAScore());
		FDominoHandOutcome FinalOutcome;
		FinalOutcome.Type = EDominoHandOutcomeType::NormalWin;
		FinalOutcome.WinningTeam = EDominoTeam::TeamA;
		FinalOutcome.BaseAward = Needed;
		FinalOutcome.FinalAwardedPoints = Needed;
		LastHandAward = Needed;
		Initial13Rule.ApplyCompletedHand(FinalOutcome, 3, OfficialScores);
		break;
	}
	default:
		break;
	}
}

void FDominoTutorialSession::AdvanceTo(EDominoTutorialStep NextStep)
{
	if (NextStep == EDominoTutorialStep::Completed)
	{
		CurrentStep = EDominoTutorialStep::Completed;
		bFinished = true;
		bCompleted = true;
		DominoTutorial::MarkCompleted(ConfigPath);
		DominoTelemetry::LogTutorialComplete();
		return;
	}

	SetupStep(NextStep);
	DominoTelemetry::LogTutorialStep(static_cast<int32>(NextStep) + 1);
}

bool FDominoTutorialSession::TryPlayTile(int32 HandIndex, EDominoBoardSide Side)
{
	if (bFinished || !PlayerHand.IsValidIndex(HandIndex))
	{
		return false;
	}

	if (CurrentStep == EDominoTutorialStep::PlaceOpeningTile)
	{
		// Must play 1|1 (index 0).
		if (HandIndex != 0 || PlayerHand[HandIndex] != FDominoTile(1, 1))
		{
			return false;
		}
		const FDominoBoardPlacementResult Placement = Board.PlaceFirstTile(PlayerHand[HandIndex]);
		if (!Placement.IsSuccess())
		{
			return false;
		}
		PlayerHand.RemoveAt(HandIndex);
		AdvanceTo(EDominoTutorialStep::MatchOpenEnd);
		return true;
	}

	if (CurrentStep == EDominoTutorialStep::MatchOpenEnd)
	{
		// Guided move: 1|4 (index 0) onto Left end (pip 1).
		if (HandIndex != 0 || Side != EDominoBoardSide::Left)
		{
			return false;
		}
		const FDominoBoardPlacementResult Placement = Board.PlaceTile(PlayerHand[HandIndex], Side);
		if (!Placement.IsSuccess())
		{
			return false;
		}
		PlayerHand.RemoveAt(HandIndex);
		AdvanceTo(EDominoTutorialStep::PassNoBoneyard);
		return true;
	}

	if (CurrentStep == EDominoTutorialStep::ScoringAndInitial13)
	{
		if (HandIndex != 0)
		{
			return false;
		}
		const FDominoBoardPlacementResult Placement = Board.PlaceTile(PlayerHand[HandIndex], Side);
		if (!Placement.IsSuccess())
		{
			return false;
		}
		PlayerHand.RemoveAt(HandIndex);

		// Resolve real hand outcome & Initial 13-point rule (opponents hold 6|4 + 6|0 = 16 >= 13).
		TArray<TArray<FDominoTile>> Hands;
		Hands.SetNum(4);
		Hands[0] = PlayerHand; // Empty -> Team A wins
		Hands[1] = { FDominoTile(6, 4) }; // 10
		Hands[2] = { FDominoTile(1, 2) }; // Partner
		Hands[3] = { FDominoTile(6, 0) }; // 6 -> Team B total = 16
		FDominoTieCarryState TieCarry;
		const FDominoHandOutcome Outcome = FDominoHandOutcomeRules::Resolve(Board, Hands, 0, TieCarry);
		if (Outcome.IsSuccess() && Outcome.IsFinished())
		{
			LastHandAward = Outcome.FinalAwardedPoints; // 16
			Initial13Rule.ApplyCompletedHand(Outcome, 1, OfficialScores);
		}
		AdvanceTo(EDominoTutorialStep::LockedHandFish);
		return true;
	}

	return false;
}

bool FDominoTutorialSession::TryPass()
{
	if (bFinished || CurrentStep != EDominoTutorialStep::PassNoBoneyard)
	{
		return false;
	}
	if (Board.HasAnyLegalMove(PlayerHand))
	{
		return false;
	}
	AdvanceTo(EDominoTutorialStep::ScoringAndInitial13);
	return true;
}

bool FDominoTutorialSession::TryContinue()
{
	if (bFinished)
	{
		return false;
	}
	if (CurrentStep == EDominoTutorialStep::LockedHandFish)
	{
		AdvanceTo(EDominoTutorialStep::MatchEnd101);
		return true;
	}
	if (CurrentStep == EDominoTutorialStep::MatchEnd101)
	{
		AdvanceTo(EDominoTutorialStep::Completed);
		return true;
	}
	return false;
}

void FDominoTutorialSession::Skip()
{
	if (bFinished)
	{
		return;
	}
	const int32 StepNum = FMath::Clamp(static_cast<int32>(CurrentStep) + 1, 1, TotalStepCount);
	bFinished = true;
	bSkipped = true;
	CurrentStep = EDominoTutorialStep::Completed;
	DominoTutorial::MarkCompleted(ConfigPath);
	DominoTelemetry::LogTutorialSkip(StepNum);
}

FDominoTutorialStepView FDominoTutorialSession::GetCurrentStepView() const
{
	FDominoTutorialStepView View;
	View.Step = CurrentStep;
	View.TotalSteps = TotalStepCount;
	View.StepNumber = FMath::Clamp(static_cast<int32>(CurrentStep) + 1, 1, TotalStepCount);
	View.PlayerHand = PlayerHand;
	View.TeamAScore = OfficialScores.GetTeamAScore();
	View.TeamBScore = OfficialScores.GetTeamBScore();
	View.LastHandAward = LastHandAward;

	for (const FDominoBoardTile& Placed : Board.GetPlayedTiles())
	{
		View.BoardTiles.Add(FDominoTile(Placed.OrientedLeft, Placed.OrientedRight));
	}

	switch (CurrentStep)
	{
	case EDominoTutorialStep::PlaceOpeningTile:
		View.TitleKey = TEXT("Opening move: 1|1");
		View.BodyKey = TEXT("The first hand always starts with the 1|1 double. Tap the highlighted 1|1 tile to place it on the table.");
		View.HighlightedHandIndex = 0;
		View.ExpectedSide = EDominoBoardSide::Left;
		View.ArrowTarget = EDominoTutorialArrowTarget::BoardCenter;
		View.bRequiresTilePlay = true;
		break;
	case EDominoTutorialStep::MatchOpenEnd:
		View.TitleKey = TEXT("Match an open end");
		View.BodyKey = TEXT("Match either open end on the table (1 or 6). Tap the highlighted 1|4 tile to connect it to the left end (1).");
		View.HighlightedHandIndex = 0;
		View.ExpectedSide = EDominoBoardSide::Left;
		View.ArrowTarget = EDominoTutorialArrowTarget::BoardLeftEnd;
		View.bRequiresTilePlay = true;
		break;
	case EDominoTutorialStep::PassNoBoneyard:
		View.TitleKey = TEXT("No boneyard — Pass");
		View.BodyKey = TEXT("All 28 tiles are dealt (7 each, 2x2 teams) with no boneyard. When you have no legal tile, pass (auto-pass triggers after 5 seconds).");
		View.ActionLabelKey = TEXT("Pass");
		View.ArrowTarget = EDominoTutorialArrowTarget::PassButton;
		View.bRequiresPass = true;
		break;
	case EDominoTutorialStep::ScoringAndInitial13:
		View.TitleKey = TEXT("Scoring & Initial 13 rule");
		View.BodyKey = TEXT("Play your last tile (5|2) to win the hand! The winning team scores the opponents' remaining pips (lone 0|0 = 10). At 0:0, the first official score needs at least 13 points in one hand.");
		View.HighlightedHandIndex = 0;
		View.ExpectedSide = EDominoBoardSide::Left;
		View.ArrowTarget = EDominoTutorialArrowTarget::BoardLeftEnd;
		View.bRequiresTilePlay = true;
		break;
	case EDominoTutorialStep::LockedHandFish:
		View.TitleKey = TEXT("Blocked hand (Fish)");
		View.BodyKey = TEXT("If nobody can move, the hand locks (\"fish\"). The team with fewer remaining pips wins the opponents' pips; ties carry over to the next hand.");
		View.ActionLabelKey = TEXT("Continue");
		View.ArrowTarget = EDominoTutorialArrowTarget::ContinueButton;
		View.bRequiresContinue = true;
		break;
	case EDominoTutorialStep::MatchEnd101:
	default:
		View.TitleKey = TEXT("Match end — 101 points");
		View.BodyKey = TEXT("The first team to reach 101 points wins the set and match! You now know the real rules — good luck at the table!");
		View.ActionLabelKey = TEXT("Finish");
		View.ArrowTarget = EDominoTutorialArrowTarget::FinishButton;
		View.bRequiresContinue = true;
		break;
	}

	return View;
}
