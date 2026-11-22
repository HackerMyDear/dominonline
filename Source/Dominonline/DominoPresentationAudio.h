#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "DominoPresentationAudio.generated.h"

class UAudioComponent;
class USoundBase;
class ADominoGameState;

UENUM(BlueprintType)
enum class EDominoPresentationCue : uint8
{
    UIClick,
    TileSelect,
    InvalidAction,
    Pass,
    DominoPlaced,
    HandWin,
    HandLoss,
    ShuffleScrape,
    ShuffleSettle,
    YourTurn,
    TimerTick,
    /** The tile that ends a hand: the placement sound, louder and pitched down. */
    DominoSlam
};

/** Short phone vibrations. Presentation only; never tied to authoritative state changes. */
UENUM(BlueprintType)
enum class EDominoHaptic : uint8
{
    Tap,
    Turn,
    Invalid,
    Slam
};

/** Local presentation preferences and short sound ownership. No gameplay or replicated state. */
UCLASS(Config=GameUserSettings)
class DOMINONLINE_API UDominoPresentationAudioState : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override { return bInitialized && !IsTemplate(); }
    virtual TStatId GetStatId() const override;
    virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }
    /** Asset paths preloaded asynchronously before match start to avoid mid-match LoadObject hitches. */
    static TArray<FSoftObjectPath> GetPreloadAssetPaths();
    bool HasPreloadRequest() const { return AudioPreloadHandle.IsValid(); }
    bool HasCafePreloadHandle() const { return CafePreloadHandle.IsValid(); }
    void ReleaseCafePreloadHandle();

private:
    friend class UDominoPresentationAudio;
    FStreamableManager PreloadManager;
    TSharedPtr<FStreamableHandle> AudioPreloadHandle;
    TSharedPtr<FStreamableHandle> CafePreloadHandle;
    void StartAsyncPreload();
    UPROPERTY(Config) bool bSoundEnabled = true;
    UPROPERTY(Config) float MasterVolume = 0.8f;
    UPROPERTY(Config) float UIVolume = 0.32f;
    UPROPERTY(Config) float EffectsVolume = 0.7f;
    UPROPERTY(Config) float AmbienceVolume = 0.12f;
    UPROPERTY(Config) bool bHapticsEnabled = true;
    UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> LoadedSounds;
    UPROPERTY() TObjectPtr<USoundBase> AmbienceAsset;
    UPROPERTY() TObjectPtr<UAudioComponent> AmbienceComponent;
    TArray<TWeakObjectPtr<UAudioComponent>> ActiveCues;
    TMap<EDominoPresentationCue, double> LastCueTimes;
    TWeakObjectPtr<UWorld> LastCueWorld;
    double LastHapticTime = -1.0;
    bool bDefaultAmbienceLoaded = false;
    int32 PlacementVariant = 0;
    bool bInitialized = false;
    float ObservationAccumulator = 0.f;
    TWeakObjectPtr<ADominoGameState> LastObservedState;
    int32 LastResultSerial = 0;
    int32 LastPlayedCount = 0;
    int32 LastScoreA = 0, LastScoreB = 0, LastWinsA = 0, LastWinsB = 0;
    int32 LastPassSeat = INDEX_NONE;
    int32 LastConfirmedPassSerial = 0;
    float LastPassEndTime = 0.f;
    bool bLastPassing = false;
    bool bLastMatchComplete = false;
    void SavePreferences();
    void StopAll();
    void UpdateActiveMix();
    /** Keeps the cafe loop running in the V2 gameplay world; travel destroys the old component. */
    void EnsureAmbience(UWorld* World);
};

/** V2-only sound hooks. Play confirmed gameplay events, never speculative server requests. */
UCLASS()
class DOMINONLINE_API UDominoPresentationAudio : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static void PlayCue(const UObject* WorldContextObject, EDominoPresentationCue Cue);

    UFUNCTION(BlueprintPure, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static bool IsSoundEnabled(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static void SetSoundEnabled(const UObject* WorldContextObject, bool bEnabled);

    UFUNCTION(BlueprintPure, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static float GetMasterVolume(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static void SetMasterVolume(const UObject* WorldContextObject, float Volume);
    UFUNCTION(BlueprintPure, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static float GetUIVolume(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static void SetUIVolume(const UObject* WorldContextObject, float Volume);
    UFUNCTION(BlueprintPure, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static float GetEffectsVolume(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static void SetEffectsVolume(const UObject* WorldContextObject, float Volume);
    UFUNCTION(BlueprintPure, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static float GetAmbienceVolume(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static void SetAmbienceVolume(const UObject* WorldContextObject, float Volume);

    /** Replaces the cafe loop (SW_V2_CafeAmbience by default). Null stops it until another sound is set. */
    UFUNCTION(BlueprintCallable, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static void SetAmbience(const UObject* WorldContextObject, USoundBase* Sound);
    UFUNCTION(BlueprintPure, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static bool HasAmbienceAsset(const UObject* WorldContextObject);
    UFUNCTION(BlueprintPure, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static bool IsAmbiencePlaying(const UObject* WorldContextObject);
    /** Off, quiet (default 0.12), lively (0.24), then off again. */
    static void CycleAmbienceLevel(const UObject* WorldContextObject);
    /** Catalog key for the menu label: "off", "quiet" or "lively". */
    static const TCHAR* AmbienceLevelName(float Volume);

    /** Vibrates the phone briefly. Respects the haptics preference; harmless where no vibrator exists. */
    UFUNCTION(BlueprintCallable, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static void PlayHaptic(const UObject* WorldContextObject, EDominoHaptic Haptic);
    UFUNCTION(BlueprintPure, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static bool IsHapticsEnabled(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, Category="Domino|Presentation|Audio", meta=(WorldContext="WorldContextObject"))
    static void SetHapticsEnabled(const UObject* WorldContextObject, bool bEnabled);

private:
    static UDominoPresentationAudioState* State(const UObject* WorldContextObject);
};
