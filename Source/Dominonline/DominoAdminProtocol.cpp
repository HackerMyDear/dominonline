#include "DominoAdminProtocol.h"
#include "DominonlineAccountServices.h"
#include "DominoText.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"

namespace
{
    TSharedPtr<FJsonValue> ParseValue(const FString& Json)
    {
        TSharedPtr<FJsonValue> Value;
        if (Json.IsEmpty() || Json.Len() > 2 * 1024 * 1024) return nullptr;
        auto Reader = TJsonReaderFactory<>::Create(Json);
        if (!FJsonSerializer::Deserialize(Reader, Value) || !Value.IsValid()) return nullptr;
        return Value;
    }
    // PostgREST sometimes wraps a scalar jsonb result in a one-element array.
    TSharedPtr<FJsonObject> AsObject(const TSharedPtr<FJsonValue>& Value)
    {
        if (!Value.IsValid()) return nullptr;
        if (Value->Type == EJson::Object) return Value->AsObject();
        if (Value->Type == EJson::Array)
        {
            const auto& Items = Value->AsArray();
            if (Items.Num() == 1 && Items[0].IsValid() && Items[0]->Type == EJson::Object) return Items[0]->AsObject();
        }
        return nullptr;
    }
    const TArray<TSharedPtr<FJsonValue>>* AsArray(const TSharedPtr<FJsonValue>& Value)
    {
        return Value.IsValid() && Value->Type == EJson::Array ? &Value->AsArray() : nullptr;
    }
    FString Str(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, int32 MaxLen = 600)
    {
        if (!O.IsValid()) return FString();
        const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
        if (!V.IsValid() || V->IsNull()) return FString();
        if (V->Type == EJson::String) return DominoAdminProtocol::PlainText(V->AsString(), MaxLen);
        if (V->Type == EJson::Number)
        {
            const double D = V->AsNumber();
            return FMath::IsNearlyEqual(D, FMath::RoundToDouble(D)) ? FString::Printf(TEXT("%lld"), static_cast<int64>(D)) : FString::SanitizeFloat(D);
        }
        if (V->Type == EJson::Boolean) return V->AsBool() ? TEXT("true") : TEXT("false");
        return FString();
    }
    int64 Num(const TSharedPtr<FJsonObject>& O, const TCHAR* Key)
    {
        if (!O.IsValid()) return 0;
        const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
        if (!V.IsValid() || V->IsNull()) return 0;
        if (V->Type == EJson::Number) return static_cast<int64>(V->AsNumber());
        if (V->Type == EJson::String) return FCString::Atoi64(*V->AsString());
        return 0;
    }
    bool Bool(const TSharedPtr<FJsonObject>& O, const TCHAR* Key)
    {
        bool B = false; return O.IsValid() && O->TryGetBoolField(Key, B) && B;
    }
    const TArray<TSharedPtr<FJsonValue>>* Field(const TSharedPtr<FJsonObject>& O, const TCHAR* Key)
    {
        const TArray<TSharedPtr<FJsonValue>>* Out = nullptr;
        return O.IsValid() && O->TryGetArrayField(Key, Out) ? Out : nullptr;
    }
    FString Signed(int64 Value)
    {
        return (Value > 0 ? TEXT("+") : Value < 0 ? TEXT("−") : TEXT("")) + DominoAdminProtocol::FormatNumber(FMath::Abs(Value));
    }
    bool ParseAnnouncement(const TSharedPtr<FJsonObject>& O, FDominoAnnouncement& A)
    {
        if (!O.IsValid()) return false;
        A.Id = Str(O, TEXT("id"), 64); A.Title = Str(O, TEXT("title"), 80); A.Body = Str(O, TEXT("body"), 500);
        A.Style = Str(O, TEXT("style"), 16); A.StartsAt = Str(O, TEXT("starts_at"), 40); A.EndsAt = Str(O, TEXT("ends_at"), 40);
        return !A.Title.IsEmpty();
    }
}

FString DominoAdminProtocol::PlainText(const FString& Value, int32 MaxLen)
{
    FString Out; Out.Reserve(FMath::Min(Value.Len(), MaxLen));
    for (const TCHAR C : Value)
    {
        if (Out.Len() >= MaxLen) break;
        if (C == TEXT('\n')) { Out.AppendChar(C); continue; }
        if (C < 0x20 || C == 0x7F || (C >= 0x200B && C <= 0x200F) || (C >= 0x202A && C <= 0x202E) || (C >= 0x2066 && C <= 0x2069)) continue;
        Out.AppendChar(C);
    }
    return Out.TrimStartAndEnd();
}

