#include "DominonlineTournamentTypes.h"
#include "Dom/JsonObject.h"
#include "DominonlineRewardTypes.h"
#include "DominonlineTournamentMatchTypes.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
namespace DominonlineTournamentInternal
{
bool Text(const TSharedPtr<FJsonObject> &O, const TCHAR *K, FString &V, int32 Max = 128, bool Optional = false)
{
    if (!O->TryGetStringField(K, V))
    {
        V.Empty();
        return Optional && (!O->HasField(K) || O->HasTypedField<EJson::Null>(K));
    }
    return V.Len() <= Max && (Optional || !V.IsEmpty());
}
bool Id(const TSharedPtr<FJsonObject> &O, const TCHAR *K, FString &V, bool Optional = false)
{
    return Text(O, K, V, 36, Optional) && ((Optional && V.IsEmpty()) || DominonlineRewardProtocol::ValidId(V));
}
bool Num(const TSharedPtr<FJsonObject> &O, const TCHAR *K, int64 &V, bool Optional = false)
{
    FString S;
    V = 0;
    if (!O->TryGetStringField(K, S))
        return Optional && (!O->HasField(K) || O->HasTypedField<EJson::Null>(K));
    if (S.IsEmpty() || S.Len() > 19)
        return false;
    for (TCHAR C : S)
    {
        if (C < '0' || C > '9' || V > (MAX_int64 - (C - '0')) / 10)
            return false;
        V = V * 10 + C - '0';
    }
    return true;
}
bool Small(const TSharedPtr<FJsonObject> &O, const TCHAR *K, int32 &V, bool Optional = false)
{
    int64 N = 0;
    if (!Num(O, K, N, Optional) || N > MAX_int32)
        return false;
    V = static_cast<int32>(N);
    return true;
}
bool Time(const TSharedPtr<FJsonObject> &O, const TCHAR *K, FString &V)
{
    FDateTime D;
    return Text(O, K, V, 64) && FDateTime::ParseIso8601(*V, D);
}
bool Participant(const TSharedPtr<FJsonObject> &O, FDominonlineTournamentParticipant &P, bool Own = false)
{
    return Id(O, TEXT("id"), P.Id) && Id(O, TEXT("team_id"), P.TeamId, true) &&
           Text(O, TEXT("registration_status"), P.Status, 20) &&
           TArray<FString>{TEXT("registered"), TEXT("checked_in"),   TEXT("active"),
                           TEXT("eliminated"), TEXT("disqualified"), TEXT("withdrawn")}
               .Contains(P.Status) &&
           Small(O, TEXT("rank"), P.Rank, true) && Small(O, TEXT("placement_from"), P.PlacementFrom, true) &&
           Small(O, TEXT("placement_to"), P.PlacementTo, true) && Small(O, TEXT("wins"), P.Wins) &&
           Small(O, TEXT("losses"), P.Losses) && Small(O, TEXT("seed"), P.Seed, true) &&
           Num(O, TEXT("score"), P.Score) &&
           (Own ? (Id(O, TEXT("user_id"), P.UserId) && Num(O, TEXT("fee_paid"), P.FeePaid) &&
                   Num(O, TEXT("refund_paid"), P.RefundPaid))
                : (Text(O, TEXT("username"), P.Username, 20) && Text(O, TEXT("display_name"), P.DisplayName, 32)));
}
bool Reward(const TSharedPtr<FJsonObject> &O, FDominonlineTournamentReward &R, bool Grant = false)
{
    return Id(O, TEXT("id"), R.Id) && Small(O, TEXT("placement_from"), R.From, Grant) &&
           Small(O, TEXT("placement_to"), R.To, Grant) &&
           Num(O, Grant ? TEXT("coin_amount") : TEXT("coin_reward"), R.Coins) &&
           Num(O, Grant ? TEXT("xp_amount") : TEXT("xp_reward"), R.XP) &&
           Id(O, TEXT("cosmetic_item_id"), R.CosmeticId, true) &&
           Text(O, TEXT("cosmetic_key"), R.CosmeticKey, 64, true) &&
           Text(O, TEXT("cosmetic_name"), R.CosmeticName, 100, true) &&
           Text(O, TEXT("title_reward"), R.TitleKey, 64, true) && Text(O, TEXT("badge_key"), R.BadgeKey, 64, true);
}
template <typename T, typename F>
bool Rows(const TSharedPtr<FJsonObject> &O, const TCHAR *K, TArray<T> &Out, int32 Max, F Parse)
{
    const TArray<TSharedPtr<FJsonValue>> *A = nullptr;
    if (!O->TryGetArrayField(K, A) || A->Num() > Max)
        return false;
    Out.Empty();
    for (const auto &V : *A)
    {
        const TSharedPtr<FJsonObject> *P = nullptr;
        T R;
        if (!V->TryGetObject(P) || !P || !P->IsValid() || !Parse(*P, R))
            return false;
        Out.Add(MoveTemp(R));
    }
    return true;
}
FString Path(const FString &Own)
{
    return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Accounts"),
                           TEXT("Tournament-") + Own.ToLower() + TEXT(".json"));
}
} // namespace DominonlineTournamentInternal
TSharedPtr<FJsonObject> DominonlineTournamentProtocol::Object(const FString &Json)
{
    TSharedPtr<FJsonObject> O;
    if (Json.Len() > 4194304 || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), O,
                                                              FJsonSerializer::EFlags::StoreNumbersAsStrings))
        return nullptr;
    return O;
}
FString DominonlineTournamentProtocol::Write(const TSharedRef<FJsonObject> &O)
{
    FString S;
    FJsonSerializer::Serialize(O, TJsonWriterFactory<>::Create(&S));
    return S;
}
bool DominonlineTournamentProtocol::Status(const FString &V)
{
    return TArray<FString>{TEXT("draft"),       TEXT("registration_open"), TEXT("registration_closed"),
                           TEXT("in_progress"), TEXT("completed"),         TEXT("cancelled")}
        .Contains(V);
}
bool DominonlineTournamentProtocol::Format(const FString &V)
{
    return V == TEXT("single_elimination") || V == TEXT("league");
}
bool DominonlineTournamentProtocol::ParseTournament(const TSharedPtr<FJsonObject> &O, FDominonlineTournament &Out)
{
    using namespace DominonlineTournamentInternal;
    FDominonlineTournament T;
    if (!O.IsValid() || !Id(O, TEXT("id"), T.Id) || !Text(O, TEXT("tournament_key"), T.Key, 64) ||
        !Text(O, TEXT("name"), T.Name, 100) || !Text(O, TEXT("description"), T.Description, 2000, true) ||
        !Text(O, TEXT("status"), T.Status, 24) || !Status(T.Status) || !Text(O, TEXT("format"), T.Format, 24) ||
        !Format(T.Format) || !Text(O, TEXT("team_mode"), T.TeamMode, 16) ||
        !(T.TeamMode == TEXT("solo_1v1") || T.TeamMode == TEXT("team_2v2")) ||
        !Time(O, TEXT("registration_start"), T.RegistrationStart) ||
        !Time(O, TEXT("registration_end"), T.RegistrationEnd) || !Time(O, TEXT("start_at"), T.StartAt) ||
        !Small(O, TEXT("minimum_level"), T.MinimumLevel) || T.MinimumLevel < 1 ||
        !Small(O, TEXT("maximum_level"), T.MaximumLevel, true) ||
        !Small(O, TEXT("max_participants"), T.MaxParticipants) || T.MaxParticipants < 2 || T.MaxParticipants > 1024 ||
        !Small(O, TEXT("participant_count"), T.ParticipantCount) || T.ParticipantCount > T.MaxParticipants ||
        !Num(O, TEXT("entry_coin_cost"), T.EntryCost) || !Text(O, TEXT("refund_policy"), T.RefundPolicy, 24) ||
        !TArray<FString>{TEXT("none"), TEXT("full_before_close"), TEXT("admin_only")}.Contains(T.RefundPolicy) ||
        !O->TryGetBoolField(TEXT("is_visible"), T.bVisible) ||
        !O->TryGetBoolField(TEXT("allow_withdrawal"), T.bAllowWithdrawal) ||
        !Rows(O, TEXT("rewards"), T.Rewards, 32, [](const auto &P, auto &R) { return Reward(P, R); }))
        return false;
    FDateTime Start, End, Play;
    FDateTime::ParseIso8601(*T.RegistrationStart, Start);
    FDateTime::ParseIso8601(*T.RegistrationEnd, End);
    FDateTime::ParseIso8601(*T.StartAt, Play);
    if (Start >= End || End > Play || (T.MaximumLevel > 0 && T.MaximumLevel < T.MinimumLevel))
        return false;
    if (!Small(O, TEXT("bracket_version"), T.BracketVersion, true) ||
        !Id(O, TEXT("champion_participant_id"), T.ChampionParticipant, true) ||
        !Id(O, TEXT("champion_team_id"), T.ChampionTeam, true) ||
        !Text(O, TEXT("reward_distribution_status"), T.RewardStatus, 16, true))
        return false;
    Out = MoveTemp(T);
    return true;
}
bool DominonlineTournamentProtocol::ParseList(const FString &Json, TArray<FDominonlineTournament> &Out,
                                              TArray<FString> &Formats, TArray<FString> &Modes,
                                              TArray<FString> &Refunds, bool &More)
{
    using namespace DominonlineTournamentInternal;
    const auto O = Object(Json);
    if (!O || !Rows(O, TEXT("tournaments"), Out, 50, [](const auto &P, auto &T) { return ParseTournament(P, T); }) ||
        !O->TryGetBoolField(TEXT("has_more"), More))
        return false;
    auto Options = [&](const TCHAR *Key, TArray<FString> &Values, const TArray<FString> &Allowed) {
        const TArray<TSharedPtr<FJsonValue>> *A = nullptr;
        Values.Empty();
        if (!O->TryGetArrayField(Key, A) || A->Num() > 8 || A->IsEmpty())
            return false;
        for (const auto &V : *A)
        {
            FString S;
            if (!V->TryGetString(S) || !Allowed.Contains(S))
                return false;
            Values.AddUnique(S);
        }
        return true;
    };
    return Options(TEXT("formats"), Formats, {TEXT("single_elimination"), TEXT("league")}) &&
           Options(TEXT("team_modes"), Modes, {TEXT("solo_1v1"), TEXT("team_2v2")}) &&
           Options(TEXT("refund_policies"), Refunds, {TEXT("none"), TEXT("full_before_close"), TEXT("admin_only")});
}
bool DominonlineTournamentProtocol::ParseDetails(const FString &Json, const FString &Tournament, const FString &Owner,
                                                 FDominonlineTournamentDetails &Out)
{
    using namespace DominonlineTournamentInternal;
    auto O = Object(Json);
    FDominonlineTournamentDetails D;
    const TSharedPtr<FJsonObject> *T = nullptr;
    if (!O || !O->TryGetObjectField(TEXT("tournament"), T) || !ParseTournament(*T, D.Tournament) ||
        !D.Tournament.Id.Equals(Tournament, ESearchCase::IgnoreCase) || !Small(O, TEXT("page_offset"), D.Offset) ||
        !O->TryGetBoolField(TEXT("has_more"), D.bMoreParticipants))
        return false;
    const TSharedPtr<FJsonObject> *P = nullptr;
    if (O->TryGetObjectField(TEXT("own_registration"), P))
    {
        if (!Participant(*P, D.OwnRegistration, true) ||
            !D.OwnRegistration.UserId.Equals(Owner, ESearchCase::IgnoreCase))
            return false;
        D.bRegistered = true;
    }
    else if (!O->HasTypedField<EJson::Null>(TEXT("own_registration")))
        return false;
    if (!Rows(O, TEXT("participants"), D.Standings, 100, [](const auto &V, auto &R) { return Participant(V, R); }) ||
        !Rows(O, TEXT("own_rewards"), D.OwnRewards, 32,
              [&](const auto &V, auto &R) {
                  FString U;
                  return Id(V, TEXT("user_id"), U) && U.Equals(Owner, ESearchCase::IgnoreCase) && Reward(V, R, true);
              }) ||
        !Rows(O, TEXT("matches"), D.Matches, 1023,
              [](const auto &V, auto &M) { return DominonlineTournamentMatchProtocol::ParseMatch(V, M); }))
        return false;
    const TArray<TSharedPtr<FJsonValue>> *Teams = nullptr;
    if (!O->TryGetArrayField(TEXT("teams"), Teams) || Teams->Num() > 512)
        return false;
    for (const auto &V : *Teams)
    {
        const TSharedPtr<FJsonObject> *Team = nullptr;
        FString TeamId, Name;
        if (!V->TryGetObject(Team) || !Team || !Id(*Team, TEXT("id"), TeamId) ||
            !Text(*Team, TEXT("name"), Name, 80, true))
            return false;
        D.TeamNames.Add(TeamId, Name.IsEmpty() ? FString::Printf(TEXT("Komanda %d"), D.TeamNames.Num() + 1) : Name);
    }
    const TSharedPtr<FJsonObject> *Labels = nullptr;
    if (O->HasField(TEXT("participant_labels")))
    {
        if (!O->TryGetObjectField(TEXT("participant_labels"), Labels) || (*Labels)->Values.Num() > 1024)
            return false;
        for (const auto &L : (*Labels)->Values)
        {
            FString Name;
            if (!DominonlineRewardProtocol::ValidId(FString(*L.Key)) || !L.Value->TryGetString(Name) || Name.Len() > 80)
                return false;
            D.ParticipantLabels.Add(FString(*L.Key), Name);
        }
    }
    const TArray<TSharedPtr<FJsonValue>> *Audit = nullptr;
    if (O->HasField(TEXT("match_audit")))
    {
        if (!O->TryGetArrayField(TEXT("match_audit"), Audit) || Audit->Num() > 100)
            return false;
        for (const auto &V : *Audit)
        {
            const TSharedPtr<FJsonObject> *A = nullptr;
            FString Source, Reason, Match;
            if (!V->TryGetObject(A) || !Id(*A, TEXT("tournament_match_id"), Match) ||
                !Text(*A, TEXT("source"), Source, 32) || !Text(*A, TEXT("reason"), Reason, 1000, true))
                return false;
            const FString Label = Source == TEXT("server")          ? TEXT("Server nəticəsi")
                                  : Source == TEXT("conflict")      ? TEXT("Nəticə ziddiyyəti")
                                  : Source == TEXT("admin_dispute") ? TEXT("Admin mübahisə qeydi")
                                                                    : TEXT("Oyunsuz keçid");
            D.MatchAudit.Add(Label + TEXT(" · ") + Match.Left(8) +
                             (Reason.IsEmpty() ? FString() : TEXT(" · ") + Reason));
        }
    }
    Out = MoveTemp(D);
    return true;
}
bool DominonlineTournamentProtocol::ParseReceipt(const FString &Json, const FDominonlineTournamentJoinIntent &I,
                                                 FDominonlineTournamentRegistrationResult &Out)
{
    using namespace DominonlineTournamentInternal;
    auto O = Object(Json);
    FDominonlineTournamentRegistrationResult R;
    if (!O || !Id(O, TEXT("tournament_id"), R.TournamentId) ||
        !R.TournamentId.Equals(I.Tournament, ESearchCase::IgnoreCase) || !Id(O, TEXT("user_id"), R.UserId) ||
        !R.UserId.Equals(I.Owner, ESearchCase::IgnoreCase) || !Id(O, TEXT("request_id"), R.RequestId) ||
        !R.RequestId.Equals(I.Request, ESearchCase::IgnoreCase) || !Id(O, TEXT("participant_id"), R.ParticipantId) ||
        !Text(O, TEXT("registration_status"), R.Status, 20) || !Num(O, TEXT("fee_paid"), R.FeePaid) ||
        !Num(O, TEXT("balance_after"), R.BalanceAfter) || !Small(O, TEXT("participant_count"), R.ParticipantCount) ||
        !O->TryGetBoolField(TEXT("duplicate"), R.bDuplicate))
        return false;
    Out = MoveTemp(R);
    return true;
}
bool DominonlineTournamentProtocol::BalanceAfter(int64 Balance, int64 Fee, int64 &After)
{
    After = 0;
    if (Balance < 0 || Fee < 0 || Fee > Balance)
        return false;
    After = Balance - Fee;
    return true;
}
bool DominonlineTournamentProtocol::Eligible(const FDominonlineTournament &T, int32 Level, int64 Balance,
                                             const FDateTime &Now)
{
    FDateTime A, B;
    return T.bVisible && T.Status == TEXT("registration_open") && Level >= T.MinimumLevel &&
           (T.MaximumLevel == 0 || Level <= T.MaximumLevel) && T.ParticipantCount < T.MaxParticipants &&
           Balance >= T.EntryCost && FDateTime::ParseIso8601(*T.RegistrationStart, A) &&
           FDateTime::ParseIso8601(*T.RegistrationEnd, B) && Now >= A && Now < B;
}
FString DominonlineTournamentProtocol::Date(const FString &UTC)
{
    FDateTime D;
    return FDateTime::ParseIso8601(*UTC, D) ? D.ToString(TEXT("%d.%m.%Y  %H:%M UTC")) : TEXT("—");
}
FString FDominonlineTournamentReward::Summary() const
{
    FString S = FString::Printf(TEXT("%lld Coin · %lld XP"), static_cast<long long>(Coins), static_cast<long long>(XP));
    if (!CosmeticName.IsEmpty())
        S += TEXT(" · ") + CosmeticName;
    if (!TitleKey.IsEmpty())
        S += TEXT(" · Titul");
    if (!BadgeKey.IsEmpty())
        S += TEXT(" · Nişan");
    return S;
}
FString DominonlineTournamentProtocol::SafeError(int32 Http, const FString &Json)
{
    auto O = Object(Json);
    FString Code;
    if (O)
        O->TryGetStringField(TEXT("message"), Code);
    if (Code == TEXT("tournament_insufficient_coins"))
        return TEXT("Qeydiyyat üçün Coin kifayət etmir.");
    if (Code == TEXT("tournament_full"))
        return TEXT("Turnirdə boş yer yoxdur.");
    if (Code == TEXT("tournament_level_required"))
        return TEXT("Səviyyəniz turnirin şərtinə uyğun deyil.");
    if (Code == TEXT("tournament_already_registered"))
        return TEXT("Bu turnirdə artıq qeydiyyatınız var.");
    if (Code == TEXT("tournament_admin_denied"))
        return TEXT("Bu əməliyyat üçün təsdiqlənmiş Admin rolu tələb olunur.");
    if (Code == TEXT("tournament_not_started"))
        return TEXT("Başlama vaxtı hələ çatmayıb.");
    if (Code == TEXT("tournament_placements_missing"))
        return TEXT("Əvvəlcə bütün iştirakçıların yekun yerlərini təyin edin.");
    if (Code == TEXT("tournament_invalid_team"))
        return TEXT("Hər komandaya iki iştirakçı təyin edilməlidir.");
    if (Code.StartsWith(TEXT("tournament_")))
        return TEXT("Turnir qaydası əməliyyata icazə vermir. Məlumatları yeniləyin.");
    return Http == 0 ? TEXT("Bağlantı yoxdur. Eyni sorğunu yenidən yoxlayın.")
                     : TEXT("Əməliyyat təsdiqlənmədi. Məlumatları yoxlayıb yenidən cəhd edin.");
}
bool DominonlineTournamentProtocol::LoadIntent(const FString &Owner, FDominonlineTournamentJoinIntent &Out)
{
    using namespace DominonlineTournamentInternal;
    Out = {};
    if (!DominonlineRewardProtocol::ValidId(Owner))
        return false;
    const FString P = Path(Owner);
    if (!IFileManager::Get().FileExists(*P))
        return true;
    FString S;
    if (IFileManager::Get().FileSize(*P) > 4096 || !FFileHelper::LoadFileToString(S, *P))
        return false;
    auto O = Object(S);
    return O && Id(O, TEXT("owner"), Out.Owner) && Out.Owner.Equals(Owner, ESearchCase::IgnoreCase) &&
           Id(O, TEXT("tournament"), Out.Tournament) && Id(O, TEXT("request"), Out.Request);
}
bool DominonlineTournamentProtocol::SaveIntent(const FDominonlineTournamentJoinIntent &I)
{
    if (!DominonlineRewardProtocol::ValidId(I.Owner) || !DominonlineRewardProtocol::ValidId(I.Tournament) ||
        !DominonlineRewardProtocol::ValidId(I.Request))
        return false;
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("owner"), I.Owner);
    O->SetStringField(TEXT("tournament"), I.Tournament);
    O->SetStringField(TEXT("request"), I.Request);
    const FString P = DominonlineTournamentInternal::Path(I.Owner), Temp = P + TEXT(".tmp");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(P), true);
    return FFileHelper::SaveStringToFile(Write(O), *Temp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) &&
           IFileManager::Get().Move(*P, *Temp, true, true, false, true);
}
bool DominonlineTournamentProtocol::ClearIntent(const FString &Owner)
{
    return DominonlineRewardProtocol::ValidId(Owner) &&
           IFileManager::Get().Delete(*DominonlineTournamentInternal::Path(Owner), false, true, true);
}
