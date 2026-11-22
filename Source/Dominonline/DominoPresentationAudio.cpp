#include "DominoPresentationAudio.h"

#include "Components/AudioComponent.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoGameState.h"
#include "DominoPlayerState.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundBase.h"

namespace
{
    float AudioLevel(float Value)
    {
        return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.f, 1.f) : 0.f;
    }

    UWorld* AudioWorld(const UObject* Context)
    {
        return GEngine && Context ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::ReturnNull) : nullptr;
    }

    bool CanPlayV2Audio(const UWorld* World)
    {
        return World && World->IsGameWorld() && World->AllowAudioPlayback()
            && World->GetNetMode() != NM_DedicatedServer
            && World->GetMapName().Contains(TEXT("CafeGameplay_V2"));
    }

    bool IsUICue(EDominoPresentationCue Cue)
    {
        return Cue == EDominoPresentationCue::UIClick || Cue == EDominoPresentationCue::TileSelect
            || Cue == EDominoPresentationCue::InvalidAction;
    }

    const TCHAR* CueAsset(EDominoPresentationCue Cue, int32 Variant)
    {
        switch (Cue)
        {
        case EDominoPresentationCue::UIClick: return TEXT("SW_V2_UIClick");
        case EDominoPresentationCue::TileSelect: return TEXT("SW_V2_TileSelect");
        case EDominoPresentationCue::InvalidAction: return TEXT("SW_V2_InvalidAction");
        case EDominoPresentationCue::Pass: return TEXT("SW_V2_Pass");
        case EDominoPresentationCue::DominoPlaced:
            return Variant == 0 ? TEXT("SW_V2_DominoPlaced_A") : Variant == 1
                ? TEXT("SW_V2_DominoPlaced_B") : TEXT("SW_V2_DominoPlaced_C");
        case EDominoPresentationCue::HandWin: return TEXT("SW_V2_HandWin");
        case EDominoPresentationCue::HandLoss: return TEXT("SW_V2_HandLoss");
        case EDominoPresentationCue::ShuffleScrape: return TEXT("SW_V2_ShuffleScrape");
        case EDominoPresentationCue::ShuffleSettle: return TEXT("SW_V2_ShuffleSettle");
        case EDominoPresentationCue::YourTurn: return TEXT("SW_V2_YourTurn");
        case EDominoPresentationCue::TimerTick: return TEXT("SW_V2_TimerTick");
        case EDominoPresentationCue::DominoSlam: return TEXT("SW_V2_DominoPlaced_A");
        default: return nullptr;
        }
    }
}

TArray<FSoftObjectPath> UDominoPresentationAudioState::GetPreloadAssetPaths()
{
    static const TCHAR* SoundNames[] = {
        TEXT("SW_V2_CafeAmbience"),
        TEXT("SW_V2_UIClick"),
        TEXT("SW_V2_TileSelect"),
        TEXT("SW_V2_InvalidAction"),
        TEXT("SW_V2_Pass"),
        TEXT("SW_V2_DominoPlaced_A"),
        TEXT("SW_V2_DominoPlaced_B"),
        TEXT("SW_V2_DominoPlaced_C"),
        TEXT("SW_V2_HandWin"),
        TEXT("SW_V2_HandLoss"),
        TEXT("SW_V2_ShuffleScrape"),
        TEXT("SW_V2_ShuffleSettle"),
        TEXT("SW_V2_YourTurn"),
        TEXT("SW_V2_TimerTick"),
    };
    TArray<FSoftObjectPath> Paths;
    Paths.Reserve(UE_ARRAY_COUNT(SoundNames));
    for (const TCHAR* Name : SoundNames)
    {
        Paths.Emplace(FString::Printf(TEXT("/Game/Audio/V2/%s.%s"), Name, Name));
    }
    return Paths;
}

