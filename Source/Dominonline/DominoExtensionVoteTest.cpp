// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS
// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoExtensionVoteRules.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoExtensionVoteTest,
	"Dominonline.DominoExtensionVote",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

namespace DominoExtensionVoteTestPrivate
{
	FDominoSetResult MakeNormalSetResult(EDominoTeam Winner)
	{
		FDominoSetResult Result;
		Result.Failure = EDominoSetResultFailure::None;
		Result.bIsSetComplete = true;
		Result.WinningTeam = Winner;
		Result.TeamAScore = Winner == EDominoTeam::TeamA ? 101 : 5;
		Result.TeamBScore = Winner == EDominoTeam::TeamB ? 101 : 5;
		Result.MatchWinsAwarded = 1;
		return Result;
	}

	FDominoMatchState MakeMatch(int32 Target, int32 TeamAWins, int32 TeamBWins)
	{
		FDominoMatchState Match;
		Match.Reset(Target);
		for (int32 Index = 0; Index < TeamAWins; ++Index)
		{
			Match.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		}
		for (int32 Index = 0; Index < TeamBWins; ++Index)
		{
			Match.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamB));
		}
		return Match;
	}

	void SubmitFourYes(FDominoExtensionVoteRules& Vote)
	{
		for (int32 PlayerIndex = 0; PlayerIndex < FDominoExtensionVoteRules::PlayerCount; ++PlayerIndex)
		{
			Vote.SubmitVote(PlayerIndex, EDominoExtensionVote::Yes);
		}
	}
}

