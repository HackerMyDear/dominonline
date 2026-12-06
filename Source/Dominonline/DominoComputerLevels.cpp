#include "DominoComputerLevels.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
    const TCHAR* ComputerLevelsSection = TEXT("Dominonline.ComputerLevels");
    int32 ReadInt(const TCHAR* Key, int32 Fallback, const FString& Path)
    {
        int32 Value = Fallback;
        if (GConfig && !Path.IsEmpty()) GConfig->GetInt(ComputerLevelsSection, Key, Value, Path);
        return Value;
    }
    void WriteInt(const TCHAR* Key, int32 Value, const FString& Path)
    {
        if (!GConfig || Path.IsEmpty()) return;
        GConfig->SetInt(ComputerLevelsSection, Key, Value, Path);
        GConfig->Flush(false, Path);
    }
}

int32 DominoComputerLevels::LoadUnlocked(const FString& Path)
{
    // Every level is open (decided 2026-11-29); the stored value only matters to old saves.
    (void)Path;
    return Count;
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
    if (Level < 1 || Level > Count) return INDEX_NONE;
    WriteInt(TEXT("Beaten"), FMath::Max(LoadBeaten(Path), Level), Path);
    // Nothing is left to unlock: every level is open.
    return INDEX_NONE;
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
    // Names chosen by the game's owner, weakest pair first.
    static const TCHAR* Pairs[Count] = {
        TEXT("Ceyhun & Abbas"), TEXT("Əli & Ceyhun"), TEXT("Ülvi & İlqar"), TEXT("Ceyhun & Orxan"),
        TEXT("Eşqin & Dadaş"), TEXT("Kənan & Elvin"), TEXT("Sənan & Aydın")};
    return Pairs[FMath::Clamp(Level, 1, Count) - 1];
}

FString DominoComputerLevels::OpponentName(int32 Level, int32 Index)
{
    FString First, Second;
    if (!FString(Opponents(Level)).Split(TEXT(" & "), &First, &Second)) return Opponents(Level);
    return Index == 0 ? First : Second;
}

int32 DominoComputerLevels::WinCoins(int32 Level)
{
    static const int32 Coins[Count] = {10, 12, 14, 16, 18, 21, 25};
    return Coins[FMath::Clamp(Level, 1, Count) - 1];
}

int32 DominoComputerLevels::WinXp(int32 Level)
{
    static const int32 Xp[Count] = {5, 6, 7, 8, 10, 12, 15};
    return Xp[FMath::Clamp(Level, 1, Count) - 1];
}
