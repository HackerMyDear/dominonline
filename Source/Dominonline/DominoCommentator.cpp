#include "DominoCommentator.h"

#include "DominoPresentationState.h"
#include "DominoText.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	struct FCommentLine { EDominoCommentEvent Event; const TCHAR* English; const TCHAR* Azerbaijani; };
	using E = EDominoCommentEvent;
	const FCommentLine CommentatorLines[] =
	{
#include "DominoCommentatorLines.inl"
	};
	const TCHAR* CommentatorSection = TEXT("/Script/Dominonline.Commentator");
}

bool FDominoCommentator::IsMajor(EDominoCommentEvent Event)
{
	switch (Event)
	{
	case E::Fish: case E::Tie: case E::HandWonUs: case E::HandWonThem: case E::BigHandUs: case E::BigHandThem:
	case E::Comeback: case E::MatchWonUs: case E::MatchWonThem: case E::MatchStart:
		return true;
	default:
		return false;
	}
}

int32 FDominoCommentator::LineCount(EDominoCommentEvent Event)
{
	int32 N = 0;
	for (const FCommentLine& L : CommentatorLines) N += L.Event == Event;
	return N;
}

FString FDominoCommentator::LineFor(EDominoCommentEvent Event, uint32 Seed)
{
	const int32 N = LineCount(Event);
	if (N == 0) return FString();
	int32 Pick = int32(Seed % uint32(N));
	const bool bAz = DominoText::GetLanguage() == TEXT("az");
	for (const FCommentLine& L : CommentatorLines)
		if (L.Event == Event && Pick-- == 0) return bAz ? L.Azerbaijani : L.English;
	return FString();
}

bool FDominoCommentator::IsEnabled()
{
	bool bEnabled = true;
	if (GConfig) GConfig->GetBool(CommentatorSection, TEXT("bEnabled"), bEnabled, GGameUserSettingsIni);
	return bEnabled;
}

void FDominoCommentator::SetEnabled(bool bEnabled)
{
	if (!GConfig) return;
	GConfig->SetBool(CommentatorSection, TEXT("bEnabled"), bEnabled, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

EDominoCommentEvent FDominoCommentator::Observe(const FDominoPresentationState& S, int32 LocalTeam)
{
	const auto Side = [LocalTeam](int32 Team, E Us, E Them) { return Team == LocalTeam ? Us : Them; };
	// A new match (or a rewound state) starts a fresh scope without commenting on the jump itself.
	const bool bRewound = bSeen && (S.LastHandResult.Serial < Result || (bComplete && !S.bMatchComplete));
	if (bRewound) Reset();
	E Event = E::None;
	if (!bSeen)
	{
		if (S.bHandActive && S.LastHandResult.Serial == 0 && S.PlayedTileCount <= 1 && !S.bMatchComplete) Event = E::MatchStart;
	}
	else if (S.bMatchComplete && !bComplete && S.WinningTeamIndex != INDEX_NONE)
	{
		Event = Side(S.WinningTeamIndex, E::MatchWonUs, E::MatchWonThem);
	}
	else if (S.LastHandResult.Serial > Result)
	{
		const FDominoPublicHandResult& R = S.LastHandResult;
		const int32 OldUs = LocalTeam == 0 ? ScoreA : ScoreB, OldThem = LocalTeam == 0 ? ScoreB : ScoreA;
		const int32 NewUs = LocalTeam == 0 ? S.TeamASetScore : S.TeamBSetScore, NewThem = LocalTeam == 0 ? S.TeamBSetScore : S.TeamASetScore;
		if (R.Summary.Reason == EDominoHandEndReason::EqualityCarry || R.WinningTeam == INDEX_NONE) Event = E::Tie;
		else if (R.Summary.Reason == EDominoHandEndReason::BlockedWin) Event = E::Fish;
		else if (R.WinningTeam == LocalTeam && OldUs < OldThem && NewUs > NewThem) Event = E::Comeback;
		else if (R.Points >= 30) Event = Side(R.WinningTeam, E::BigHandUs, E::BigHandThem);
		else Event = Side(R.WinningTeam, E::HandWonUs, E::HandWonThem);
	}
	else if (S.bHandActive)
	{
		// Last tile beats a double, a double beats a pass: one line per moment.
		for (int32 Seat = 0; Seat < S.PublicSeatHandCounts.Num() && Event == E::None; ++Seat)
			if (S.PublicSeatHandCounts[Seat] == 1 && Counts.IsValidIndex(Seat) && Counts[Seat] > 1)
				Event = Side(Seat % 2, E::LastTileUs, E::LastTileThem);
		if (Event == E::None && S.PlayedTileCount > Tiles && Turn != INDEX_NONE)
		{
			const FDominoPublicBoardTile* Newest = nullptr;
			for (const FDominoPublicBoardTile& T : S.PublicPlayedTiles)
				if (!Newest || T.PlacementSequence > Newest->PlacementSequence) Newest = &T;
			if (Newest && Newest->PlacementSequence > 0 && Newest->LeftPip == Newest->RightPip)
				Event = Side(Turn % 2, E::DoubleUs, E::DoubleThem);
		}
		if (Event == E::None && S.ConfirmedPassSerial > Pass && Turn != INDEX_NONE)
			Event = Side(Turn % 2, E::PassUs, E::PassThem);
	}
	bSeen = true; bComplete = S.bMatchComplete; Tiles = S.PlayedTileCount; Pass = S.ConfirmedPassSerial;
	Turn = S.CurrentPlayerIndex; Result = S.LastHandResult.Serial; ScoreA = S.TeamASetScore; ScoreB = S.TeamBSetScore;
	Counts = S.PublicSeatHandCounts;
	return Event;
}
