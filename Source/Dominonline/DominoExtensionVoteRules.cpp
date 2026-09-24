// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoExtensionVoteRules.h"

bool FDominoExtensionVoteRules::CanOfferExtension(const FDominoMatchState& MatchState)
{
	return MatchState.CanExtendTargetByOne();
}

FDominoExtensionVoteResult FDominoExtensionVoteRules::BeginVote(
	const FDominoMatchState& MatchState)
{
	if (bStarted)
	{
		return MakeResult(EDominoExtensionVoteFailure::VoteAlreadyStarted);
	}
	if (!CanOfferExtension(MatchState))
	{
		return MakeResult(EDominoExtensionVoteFailure::ExtensionNotEligible);
	}

	bStarted = true;
	bActive = true;
	CurrentTarget = MatchState.GetTargetMatchWins();
	ProposedTarget = CurrentTarget + 1;
	return MakeResult(EDominoExtensionVoteFailure::None, true);
}

FDominoExtensionVoteResult FDominoExtensionVoteRules::SubmitVote(
	int32 PlayerIndex,
	EDominoExtensionVote Vote)
{
	if (PlayerIndex < 0 || PlayerIndex >= PlayerCount)
	{
		return MakeResult(EDominoExtensionVoteFailure::InvalidPlayerIndex);
	}
	if (!bStarted)
	{
		return MakeResult(EDominoExtensionVoteFailure::VoteNotActive);
	}
	if (bResolved)
	{
		return MakeResult(EDominoExtensionVoteFailure::VoteAlreadyResolved);
	}
	if (!bActive)
	{
		return MakeResult(EDominoExtensionVoteFailure::VoteNotActive);
	}
	if (Vote != EDominoExtensionVote::Yes && Vote != EDominoExtensionVote::No)
	{
		return MakeResult(EDominoExtensionVoteFailure::InvalidVote);
	}
	if (PlayerVotes[PlayerIndex] != EDominoExtensionVote::NotAnswered)
	{
		return MakeResult(EDominoExtensionVoteFailure::PlayerAlreadyVoted);
	}

	PlayerVotes[PlayerIndex] = Vote;
	if (Vote == EDominoExtensionVote::No)
	{
		Resolve(EDominoExtensionVoteResolution::Rejected);
		return MakeResult(EDominoExtensionVoteFailure::None, true);
	}

	bool bAllPlayersVotedYes = true;
	for (const EDominoExtensionVote PlayerVote : PlayerVotes)
	{
		if (PlayerVote != EDominoExtensionVote::Yes)
		{
			bAllPlayersVotedYes = false;
			break;
		}
	}
	if (bAllPlayersVotedYes)
	{
		Resolve(EDominoExtensionVoteResolution::Accepted);
	}

	return MakeResult(EDominoExtensionVoteFailure::None, true);
}

FDominoExtensionVoteResult FDominoExtensionVoteRules::ResolveOnTimeout()
{
	if (!bStarted || !bActive)
	{
		return MakeResult(bResolved
			? EDominoExtensionVoteFailure::VoteAlreadyResolved
			: EDominoExtensionVoteFailure::VoteNotActive);
	}

	for (EDominoExtensionVote& PlayerVote : PlayerVotes)
	{
		if (PlayerVote == EDominoExtensionVote::NotAnswered)
		{
			PlayerVote = EDominoExtensionVote::Yes;
		}
	}
	Resolve(EDominoExtensionVoteResolution::Accepted);
	return MakeResult(EDominoExtensionVoteFailure::None, true);
}

FDominoExtensionVoteResult FDominoExtensionVoteRules::ApplyAcceptedExtension(
	FDominoMatchState& MatchState)
{
	if (!bResolved || Resolution != EDominoExtensionVoteResolution::Accepted)
	{
		return MakeResult(EDominoExtensionVoteFailure::VoteNotAccepted);
	}
	if (bExtensionApplied)
	{
		return MakeResult(EDominoExtensionVoteFailure::ExtensionAlreadyApplied);
	}
	if (MatchState.GetTargetMatchWins() != CurrentTarget)
	{
		return MakeResult(EDominoExtensionVoteFailure::MatchTargetChanged);
	}

	const FDominoMatchExtensionResult ExtensionResult = MatchState.ExtendTargetByOne();
	if (!ExtensionResult.IsSuccess())
	{
		return MakeResult(EDominoExtensionVoteFailure::MatchExtensionRejected);
	}

	bExtensionApplied = true;
	return MakeResult(EDominoExtensionVoteFailure::None, true);
}

bool FDominoExtensionVoteRules::IsActive() const
{
	return bActive;
}

bool FDominoExtensionVoteRules::IsResolved() const
{
	return bResolved;
}

bool FDominoExtensionVoteRules::IsAccepted() const
{
	return bResolved && Resolution == EDominoExtensionVoteResolution::Accepted;
}

bool FDominoExtensionVoteRules::IsRejected() const
{
	return bResolved && Resolution == EDominoExtensionVoteResolution::Rejected;
}

bool FDominoExtensionVoteRules::IsExtensionApplied() const
{
	return bExtensionApplied;
}

int32 FDominoExtensionVoteRules::GetCurrentTarget() const
{
	return CurrentTarget;
}

int32 FDominoExtensionVoteRules::GetProposedTarget() const
{
	return ProposedTarget;
}

EDominoExtensionVote FDominoExtensionVoteRules::GetPlayerVote(int32 PlayerIndex) const
{
	return (PlayerIndex >= 0 && PlayerIndex < PlayerCount)
		? PlayerVotes[PlayerIndex]
		: EDominoExtensionVote::NotAnswered;
}

EDominoExtensionVoteResolution FDominoExtensionVoteRules::GetResolution() const
{
	return Resolution;
}

FDominoExtensionVoteResult FDominoExtensionVoteRules::MakeResult(
	EDominoExtensionVoteFailure Failure,
	bool bStateChanged) const
{
	FDominoExtensionVoteResult Result;
	Result.Failure = Failure;
	Result.bStateChanged = bStateChanged;
	Result.bVoteActive = bActive;
	Result.bVoteResolved = bResolved;
	Result.Resolution = Resolution;
	Result.CurrentTarget = CurrentTarget;
	Result.ProposedTarget = ProposedTarget;
	return Result;
}

void FDominoExtensionVoteRules::Resolve(EDominoExtensionVoteResolution NewResolution)
{
	bActive = false;
	bResolved = true;
	Resolution = NewResolution;
}