void UDominoPresentationAudioState::StartAsyncPreload()
{
    if (IsRunningDedicatedServer()) return;
    const TArray<FSoftObjectPath> AudioPaths = GetPreloadAssetPaths();
    if (!AudioPaths.IsEmpty())
    {
        const TWeakObjectPtr<UDominoPresentationAudioState> Weak(this);
        AudioPreloadHandle = PreloadManager.RequestAsyncLoad(
            AudioPaths,
            FStreamableDelegate::CreateLambda([Weak]()
            {
                UDominoPresentationAudioState* Self = Weak.Get();
                if (!Self || !Self->bInitialized) return;
                for (const FSoftObjectPath& Path : GetPreloadAssetPaths())
                {
                    if (USoundBase* Sound = Cast<USoundBase>(Path.ResolveObject()))
                    {
                        const FName AssetName = Sound->GetFName();
                        if (AssetName == TEXT("SW_V2_CafeAmbience"))
                        {
                            if (!Self->AmbienceAsset) Self->AmbienceAsset = Sound;
                            Self->bDefaultAmbienceLoaded = true;
                        }
                        else if (!Self->LoadedSounds.Contains(AssetName))
                        {
                            Self->LoadedSounds.Add(AssetName, Sound);
                        }
                    }
                }
            }),
            FStreamableManager::AsyncLoadHighPriority);
    }
    const TArray<FSoftObjectPath> CafePaths = ADominoCafeEnvironmentV2::GetPreloadAssetPaths();
    if (!CafePaths.IsEmpty())
    {
        CafePreloadHandle = PreloadManager.RequestAsyncLoad(CafePaths, FStreamableDelegate());
    }
}

void UDominoPresentationAudioState::ReleaseCafePreloadHandle()
{
    if (CafePreloadHandle.IsValid())
    {
        CafePreloadHandle->ReleaseHandle();
        CafePreloadHandle.Reset();
    }
}

void UDominoPresentationAudioState::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (!GGameUserSettingsIni.IsEmpty()) LoadConfig(nullptr, *GGameUserSettingsIni);
    MasterVolume = AudioLevel(MasterVolume); UIVolume = AudioLevel(UIVolume);
    EffectsVolume = AudioLevel(EffectsVolume); AmbienceVolume = AudioLevel(AmbienceVolume);
    bInitialized = true;
    StartAsyncPreload();
}

void UDominoPresentationAudioState::Deinitialize()
{
    bInitialized = false;
    if (AudioPreloadHandle.IsValid()) { AudioPreloadHandle->CancelHandle(); AudioPreloadHandle.Reset(); }
    if (CafePreloadHandle.IsValid()) { CafePreloadHandle->CancelHandle(); CafePreloadHandle.Reset(); }
    StopAll(); LoadedSounds.Reset(); AmbienceAsset = nullptr;
    Super::Deinitialize();
}

TStatId UDominoPresentationAudioState::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UDominoPresentationAudioState, STATGROUP_Tickables);
}

void UDominoPresentationAudioState::Tick(float DeltaTime)
{
    ObservationAccumulator += DeltaTime;
    if (ObservationAccumulator < .05f) return;
    ObservationAccumulator = 0.f;
    UWorld* World = GetWorld();
    if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer
        || !World->GetMapName().Contains(TEXT("CafeGameplay_V2"))) return;
    EnsureAmbience(World);
    const APlayerController* Player = World->GetFirstPlayerController();
    if (!Player || !Player->IsLocalController()) return;
    ADominoGameState* Public = World->GetGameState<ADominoGameState>();
    if (!Public) return;
    const bool bPassing = Public->CurrentTimerMode == EDominoPublicTimerMode::Pass;
    // The first observation establishes the baseline: loading a live board must remain silent.
    if (LastObservedState.Get() == Public)
    {
        // Tile landing cues belong to the board visualizer, after any hand flight.
        if (Public->ConfirmedPassSerial != LastConfirmedPassSerial)
        {
            UDominoPresentationAudio::PlayCue(this, EDominoPresentationCue::Pass);
            FTimerHandle Knock; TWeakObjectPtr<UWorld> CueWorld(World);
            World->GetTimerManager().SetTimer(Knock, FTimerDelegate::CreateWeakLambda(this,[this,CueWorld]()
            {if(CueWorld.IsValid() && GetWorld()==CueWorld.Get()) UDominoPresentationAudio::PlayCue(this,EDominoPresentationCue::Pass);}),.13f,false);
        }
        int32 Winner = INDEX_NONE;
        if (Public->LastHandResult.Serial != LastResultSerial) Winner = Public->LastHandResult.WinningTeam;
        else if (Public->TeamASetScore > LastScoreA || Public->TeamAMatchWins > LastWinsA) Winner = 0;
        else if (Public->TeamBSetScore > LastScoreB || Public->TeamBMatchWins > LastWinsB) Winner = 1;
        else if (Public->bMatchComplete && !bLastMatchComplete) Winner = Public->WinningTeamIndex;
        const ADominoPlayerState* Seat = Player->GetPlayerState<ADominoPlayerState>();
        if (Winner != INDEX_NONE && Seat && Seat->SeatIndex >= 0 && Seat->SeatIndex < 4)
            UDominoPresentationAudio::PlayCue(this, Winner == Seat->SeatIndex % 2
                ? EDominoPresentationCue::HandWin : EDominoPresentationCue::HandLoss);
    }
    LastObservedState = Public;
    LastResultSerial = Public->LastHandResult.Serial;
    LastPlayedCount = Public->PlayedTileCount;
    LastScoreA = Public->TeamASetScore; LastScoreB = Public->TeamBSetScore;
    LastWinsA = Public->TeamAMatchWins; LastWinsB = Public->TeamBMatchWins;
    LastPassSeat = Public->CurrentPlayerIndex; LastPassEndTime = Public->ServerTimerEndTime;
    LastConfirmedPassSerial = Public->ConfirmedPassSerial;
    bLastPassing = bPassing; bLastMatchComplete = Public->bMatchComplete;
}

