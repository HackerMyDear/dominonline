#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DominoGameState.h"
#include "DominoPresentationState.h"
#include "DominoShufflePresentation.generated.h"

UENUM(BlueprintType)
enum class EDominoShuffleStage : uint8 { Idle, ResultHold, Mixing, AwaitingDeal };

/** Local visual clock and a fixed instanced pool. Never invokes rules or deal RNG. */
UCLASS()
class DOMINONLINE_API ADominoShufflePresentation : public AActor
{
    GENERATED_BODY()
public:
    ADominoShufflePresentation();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void StartInitial(int32 Seat);
    void Observe(const ADominoGameState& State);
    void Observe(const FDominoPresentationState& State);
    void Cancel();
    static int32 ChooseLoserSeat(int32 WinningTeam, const TArray<bool>& Available, int32 PreviousSeat);
    UFUNCTION(BlueprintPure) EDominoShuffleStage GetStage() const { return Stage; }
    UFUNCTION(BlueprintPure) int32 GetShuffleSeat() const { return ShuffleSeat; }
    UFUNCTION(BlueprintPure) bool IsPresenting() const { return Stage != EDominoShuffleStage::Idle; }
    UFUNCTION(BlueprintPure) int32 GetPoolCount() const;
    const FDominoPublicHandResult& GetResult() const { return Result; }
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UInstancedStaticMeshComponent> Stones;
private:
    FVector PoolOffset = FVector::ZeroVector;
    EDominoShuffleStage Stage = EDominoShuffleStage::Idle;
    FDominoPublicHandResult Result;
    float Elapsed = 0.f;
    int32 ShuffleSeat = INDEX_NONE, ObservedSerial = INDEX_NONE;
    int32 PreviousSeats[2] = { INDEX_NONE, INDEX_NONE };
    bool bInitial = false;
    int32 LastClack = INDEX_NONE;
    void BeginMixing();
    void UpdateStones(float Alpha);
};