bool DominoAdminProtocol::IsUuid(const FString& Value)
{
    if (Value.Len() != 36) return false;
    for (int32 I = 0; I < 36; ++I)
    {
        const TCHAR C = Value[I];
        if (I == 8 || I == 13 || I == 18 || I == 23) { if (C != TEXT('-')) return false; }
        else if (!((C >= TEXT('0') && C <= TEXT('9')) || (C >= TEXT('a') && C <= TEXT('f')))) return false;
    }
    return true;
}

FString DominoAdminProtocol::Body(const TSharedRef<FJsonObject>& Args)
{
    FString Out;
    auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
    FJsonSerializer::Serialize(Args, Writer);
    return Out;
}

bool DominoAdminProtocol::Succeeded(const FDominonlineHttpResult& Result)
{
    if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300) return false;
    const TSharedPtr<FJsonObject> O = AsObject(ParseValue(Result.Json));
    return !(O.IsValid() && O->HasField(TEXT("error")));
}

FString DominoAdminProtocol::ErrorText(const FDominonlineHttpResult& Result)
{
    if (!Result.bConnected) return DominoText::String(TEXT("Serverə qoşulmaq olmadı. Yenidən cəhd et."));
    FString Code;
    if (const TSharedPtr<FJsonObject> O = AsObject(ParseValue(Result.Json)))
    {
        if (!O->TryGetStringField(TEXT("error"), Code)) O->TryGetStringField(TEXT("message"), Code);
    }
    Code = Code.TrimStartAndEnd().ToLower();
    struct FMap { const TCHAR* Code; const TCHAR* Text; };
    static const FMap Known[] = {
        {TEXT("admin_required"), TEXT("Admin hüququ yoxdur.")},
        {TEXT("admin_self_ban"), TEXT("Özünü bloklaya bilməzsən.")},
        {TEXT("admin_target_is_admin"), TEXT("Admini bloklamaq olmaz.")},
        {TEXT("admin_ban_reason_required"), TEXT("Səbəb yaz (3–200 simvol).")},
        {TEXT("admin_reason_required"), TEXT("Səbəb yaz (3–200 simvol).")},
        {TEXT("admin_reason_invalid"), TEXT("Səbəb yaz (3–200 simvol).")},
        {TEXT("admin_ban_days_invalid"), TEXT("Gün sayı 1–3650 olmalıdır.")},
        {TEXT("admin_player_not_found"), TEXT("Oyunçu tapılmadı.")},
        {TEXT("admin_invalid_request"), TEXT("Sorğu yanlışdır.")},
        {TEXT("admin_amount_invalid"), TEXT("Miqdar 1 ilə 1 000 000 arasında olmalıdır.")},
        {TEXT("admin_delta_invalid"), TEXT("Miqdar 1 ilə 1 000 000 arasında olmalıdır.")},
        {TEXT("admin_balance_negative"), TEXT("Balans sıfırdan aşağı düşə bilməz.")},
        {TEXT("admin_insufficient_balance"), TEXT("Balans sıfırdan aşağı düşə bilməz.")},
        {TEXT("admin_self_coins"), TEXT("Özündən coin ala bilməzsən.")},
        {TEXT("admin_self_take"), TEXT("Özündən coin ala bilməzsən.")},
        {TEXT("admin_self_demote"), TEXT("Özünü admin siyahısından çıxara bilməzsən.")},
        {TEXT("admin_item_not_found"), TEXT("Belə əşya yoxdur.")},
        {TEXT("admin_item_unknown"), TEXT("Belə əşya yoxdur.")},
        {TEXT("admin_item_not_owned"), TEXT("Oyunçuda bu əşya yoxdur.")},
        {TEXT("admin_item_protected"), TEXT("Bu əşyanı geri almaq olmaz.")},
        {TEXT("admin_name_invalid"), TEXT("Ad 1–64 simvol olmalıdır.")},
        {TEXT("admin_message_invalid"), TEXT("Başlıq 1–80, mətn 0–500 simvol olmalıdır.")},
        {TEXT("admin_title_invalid"), TEXT("Başlıq 1–80, mətn 0–500 simvol olmalıdır.")},
        {TEXT("admin_announcement_invalid"), TEXT("Elan yanlışdır: başlıq 1–80, mətn 0–500 simvol, müddət 60 günə qədər.")},
        {TEXT("admin_style_invalid"), TEXT("Elan yanlışdır: başlıq 1–80, mətn 0–500 simvol, müddət 60 günə qədər.")},
        {TEXT("admin_dates_invalid"), TEXT("Elan yanlışdır: başlıq 1–80, mətn 0–500 simvol, müddət 60 günə qədər.")},
        {TEXT("admin_announcement_not_found"), TEXT("Elan tapılmadı.")},
        {TEXT("admin_report_not_found"), TEXT("Hesabat tapılmadı.")},
    };
    for (const FMap& Entry : Known)
        if (Code == Entry.Code) return DominoText::String(Entry.Text);
    if (Result.Status == 401 || Result.Status == 403) return DominoText::String(TEXT("Admin hüququ yoxdur."));
    if (Result.Status == 404) return DominoText::String(TEXT("Bu funksiya serverdə hələ yoxdur."));
    if (Result.Status == 429) return DominoText::String(TEXT("Çox tez-tez. Bir az gözlə."));
    if (Code.StartsWith(TEXT("admin_"))) return DominoText::String(TEXT("Server əməliyyatı rədd etdi."));
    return DominoText::String(TEXT("Əməliyyat alınmadı. Yenidən cəhd et."));
}

