#pragma once

#include "CoreMinimal.h"
#include "DominoTile.h"
#include "DominoHandOutcomeRules.h"
#include "DominoHandEndSummary.generated.h"

UENUM(BlueprintType)
enum class EDominoHandEndReason : uint8 { None, NormalFinish, BlockedWin, EqualityCarry };

/** Public only after resolution. Live hands remain owner-only in PlayerState. */
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominoHandEndPlayer
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 Seat = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) int32 Team = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) TArray<FDominoTile> RemainingTiles;
    UPROPERTY(BlueprintReadOnly) int32 RemainingPips = 0;
    UPROPERTY(BlueprintReadOnly) int32 HandPoints = 0;
    UPROPERTY(BlueprintReadOnly) bool bLoneDoubleBlank = false;
};

/** Immutable scoring snapshot produced by GameMode, never recalculated by the HUD. */
USTRUCT(BlueprintType)
struct DOMINONLINE_API FDominoHandEndSummary
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) bool bValid = false;
    UPROPERTY(BlueprintReadOnly) EDominoHandEndReason Reason = EDominoHandEndReason::None;
    UPROPERTY(BlueprintReadOnly) int32 WinningTeam = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) int32 LosingTeam = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) int32 ResolvingSeat = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) TArray<FDominoHandEndPlayer> Players;
    UPROPERTY(BlueprintReadOnly) int32 Team0Subtotal = 0;
    UPROPERTY(BlueprintReadOnly) int32 Team1Subtotal = 0;
    UPROPERTY(BlueprintReadOnly) int32 BaseAward = 0;
    UPROPERTY(BlueprintReadOnly) int32 AwardedPoints = 0;
    UPROPERTY(BlueprintReadOnly) bool bInitial13RuleApplied = false;
    UPROPERTY(BlueprintReadOnly) bool bInitial13PhaseStillActive = false;
    UPROPERTY(BlueprintReadOnly) int32 OfficialAwardedPoints = 0;
    UPROPERTY(BlueprintReadOnly) FString Initial13Explanation;
    UPROPERTY(BlueprintReadOnly) int32 CarryIn = 0;
    UPROPERTY(BlueprintReadOnly) int32 CarryCandidate = 0;
    UPROPERTY(BlueprintReadOnly) int32 CarryOut = 0;
    UPROPERTY(BlueprintReadOnly) int32 NextStartingSeat = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) int32 NextStartingTeam = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly) int32 Team0SetScore = 0;
    UPROPERTY(BlueprintReadOnly) int32 Team1SetScore = 0;
    UPROPERTY(BlueprintReadOnly) int32 Team0MatchWins = 0;
    UPROPERTY(BlueprintReadOnly) int32 Team1MatchWins = 0;
    UPROPERTY(BlueprintReadOnly) int32 MatchTarget = 0;
    UPROPERTY(BlueprintReadOnly) bool bSetComplete = false;
    UPROPERTY(BlueprintReadOnly) bool bMatchComplete = false;
    UPROPERTY(BlueprintReadOnly) FString ReasonText;
    UPROPERTY(BlueprintReadOnly) FString ScoringExplanation;
    UPROPERTY(BlueprintReadOnly) FString SpecialRuleNotes;
    UPROPERTY(BlueprintReadOnly) FString NextStarterText;
};

struct DOMINONLINE_API FDominoHandEndSummaryBuilder
{
    static FDominoHandEndSummary Build(const FDominoHandOutcome& Outcome,
        const TArray<TArray<FDominoTile>>& ResolvedHands, int32 ResolvingSeat, int32 NextStartingSeat);
};