void UDominoPresentationAudioState::EnsureAmbience(UWorld* World)
{
    if (!bDefaultAmbienceLoaded)
    {
        bDefaultAmbienceLoaded = true;
        AmbienceAsset = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/V2/SW_V2_CafeAmbience.SW_V2_CafeAmbience"));
    }
    // Components do not survive travel, so a dead one in a fresh world means start again.
    if (AmbienceAsset && !IsValid(AmbienceComponent) && CanPlayV2Audio(World) && bSoundEnabled && MasterVolume * AmbienceVolume > 0.f)
        UDominoPresentationAudio::SetAmbience(World, AmbienceAsset);
}

void UDominoPresentationAudioState::SavePreferences()
{
    if (!GGameUserSettingsIni.IsEmpty()) SaveConfig(CPF_Config, *GGameUserSettingsIni);
}

void UDominoPresentationAudioState::StopAll()
{
    for (const TWeakObjectPtr<UAudioComponent>& Component : ActiveCues)
        if (Component.IsValid()) Component->Stop();
    ActiveCues.Reset();
    if (IsValid(AmbienceComponent)) AmbienceComponent->Stop();
    AmbienceComponent = nullptr;
}

void UDominoPresentationAudioState::UpdateActiveMix()
{
    if (!bSoundEnabled || MasterVolume <= 0.f) { StopAll(); return; }
    // One-shots are all shorter than half a second; apply their group gain immediately.
    ActiveCues.RemoveAll([](const TWeakObjectPtr<UAudioComponent>& Item) { return !Item.IsValid() || !Item->IsPlaying(); });
    for (const TWeakObjectPtr<UAudioComponent>& Component : ActiveCues)
    {
        const bool bUI = Component->ComponentHasTag(TEXT("DominoUIAudio"));
        Component->SetVolumeMultiplier(MasterVolume * (bUI ? UIVolume : EffectsVolume));
    }
    if (IsValid(AmbienceComponent)) AmbienceComponent->SetVolumeMultiplier(MasterVolume * AmbienceVolume);
}

UDominoPresentationAudioState* UDominoPresentationAudio::State(const UObject* WorldContextObject)
{
    UWorld* World = AudioWorld(WorldContextObject);
    UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
    return Game ? Game->GetSubsystem<UDominoPresentationAudioState>() : nullptr;
}