FString DominoAdminProtocol::ShortTime(const FString& Iso)
{
    FDateTime Time;
    if (Iso.IsEmpty() || !FDateTime::ParseIso8601(*Iso, Time)) return Iso.Left(16);
    const FTimespan Offset = FDateTime::Now() - FDateTime::UtcNow();
    const FDateTime Local = Time + FTimespan::FromMinutes(FMath::RoundToDouble(Offset.GetTotalMinutes() / 15.0) * 15.0);
    return FString::Printf(TEXT("%02d.%02d.%04d %02d:%02d"), Local.GetDay(), Local.GetMonth(), Local.GetYear(), Local.GetHour(), Local.GetMinute());
}

FString DominoAdminProtocol::FormatNumber(int64 Value)
{
    const bool bNegative = Value < 0;
    FString Digits = FString::Printf(TEXT("%lld"), bNegative ? -Value : Value), Out;
    for (int32 I = 0; I < Digits.Len(); ++I)
    {
        if (I > 0 && (Digits.Len() - I) % 3 == 0) Out.AppendChar(TEXT(' '));
        Out.AppendChar(Digits[I]);
    }
    return bNegative ? TEXT("−") + Out : Out;
}

FString DominoAdminProtocol::StyleLabel(const FString& Style)
{
    if (Style == TEXT("event")) return DominoText::String(TEXT("Tədbir"));
    if (Style == TEXT("warning")) return DominoText::String(TEXT("Xəbərdarlıq"));
    if (Style == TEXT("maintenance")) return DominoText::String(TEXT("Texniki iş"));
    return DominoText::String(TEXT("Məlumat"));
}

bool DominoAdminProtocol::ParseAnnouncements(const FString& Json, TArray<FDominoAnnouncement>& Out)
{
    Out.Reset();
    const auto Value = ParseValue(Json);
    const auto* Items = AsArray(Value);
    if (!Items) return false;
    for (const auto& Item : *Items)
    {
        FDominoAnnouncement A;
        if (Item.IsValid() && Item->Type == EJson::Object && ParseAnnouncement(Item->AsObject(), A)) Out.Add(MoveTemp(A));
        if (Out.Num() >= 5) break;
    }
    return true;
}

