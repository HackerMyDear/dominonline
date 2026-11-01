#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"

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
    AddInfo(FString::Printf(TEXT("V2 authored audio: 9 mono clips; %d bytes original PCM; no ambience loop."), TotalPCMBytes));
    return true;
}
#endif