void UDominoPresentationAudio::PlayCue(const UObject* WorldContextObject, EDominoPresentationCue Cue)
{
    UWorld* World = AudioWorld(WorldContextObject);
    UDominoPresentationAudioState* Audio = State(WorldContextObject);
    if (!CanPlayV2Audio(World) || !Audio || !Audio->bSoundEnabled || Audio->MasterVolume <= 0.f) return;
    const float Gain = Audio->MasterVolume * (IsUICue(Cue) ? Audio->UIVolume : Audio->EffectsVolume);
    if (Gain <= 0.f) return;
    // World time restarts during menu travel. Never let old timestamps suppress new-world feedback.
    if (Audio->LastCueWorld.Get() != World) { Audio->LastCueWorld = World; Audio->LastCueTimes.Reset(); }
    const double Now = World->GetRealTimeSeconds();
    if (const double* Previous = Audio->LastCueTimes.Find(Cue))
        if (Now - *Previous < 0.045) return;
    const TCHAR* Name = CueAsset(Cue, Audio->PlacementVariant % 3);
    if (!Name) return;
    const FName Key(Name);
    TObjectPtr<USoundBase>* Cached = Audio->LoadedSounds.Find(Key);
    if (!Cached)
    {
        const FString Path = FString::Printf(TEXT("/Game/Audio/V2/%s.%s"), Name, Name);
        Audio->LoadedSounds.Add(Key, LoadObject<USoundBase>(nullptr, *Path));
        Cached = Audio->LoadedSounds.Find(Key);
    }
    if (!Cached || !IsValid(Cached->Get())) return;
    Audio->ActiveCues.RemoveAll([](const TWeakObjectPtr<UAudioComponent>& Item) { return !Item.IsValid() || !Item->IsPlaying(); });
    if (Audio->ActiveCues.Num() >= 8)
    {
        if (Audio->ActiveCues[0].IsValid()) Audio->ActiveCues[0]->Stop();
        Audio->ActiveCues.RemoveAt(0);
    }
    const bool bSlam = Cue == EDominoPresentationCue::DominoSlam;
    if (UAudioComponent* Component = UGameplayStatics::SpawnSound2D(World, Cached->Get(), bSlam ? Gain * 1.6f : Gain, bSlam ? .78f : 1.f))
    {
        if (IsUICue(Cue)) Component->ComponentTags.Add(TEXT("DominoUIAudio"));
        Audio->ActiveCues.Add(Component);
        Audio->LastCueTimes.Add(Cue, Now);
        if (Cue == EDominoPresentationCue::DominoPlaced) ++Audio->PlacementVariant;
    }
}

bool UDominoPresentationAudio::IsSoundEnabled(const UObject* Context)
{
    const UDominoPresentationAudioState* Audio = State(Context);
    return Audio ? Audio->bSoundEnabled : true;
}

void UDominoPresentationAudio::SetSoundEnabled(const UObject* Context, bool bEnabled)
{
    if (UDominoPresentationAudioState* Audio = State(Context))
    {
        Audio->bSoundEnabled = bEnabled;
        Audio->UpdateActiveMix(); Audio->SavePreferences();
        if (bEnabled && Audio->AmbienceAsset) SetAmbience(Context, Audio->AmbienceAsset);
    }
}

float UDominoPresentationAudio::GetMasterVolume(const UObject* Context) { auto* Audio = State(Context); return Audio ? Audio->MasterVolume : .8f; }
float UDominoPresentationAudio::GetUIVolume(const UObject* Context) { auto* Audio = State(Context); return Audio ? Audio->UIVolume : .32f; }
float UDominoPresentationAudio::GetEffectsVolume(const UObject* Context) { auto* Audio = State(Context); return Audio ? Audio->EffectsVolume : .7f; }
float UDominoPresentationAudio::GetAmbienceVolume(const UObject* Context) { auto* Audio = State(Context); return Audio ? Audio->AmbienceVolume : .12f; }

void UDominoPresentationAudio::SetMasterVolume(const UObject* Context, float Volume)
{
    if (auto* Audio = State(Context))
    {
        Audio->MasterVolume = AudioLevel(Volume); Audio->UpdateActiveMix(); Audio->SavePreferences();
        if (Audio->bSoundEnabled && Audio->MasterVolume > 0.f && Audio->AmbienceAsset && !IsValid(Audio->AmbienceComponent))
            SetAmbience(Context, Audio->AmbienceAsset);
    }
}
void UDominoPresentationAudio::SetUIVolume(const UObject* Context, float Volume)
{
    if (auto* Audio = State(Context)) { Audio->UIVolume = AudioLevel(Volume); Audio->UpdateActiveMix(); Audio->SavePreferences(); }
}
void UDominoPresentationAudio::SetEffectsVolume(const UObject* Context, float Volume)
{
    if (auto* Audio = State(Context)) { Audio->EffectsVolume = AudioLevel(Volume); Audio->UpdateActiveMix(); Audio->SavePreferences(); }
}
void UDominoPresentationAudio::SetAmbienceVolume(const UObject* Context, float Volume)
{
    if (auto* Audio = State(Context))
    {
        Audio->AmbienceVolume = AudioLevel(Volume); Audio->UpdateActiveMix(); Audio->SavePreferences();
        if (Audio->bSoundEnabled && Audio->AmbienceVolume > 0.f && Audio->AmbienceAsset && !IsValid(Audio->AmbienceComponent))
            SetAmbience(Context, Audio->AmbienceAsset);
    }
}

