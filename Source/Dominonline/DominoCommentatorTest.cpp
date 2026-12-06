#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DominoCommentator.h"
#include "DominoPresentationState.h"
#include "DominoText.h"

namespace DominoCommentatorTestData
{
	FDominoPresentationState Hand()
	{
		FDominoPresentationState S;
		S.bHandActive = true;
		S.PublicSeatHandCounts = {7, 7, 7, 7};
		S.CurrentPlayerIndex = 0;
		return S;
	}
	void Play(FDominoPresentationState& S, int32 Left, int32 Right)
	{
		FDominoPublicBoardTile T; T.LeftPip = Left; T.RightPip = Right; T.PlacementSequence = S.PlayedTileCount;
		S.PublicPlayedTiles.Add(T); --S.PublicSeatHandCounts[S.CurrentPlayerIndex];
		++S.PlayedTileCount; S.CurrentPlayerIndex = (S.CurrentPlayerIndex + 1) % 4;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoCommentatorEventsTest, "Dominonline.Commentator.Events",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FDominoCommentatorEventsTest::RunTest(const FString&)
{
	using namespace DominoCommentatorTestData;
	using E = EDominoCommentEvent;
	FDominoCommentator C;
	FDominoPresentationState S = Hand();
	TestEqual(TEXT("fresh hand opens the match"), C.Observe(S, 0), E::MatchStart);
	TestEqual(TEXT("no change, no line"), C.Observe(S, 0), E::None);
	Play(S, 6, 6);
	TestEqual(TEXT("opening double is not news"), C.Observe(S, 0), E::None);
	Play(S, 6, 3);
	TestEqual(TEXT("ordinary tile"), C.Observe(S, 0), E::None);
	Play(S, 3, 3);
	TestEqual(TEXT("seat 2 is our partner: our double"), C.Observe(S, 0), E::DoubleUs);
	Play(S, 3, 1);
	TestEqual(TEXT("seat 3 double check from team 1 view"), C.Observe(S, 1), E::None);
	++S.ConfirmedPassSerial; S.CurrentPlayerIndex = 1;
	TestEqual(TEXT("seat 0 passed"), C.Observe(S, 0), E::PassUs);
	S.PublicSeatHandCounts[1] = 1;
	TestEqual(TEXT("opponent down to one tile"), C.Observe(S, 0), E::LastTileThem);

	S.bHandActive = false; S.LastHandResult.Serial = 1; S.LastHandResult.WinningTeam = 1; S.LastHandResult.Points = 12;
	S.LastHandResult.Summary.Reason = EDominoHandEndReason::NormalFinish; S.TeamBSetScore = 12;
	TestEqual(TEXT("they won the hand"), C.Observe(S, 0), E::HandWonThem);
	S.LastHandResult.Serial = 2; S.LastHandResult.WinningTeam = 0; S.LastHandResult.Points = 40; S.TeamASetScore = 40;
	TestEqual(TEXT("we overtake: comeback"), C.Observe(S, 0), E::Comeback);
	S.LastHandResult.Serial = 3; S.LastHandResult.Summary.Reason = EDominoHandEndReason::BlockedWin; S.TeamASetScore = 50;
	TestEqual(TEXT("blocked board is a fish"), C.Observe(S, 0), E::Fish);
	S.LastHandResult.Serial = 4; S.LastHandResult.Summary.Reason = EDominoHandEndReason::NormalFinish; S.LastHandResult.Points = 35;
	S.TeamBSetScore = 47;
	S.LastHandResult.WinningTeam = 1;
	TestEqual(TEXT("big hand for them"), C.Observe(S, 0), E::BigHandThem);
	S.bMatchComplete = true; S.WinningTeamIndex = 0;
	TestEqual(TEXT("match won"), C.Observe(S, 0), E::MatchWonUs);
	TestEqual(TEXT("said once"), C.Observe(S, 0), E::None);

	// A new match rewinds the state; the jump itself is silent and the next match can start fresh.
	FDominoPresentationState Next = Hand();
	TestEqual(TEXT("rewind starts a new match"), C.Observe(Next, 0), E::MatchStart);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoCommentatorLinesTest, "Dominonline.Commentator.Lines",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FDominoCommentatorLinesTest::RunTest(const FString&)
{
	const FString Previous = DominoText::GetLanguage();
	for (uint8 I = 1; I < uint8(EDominoCommentEvent::Count); ++I)
	{
		const EDominoCommentEvent Event = EDominoCommentEvent(I);
		TestTrue(FString::Printf(TEXT("event %d has lines"), I), FDominoCommentator::LineCount(Event) > 0);
		for (int32 Seed = 0; Seed < FDominoCommentator::LineCount(Event); ++Seed)
		{
			const FString Line = FDominoCommentator::LineFor(Event, Seed);
			TestTrue(FString::Printf(TEXT("event %d line %d fits the caption"), I, Seed), !Line.IsEmpty() && Line.Len() <= 70);
		}
	}
	(void)Previous;
	return true;
}
#endif