bool DominoAdminProtocol::ParseMessages(const FString& Json, TArray<FDominoInboxMessage>& Out)
{
    Out.Reset();
    const auto Value = ParseValue(Json);
    const auto* Items = AsArray(Value);
    if (!Items) return false;
    for (const auto& Item : *Items)
    {
        if (!Item.IsValid() || Item->Type != EJson::Object) continue;
        const auto O = Item->AsObject();
        FDominoInboxMessage M;
        M.Id = Str(O, TEXT("id"), 64); M.Title = Str(O, TEXT("title"), 80); M.Body = Str(O, TEXT("body"), 500);
        M.Kind = Str(O, TEXT("kind"), 32); M.CreatedAt = Str(O, TEXT("created_at"), 40); M.bRead = Bool(O, TEXT("is_read"));
        if (!M.Id.IsEmpty() && (!M.Title.IsEmpty() || !M.Body.IsEmpty())) Out.Add(MoveTemp(M));
        if (Out.Num() >= 50) break;
    }
    return true;
}

bool DominoAdminProtocol::ParseDashboard(const FString& Json, TArray<FDominoAdminStat>& Out)
{
    Out.Reset();
    const auto O = AsObject(ParseValue(Json));
    if (!O.IsValid() || O->HasField(TEXT("error"))) return false;
    struct FKey { const TCHAR* Key; const TCHAR* Label; };
    static const FKey Keys[] = {
        {TEXT("players_total"), TEXT("Oyunçular")}, {TEXT("players_new_24h"), TEXT("Yeni (24 saat)")},
        {TEXT("online_now"), TEXT("İndi onlayn")}, {TEXT("online_15m"), TEXT("Son 15 dəqiqə")},
        {TEXT("matches_24h"), TEXT("Matçlar (24 saat)")}, {TEXT("coins_total"), TEXT("Dövriyyədəki coin")},
        {TEXT("open_reports_7d"), TEXT("Şikayətlər (7 gün)")}, {TEXT("open_fair_play_flags"), TEXT("Fair play bayraqları")},
        {TEXT("active_bans"), TEXT("Aktiv bloklar")}, {TEXT("active_announcements"), TEXT("Aktiv elanlar")},
    };
    for (const FKey& K : Keys)
        Out.Add({K.Label, O->HasField(K.Key) ? FormatNumber(Num(O, K.Key)) : FString(TEXT("—"))});
    return true;
}

static void ParsePlayerRow(const TSharedPtr<FJsonObject>& O, FDominoAdminPlayerRow& R)
{
    R.Id = Str(O, TEXT("id"), 64); R.Username = Str(O, TEXT("username"), 64); R.DisplayName = Str(O, TEXT("display_name"), 64);
    R.Level = Num(O, TEXT("level")); R.Coins = Num(O, TEXT("coins")); R.bAdmin = Bool(O, TEXT("is_admin"));
    R.BannedUntil = Str(O, TEXT("banned_until"), 40); R.BanReason = Str(O, TEXT("ban_reason"), 200);
}

bool DominoAdminProtocol::ParsePlayers(const FString& Json, TArray<FDominoAdminPlayerRow>& Out)
{
    Out.Reset();
    const auto Value = ParseValue(Json);
    const auto* Items = AsArray(Value);
    if (!Items) return false;
    for (const auto& Item : *Items)
    {
        if (!Item.IsValid() || Item->Type != EJson::Object) continue;
        FDominoAdminPlayerRow R; ParsePlayerRow(Item->AsObject(), R);
        if (IsUuid(R.Id)) Out.Add(MoveTemp(R));
    }
    return true;
}