void UDominoPresentationAudio::SetAmbience(const UObject* Context, USoundBase* Sound)
{
    UDominoPresentationAudioState* Audio = State(Context);
    if (!Audio) return;
    Audio->AmbienceAsset = Sound;
    if (IsValid(Audio->AmbienceComponent)) Audio->AmbienceComponent->Stop();
    Audio->AmbienceComponent = nullptr;
    UWorld* World = AudioWorld(Context);
    if (Sound && CanPlayV2Audio(World) && Audio->bSoundEnabled && Audio->MasterVolume * Audio->AmbienceVolume > 0.f)
    {
        Audio->AmbienceComponent = UGameplayStatics::SpawnSound2D(World, Sound, Audio->MasterVolume * Audio->AmbienceVolume);
        UE_LOG(LogTemp, Log, TEXT("V2_AMBIENCE_STARTED Sound=%s Gain=%.3f Playing=%d"), *Sound->GetName(),
            Audio->MasterVolume * Audio->AmbienceVolume, IsValid(Audio->AmbienceComponent) && Audio->AmbienceComponent->IsPlaying());
    }
}

bool UDominoPresentationAudio::HasAmbienceAsset(const UObject* Context)
{
    const UDominoPresentationAudioState* Audio = State(Context);
    return Audio && IsValid(Audio->AmbienceAsset);
}

void UDominoPresentationAudio::CycleAmbienceLevel(const UObject* Context)
{
    const float Current = GetAmbienceVolume(Context);
    SetAmbienceVolume(Context, Current <= 0.f ? .12f : Current < .18f ? .24f : 0.f);
}

const TCHAR* UDominoPresentationAudio::AmbienceLevelName(float Volume)
{
    return Volume <= 0.f ? TEXT("off") : Volume < .18f ? TEXT("quiet") : TEXT("lively");
}

bool UDominoPresentationAudio::IsAmbiencePlaying(const UObject* Context)
{
    const UDominoPresentationAudioState* Audio = State(Context);
    return Audio && IsValid(Audio->AmbienceComponent) && Audio->AmbienceComponent->IsPlaying();
}

void UDominoPresentationAudio::PlayHaptic(const UObject* Context, EDominoHaptic Haptic)
{
    UWorld* World = AudioWorld(Context);
    UDominoPresentationAudioState* Audio = State(Context);
    if (!Audio || !Audio->bHapticsEnabled || !World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer
        || !World->GetMapName().Contains(TEXT("CafeGameplay_V2"))) return;
    APlayerController* Player = World->GetFirstPlayerController();
    if (!Player || !Player->IsLocalController()) return;
    const double Now = World->GetRealTimeSeconds();
    if (Now - Audio->LastHapticTime < .06) return;
    Audio->LastHapticTime = Now;
    // Android rounds any request above its 0.3 threshold to full strength, so length is the only dial.
    const float Duration = Haptic == EDominoHaptic::Tap ? .03f : Haptic == EDominoHaptic::Turn ? .07f
        : Haptic == EDominoHaptic::Slam ? .16f : .11f;
    Player->PlayDynamicForceFeedback(1.f, Duration, true, true, true, true);
}

bool UDominoPresentationAudio::IsHapticsEnabled(const UObject* Context)
{
    const UDominoPresentationAudioState* Audio = State(Context);
    return Audio ? Audio->bHapticsEnabled : true;
}

void UDominoPresentationAudio::SetHapticsEnabled(const UObject* Context, bool bEnabled)
{
    if (UDominoPresentationAudioState* Audio = State(Context)) { Audio->bHapticsEnabled = bEnabled; Audio->SavePreferences(); }
}
