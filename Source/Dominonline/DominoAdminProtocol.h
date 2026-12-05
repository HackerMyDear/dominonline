#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

struct FDominonlineHttpResult;

// Admin / GM powers and what players see of them (Docs/ADMIN_GM_PLAN.md).
// Plain data parsed from server JSON. Every string here is server data and is
// shown with UTextBlock as plain text only (no rich text, no markup parsing).
struct FDominoAnnouncement
{
    FString Id, Title, Body, Style, StartsAt, EndsAt;
};

struct FDominoInboxMessage
{
    FString Id, Title, Body, Kind, CreatedAt;
    bool bRead = false;
};

struct FDominoAdminPlayerRow
{
    FString Id, Username, DisplayName, BannedUntil, BanReason;
    int64 Level = 0, Coins = 0;
    bool bAdmin = false;
};

struct FDominoAdminItem
{
    FString ItemKey, DisplayName, Category, Source;
    int64 Quantity = 1;
};

struct FDominoAdminLine
{
    FString Title, Detail;
};

struct FDominoAdminPlayerCard
{
    FDominoAdminPlayerRow Row;
    int64 Xp = 0;
    FString CreatedAt, LastSeenAt, Rating, Club;
    int64 ReportsMadeCount = 0;
    int32 FairPlayFlagCount = 0;
    TArray<FDominoAdminItem> Inventory;
    TArray<FDominoAdminLine> CoinTx, XpTx, Matches, ReportsAgainst;
};

struct FDominoAdminReport
{
    FString Id, Reporter, ReporterName, Target, TargetName, Reason, Details, CreatedAt;
    int64 TargetReportCount = 0;
};

struct FDominoAdminCosmetic
{
    FString ItemKey, DisplayName, Category, Rarity;
    int64 CoinPrice = 0, Owners = 0;
    bool bActive = true;
};

struct FDominoAdminStat
{
    FString Label;   // authored Azerbaijani label (catalogued)
    FString Value;
};

struct FDominoAdminConfig
{
    bool bWeeklyCupEnabled = false, bHasWeeklyCup = false;
    bool bFairPlayEnforce = false, bHasFairPlay = false;
    TArray<FDominoAnnouncement> Announcements;
    TArray<FDominoAdminLine> Seasons;
};

namespace DominoAdminProtocol
{
    /** Strips control characters (keeps line breaks) and bounds length; the result is shown as plain text. */
    DOMINONLINE_API FString PlainText(const FString& Value, int32 MaxLen = 600);
    DOMINONLINE_API bool IsUuid(const FString& Value);
    DOMINONLINE_API FString Body(const TSharedRef<FJsonObject>& Args);
    /** Azerbaijani (catalogued) user-facing message for any failed admin/news call. */
    DOMINONLINE_API FString ErrorText(const FDominonlineHttpResult& Result);
    /** True when the call succeeded and the jsonb body carries no {"error":...}. */
    DOMINONLINE_API bool Succeeded(const FDominonlineHttpResult& Result);
    DOMINONLINE_API FString ShortTime(const FString& Iso);
    DOMINONLINE_API FString FormatNumber(int64 Value);

    DOMINONLINE_API bool ParseAnnouncements(const FString& Json, TArray<FDominoAnnouncement>& Out);
    DOMINONLINE_API bool ParseMessages(const FString& Json, TArray<FDominoInboxMessage>& Out);
    DOMINONLINE_API bool ParseDashboard(const FString& Json, TArray<FDominoAdminStat>& Out);
    DOMINONLINE_API bool ParsePlayers(const FString& Json, TArray<FDominoAdminPlayerRow>& Out);
    DOMINONLINE_API bool ParsePlayerCard(const FString& Json, FDominoAdminPlayerCard& Out);
    DOMINONLINE_API bool ParseReports(const FString& Json, TArray<FDominoAdminReport>& Out);
    DOMINONLINE_API bool ParseCosmetics(const FString& Json, TArray<FDominoAdminCosmetic>& Out);
    DOMINONLINE_API bool ParseConfig(const FString& Json, FDominoAdminConfig& Out);
    DOMINONLINE_API bool ParseAuditLog(const FString& Json, TArray<FDominoAdminLine>& Out);
    /** Azerbaijani label for an announcement style key (info, event, warning, maintenance). */
    DOMINONLINE_API FString StyleLabel(const FString& Style);
}