bool DominoAdminProtocol::ParsePlayerCard(const FString& Json, FDominoAdminPlayerCard& Out)
{
    Out = FDominoAdminPlayerCard();
    const auto O = AsObject(ParseValue(Json));
    if (!O.IsValid() || O->HasField(TEXT("error"))) return false;
    const TSharedPtr<FJsonObject>* Profile = nullptr;
    if (!O->TryGetObjectField(TEXT("profile"), Profile) || !Profile) return false;
    ParsePlayerRow(*Profile, Out.Row);
    if (!IsUuid(Out.Row.Id)) return false;
    Out.Xp = Num(*Profile, TEXT("xp")); Out.CreatedAt = Str(*Profile, TEXT("created_at"), 40); Out.LastSeenAt = Str(*Profile, TEXT("last_seen_at"), 40);
    if (const auto Rating = O->TryGetField(TEXT("rating")))
    {
        if (Rating->Type == EJson::Number) Out.Rating = FormatNumber(static_cast<int64>(Rating->AsNumber()));
        else if (Rating->Type == EJson::Object) Out.Rating = Str(Rating->AsObject(), TEXT("rating"), 16);
    }
    if (const auto Club = O->TryGetField(TEXT("club")))
    {
        if (Club->Type == EJson::String) Out.Club = PlainText(Club->AsString(), 64);
        else if (Club->Type == EJson::Object) Out.Club = Str(Club->AsObject(), TEXT("name"), 64);
    }
    Out.ReportsMadeCount = Num(O, TEXT("reports_made_count"));
    if (const auto* Flags = Field(O, TEXT("fair_play_flags"))) Out.FairPlayFlagCount = Flags->Num();
    if (const auto* Items = Field(O, TEXT("inventory")))
        for (const auto& Item : *Items)
            if (Item.IsValid() && Item->Type == EJson::Object)
            {
                const auto I = Item->AsObject();
                FDominoAdminItem Entry;
                Entry.ItemKey = Str(I, TEXT("item_key"), 80); Entry.DisplayName = Str(I, TEXT("display_name"), 100);
                Entry.Category = Str(I, TEXT("category"), 40); Entry.Source = Str(I, TEXT("source"), 40);
                Entry.Quantity = FMath::Max<int64>(1, Num(I, TEXT("quantity")));
                if (!Entry.ItemKey.IsEmpty()) Out.Inventory.Add(MoveTemp(Entry));
            }
    auto Lines = [&O](const TCHAR* Key, TArray<FDominoAdminLine>& Target, TFunctionRef<FDominoAdminLine(const TSharedPtr<FJsonObject>&)> Make)
    {
        if (const auto* Items = Field(O, Key))
            for (const auto& Item : *Items)
                if (Item.IsValid() && Item->Type == EJson::Object) Target.Add(Make(Item->AsObject()));
    };
    Lines(TEXT("coin_tx"), Out.CoinTx, [](const TSharedPtr<FJsonObject>& T)
    {
        return FDominoAdminLine{ Signed(Num(T, TEXT("amount"))) + TEXT(" coin · ") + Str(T, TEXT("source"), 40),
            ShortTime(Str(T, TEXT("created_at"), 40)) + TEXT(" · ") + DominoText::Format(TEXT("balans %s"), *FormatNumber(Num(T, TEXT("balance_after")))) };
    });
    Lines(TEXT("xp_tx"), Out.XpTx, [](const TSharedPtr<FJsonObject>& T)
    {
        return FDominoAdminLine{ Signed(Num(T, TEXT("amount"))) + TEXT(" XP · ") + Str(T, TEXT("source"), 40), ShortTime(Str(T, TEXT("created_at"), 40)) };
    });
    Lines(TEXT("matches"), Out.Matches, [](const TSharedPtr<FJsonObject>& T)
    {
        const bool bWon = Bool(T, TEXT("won")) || Str(T, TEXT("result"), 16) == TEXT("win") || Str(T, TEXT("result"), 16) == TEXT("won");
        return FDominoAdminLine{ Str(T, TEXT("mode"), 32) + TEXT(" · ") + DominoText::String(bWon ? TEXT("Qələbə") : TEXT("Məğlubiyyət")),
            ShortTime(Str(T, TEXT("created_at"), 40)) + TEXT(" · ") + Signed(Num(T, TEXT("coins"))) + TEXT(" coin · ") + Signed(Num(T, TEXT("xp"))) + TEXT(" XP") };
    });
    Lines(TEXT("reports_against"), Out.ReportsAgainst, [](const TSharedPtr<FJsonObject>& T)
    {
        FString Detail = Str(T, TEXT("reporter"), 64) + TEXT(" · ") + ShortTime(Str(T, TEXT("created_at"), 40));
        const FString Details = Str(T, TEXT("details"), 200);
        if (!Details.IsEmpty()) Detail += TEXT(" · ") + Details;
        return FDominoAdminLine{ Str(T, TEXT("reason"), 64), Detail };
    });
    return true;
}

