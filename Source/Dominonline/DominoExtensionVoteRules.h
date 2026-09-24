// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DominoMatchState.h"

/** A player's explicit response to an extension offer. */
enum class EDominoExtensionVote : uint8
{
	NotAnswered = 0,
	Yes,
	No,
};

/** Final vote outcome. */
enum class EDominoExtensionVoteResolution : uint8
{
	Unresolved = 0,
	Accepted,
	Rejected,
};

/** Why a vote operation was rejected. */
enum class EDominoExtensionVoteFailure : uint8
{
	None = 0,
	ExtensionNotEligible,
	VoteAlreadyStarted,
	VoteNotActive,
	VoteAlreadyResolved,
	InvalidPlayerIndex,
	InvalidVote,
	PlayerAlreadyVoted,
	VoteNotAccepted,
	ExtensionAlreadyApplied,
	MatchTargetChanged,
	MatchExtensionRejected,
};

/** Snapshot returned by each extension-vote operation. */
struct DOMINONLINE_API FDominoExtensionVoteResult
{
	EDominoExtensionVoteFailure Failure = EDominoExtensionVoteFailure::None;
	bool bStateChanged = false;
	bool bVoteActive = false;
	bool bVoteResolved = false;
	EDominoExtensionVoteResolution Resolution = EDominoExtensionVoteResolution::Unresolved;
	int32 CurrentTarget = 0;
	int32 ProposedTarget = 0;

	bool IsSuccess() const
	{
		return Failure == EDominoExtensionVoteFailure::None;
	}
};

/**
 * Pure-domain state machine for one four-player match-extension vote.
 *
 * One explicit No rejects immediately. Four explicit Yes votes accept
 * immediately. Otherwise the vote remains active until the caller reports the
 * 15-second timeout, at which point unanswered votes become Yes.
 */
struct DOMINONLINE_API FDominoExtensionVoteRules
{
	static constexpr int32 PlayerCount = 4;
	static constexpr int32 VoteDurationSeconds = 15;

	static bool CanOfferExtension(const FDominoMatchState& MatchState);

	FDominoExtensionVoteResult BeginVote(const FDominoMatchState& MatchState);
	FDominoExtensionVoteResult SubmitVote(int32 PlayerIndex, EDominoExtensionVote Vote);
	FDominoExtensionVoteResult ResolveOnTimeout();
	FDominoExtensionVoteResult ApplyAcceptedExtension(FDominoMatchState& MatchState);

	bool IsActive() const;
	bool IsResolved() const;
	bool IsAccepted() const;
	bool IsRejected() const;
	bool IsExtensionApplied() const;
	int32 GetCurrentTarget() const;
	int32 GetProposedTarget() const;
	EDominoExtensionVote GetPlayerVote(int32 PlayerIndex) const;
	EDominoExtensionVoteResolution GetResolution() const;

private:
	bool bStarted = false;
	bool bActive = false;
	bool bResolved = false;
	bool bExtensionApplied = false;
	int32 CurrentTarget = 0;
	int32 ProposedTarget = 0;
	EDominoExtensionVote PlayerVotes[PlayerCount] = {};
	EDominoExtensionVoteResolution Resolution = EDominoExtensionVoteResolution::Unresolved;

	FDominoExtensionVoteResult MakeResult(
		EDominoExtensionVoteFailure Failure = EDominoExtensionVoteFailure::None,
		bool bStateChanged = false) const;
	void Resolve(EDominoExtensionVoteResolution NewResolution);
};
