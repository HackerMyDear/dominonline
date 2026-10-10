#include "DominoHandEndSummary.h"

FDominoHandEndSummary FDominoHandEndSummaryBuilder::Build(const FDominoHandOutcome& Outcome,
    const TArray<TArray<FDominoTile>>& Hands, int32 ResolvingSeat, int32 NextStartingSeat)
{
    FDominoHandEndSummary S;
    if (!Outcome.IsSuccess() || !Outcome.IsFinished() || Hands.Num() != 4 || ResolvingSeat < 0 || ResolvingSeat > 3) return S;
    for (int32 Seat = 0; Seat < 4; ++Seat)
    {
        const auto Score = FDominoLockRules::CalculateHandScore(Hands[Seat]);
        if (!Score.IsSuccess()) return FDominoHandEndSummary{};
        auto& P = S.Players.AddDefaulted_GetRef();
        P.Seat = Seat; P.Team = Seat % 2; P.RemainingTiles = Hands[Seat]; P.HandPoints = Score.Score;
        for (const auto& Tile : Hands[Seat]) P.RemainingPips += Tile.GetTotalPips();
        P.bLoneDoubleBlank = Hands[Seat].Num() == 1 && Hands[Seat][0] == FDominoTile(0, 0);
        if (P.bLoneDoubleBlank)
        {
            if (!S.SpecialRuleNotes.IsEmpty()) S.SpecialRuleNotes += TEXT("  ");
            S.SpecialRuleNotes += FString::Printf(TEXT("Seat %d: lone [0|0] counts as 10 points, not 0 pips."), Seat);
        }
    }
    S.Team0Subtotal = FDominoLockRules::CalculateTeamScore(Hands, EDominoTeam::TeamA).Score;
    S.Team1Subtotal = FDominoLockRules::CalculateTeamScore(Hands, EDominoTeam::TeamB).Score;
    S.WinningTeam = Outcome.WinningTeam.IsSet() ? static_cast<int32>(Outcome.WinningTeam.GetValue()) : INDEX_NONE;
    S.LosingTeam = S.WinningTeam == INDEX_NONE ? INDEX_NONE : 1 - S.WinningTeam;
    S.ResolvingSeat = ResolvingSeat;
    S.BaseAward = Outcome.BaseAward; S.AwardedPoints = Outcome.FinalAwardedPoints;
    S.CarryIn = Outcome.PendingTiePointsBeforeResolution;
    S.CarryCandidate = Outcome.TieCandidate; S.CarryOut = Outcome.PendingTiePointsAfterResolution;
    switch (Outcome.Type)
    {
    case EDominoHandOutcomeType::NormalWin:
        S.Reason = EDominoHandEndReason::NormalFinish;
        S.ReasonText = FString::Printf(TEXT("Normal finish - Seat %d played their last tile"), ResolvingSeat);
        break;
    case EDominoHandOutcomeType::LockedWin:
        S.Reason = EDominoHandEndReason::BlockedWin;
        S.ReasonText = TEXT("Blocked hand - lower team total wins");
        break;
    case EDominoHandOutcomeType::LockedTie:
        S.Reason = EDominoHandEndReason::EqualityCarry;
        S.ReasonText = TEXT("Equality lock - points carried forward");
        break;
    default: return FDominoHandEndSummary{};
    }
    if (S.Reason == EDominoHandEndReason::EqualityCarry)
    {
        S.ScoringExplanation = FString::Printf(TEXT("Equal totals: %d = %d. No points awarded. Carry keeps the larger of previous %d and this hand's combined %d: %d goes forward."),
            S.Team0Subtotal, S.Team1Subtotal, S.CarryIn, S.CarryCandidate, S.CarryOut);
    }
    else
    {
        S.ScoringExplanation = FString::Printf(TEXT("Team %d receives the losing team's %d points + %d carried points = %d awarded."),
            S.WinningTeam, S.BaseAward, S.CarryIn, S.AwardedPoints);
    }
    if (NextStartingSeat >= 0 && NextStartingSeat < 4)
    {
        S.NextStartingSeat = NextStartingSeat; S.NextStartingTeam = NextStartingSeat % 2;
        S.NextStarterText = FString::Printf(TEXT("Next hand: Seat %d / Team %d starts"), S.NextStartingSeat, S.NextStartingTeam);
    }
    else S.NextStarterText = TEXT("Next set starter is determined by the required double after dealing");
    S.bValid = true;
    return S;
}
