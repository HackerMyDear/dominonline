#pragma once
#include "DominoGameMode.h"
#if WITH_DEV_AUTOMATION_TESTS
/** Simulates trusted gameplay setup; the existing match and set rules still compute the winner. */
struct FDominonlineTournamentCompletionTestAccessor
{
 static FDominoGameFlowResult Complete(ADominoGameMode& Mode,EDominoTeam Team)
 {
  Mode.MatchState.Reset(3);Mode.SetScoreState.Reset();
  FDominoSetResult Set;Set.WinningTeam=Team;Set.MatchWinsAwarded=1;
  Mode.MatchState.ApplySetResult(Set);Mode.MatchState.ApplySetResult(Set);
  FDominoHandOutcome Outcome;Outcome.Type=EDominoHandOutcomeType::NormalWin;Outcome.WinningTeam=Team;Outcome.BaseAward=101;Outcome.FinalAwardedPoints=101;
  Mode.SetScoreState.ApplyHandOutcome(Outcome);
  return Mode.CompletePhysicalSet();
 }
};
#endif
