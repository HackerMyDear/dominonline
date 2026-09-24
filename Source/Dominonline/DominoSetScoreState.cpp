// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoSetScoreState.h"

int32 FDominoSetScoreState::GetTeamAScore() const
{
	return TeamAScore;
}

int32 FDominoSetScoreState::GetTeamBScore() const
{
	return TeamBScore;
}

bool FDominoSetScoreState::IsSetComplete() const
{
	return bSetComplete;
}

TOptional<EDominoTeam> FDominoSetScoreState::GetWinningTeam() const
{
	return WinningTeam;
}

FDominoSetScoreApplicationResult FDominoSetScoreState::ApplyHandOutcome(
	const FDominoHandOutcome& HandOutcome)
{
	if (bSetComplete)
	{
		return MakeResult(EDominoSetScoreFailure::SetAlreadyComplete);
	}
	if (!HandOutcome.IsSuccess())
	{
		return MakeResult(EDominoSetScoreFailure::InvalidHandOutcome);
	}

	const bool bIsWinningOutcome =
		HandOutcome.Type == EDominoHandOutcomeType::NormalWin
		|| HandOutcome.Type == EDominoHandOutcomeType::LockedWin;
	const bool bIsNonScoringOutcome =
		HandOutcome.Type == EDominoHandOutcomeType::NotFinished
		|| HandOutcome.Type == EDominoHandOutcomeType::LockedTie;

	if (!bIsWinningOutcome && !bIsNonScoringOutcome)
	{
		return MakeResult(EDominoSetScoreFailure::InvalidOutcomeType);
	}

	if (bIsNonScoringOutcome)
	{
		if (HandOutcome.WinningTeam.IsSet())
		{
			return MakeResult(EDominoSetScoreFailure::UnexpectedWinningTeam);
		}
		if (HandOutcome.FinalAwardedPoints < 0)
		{
			return MakeResult(EDominoSetScoreFailure::NegativeAward);
		}
		if (HandOutcome.FinalAwardedPoints > 0)
		{
			return MakeResult(EDominoSetScoreFailure::UnexpectedAward);
		}

		return MakeResult(EDominoSetScoreFailure::None);
	}

	if (!HandOutcome.WinningTeam.IsSet())
	{
		return MakeResult(EDominoSetScoreFailure::MissingWinningTeam);
	}
	if (HandOutcome.FinalAwardedPoints < 0)
	{
		return MakeResult(EDominoSetScoreFailure::NegativeAward);
	}
	if (HandOutcome.FinalAwardedPoints == 0)
	{
		return MakeResult(EDominoSetScoreFailure::NonPositiveWinningAward);
	}

	int32* ScoreToUpdate = nullptr;
	switch (HandOutcome.WinningTeam.GetValue())
	{
	case EDominoTeam::TeamA:
		ScoreToUpdate = &TeamAScore;
		break;
	case EDominoTeam::TeamB:
		ScoreToUpdate = &TeamBScore;
		break;
	default:
		return MakeResult(EDominoSetScoreFailure::InvalidWinningTeam);
	}

	const int64 UpdatedScore =
		static_cast<int64>(*ScoreToUpdate) + HandOutcome.FinalAwardedPoints;
	if (UpdatedScore > TNumericLimits<int32>::Max())
	{
		return MakeResult(EDominoSetScoreFailure::IntegerOverflow);
	}

	*ScoreToUpdate = static_cast<int32>(UpdatedScore);
	if (*ScoreToUpdate >= TargetScore)
	{
		bSetComplete = true;
		WinningTeam = HandOutcome.WinningTeam;
	}

	return MakeResult(EDominoSetScoreFailure::None, true);
}

void FDominoSetScoreState::Reset()
{
	TeamAScore = 0;
	TeamBScore = 0;
	bSetComplete = false;
	WinningTeam.Reset();
}

FDominoSetScoreApplicationResult FDominoSetScoreState::MakeResult(
	EDominoSetScoreFailure Failure,
	bool bScoreApplied) const
{
	FDominoSetScoreApplicationResult Result;
	Result.Failure = Failure;
	Result.bScoreApplied = bScoreApplied;
	Result.TeamAScore = TeamAScore;
	Result.TeamBScore = TeamBScore;
	Result.bSetComplete = bSetComplete;
	Result.WinningTeam = WinningTeam;
	return Result;
}
