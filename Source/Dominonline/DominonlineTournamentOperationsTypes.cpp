#include "DominonlineTournamentOperationsTypes.h"
#include "Dom/JsonObject.h"
#include "DominonlineRewardTypes.h"
#include "DominonlineTournamentTypes.h"
namespace DomTournamentOpsInternal
{
bool Id(const TSharedPtr<FJsonObject> &O, const TCHAR *K, FString &V)
{
    return O && O->TryGetStringField(K, V) && DominonlineRewardProtocol::ValidId(V);
}
bool Str(const TSharedPtr<FJsonObject> &O, const TCHAR *K, FString &V, int32 Max = 120)
{
    return O && O->TryGetStringField(K, V) && V.Len() <= Max;
}
bool Num(const TSharedPtr<FJsonObject> &O, const TCHAR *K, int32 &V, int32 Max = 1024)
{
    double N = 0;
    if (!O || !O->TryGetNumberField(K, N) || N < 0 || N > Max || N != FMath::FloorToDouble(N))
        return false;
    V = static_cast<int32>(N);
    return true;
}
bool Date(const TSharedPtr<FJsonObject> &O, const TCHAR *K, FString &V, bool Optional = true)
{
    if (!O)
        return false;
    const auto *F = O->Values.Find(K);
    if (!F)
        return false;
    if ((*F)->IsNull())
    {
        V.Empty();
        return Optional;
    }
    FDateTime D;
    return Str(O, K, V, 64) && FDateTime::ParseIso8601(*V, D);
}
bool Values(const TSharedPtr<FJsonObject> &O, const TCHAR *K, const TArray<TSharedPtr<FJsonValue>> *&A, int32 Max)
{
    return O && O->TryGetArrayField(K, A) && A->Num() <= Max;
}
} // namespace DomTournamentOpsInternal
bool DominonlineTournamentOperationsProtocol::Team(const TSharedPtr<FJsonObject> &O, FDomTournamentTeam &Out)
{
    using namespace DomTournamentOpsInternal;
    FDomTournamentTeam T;
    const TArray<TSharedPtr<FJsonValue>> *A = nullptr;
    if (!Id(O, TEXT("id"), T.Id) || !Id(O, TEXT("captain_user_id"), T.CaptainId) || !Str(O, TEXT("name"), T.Name, 80) ||
        !Str(O, TEXT("status"), T.Status) ||
        !TArray<FString>{TEXT("forming"), TEXT("ready"), TEXT("registered"), TEXT("locked"), TEXT("eliminated"),
                         TEXT("withdrawn")}
             .Contains(T.Status) ||
        !Values(O, TEXT("members"), A, 2) || A->IsEmpty() || !Num(O, TEXT("checked_in_count"), T.CheckedInCount, 2))
        return false;
    TSet<FString> Seen;
    int32 Captains = 0, Checked = 0;
    for (const auto &V : *A)
    {
        auto M = V->AsObject();
        FDomTournamentMember P;
        if (!Id(M, TEXT("user_id"), P.UserId) || Seen.Contains(P.UserId) || !Str(M, TEXT("username"), P.Username, 32) ||
            !Str(M, TEXT("display_name"), P.DisplayName, 80) || !M->TryGetBoolField(TEXT("captain"), P.Captain) ||
            !M->TryGetBoolField(TEXT("checked_in"), P.CheckedIn) || P.Captain != (P.UserId == T.CaptainId))
            return false;
        Seen.Add(P.UserId);
        Captains += P.Captain;
        Checked += P.CheckedIn;
        T.Members.Add(P);
    }
    if (Captains != 1 || Checked != T.CheckedInCount ||
        (T.Status != TEXT("forming") && T.Status != TEXT("withdrawn") && T.Members.Num() != 2))
        return false;
    Out = MoveTemp(T);
    return true;
}
bool DominonlineTournamentOperationsProtocol::Parse(const FString &Json, const FString &Tour, const FString &User,
                                                    FDomTournamentOperations &Out)
{
    using namespace DomTournamentOpsInternal;
    auto O = DominonlineTournamentProtocol::Object(Json);
    FDomTournamentOperations D;
    const TArray<TSharedPtr<FJsonValue>> *A = nullptr;
    double Fee = 0;
    if (!Id(O, TEXT("tournament_id"), D.TournamentId) || D.TournamentId != Tour ||
        !O->TryGetBoolField(TEXT("operations_enabled"), D.Enabled) ||
        !O->TryGetBoolField(TEXT("check_in_required"), D.CheckInRequired) || !Str(O, TEXT("team_mode"), D.TeamMode) ||
        !TArray<FString>{TEXT("solo_1v1"), TEXT("team_2v2")}.Contains(D.TeamMode) ||
        !Str(O, TEXT("team_entry_fee_policy"), D.FeePolicy) ||
        !TArray<FString>{TEXT("per_player"), TEXT("per_team")}.Contains(D.FeePolicy) ||
        !Str(O, TEXT("no_show_policy"), D.NoShowPolicy) ||
        !TArray<FString>{TEXT("manual_admin"), TEXT("auto_forfeit_after_grace")}.Contains(D.NoShowPolicy) ||
        !Str(O, TEXT("check_in_state"), D.CheckInState) ||
        !TArray<FString>{TEXT("not_required"), TEXT("not_open"), TEXT("open"), TEXT("checked_in"), TEXT("missed")}
             .Contains(D.CheckInState) ||
        !Date(O, TEXT("check_in_opens_at"), D.CheckInOpensAt) ||
        !Date(O, TEXT("check_in_closes_at"), D.CheckInClosesAt) || !Date(O, TEXT("server_time"), D.ServerTime, false) ||
        !O->TryGetNumberField(TEXT("entry_coin_cost"), Fee) || Fee < 0 || Fee > 9007199254740991.0 ||
        Fee != FMath::FloorToDouble(Fee))
        return false;
    D.EntryFee = static_cast<int64>(Fee);
    const auto *Own = O->Values.Find(TEXT("own_team"));
    if (!Own)
        return false;
    if (!(*Own)->IsNull())
    {
        if (!Team((*Own)->AsObject(), D.OwnTeam) ||
            !D.OwnTeam.Members.ContainsByPredicate([&](const auto &M) { return M.UserId == User; }))
            return false;
    }
    if (!Values(O, TEXT("teams"), A, 1024))
        return false;
    for (const auto &V : *A)
    {
        FDomTournamentTeam T;
        if (!Team(V->AsObject(), T))
            return false;
        D.Teams.Add(T);
    }
    if (!Values(O, TEXT("invitations"), A, 1024))
        return false;
    for (const auto &V : *A)
    {
        auto I = V->AsObject();
        FDomTournamentInvite T;
        if (!Id(I, TEXT("id"), T.Id) || !Id(I, TEXT("team_id"), T.TeamId) ||
            !Id(I, TEXT("inviter_user_id"), T.Inviter) || !Id(I, TEXT("invitee_user_id"), T.Invitee) ||
            (T.Inviter != User && T.Invitee != User) || T.Inviter == T.Invitee ||
            !Str(I, TEXT("team_name"), T.TeamName, 80) || !Str(I, TEXT("inviter_username"), T.Username, 32) ||
            !Str(I, TEXT("status"), T.Status) ||
            !TArray<FString>{TEXT("pending"), TEXT("accepted"), TEXT("declined"), TEXT("expired"), TEXT("cancelled")}
                 .Contains(T.Status) ||
            !Date(I, TEXT("expires_at"), T.ExpiresAt, false))
            return false;
        D.Invitations.Add(T);
    }
    if (!Values(O, TEXT("matches"), A, 1023))
        return false;
    for (const auto &V : *A)
    {
        auto M = V->AsObject();
        FDomTournamentScheduledMatch T;
        if (!Id(M, TEXT("match_id"), T.Id) || !Str(M, TEXT("state"), T.State) ||
            !TArray<FString>{TEXT("waiting_schedule"), TEXT("scheduled"), TEXT("ready_window"),
                             TEXT("waiting_opponent"), TEXT("ready_to_launch"), TEXT("missed_ready_window"),
                             TEXT("launched"), TEXT("completed"), TEXT("forfeit"), TEXT("cancelled")}
                 .Contains(T.State) ||
            !Date(M, TEXT("scheduled_at"), T.ScheduledAt) || !Date(M, TEXT("ready_window_opens_at"), T.OpensAt) ||
            !Date(M, TEXT("ready_deadline_at"), T.DeadlineAt) || !Date(M, TEXT("grace_deadline_at"), T.GraceAt) ||
            !Num(M, TEXT("round_number"), T.Round, 10) || T.Round < 1 || !Num(M, TEXT("match_number"), T.Number, 512) ||
            T.Number < 1 || !Num(M, TEXT("ready_count"), T.ReadyCount, 4) ||
            !Num(M, TEXT("required_players"), T.RequiredPlayers, 4) ||
            T.RequiredPlayers != (D.TeamMode == TEXT("team_2v2") ? 4 : 2) || T.ReadyCount > T.RequiredPlayers ||
            !Num(M, TEXT("schedule_revision"), T.Revision, MAX_int32) ||
            !Num(M, TEXT("team_ready_count"), T.TeamReadyCount, 2) ||
            !M->TryGetBoolField(TEXT("player_ready"), T.PlayerReady) ||
            !M->TryGetBoolField(TEXT("can_mark_ready"), T.CanMarkReady) ||
            !M->TryGetBoolField(TEXT("can_launch"), T.CanLaunch))
            return false;
        if (T.CanLaunch &&
            (T.State != TEXT("ready_to_launch") || T.ReadyCount != T.RequiredPlayers || T.ScheduledAt.IsEmpty()))
            return false;
        M->TryGetStringField(TEXT("session_status"), T.SessionStatus);
        M->TryGetStringField(TEXT("session_id"), T.SessionId);
        M->TryGetStringField(TEXT("server_heartbeat"), T.Heartbeat);
        if (M->HasField(TEXT("connected_players")) && !Num(M, TEXT("connected_players"), T.Connected, 4))
            return false;
        D.Matches.Add(T);
    }
    Out = MoveTemp(D);
    return true;
}
bool DominonlineTournamentOperationsProtocol::Notifications(const FString &Json, const FString &User,
                                                            TArray<FDomTournamentNotification> &Out, int32 &Unread,
                                                            bool &More)
{
    using namespace DomTournamentOpsInternal;
    auto O = DominonlineTournamentProtocol::Object(Json);
    const TArray<TSharedPtr<FJsonValue>> *A = nullptr;
    TArray<FDomTournamentNotification> Rows;
    int32 Count = 0;
    bool HasMore = false;
    if (!Values(O, TEXT("notifications"), A, 50) || !Num(O, TEXT("unread_count"), Count, MAX_int32) ||
        !O->TryGetBoolField(TEXT("has_more"), HasMore))
        return false;
    TSet<FString> Seen;
    for (const auto &V : *A)
    {
        auto N = V->AsObject();
        FDomTournamentNotification T;
        if (!Id(N, TEXT("id"), T.Id) || Seen.Contains(T.Id) || !Id(N, TEXT("user_id"), T.UserId) || T.UserId != User ||
            !Id(N, TEXT("reference_id"), T.ReferenceId) || !Id(N, TEXT("tournament_id"), T.TournamentId) ||
            !Str(N, TEXT("reference_type"), T.ReferenceType) ||
            !TArray<FString>{TEXT("team"), TEXT("match"), TEXT("tournament")}.Contains(T.ReferenceType) ||
            !Str(N, TEXT("type"), T.Type) || NotificationLabel(T.Type).IsEmpty() || !Str(N, TEXT("title"), T.Title) ||
            !Str(N, TEXT("body"), T.Body, 1000) || !Date(N, TEXT("created_at"), T.CreatedAt, false) ||
            !N->TryGetBoolField(TEXT("is_read"), T.Read))
            return false;
        Seen.Add(T.Id);
        Rows.Add(T);
    }
    Out = MoveTemp(Rows);
    Unread = Count;
    More = HasMore;
    return true;
}
int64 DominonlineTournamentOperationsProtocol::SecondsUntil(const FString &Date, const FDateTime &Now)
{
    FDateTime D;
    return FDateTime::ParseIso8601(*Date, D) ? FMath::Max<int64>(0, static_cast<int64>((D - Now).GetTotalSeconds()))
                                             : 0;
}
FString DominonlineTournamentOperationsProtocol::NotificationLabel(const FString &T)
{
    const TArray<FString> Keys = {TEXT("team_invite"),          TEXT("team_invite_accepted"),
                                  TEXT("team_invite_declined"), TEXT("tournament_registered"),
                                  TEXT("check_in_open"),        TEXT("check_in_reminder"),
                                  TEXT("match_scheduled"),      TEXT("upcoming_match_reminder"),
                                  TEXT("match_ready_window"),   TEXT("opponent_ready"),
                                  TEXT("match_starting"),       TEXT("match_result"),
                                  TEXT("advanced_round"),       TEXT("eliminated"),
                                  TEXT("tournament_completed"), TEXT("reward_received")};
    const TArray<FString> Labels = {TEXT("Komanda dəvəti"),
                                    TEXT("Dəvət qəbul edildi"),
                                    TEXT("Dəvət rədd edildi"),
                                    TEXT("Turnir qeydiyyatı"),
                                    TEXT("İştirakı təsdiqlə"),
                                    TEXT("İştirak təsdiqi xatırlatması"),
                                    TEXT("Matç planlaşdırıldı"),
                                    TEXT("Yaxınlaşan matç"),
                                    TEXT("Hazırlıq vaxtı açıldı"),
                                    TEXT("Oyunçu hazırdır"),
                                    TEXT("Matç başlaya bilər"),
                                    TEXT("Matç nəticəsi"),
                                    TEXT("Növbəti mərhələyə keçdiniz"),
                                    TEXT("Turniri tamamladınız"),
                                    TEXT("Turnir tamamlandı"),
                                    TEXT("Mükafat verildi")};
    const int32 I = Keys.IndexOfByKey(T);
    return I == INDEX_NONE ? FString() : Labels[I];
}
FString DominonlineTournamentOperationsProtocol::StateLabel(const FString &S)
{
    if (S == TEXT("checked_in"))
        return TEXT("İştirak təsdiqlənib");
    if (S == TEXT("open"))
        return TEXT("İŞTİRAKI İNDİ TƏSDİQLƏ");
    if (S == TEXT("not_open"))
        return TEXT("Təsdiq vaxtı gözlənilir");
    if (S == TEXT("not_required"))
        return TEXT("İştirak təsdiqi tələb olunmur");
    if (S == TEXT("missed"))
        return TEXT("Təsdiq vaxtı bitib");
    if (S == TEXT("ready_to_launch"))
        return TEXT("BÜTÜN OYUNÇULAR HAZIRDIR");
    if (S == TEXT("waiting_schedule"))
        return TEXT("Matç vaxtı gözlənilir");
    if (S == TEXT("scheduled"))
        return TEXT("Planlaşdırılıb");
    if (S == TEXT("ready_window"))
        return TEXT("Hazırlıq vaxtı açıqdır");
    if (S == TEXT("waiting_opponent"))
        return TEXT("Digər oyunçular gözlənilir");
    if (S == TEXT("missed_ready_window"))
        return TEXT("Hazırlıq vaxtı bitib");
    if (S == TEXT("launched"))
        return TEXT("Matç serverə ayrılıb");
    return TEXT("Tamamlanıb");
}
