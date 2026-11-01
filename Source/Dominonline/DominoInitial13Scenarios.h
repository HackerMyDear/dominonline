#pragma once
#include "DominoInitial13PointRule.h"

#if WITH_EDITOR && !UE_BUILD_SHIPPING
struct DOMINONLINE_API FDominoInitial13ScenarioResult
{
    FString TestId;
    FString TimestampUTC;
    FString Status;
    FString Input;
    FString Expected;
    FString Actual;
    FString Reason;
    FString Trace;
    bool IsPass() const { return Status == TEXT("PASS"); }
    FString ToDisplayString() const;
};

/** Both the dashboard and automation call these isolated cases. The scoring
 * implementation is the same pure gate used by the authoritative GameMode. */
namespace DominoInitial13Scenarios
{
    inline constexpr int32 Count = 7;
    DOMINONLINE_API FDominoInitial13ScenarioResult Run(int32 Index,
        FDominoInitial13PointRule& Model, FDominoSetScoreState& Scores);
    DOMINONLINE_API FString DescribeState(const FDominoInitial13PointRule& Model, const FDominoSetScoreState& Scores);
}
#endif