bool FDominoExtensionVoteTest::RunTest(const FString& Parameters)
{
	using namespace DominoExtensionVoteTestPrivate;

	TestEqual(TEXT("Vote duration is exactly 15 seconds"),
		FDominoExtensionVoteRules::VoteDurationSeconds, 15);

	// Exact near-target ties are eligible, including extended targets.
	{
		const FDominoMatchState Target3 = MakeMatch(3, 2, 2);
		const FDominoMatchState Target5 = MakeMatch(5, 4, 4);
		TestTrue(TEXT("Eligibility: target 3 at 2-2"), FDominoExtensionVoteRules::CanOfferExtension(Target3));
		TestTrue(TEXT("Eligibility: target 5 at 4-4"), FDominoExtensionVoteRules::CanOfferExtension(Target5));

		FDominoMatchState Target4 = MakeMatch(3, 2, 2);
		TestTrue(TEXT("Fixture: direct eligible extension 3 to 4 succeeds"), Target4.ExtendTargetByOne().IsSuccess());
		Target4.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		Target4.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamB));
		TestEqual(TEXT("Fixture: extended target is 4"), Target4.GetTargetMatchWins(), 4);
		TestTrue(TEXT("Eligibility: target 4 at 3-3"), FDominoExtensionVoteRules::CanOfferExtension(Target4));
	}

	// Unrelated ties and non-tied near-target scores are ineligible.
	{
		const FDominoMatchState UnrelatedTie = MakeMatch(5, 2, 2);
		const FDominoMatchState NonTie = MakeMatch(5, 4, 3);
		TestFalse(TEXT("Eligibility: target 5 at 2-2 is ineligible"),
			FDominoExtensionVoteRules::CanOfferExtension(UnrelatedTie));
		TestFalse(TEXT("Eligibility: target 5 at 4-3 is ineligible"),
			FDominoExtensionVoteRules::CanOfferExtension(NonTie));

		FDominoExtensionVoteRules Vote;
		const FDominoExtensionVoteResult BeginResult = Vote.BeginVote(UnrelatedTie);
		TestFalse(TEXT("Ineligible begin is rejected"), BeginResult.IsSuccess());
		TestFalse(TEXT("Ineligible begin leaves vote inactive"), Vote.IsActive());
		TestFalse(TEXT("Ineligible begin leaves vote unresolved"), Vote.IsResolved());
	}

	// Beginning a valid vote captures current and proposed targets and starts unanswered.
	{
		const FDominoMatchState Match = MakeMatch(3, 2, 2);
		FDominoExtensionVoteRules Vote;
		const FDominoExtensionVoteResult Result = Vote.BeginVote(Match);
		TestTrue(TEXT("Begin: eligible vote succeeds"), Result.IsSuccess());
		TestTrue(TEXT("Begin: vote is active"), Vote.IsActive());
		TestFalse(TEXT("Begin: vote is unresolved"), Vote.IsResolved());
		TestEqual(TEXT("Begin: current target is 3"), Vote.GetCurrentTarget(), 3);
		TestEqual(TEXT("Begin: proposed target is 4"), Vote.GetProposedTarget(), 4);
		for (int32 PlayerIndex = 0; PlayerIndex < FDominoExtensionVoteRules::PlayerCount; ++PlayerIndex)
		{
			TestEqual(TEXT("Begin: every player is unanswered"),
				Vote.GetPlayerVote(PlayerIndex), EDominoExtensionVote::NotAnswered);
		}
	}

	// Four explicit Yes votes accept immediately; unanswered is not Yes beforehand.
	{
		FDominoMatchState Match = MakeMatch(3, 2, 2);
		FDominoExtensionVoteRules Vote;
		Vote.BeginVote(Match);
		for (int32 PlayerIndex = 0; PlayerIndex < 3; ++PlayerIndex)
		{
			Vote.SubmitVote(PlayerIndex, EDominoExtensionVote::Yes);
		}
		TestEqual(TEXT("Before timeout: unanswered remains distinct"),
			Vote.GetPlayerVote(3), EDominoExtensionVote::NotAnswered);
		TestFalse(TEXT("Before timeout: three Yes votes do not resolve"), Vote.IsResolved());
		Vote.SubmitVote(3, EDominoExtensionVote::Yes);
		TestTrue(TEXT("Four Yes: resolves"), Vote.IsResolved());
		TestTrue(TEXT("Four Yes: accepted"), Vote.IsAccepted());
		TestFalse(TEXT("Four Yes: no longer active"), Vote.IsActive());
	}

	// One explicit No rejects immediately, before timeout.
	{
		const FDominoMatchState Match = MakeMatch(3, 2, 2);
		FDominoExtensionVoteRules Vote;
		Vote.BeginVote(Match);
		Vote.SubmitVote(0, EDominoExtensionVote::Yes);
		const FDominoExtensionVoteResult NoResult = Vote.SubmitVote(1, EDominoExtensionVote::No);
		TestTrue(TEXT("No: submission succeeds"), NoResult.IsSuccess());
		TestTrue(TEXT("No: vote resolves immediately"), Vote.IsResolved());
		TestTrue(TEXT("No: vote is rejected"), Vote.IsRejected());
		TestFalse(TEXT("No: vote is no longer active"), Vote.IsActive());
		TestEqual(TEXT("No: remaining player stays unanswered"),
			Vote.GetPlayerVote(2), EDominoExtensionVote::NotAnswered);
	}

	// Timeout converts every unanswered vote to Yes and accepts when no No exists.
	{
		const FDominoMatchState Match = MakeMatch(3, 2, 2);
		FDominoExtensionVoteRules Vote;
		Vote.BeginVote(Match);
		Vote.SubmitVote(0, EDominoExtensionVote::Yes);
		Vote.SubmitVote(1, EDominoExtensionVote::Yes);
		Vote.SubmitVote(2, EDominoExtensionVote::Yes);
		const FDominoExtensionVoteResult TimeoutResult = Vote.ResolveOnTimeout();
		TestTrue(TEXT("Timeout: resolves successfully"), TimeoutResult.IsSuccess());
		TestTrue(TEXT("Timeout: 3 Yes plus unanswered accepts"), Vote.IsAccepted());
		TestEqual(TEXT("Timeout: unanswered becomes effective Yes"),
			Vote.GetPlayerVote(3), EDominoExtensionVote::Yes);
	}

	// A prior No wins over unanswered votes and prevents timeout mutation.
	{
		const FDominoMatchState Match = MakeMatch(3, 2, 2);
		FDominoExtensionVoteRules Vote;
		Vote.BeginVote(Match);
		Vote.SubmitVote(0, EDominoExtensionVote::Yes);
		Vote.SubmitVote(1, EDominoExtensionVote::Yes);
		Vote.SubmitVote(2, EDominoExtensionVote::No);
		const FDominoExtensionVoteResult TimeoutResult = Vote.ResolveOnTimeout();
		TestFalse(TEXT("No then timeout: resolved vote cannot resolve again"), TimeoutResult.IsSuccess());
		TestTrue(TEXT("No then timeout: remains rejected"), Vote.IsRejected());
		TestEqual(TEXT("No then timeout: unanswered is not rewritten"),
			Vote.GetPlayerVote(3), EDominoExtensionVote::NotAnswered);
	}

	// Accepted extension applies exactly once and preserves the 2-2 score.
	{
		FDominoMatchState Match = MakeMatch(3, 2, 2);
		FDominoExtensionVoteRules Vote;
		Vote.BeginVote(Match);
		SubmitFourYes(Vote);
		const FDominoExtensionVoteResult ApplyResult = Vote.ApplyAcceptedExtension(Match);
		TestTrue(TEXT("Apply accepted: succeeds"), ApplyResult.IsSuccess());
		TestTrue(TEXT("Apply accepted: marks extension applied"), Vote.IsExtensionApplied());
		TestEqual(TEXT("Apply accepted: target changes 3 to 4"), Match.GetTargetMatchWins(), 4);
		TestEqual(TEXT("Apply accepted: Team A stays at 2"), Match.GetTeamAMatchWins(), 2);
		TestEqual(TEXT("Apply accepted: Team B stays at 2"), Match.GetTeamBMatchWins(), 2);

		const FDominoExtensionVoteResult DuplicateApply = Vote.ApplyAcceptedExtension(Match);
		TestFalse(TEXT("Apply accepted twice: rejected"), DuplicateApply.IsSuccess());
		TestEqual(TEXT("Apply accepted twice: specific failure"),
			DuplicateApply.Failure, EDominoExtensionVoteFailure::ExtensionAlreadyApplied);
		TestEqual(TEXT("Apply accepted twice: target remains 4"), Match.GetTargetMatchWins(), 4);
	}

	// A later independent vote can extend the same active match from 4 to 5.
	{
		FDominoMatchState Match = MakeMatch(3, 2, 2);
		FDominoExtensionVoteRules FirstVote;
		FirstVote.BeginVote(Match);
		SubmitFourYes(FirstVote);
		FirstVote.ApplyAcceptedExtension(Match);
		Match.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamA));
		Match.ApplySetResult(MakeNormalSetResult(EDominoTeam::TeamB));
		TestEqual(TEXT("Later extension fixture: score is 3-3"), Match.GetTeamAMatchWins(), 3);
		TestEqual(TEXT("Later extension fixture: other score is 3"), Match.GetTeamBMatchWins(), 3);

		FDominoExtensionVoteRules SecondVote;
		TestTrue(TEXT("Later extension: target 4 at 3-3 can begin"), SecondVote.BeginVote(Match).IsSuccess());
		SubmitFourYes(SecondVote);
		TestTrue(TEXT("Later extension: accepted apply succeeds"),
			SecondVote.ApplyAcceptedExtension(Match).IsSuccess());
		TestEqual(TEXT("Later extension: target changes 4 to 5"), Match.GetTargetMatchWins(), 5);
		TestEqual(TEXT("Later extension: Team A remains 3"), Match.GetTeamAMatchWins(), 3);
		TestEqual(TEXT("Later extension: Team B remains 3"), Match.GetTeamBMatchWins(), 3);
	}

	// Rejection never changes the match target or score.
	{
		FDominoMatchState Match = MakeMatch(3, 2, 2);
		FDominoExtensionVoteRules Vote;
		Vote.BeginVote(Match);
		Vote.SubmitVote(0, EDominoExtensionVote::No);
		const FDominoExtensionVoteResult ApplyResult = Vote.ApplyAcceptedExtension(Match);
		TestFalse(TEXT("Rejected apply: fails"), ApplyResult.IsSuccess());
		TestEqual(TEXT("Rejected apply: target remains 3"), Match.GetTargetMatchWins(), 3);
		TestEqual(TEXT("Rejected apply: Team A remains 2"), Match.GetTeamAMatchWins(), 2);
		TestEqual(TEXT("Rejected apply: Team B remains 2"), Match.GetTeamBMatchWins(), 2);
	}

	// Invalid and duplicate submissions do not mutate vote state.
	{
		const FDominoMatchState Match = MakeMatch(3, 2, 2);
		FDominoExtensionVoteRules Vote;
		Vote.BeginVote(Match);
		const FDominoExtensionVoteResult InvalidIndex =
			Vote.SubmitVote(4, EDominoExtensionVote::Yes);
		TestFalse(TEXT("Invalid player: rejected"), InvalidIndex.IsSuccess());
		TestFalse(TEXT("Invalid player: vote remains unresolved"), Vote.IsResolved());
		TestEqual(TEXT("Invalid player: all valid votes remain unanswered"),
			Vote.GetPlayerVote(0), EDominoExtensionVote::NotAnswered);

		const FDominoExtensionVoteResult InvalidValue =
			Vote.SubmitVote(0, EDominoExtensionVote::NotAnswered);
		TestFalse(TEXT("Invalid vote value: rejected"), InvalidValue.IsSuccess());
		TestEqual(TEXT("Invalid vote value: player remains unanswered"),
			Vote.GetPlayerVote(0), EDominoExtensionVote::NotAnswered);

		Vote.SubmitVote(0, EDominoExtensionVote::Yes);
		const FDominoExtensionVoteResult Duplicate =
			Vote.SubmitVote(0, EDominoExtensionVote::No);
		TestFalse(TEXT("Duplicate vote: rejected"), Duplicate.IsSuccess());
		TestEqual(TEXT("Duplicate vote: original Yes is preserved"),
			Vote.GetPlayerVote(0), EDominoExtensionVote::Yes);
		TestFalse(TEXT("Duplicate vote: cannot create rejection"), Vote.IsResolved());
	}

	// A resolved vote cannot be modified, restarted, or applied to another target.
	{
		FDominoMatchState Match = MakeMatch(3, 2, 2);
		FDominoExtensionVoteRules Vote;
		Vote.BeginVote(Match);
		SubmitFourYes(Vote);
		const FDominoExtensionVoteResult LateVote =
			Vote.SubmitVote(0, EDominoExtensionVote::No);
		TestFalse(TEXT("Resolved vote: submission rejected"), LateVote.IsSuccess());
		TestTrue(TEXT("Resolved vote: accepted result unchanged"), Vote.IsAccepted());
		TestFalse(TEXT("Resolved vote: restart rejected"), Vote.BeginVote(Match).IsSuccess());

		FDominoMatchState DifferentTarget = MakeMatch(5, 4, 4);
		const FDominoExtensionVoteResult WrongMatch = Vote.ApplyAcceptedExtension(DifferentTarget);
		TestFalse(TEXT("Changed target: accepted vote cannot apply"), WrongMatch.IsSuccess());
		TestEqual(TEXT("Changed target: specific failure"),
			WrongMatch.Failure, EDominoExtensionVoteFailure::MatchTargetChanged);
		TestEqual(TEXT("Changed target: target remains 5"), DifferentTarget.GetTargetMatchWins(), 5);
		TestEqual(TEXT("Changed target: Team A remains 4"), DifferentTarget.GetTeamAMatchWins(), 4);
		TestEqual(TEXT("Changed target: Team B remains 4"), DifferentTarget.GetTeamBMatchWins(), 4);
	}

	return true;
}
#endif
