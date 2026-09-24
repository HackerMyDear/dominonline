// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoMatchState.h"

// -------------------------------------------------------------------------
// Accessors
// -------------------------------------------------------------------------

int32 FDominoMatchState::GetTeamAMatchWins() const
{
	return TeamAMatchWins;
}

int32 FDominoMatchState::GetTeamBMatchWins() const
{
	return TeamBMatchWins;
}

int32 FDominoMatchState::GetTargetMatchWins() const
{
	return TargetMatchWins;
}

bool FDominoMatchState::IsMatchComplete() const
{
	return bMatchComplete;
}

TOptional<EDominoTeam> FDominoMatchState::GetWinningTeam() const
{
	return WinningTeam;
}

// -------------------------------------------------------------------------
// Mutation
// -------------------------------------------------------------------------

FDominoMatchApplicationResult FDominoMatchState::ApplySetResult(
	const FDominoSetResult& SetResult)
{
	if (bMatchComplete)
	{
		return MakeApplicationResult(EDominoMatchStateFailure::MatchAlreadyComplete);
	}
	if (!SetResult.IsSuccess())
	{
		return MakeApplicationResult(EDominoMatchStateFailure::SetResultNotSuccessful);
	}
	if (!SetResult.WinningTeam.IsSet())
	{
		return MakeApplicationResult(EDominoMatchStateFailure::MissingWinningTeam);
	}
	if (SetResult.MatchWinsAwarded != 1 && SetResult.MatchWinsAwarded != 2)
	{
		return MakeApplicationResult(EDominoMatchStateFailure::InvalidMatchWinsAwarded);
	}

	int32* WinsToUpdate = nullptr;
	switch (SetResult.WinningTeam.GetValue())
	{
	case EDominoTeam::TeamA:
		WinsToUpdate = &TeamAMatchWins;
		break;
	case EDominoTeam::TeamB:
		WinsToUpdate = &TeamBMatchWins;
		break;
	default:
		return MakeApplicationResult(EDominoMatchStateFailure::InvalidWinningTeam);
	}

	// Clamp: wins cannot exceed the target.
	const int32 RoomRemaining = TargetMatchWins - *WinsToUpdate;
	const int32 WinsToAdd = FMath::Min(SetResult.MatchWinsAwarded, RoomRemaining);
	*WinsToUpdate += WinsToAdd;

	if (*WinsToUpdate >= TargetMatchWins)
	{
		bMatchComplete = true;
		WinningTeam = SetResult.WinningTeam;
	}

	return MakeApplicationResult(EDominoMatchStateFailure::None, true);
}

FDominoMatchResetResult FDominoMatchState::Reset(int32 NewTarget)
{
	if (!IsValidTarget(NewTarget))
	{
		FDominoMatchResetResult Result;
		Result.Failure = EDominoMatchResetFailure::InvalidTarget;
		return Result;
	}

	TeamAMatchWins = 0;
	TeamBMatchWins = 0;
	TargetMatchWins = NewTarget;
	bMatchComplete = false;
	WinningTeam.Reset();

	FDominoMatchResetResult Result;
	return Result;
}

bool FDominoMatchState::CanExtendTargetByOne() const
{
	return !bMatchComplete
		&& TargetMatchWins < MAX_int32
		&& TeamAMatchWins == TargetMatchWins - 1
		&& TeamBMatchWins == TargetMatchWins - 1;
}

FDominoMatchExtensionResult FDominoMatchState::ExtendTargetByOne()
{
	FDominoMatchExtensionResult Result;
	Result.TargetMatchWins = TargetMatchWins;

	if (TargetMatchWins == MAX_int32)
	{
		Result.Failure = EDominoMatchExtensionFailure::TargetOverflow;
		return Result;
	}
	if (!CanExtendTargetByOne())
	{
		Result.Failure = EDominoMatchExtensionFailure::ExtensionNotEligible;
		return Result;
	}

	++TargetMatchWins;
	Result.bTargetChanged = true;
	Result.TargetMatchWins = TargetMatchWins;
	return Result;
}

// -------------------------------------------------------------------------
// Private helpers
// -------------------------------------------------------------------------

bool FDominoMatchState::IsValidTarget(int32 Target)
{
	for (int32 V : ValidTargets)
	{
		if (Target == V)
		{
			return true;
		}
	}
	return false;
}

FDominoMatchApplicationResult FDominoMatchState::MakeApplicationResult(
	EDominoMatchStateFailure Failure,
	bool bWinsApplied) const
{
	FDominoMatchApplicationResult Result;
	Result.Failure = Failure;
	Result.bWinsApplied = bWinsApplied;
	Result.TeamAMatchWins = TeamAMatchWins;
	Result.TeamBMatchWins = TeamBMatchWins;
	Result.bMatchComplete = bMatchComplete;
	Result.WinningTeam = WinningTeam;
	return Result;
}
