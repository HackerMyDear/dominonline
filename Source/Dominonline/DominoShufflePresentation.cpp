#include "DominoShufflePresentation.h"
#include "DominoPresentationTiming.h"
#include "DominoTablePresentation.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "DominoPlayerController.h"
#include "DominoCharacterPresentation.h"
#include "DominoPresentationAudio.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

ADominoShufflePresentation::ADominoShufflePresentation()
{
    bReplicates = false;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    Stones = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FaceDownShuffleStones"));
    RootComponent = Stones;
    Stones->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Stones->SetCastShadow(false);
    Stones->SetVisibility(false);
}
void ADominoShufflePresentation::BeginPlay()
{
    Super::BeginPlay();
    if (!GetWorld()->GetMapName().Contains(TEXT("V2"))) return;
    UStaticMesh* PackBlank = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/Art/V2/Domino/PackRev1/SM_Domino_00.SM_Domino_00"));
    if (PackBlank)
    {
        // Face-down pools never carry the hidden hands' numbered faces.
        Stones->SetStaticMesh(PackBlank);
        return;
    }
    Stones->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/V2/Domino/SM_V2_DominoTile.SM_V2_DominoTile")));
    auto* Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/V2/Materials/M_V2_Surface_Master.M_V2_Surface_Master"));
    if (Surface)
    {
        auto* Back = UMaterialInstanceDynamic::Create(Surface, this);
        Back->SetVectorParameterValue(TEXT("Color"), FLinearColor(.40f,.30f,.12f));
        Back->SetScalarParameterValue(TEXT("Roughness"), .8f);
        auto* Edge = UMaterialInstanceDynamic::Create(Surface, this);
        Edge->SetVectorParameterValue(TEXT("Color"), FLinearColor(.78f,.73f,.62f));
        Edge->SetScalarParameterValue(TEXT("Roughness"), .55f);
        Stones->SetMaterial(0, Back); Stones->SetMaterial(1, Edge);
    }
}
int32 ADominoShufflePresentation::ChooseLoserSeat(int32 Winner, const TArray<bool>& Available, int32 Previous)
{
    if (Winner != 0 && Winner != 1) return INDEX_NONE;
    const int32 Team = 1 - Winner;
    const int32 First = Team == 0 ? 2 : 1;
    const int32 Second = (First + 2) % 4;
    const int32 Preferred = Previous == First ? Second : First;
    const int32 Other = Preferred == First ? Second : First;
    if (Available.IsValidIndex(Preferred) && Available[Preferred]) return Preferred;
    if (Available.IsValidIndex(Other) && Available[Other]) return Other;
    return INDEX_NONE;
}
void ADominoShufflePresentation::StartInitial(int32 Seat)
{
    if (!GetWorld() || !GetWorld()->GetMapName().Contains(TEXT("V2")) || Seat < 0 || Seat > 3) return;
    Cancel(); bInitial = true; ShuffleSeat = Seat; BeginMixing();
}
void ADominoShufflePresentation::Observe(const ADominoGameState& State)
{
    FDominoPresentationState V;V.FromUdp(State);Observe(V);
}
void ADominoShufflePresentation::Observe(const FDominoPresentationState& State)
{
    if (Stage == EDominoShuffleStage::AwaitingDeal &&
        (State.GameplayPhase == EDominoGameplayPhase::WaitingForOpeningMove || State.GameplayPhase == EDominoGameplayPhase::TurnInProgress
        || State.GameplayPhase == EDominoGameplayPhase::ExtensionVote || State.bMatchComplete)) Cancel();
    if (ObservedSerial == INDEX_NONE)
    {
        ObservedSerial = State.LastHandResult.Serial;
        if (!State.LastHandResult.bAwaitingContinue) return;
        --ObservedSerial; // Reconnecting during review must observe the same retained result.
    }
    if (State.LastHandResult.Serial == ObservedSerial)
    {
        if (Stage == EDominoShuffleStage::ResultHold && Result.bAwaitingContinue && !State.LastHandResult.bAwaitingContinue)
        {
            Result = State.LastHandResult;
            Elapsed = FMath::Max(0.f, State.GetServerWorldTimeSeconds() - Result.PresentationStartTime);
            SetActorTickEnabled(true);
        }
        return;
    }
    ObservedSerial = State.LastHandResult.Serial;
    if (State.bMatchComplete || State.GameplayPhase == EDominoGameplayPhase::MatchComplete) { Cancel(); return; }
    Cancel(); Result = State.LastHandResult;
    TArray<bool> Available; Available.Init(false, 4);
    for (int32 Seat = 0; Seat < 4; ++Seat)
        Available[Seat] = (State.PublicSeatConnected.IsValidIndex(Seat) && State.PublicSeatConnected[Seat])
            || (State.PublicSeatBotControlled.IsValidIndex(Seat) && State.PublicSeatBotControlled[Seat]);
    const int32 Loser = Result.WinningTeam == INDEX_NONE ? INDEX_NONE : 1 - Result.WinningTeam;
    ShuffleSeat = ChooseLoserSeat(Result.WinningTeam, Available, Loser >= 0 ? PreviousSeats[Loser] : INDEX_NONE);
    // A tied hand has no losing team; select an available seat without inventing a winner.
    if (Result.WinningTeam == INDEX_NONE)
        for (int32 Seat : {2, 1, 3, 0}) if (Available[Seat]) { ShuffleSeat = Seat; break; }
    if (ShuffleSeat != INDEX_NONE && Loser >= 0) PreviousSeats[Loser] = ShuffleSeat;
    Stage = EDominoShuffleStage::ResultHold;
    Elapsed = Result.bAwaitingContinue ? 0.f : FMath::Max(0.f, State.GetServerWorldTimeSeconds() - Result.PresentationStartTime);
    bInitial = false;
    SetActorTickEnabled(!Result.bAwaitingContinue);
    UE_LOG(LogTemp, Display, TEXT("V2_SHUFFLE_RESULT Serial=%d WinnerTeam=%d Points=%d FinalTiles=%d ChosenSeat=%d"),
        Result.Serial, Result.WinningTeam, Result.Points, Result.FinalBoard.Num(), ShuffleSeat);
}
void ADominoShufflePresentation::BeginMixing()
{
    Stage = EDominoShuffleStage::Mixing; Elapsed = 0.f; LastClack = INDEX_NONE;
    Stones->ClearInstances();
    for (int32 Index = 0; Index < 28; ++Index) Stones->AddInstance(FTransform::Identity);
    Stones->SetVisibility(true); SetActorTickEnabled(true); SetActorTickInterval(1.f / 30.f);
    PoolOffset = FVector(30.f, 0.f, 0.f);
    if (auto* PC = Cast<ADominoPlayerController>(GetOwner()))
        if (auto* Character = PC->GetCharacterForShuffle(ShuffleSeat))
        {
            const FVector Seat = GetActorTransform().InverseTransformPosition(Character->GetActorLocation());
            PoolOffset = FVector(Seat.X, Seat.Y, 0.f).GetSafeNormal() * 30.f;
            Character->TriggerShuffleReaction();
        }
    UpdateStones(0.f);
    UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::ShuffleScrape);
    UE_LOG(LogTemp, Display, TEXT("V2_SHUFFLE_BEGIN Initial=%d Serial=%d WinnerTeam=%d SeatId=%d Tiles=28 Duration=2.2"),
        bInitial, Result.Serial, Result.WinningTeam, ShuffleSeat);
}
void ADominoShufflePresentation::UpdateStones(float Alpha)
{
    const float Envelope = FMath::Sin(PI * FMath::Clamp(Alpha, 0.f, 1.f));
    for (int32 Index = 0; Index < 28; ++Index)
    {
        const float Phase = (Index / 7) * .4f + (Index % 7) * .11f;
        // Four separated rows move in restrained waves; the pool never uses physics/RNG.
        const float X = (Index / 7 - 1.5f) * 6.f + Envelope * FMath::Sin(Alpha * 4.f * PI + Phase) * 2.1f;
        const float Y = (Index % 7 - 3.f) * 6.1f + Envelope * FMath::Cos(Alpha * 3.f * PI + Phase) * 1.3f;
        const float Yaw = Index * 17.f + Envelope * FMath::Sin(Alpha * 5.f * PI + Phase) * 24.f;
        Stones->UpdateInstanceTransform(Index, FTransform(FRotator(0.f, Yaw, 180.f), FVector(X, Y, 75.5f) + PoolOffset, FVector(DominoTablePresentation::SizeScale)), false, Index == 27, true);
    }
}
void ADominoShufflePresentation::Tick(float DeltaTime)
{
    if (Stage == EDominoShuffleStage::ResultHold && Result.bAwaitingContinue) return;
    Super::Tick(DeltaTime); Elapsed += DeltaTime;
    if (Stage == EDominoShuffleStage::ResultHold && Elapsed >= DominoPresentationTiming::ResultHold)
    {
        if (ShuffleSeat == INDEX_NONE) Cancel(); else
        {
            const float CatchUp = Elapsed - DominoPresentationTiming::ResultHold;
            BeginMixing();
            Elapsed = CatchUp;
            UpdateStones(FMath::Clamp(Elapsed / DominoPresentationTiming::Shuffle, 0.f, 1.f));
        }
    }
    if (Stage == EDominoShuffleStage::Mixing)
    {
        const float Alpha = Elapsed / DominoPresentationTiming::Shuffle;
        UpdateStones(Alpha);
        const int32 Clack = FMath::FloorToInt(Elapsed / .4f);
        if (Clack != LastClack && Elapsed < 1.9f)
        { LastClack = Clack; UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::DominoPlaced); }
        if (Alpha >= 1.f)
        {
            UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::ShuffleSettle);
            UE_LOG(LogTemp, Display, TEXT("V2_SHUFFLE_END SeatId=%d PoolClearedBeforeReveal=1"), ShuffleSeat);
            if (bInitial) Cancel();
            else
            {
                Stones->ClearInstances(); Stones->SetVisibility(false);
                Stage = EDominoShuffleStage::AwaitingDeal; SetActorTickEnabled(false);
            }
        }
    }
}
int32 ADominoShufflePresentation::GetPoolCount() const { return Stones ? Stones->GetInstanceCount() : 0; }
void ADominoShufflePresentation::Cancel()
{
    Stage = EDominoShuffleStage::Idle; Elapsed = 0.f;
    Stones->ClearInstances(); Stones->SetVisibility(false); SetActorTickEnabled(false);
}
void ADominoShufflePresentation::EndPlay(const EEndPlayReason::Type Reason)
{ Cancel(); Super::EndPlay(Reason); }
