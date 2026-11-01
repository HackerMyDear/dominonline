#pragma once

#include "CoreMinimal.h"
#include "DominoSetScoreState.h"
#include "DominoHandStartRules.h"

enum class EDominoInitial13Transition : uint8
{
    None, NewMatch, PhantomAdded, OpponentInterrupted, PhantomExpired,
    FirstOfficialScore, NormalScore, NonScoringHand
};

enum class EDominoInitial13Failure : uint8
{
    None, InvalidHandId, DuplicateOrStaleHand, IncompleteHand, InvalidOutcome, IntegerOverflow
};

struct DOMINONLINE_API FDominoInitial13Application
{
    EDominoInitial13Failure Failure = EDominoInitial13Failure::None;
    EDominoSetScoreFailure ScoreFailure = EDominoSetScoreFailure::None;
    int32 OfficialAward = 0;
    bool bWasInitialPhase = false;
    bool IsSuccess() const { return Failure == EDominoInitial13Failure::None; }
};

/** Match-lifetime, pure transactional gate around the existing 101 score state.
 * It has no account, reward, network, UObject or persistence dependencies.
 * A completed hand's existing settled award (including tie carry) is the
 * threshold input. Valid zero-award ties preserve the phantom sequence.
 */
class DOMINONLINE_API FDominoInitial13PointRule
{
public:
    static constexpr int32 Threshold = 13;
    static constexpr int32 ExpirationHands = 3;

    void ResetForNewMatch(int32 OfficialA = 0, int32 OfficialB = 0);
    FDominoInitial13Application ApplyCompletedHand(const FDominoHandOutcome& Outcome,
        int64 HandId, FDominoSetScoreState& OfficialScores);
    FDominoHandStartResult ResolveStart(const FDominoHandStartState& NormalState,
        const TArray<TArray<FDominoTile>>& FreshHands) const;

    bool IsInitialized() const { return bInitialized; }
    bool IsActive() const { return bActive; }
    bool IsFirstOfficialScoreCommitted() const { return bFirstOfficialScoreCommitted; }
    int32 GetPhantomTeam() const { return PhantomTeam; }
    int32 GetPhantomPoints() const { return PhantomPoints; }
    int32 GetConsecutiveHands() const { return ConsecutiveHands; }
    int64 GetLastProcessedHandId() const { return LastProcessedHandId; }
    int32 GetLastScoringTeam() const { return LastScoringTeam; }
    int32 GetLastHandAward() const { return LastHandAward; }
    int32 GetLastOfficialAward() const { return LastOfficialAward; }
    bool WasLastHandInitialPhase() const { return bLastHandInitialPhase; }
    EDominoInitial13Transition GetLastTransition() const { return LastTransition; }
    static const TCHAR* DescribeTransition(EDominoInitial13Transition Transition);

private:
    bool bInitialized = false;
    bool bActive = false;
    bool bFirstOfficialScoreCommitted = false;
    int32 PhantomTeam = INDEX_NONE;
    int32 PhantomPoints = 0;
    int32 ConsecutiveHands = 0;
    int64 LastProcessedHandId = 0;
    int32 LastScoringTeam = INDEX_NONE;
    int32 LastHandAward = 0;
    int32 LastOfficialAward = 0;
    bool bLastHandInitialPhase = false;
    EDominoInitial13Transition LastTransition = EDominoInitial13Transition::None;
};
