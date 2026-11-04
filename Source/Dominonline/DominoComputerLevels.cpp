#include "DominoComputerLevels.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
    const TCHAR* Section = TEXT("Dominonline.ComputerLevels");
    int32 ReadInt(const TCHAR* Key, int32 Fallback, const FString& Path)
    {
        int32 Value = Fallback;
        if (GConfig && !Path.IsEmpty()) GConfig->GetInt(Section, Key, Value, Path);
        return Value;
    }
    void WriteInt(const TCHAR* Key, int32 Value, const FString& Path)
    {
        if (!GConfig || Path.IsEmpty()) return;
        GConfig->SetInt(Section, Key, Value, Path);
        GConfig->Flush(false, Path);
    }
}

int32 DominoComputerLevels::LoadUnlocked(const FString& Path)
{
    return FMath::Clamp(ReadInt(TEXT("Unlocked"), 1, Path), 1, Count);
}

int32 DominoComputerLevels::LoadSelected(const FString& Path)
{
    return FMath::Clamp(ReadInt(TEXT("Selected"), 1, Path), 1, LoadUnlocked(Path));
}

int32 DominoComputerLevels::LoadBeaten(const FString& Path)
{
    return FMath::Clamp(ReadInt(TEXT("Beaten"), 0, Path), 0, Count);
}

bool DominoComputerLevels::Select(int32 Level, const FString& Path)
{
    if (Level < 1 || Level > LoadUnlocked(Path)) return false;
    WriteInt(TEXT("Selected"), Level, Path);
    return true;
}

int32 DominoComputerLevels::RecordWin(int32 Level, const FString& Path)
{
    const int32 Unlocked = LoadUnlocked(Path);
    if (Level < 1 || Level > Unlocked) return INDEX_NONE;
    WriteInt(TEXT("Beaten"), FMath::Max(LoadBeaten(Path), Level), Path);
    if (Level != Unlocked || Level >= Count) return INDEX_NONE;
    WriteInt(TEXT("Unlocked"), Level + 1, Path);
    return Level + 1;
}

const TCHAR* DominoComputerLevels::Name(int32 Level)
{
    static const TCHAR* Names[Count] = {
        TEXT("Beginner"), TEXT("Amateur"), TEXT("Neighbourhood player"), TEXT("Tea-house regular"),
        TEXT("Seasoned"), TEXT("Master"), TEXT("Legend")};
    return Names[FMath::Clamp(Level, 1, Count) - 1];
}

const TCHAR* DominoComputerLevels::Description(int32 Level)
{
    static const TCHAR* Descriptions[Count] = {
        TEXT("Plays any tile it can"), TEXT("Sheds heavy tiles, often slips"), TEXT("Keeps options open"),
        TEXT("Plays with the partner in mind"), TEXT("Rarely makes a mistake"), TEXT("Reads which ends are risky"),
        TEXT("Remembers every pass")};
    return Descriptions[FMath::Clamp(Level, 1, Count) - 1];
}

const TCHAR* DominoComputerLevels::Venue(int32 Level)
{
    static const TCHAR* Venues[Count] = {
        TEXT("Neighbourhood tea house"), TEXT("Boulevard tea house"), TEXT("Old City courtyard"), TEXT("Sheki caravanserai"),
        TEXT("Lankaran tea garden"), TEXT("Gabala mountain lodge"), TEXT("Masters' table")};
    return Venues[FMath::Clamp(Level, 1, Count) - 1];
}

const TCHAR* DominoComputerLevels::Opponents(int32 Level)
{
    static const TCHAR* Pairs[Count] = {
        TEXT("Rashid and Kamal"), TEXT("Elchin and Vugar"), TEXT("Tofig and Arif"), TEXT("Agha and Mubariz"),
        TEXT("Gulu and Zakir"), TEXT("Ilgar and Namig"), TEXT("Master Sadig and Master Hamid")};
    return Pairs[FMath::Clamp(Level, 1, Count) - 1];
}
