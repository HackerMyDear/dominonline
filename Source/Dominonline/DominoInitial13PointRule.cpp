#include "DominoInitial13PointRule.h"

void FDominoInitial13PointRule::ResetForNewMatch(int32 OfficialA, int32 OfficialB)
{
    *this = FDominoInitial13PointRule{};
    bInitialized = true;
    bActive = OfficialA == 0 && OfficialB == 0;
    bFirstOfficialScoreCommitted = !bActive;
    LastTransition = EDominoInitial13Transition::NewMatch;
}

FDominoHandStartResult FDominoInitial13PointRule::ResolveStart(
    const FDominoHandStartState& NormalState, const TArray<TArray<FDominoTile>>& FreshHands) const
{
    // Reuse full legal-deal/unique-tile validation and locate the actual holder.
    // The normal set-double cycle is neither reset nor advanced by this override.
    return FDominoHandStartRules::ResolveStart(bActive ? FDominoHandStartState{} : NormalState, FreshHands);
}

FDominoInitial13Application FDominoInitial13PointRule::ApplyCompletedHand(
    const FDominoHandOutcome& Outcome, int64 HandId, FDominoSetScoreState& OfficialScores)
{
    FDominoInitial13Application Result;
    if (HandId <= 0) { Result.Failure=EDominoInitial13Failure::InvalidHandId; return Result; }
    if (HandId <= LastProcessedHandId) { Result.Failure=EDominoInitial13Failure::DuplicateOrStaleHand; return Result; }
    if (!Outcome.IsFinished()) { Result.Failure=EDominoInitial13Failure::IncompleteHand; return Result; }

    // Validate with the existing scorer before changing any phantom state.
    FDominoSetScoreState ValidatedScores=OfficialScores;
    const auto Validation=ValidatedScores.ApplyHandOutcome(Outcome);
    if (!Validation.IsSuccess())
    { Result.Failure=EDominoInitial13Failure::InvalidOutcome; Result.ScoreFailure=Validation.Failure; return Result; }

    auto Next=*this;
    Next.bInitialized=true;
    // Supports a pre-existing/restored nonzero official score without ever
    // reactivating this phase when a subsequent physical set resets to 0:0.
	if (OfficialScores.GetTeamAScore()>0 || OfficialScores.GetTeamBScore()>0)
	{
		Next.bActive=false;
		Next.bFirstOfficialScoreCommitted=true;
		Next.PhantomTeam=INDEX_NONE;
		Next.PhantomPoints=0;
		Next.ConsecutiveHands=0;
	}
    Result.bWasInitialPhase=Next.bActive;
    Next.bLastHandInitialPhase=Next.bActive;
    Next.LastProcessedHandId=HandId;
    Next.LastHandAward=Outcome.FinalAwardedPoints;
    Next.LastScoringTeam=Outcome.WinningTeam.IsSet()?static_cast<int32>(Outcome.WinningTeam.GetValue()):INDEX_NONE;
    Next.LastOfficialAward=0;

    if (!Validation.bScoreApplied)
    {
        // Approved: tied/zero-scoring hands leave both phantom values intact.
        Next.LastTransition=EDominoInitial13Transition::NonScoringHand;
    }
    else if (!Next.bActive)
    {
        OfficialScores=MoveTemp(ValidatedScores);
        Next.LastOfficialAward=Outcome.FinalAwardedPoints;
        Next.bFirstOfficialScoreCommitted=true;
        Next.LastTransition=EDominoInitial13Transition::NormalScore;
    }
    else
    {
        const bool bOpponentInterrupted=Next.PhantomTeam!=INDEX_NONE && Next.PhantomTeam!=Next.LastScoringTeam;
        if (bOpponentInterrupted) { Next.PhantomPoints=0; Next.ConsecutiveHands=0; }
        Next.PhantomTeam=Next.LastScoringTeam;
        const int64 Combined=int64(Next.PhantomPoints)+Outcome.FinalAwardedPoints;
        if (Combined>MAX_int32) { Result.Failure=EDominoInitial13Failure::IntegerOverflow; return Result; }
        if (Outcome.FinalAwardedPoints>=Threshold)
        {
            auto OfficialOutcome=Outcome;
            OfficialOutcome.FinalAwardedPoints=int32(Combined);
            FDominoSetScoreState CommittedScores=OfficialScores;
            const auto Commit=CommittedScores.ApplyHandOutcome(OfficialOutcome);
            if (!Commit.IsSuccess())
            { Result.Failure=EDominoInitial13Failure::InvalidOutcome; Result.ScoreFailure=Commit.Failure; return Result; }
            OfficialScores=MoveTemp(CommittedScores);
            Next.LastOfficialAward=int32(Combined);
            Next.PhantomTeam=INDEX_NONE; Next.PhantomPoints=0; Next.ConsecutiveHands=0;
            Next.bFirstOfficialScoreCommitted=true; Next.bActive=false;
            Next.LastTransition=EDominoInitial13Transition::FirstOfficialScore;
        }
        else
        {
            Next.PhantomPoints=int32(Combined); ++Next.ConsecutiveHands;
            Next.LastTransition=bOpponentInterrupted?EDominoInitial13Transition::OpponentInterrupted:EDominoInitial13Transition::PhantomAdded;
            if (Next.ConsecutiveHands==ExpirationHands)
            {
                Next.PhantomTeam=INDEX_NONE; Next.PhantomPoints=0; Next.ConsecutiveHands=0;
                Next.LastTransition=EDominoInitial13Transition::PhantomExpired;
            }
        }
    }
    Result.OfficialAward=Next.LastOfficialAward;
    *this=MoveTemp(Next);
    return Result;
}

const TCHAR* FDominoInitial13PointRule::DescribeTransition(EDominoInitial13Transition Transition)
{
    switch(Transition)
    {
    case EDominoInitial13Transition::NewMatch: return TEXT("Yeni matç: ilkin 13 xal mərhələsi");
    case EDominoInitial13Transition::PhantomAdded: return TEXT("13-dən az əl mükafatı xəyali balansa əlavə edildi");
    case EDominoInitial13Transition::OpponentInterrupted: return TEXT("Rəqib xal qazandı: əvvəlki balans silindi, yeni ardıcıllıq başladı");
    case EDominoInitial13Transition::PhantomExpired: return TEXT("Üçüncü ardıcıl xallı əl: bütün xəyali xallar silindi, sayğac sıfırlandı");
    case EDominoInitial13Transition::FirstOfficialScore: return TEXT("Bir əl ən azı 13 xal verdi: xəyali balansla birlikdə rəsmiləşdi, mərhələ bitdi");
    case EDominoInitial13Transition::NormalScore: return TEXT("Adi Domino 101 hesablanması");
    case EDominoInitial13Transition::NonScoringHand: return TEXT("Xalsız bərabərə əl: xəyali balans və sayğac dəyişmədi");
    default: return TEXT("Hələ tamamlanmış əl yoxdur");
    }
}
