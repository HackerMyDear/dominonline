#pragma once

#include "CoreMinimal.h"

/** Məhəllə klubları (item 10 of OYUN_YENILIKLER_PLANI.md). Server: 20261202100000_neighbourhood_clubs.sql. */
struct FDominoClubTrophies
{
    int32 Gold = 0, Silver = 0, Bronze = 0, City = 0, Samovar = 0, FullTable = 0;
    int32 Total() const { return Gold + Silver + Bronze + City + Samovar + FullTable; }
};

struct FDominoClubCard
{
    FString Id;
    FString Name;
    FString City;
    int32 Emblem = 0;
    int32 Color = 0;
    int32 Motto = 0;
    int32 Members = 0;
    int32 WeekPoints = 0;
    int32 Rank = 0;
    FDominoClubTrophies Trophies;
};

struct FDominoClubMember
{
    FString UserId;
    FString Name;
    bool bOwner = false;
    bool bMe = false;
    int32 WeekPoints = 0;
};

struct FDominoClubHome
{
    bool bValid = false;
    bool bHasClub = false;
    FDominoClubCard Club;
    bool bOwner = false;
    int32 WeekMatches = 0;
    int32 ActiveMembers = 0;
    int32 Rank = 0;
    int32 CityRank = 0;
    int32 Clubs = 0;
    int32 CityClubs = 0;
    int32 LastWeekPoints = 0;
    TArray<FString> LastWeekTrophies;
    TArray<FDominoClubMember> Members;
    TArray<int32> Goals;
    int32 MaxMembers = 30;
    int64 WeekEndsAtMs = 0;
    int64 CooldownUntilMs = 0;
};

/** "Kafe xatırlayır": souvenirs of the club's real matches (get_club_memories). */
struct FDominoClubMemoryFrame
{
    FString MatchId;
    int64 AtMs = 0;
    TArray<FString> Winners, Opponents;
};
struct FDominoClubMemoryTrophy
{
    FString Kind, WeekStart, Name;
    int32 Points = 0;
};
struct FDominoClubMemories
{
    bool bValid = false;
    bool bHasClub = false;
    FString ClubName;
    int32 Matches = 0, Wins = 0;
    bool bHasPlaque = false;
    FString PlaqueName;
    int32 PlaqueGames = 0;
    TArray<FDominoClubMemoryFrame> Frames;
    TArray<FDominoClubMemoryTrophy> Trophies;
};

namespace DominoClubsProtocol
{
    constexpr int32 EmblemCount = 8;
    constexpr int32 ColorCount = 8;
    constexpr int32 MottoCount = 8;
    DOMINONLINE_API bool ParseHome(const FString& Json, FDominoClubHome& Out);
    DOMINONLINE_API bool ParseMemories(const FString& Json, FDominoClubMemories& Out);
    /** "2026-11-30" -> "30.11.2026"; anything else unchanged. */
    DOMINONLINE_API FString ShortDate(const FString& IsoDate);
    DOMINONLINE_API bool ParseList(const FString& Json, TArray<FDominoClubCard>& Out);
    /** Server error code from a JSON body, or empty. */
    DOMINONLINE_API FString ErrorCode(const FString& Json);
    /** English source text (translated through DominoText) for a club error code. */
    DOMINONLINE_API FString ErrorMessage(const FString& Code);
    DOMINONLINE_API const TArray<FString>& CityKeys();
    /** English source label for a city key ("baku" -> "Baku"); DominoText translates it. */
    DOMINONLINE_API FString CityLabel(const FString& Key);
    DOMINONLINE_API FString MottoLabel(int32 Index);
    DOMINONLINE_API FLinearColor BannerColor(int32 Index);
    /** Same rules as the server: 3-24 letters/digits/space/'.-, at least one letter. */
    DOMINONLINE_API bool IsValidName(const FString& Name);
    DOMINONLINE_API FString NormalizeName(const FString& Name);
    /** Next weekly samovar goal above Points, or 0 when every goal is reached. */
    DOMINONLINE_API int32 NextGoal(const TArray<int32>& Goals, int32 Points);
    /** Goals reached so far (0-3). */
    DOMINONLINE_API int32 GoalsReached(const TArray<int32>& Goals, int32 Points);
    /** English source label for a trophy kind ("gold" -> "Weekly gold cup"). */
    DOMINONLINE_API FString TrophyLabel(const FString& Kind);
    /** "2d 5h" style remaining time, localized through DominoText. */
    DOMINONLINE_API FString TimeLeft(int64 UntilMs, int64 NowMs);
    DOMINONLINE_API FString CreateBody(const FString& Name, const FString& City, int32 Emblem, int32 Color, int32 Motto);
    DOMINONLINE_API FString ListBody(const FString& City, const FString& Search);
    DOMINONLINE_API FString IdBody(const TCHAR* Field, const FString& Id);
}