bool DominoAdminProtocol::ParseReports(const FString& Json, TArray<FDominoAdminReport>& Out)
{
    Out.Reset();
    const auto Value = ParseValue(Json);
    const auto* Items = AsArray(Value);
    if (!Items) return false;
    for (const auto& Item : *Items)
    {
        if (!Item.IsValid() || Item->Type != EJson::Object) continue;
        const auto O = Item->AsObject();
        FDominoAdminReport R;
        R.Id = Str(O, TEXT("id"), 64); R.Reporter = Str(O, TEXT("reporter"), 64); R.ReporterName = Str(O, TEXT("reporter_name"), 64);
        R.Target = Str(O, TEXT("target"), 64); R.TargetName = Str(O, TEXT("target_name"), 64); R.Reason = Str(O, TEXT("reason"), 64);
        R.Details = Str(O, TEXT("details"), 300); R.CreatedAt = Str(O, TEXT("created_at"), 40); R.TargetReportCount = Num(O, TEXT("target_report_count"));
        if (!R.Id.IsEmpty()) Out.Add(MoveTemp(R));
    }
    return true;
}

bool DominoAdminProtocol::ParseCosmetics(const FString& Json, TArray<FDominoAdminCosmetic>& Out)
{
    Out.Reset();
    const auto Value = ParseValue(Json);
    const auto* Items = AsArray(Value);
    if (!Items) return false;
    for (const auto& Item : *Items)
    {
        if (!Item.IsValid() || Item->Type != EJson::Object) continue;
        const auto O = Item->AsObject();
        FDominoAdminCosmetic C;
        C.ItemKey = Str(O, TEXT("item_key"), 80); C.DisplayName = Str(O, TEXT("display_name"), 100); C.Category = Str(O, TEXT("category"), 40);
        C.Rarity = Str(O, TEXT("rarity"), 24); C.CoinPrice = Num(O, TEXT("coin_price")); C.Owners = Num(O, TEXT("owners"));
        C.bActive = !O->HasField(TEXT("is_active")) || Bool(O, TEXT("is_active"));
        if (!C.ItemKey.IsEmpty()) Out.Add(MoveTemp(C));
    }
    return true;
}

bool DominoAdminProtocol::ParseConfig(const FString& Json, FDominoAdminConfig& Out)
{
    Out = FDominoAdminConfig();
    const auto O = AsObject(ParseValue(Json));
    if (!O.IsValid() || O->HasField(TEXT("error"))) return false;
    const TSharedPtr<FJsonObject>* Cup = nullptr;
    if (O->TryGetObjectField(TEXT("weekly_cup"), Cup) && Cup) { Out.bHasWeeklyCup = true; Out.bWeeklyCupEnabled = Bool(*Cup, TEXT("enabled")); }
    const TSharedPtr<FJsonObject>* Fair = nullptr;
    if (O->TryGetObjectField(TEXT("fair_play"), Fair) && Fair) { Out.bHasFairPlay = true; Out.bFairPlayEnforce = Bool(*Fair, TEXT("enforce")); }
    if (const auto* Items = Field(O, TEXT("announcements")))
        for (const auto& Item : *Items)
        {
            FDominoAnnouncement A;
            if (Item.IsValid() && Item->Type == EJson::Object && ParseAnnouncement(Item->AsObject(), A)) Out.Announcements.Add(MoveTemp(A));
        }
    if (const auto* Items = Field(O, TEXT("seasons")))
        for (const auto& Item : *Items)
            if (Item.IsValid() && Item->Type == EJson::Object)
            {
                const auto S = Item->AsObject();
                FString Title = Str(S, TEXT("title"), 80); if (Title.IsEmpty()) Title = Str(S, TEXT("season_key"), 64);
                Out.Seasons.Add({Title, DominoText::String(Bool(S, TEXT("is_enabled")) ? TEXT("Açıq") : TEXT("Bağlı")) + TEXT(" · ")
                    + ShortTime(Str(S, TEXT("starts_at"), 40)) + TEXT(" – ") + ShortTime(Str(S, TEXT("ends_at"), 40))});
            }
    return true;
}

bool DominoAdminProtocol::ParseAuditLog(const FString& Json, TArray<FDominoAdminLine>& Out)
{
    Out.Reset();
    const auto Value = ParseValue(Json);
    const auto* Items = AsArray(Value);
    if (!Items) return false;
    for (const auto& Item : *Items)
        if (Item.IsValid() && Item->Type == EJson::Object)
        {
            const auto O = Item->AsObject();
            Out.Add({Str(O, TEXT("actor"), 64) + TEXT(" · ") + Str(O, TEXT("action"), 32), ShortTime(Str(O, TEXT("created_at"), 40))});
        }
    return true;
}
