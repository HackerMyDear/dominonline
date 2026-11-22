#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "DominoCafeEnvironmentV2.h"
#include "DominoPresentationAudio.h"
#include "Engine/GameInstance.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoV2AudioAssetsTest, "Dominonline.CafeV2.AudioAssetIntegrity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FDominoV2AudioAssetsTest::RunTest(const FString& Parameters)
{
    const TCHAR* Names[] = { TEXT("DominoPlaced_A"), TEXT("DominoPlaced_B"), TEXT("DominoPlaced_C"),
        TEXT("UIClick"), TEXT("TileSelect"), TEXT("InvalidAction"), TEXT("Pass"), TEXT("HandWin"), TEXT("HandLoss") };
    int32 TotalPCMBytes = 0;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
    {
        const FString Name = FString(TEXT("SW_V2_")) + Names[Index];
        const FString Path = FString::Printf(TEXT("/Game/Audio/V2/%s.%s"), *Name, *Name);
        USoundWave* Wave = LoadObject<USoundWave>(nullptr, *Path);
        if (!TestNotNull(*Name, Wave)) continue;
        TestFalse(*FString::Printf(TEXT("%s cannot start a persistent loop"), *Name), Wave->bLooping);
        TestEqual(*FString::Printf(TEXT("%s is mono"), *Name), Wave->NumChannels, 1);
        TestTrue(*FString::Printf(TEXT("%s is brief feedback"), *Name), Wave->GetDuration() > .04f && Wave->GetDuration() <= .45f);
        TestTrue(*FString::Printf(TEXT("%s stays inline instead of streaming tiny fragments"), *Name),
            Wave->GetLoadingBehavior() == ESoundWaveLoadingBehavior::ForceInline);
        const bool bUI = Index >= 3 && Index <= 5;
        const USoundClass* Category = Wave->SoundClassObject;
        if (TestNotNull(*FString::Printf(TEXT("%s has an authored mix category"), *Name), Category))
        {
            TestEqual(*FString::Printf(TEXT("%s uses the right group"), *Name), Category->GetName(),
                FString(bUI ? TEXT("SC_V2_UI") : TEXT("SC_V2_Effects")));
            TestEqual(*FString::Printf(TEXT("%s has correct UI pause policy"), *Name), bool(Category->Properties.bIsUISound), bUI);
        }
        TArray<uint8> PCM;
        uint32 Rate = 0; uint16 Channels = 0;
        if (TestTrue(*FString::Printf(TEXT("%s preserves original source PCM"), *Name), Wave->GetImportedSoundWaveData(PCM, Rate, Channels)))
        {
            TestEqual(TEXT("Source sample rate remains mobile-conscious"), Rate, 24000u);
            TestEqual(TEXT("Source channels remain mono"), Channels, uint16(1));
            TestTrue(TEXT("PCM contains actual audio samples"), PCM.Num() > 1000 && PCM.Num() % 2 == 0);
            TotalPCMBytes += PCM.Num();
            if (PCM.Num() >= 4)
            {
                int16 First = 0, Last = 0;
                FMemory::Memcpy(&First, PCM.GetData(), sizeof(int16));
                FMemory::Memcpy(&Last, PCM.GetData() + PCM.Num() - 2, sizeof(int16));
                TestEqual(TEXT("Start edge is silent"), First, int16(0));
                TestEqual(TEXT("End edge is silent"), Last, int16(0));
                int32 Peak = 0;
                for (int32 Offset = 0; Offset < PCM.Num(); Offset += 2)
                {
                    int16 Sample = 0; FMemory::Memcpy(&Sample, PCM.GetData() + Offset, sizeof(int16));
                    Peak = FMath::Max(Peak, FMath::Abs(int32(Sample)));
                }
                TestTrue(TEXT("Authored feedback is audible and retains headroom"), Peak > 4000 && Peak < 20000);
            }
        }
    }
    TestEqual(TEXT("Nine short clips preserve the expected total source PCM budget"), TotalPCMBytes, 85680);
    AddInfo(FString::Printf(TEXT("V2 authored audio: 9 mono clips; %d bytes original PCM."), TotalPCMBytes));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoV2TurnAmbienceAudioTest, "Dominonline.CafeV2.TurnAndAmbienceAudio",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FDominoV2TurnAmbienceAudioTest::RunTest(const FString& Parameters)
{
    auto Load = [](const TCHAR* Name) { return LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/V2/%s.%s"), Name, Name)); };
    for (const TCHAR* Name : { TEXT("SW_V2_YourTurn"), TEXT("SW_V2_TimerTick") })
    {
        USoundWave* Wave = Load(Name);
        if (!TestNotNull(Name, Wave)) continue;
        TestFalse(FString::Printf(TEXT("%s is a one-shot"), Name), Wave->bLooping);
        TestEqual(FString::Printf(TEXT("%s is mono"), Name), Wave->NumChannels, 1);
        TestTrue(FString::Printf(TEXT("%s is brief"), Name), Wave->GetDuration() > .04f && Wave->GetDuration() <= .45f);
        TestTrue(FString::Printf(TEXT("%s stays inline"), Name), Wave->GetLoadingBehavior() == ESoundWaveLoadingBehavior::ForceInline);
        TestTrue(FString::Printf(TEXT("%s mixes as an effect"), Name), Wave->SoundClassObject && Wave->SoundClassObject->GetName() == TEXT("SC_V2_Effects"));
    }
    USoundWave* Ambience = Load(TEXT("SW_V2_CafeAmbience"));
    if (TestNotNull(TEXT("Cafe ambience loop exists"), Ambience))
    {
        TestTrue(TEXT("Cafe ambience loops"), Ambience->bLooping);
        TestEqual(TEXT("Cafe ambience is mono"), Ambience->NumChannels, 1);
        // GetDuration() reports looping waves as indefinite; the stored length is the authored loop.
        TestTrue(TEXT("Cafe ambience is a long seamless bed"), FMath::IsNearlyEqual(Ambience->Duration, 60.f, .05f));
        TestTrue(TEXT("Cafe ambience uses the ambience group"), Ambience->SoundClassObject && Ambience->SoundClassObject->GetName() == TEXT("SC_V2_Ambience"));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoV2AsyncPreloadTest, "Dominonline.CafeV2.AsyncPreloadManifest",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FDominoV2AsyncPreloadTest::RunTest(const FString&)
{
    const TArray<FSoftObjectPath> AudioPaths = UDominoPresentationAudioState::GetPreloadAssetPaths();
    TestEqual(TEXT("All 14 V2 audio assets are registered for async preload"), AudioPaths.Num(), 14);
    for (const FSoftObjectPath& Path : AudioPaths)
    {
        TestTrue(*FString::Printf(TEXT("Valid audio preload path: %s"), *Path.ToString()), Path.IsValid());
    }
    const TArray<FSoftObjectPath> CafePaths = ADominoCafeEnvironmentV2::GetPreloadAssetPaths();
    TestTrue(TEXT("Cafe V2 registers at least 22 presentation assets for async preload"), CafePaths.Num() >= 22);
    TSet<FString> Seen;
    for (const FSoftObjectPath& Path : CafePaths)
    {
        TestTrue(*FString::Printf(TEXT("Valid cafe preload path: %s"), *Path.ToString()), Path.IsValid());
        TestFalse(*FString::Printf(TEXT("No duplicate cafe preload path: %s"), *Path.ToString()), Seen.Contains(Path.ToString()));
        Seen.Add(Path.ToString());
    }
    TStrongObjectPtr<UGameInstance> GI{NewObject<UGameInstance>()};
    GI->Init();
    UDominoPresentationAudioState* AudioState = GI->GetSubsystem<UDominoPresentationAudioState>();
    if (TestNotNull(TEXT("Presentation audio subsystem initialized"), AudioState))
    {
        TestTrue(TEXT("Cafe preload handle is active after subsystem initialization"), AudioState->HasCafePreloadHandle());
        AudioState->ReleaseCafePreloadHandle();
        TestFalse(TEXT("Cafe preload handle is released after first cafe spawn"), AudioState->HasCafePreloadHandle());
        AudioState->ReleaseCafePreloadHandle();
        TestFalse(TEXT("Releasing cafe preload handle is idempotent"), AudioState->HasCafePreloadHandle());
    }
    GI->Shutdown();
    return true;
}
#endif
