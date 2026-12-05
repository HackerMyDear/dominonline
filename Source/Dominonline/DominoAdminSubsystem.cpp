#include "DominoAdminSubsystem.h"
#include "DominoAdminPanelWidget.h"
#include "DominoNewsSubsystem.h"
#include "DominoText.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"

namespace
{
    constexpr int64 MaxDelta = 1000000;
    bool ValidReason(const FString& Reason) { const int32 Len = Reason.TrimStartAndEnd().Len(); return Len >= 3 && Len <= 200; }
    FString Clean(const FString& Value, int32 Max) { return DominoAdminProtocol::PlainText(Value, Max + 1).TrimStartAndEnd(); }
}

void UDominoAdminSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Account = Collection.InitializeDependency<UDominonlineAccountSubsystem>();
    Collection.InitializeDependency<UDominoNewsSubsystem>();
    if (Account) Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominoAdminSubsystem::HandleAuthState);
}

void UDominoAdminSubsystem::Deinitialize()
{
    Hide();
    if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &UDominoAdminSubsystem::HandleAuthState);
    Account = nullptr;
    Super::Deinitialize();
}

#if WITH_DEV_AUTOMATION_TESTS
void UDominoAdminSubsystem::InstallAccountForTest(UDominonlineAccountSubsystem* In)
{
    Hide();
    if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &UDominoAdminSubsystem::HandleAuthState);
    Account = In;
    Dashboard.Reset(); AuditLog.Reset(); SearchResults.Reset(); Player = {}; Reports.Reset(); Config = {}; Cosmetics.Reset();
    bHasPlayer = bHasConfig = bWriteInFlight = false; ReadsInFlight = 0; Status.Empty(); bStatusError = false;
    if (Account) Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominoAdminSubsystem::HandleAuthState);
}
#endif

void UDominoAdminSubsystem::HandleAuthState(EDominonlineAuthState)
{
    // Losing the admin role or the session closes the panel and drops every admin read.
    if (CanAdmin()) return;
    Hide();
    Dashboard.Reset(); AuditLog.Reset(); SearchResults.Reset(); Player = {}; Reports.Reset(); Config = {}; Cosmetics.Reset();
    bHasPlayer = bHasConfig = bWriteInFlight = false; ReadsInFlight = 0; Status.Empty(); bStatusError = false;
}

bool UDominoAdminSubsystem::CanAdmin() const { return Account && Account->CanOpenAdminPanel(); }
FString UDominoAdminSubsystem::GetOwnUserId() const { return Account ? Account->GetProfile().UserId : FString(); }

void UDominoAdminSubsystem::Show(ESection Section)
{
    if (!CanAdmin() || !GetGameInstance()) return;
    if (!Panel) Panel = CreateWidget<UDominoAdminPanelWidget>(GetGameInstance(), UDominoAdminPanelWidget::StaticClass());
    if (!Panel) return;
    Panel->Configure(this);
    if (!Panel->IsInViewport()) Panel->AddToViewport(170);
    Panel->ShowSection(Section);
}

void UDominoAdminSubsystem::Hide()
{
    if (Panel) Panel->RemoveFromParent();
    Panel = nullptr;
}

bool UDominoAdminSubsystem::IsOpen() const { return Panel && Panel->IsInViewport(); }

void UDominoAdminSubsystem::SetStatus(const FString& Text, bool bError)
{
    Status = Text; bStatusError = bError;
    OnAdminChanged.Broadcast();
}

bool UDominoAdminSubsystem::RejectLocally(const TCHAR* Text)
{
    SetStatus(DominoText::String(Text), true);
    return false;
}

void UDominoAdminSubsystem::Read(EDominonlineAccountRequest Kind, const TSharedRef<FJsonObject>& Args, TFunction<void(const FDominonlineHttpResult&)> OnOk)
{
    if (!CanAdmin() || !Account) { SetStatus(DominoText::String(TEXT("Admin hüququ yoxdur.")), true); return; }
    ++ReadsInFlight;
    const TWeakObjectPtr<UDominoAdminSubsystem> Weak(this);
    // A refused send (e.g. a session refresh is due) runs the completion at once with bConnected=false.
    Account->SendAdminRequest(Kind, DominoAdminProtocol::Body(Args), [Weak, OnOk = MoveTemp(OnOk)](const FDominonlineHttpResult& Result)
    {
        if (!Weak.IsValid()) return;
        UDominoAdminSubsystem* Self = Weak.Get();
        Self->ReadsInFlight = FMath::Max(0, Self->ReadsInFlight - 1);
        if (!DominoAdminProtocol::Succeeded(Result)) { Self->SetStatus(DominoAdminProtocol::ErrorText(Result), true); return; }
        OnOk(Result);
        Self->OnAdminChanged.Broadcast();
    });
}

bool UDominoAdminSubsystem::Write(EDominonlineAccountRequest Kind, const TSharedRef<FJsonObject>& Args, const FString& TargetUserId, const TCHAR* SuccessText)
{
    if (!CanAdmin() || !Account) return RejectLocally(TEXT("Admin hüququ yoxdur."));
    if (bWriteInFlight) return RejectLocally(TEXT("Əvvəlki əməliyyat hələ bitməyib."));
    bWriteInFlight = true;
    SetStatus(DominoText::String(TEXT("Göndərilir…")), false);
    const TWeakObjectPtr<UDominoAdminSubsystem> Weak(this);
    const FString Success = SuccessText;
    Account->SendAdminRequest(Kind, DominoAdminProtocol::Body(Args), [Weak, Kind, TargetUserId, Success](const FDominonlineHttpResult& Result)
    {
        if (!Weak.IsValid()) return;
        UDominoAdminSubsystem* Self = Weak.Get();
        Self->bWriteInFlight = false;
        if (!DominoAdminProtocol::Succeeded(Result)) { Self->SetStatus(DominoAdminProtocol::ErrorText(Result), true); return; }
        Self->SetStatus(DominoText::String(*Success), false);
        Self->AfterWrite(Kind, TargetUserId);
    });
    return true;
}

void UDominoAdminSubsystem::AfterWrite(EDominonlineAccountRequest Kind, const FString& TargetUserId)
{
    auto* GI = GetGameInstance();
    auto* News = GI ? GI->GetSubsystem<UDominoNewsSubsystem>() : nullptr;
    const bool bSelf = Kind == EDominonlineAccountRequest::AdminUnlockAllMine || (!TargetUserId.IsEmpty() && TargetUserId == GetOwnUserId());
    if (bSelf && Account)
    {
        // An admin action on yourself must show at once: balance, level, items and the inbox note.
        Account->RefreshOwnProfileSilently();
        if (auto* Inventory = GI ? GI->GetSubsystem<UDominonlineInventorySubsystem>() : nullptr) Inventory->RefreshInventory();
        if (News) News->FetchMessages();
    }
    if (!TargetUserId.IsEmpty() && bHasPlayer && Player.Row.Id == TargetUserId) OpenPlayer(TargetUserId);
    switch (Kind)
    {
    case EDominonlineAccountRequest::AdminUpsertAnnouncement:
    case EDominonlineAccountRequest::AdminEndAnnouncement:
        LoadConfig(); if (News) News->FetchAnnouncements(); break;
    case EDominonlineAccountRequest::AdminSetWeeklyCup: LoadConfig(); break;
    case EDominonlineAccountRequest::AdminResolveReport: LoadReports(); break;
    default: break;
    }
}

void UDominoAdminSubsystem::LoadDashboard()
{
    Read(EDominonlineAccountRequest::AdminDashboard, MakeShared<FJsonObject>(), [this](const FDominonlineHttpResult& R)
    {
        if (!DominoAdminProtocol::ParseDashboard(R.Json, Dashboard)) SetStatus(DominoText::String(TEXT("Server cavabı oxunmadı.")), true);
    });
    auto Args = MakeShared<FJsonObject>(); Args->SetNumberField(TEXT("p_limit"), 6);
    Read(EDominonlineAccountRequest::AdminAuditLog, Args, [this](const FDominonlineHttpResult& R) { DominoAdminProtocol::ParseAuditLog(R.Json, AuditLog); });
}

void UDominoAdminSubsystem::SearchPlayers(const FString& Query)
{
    const FString Q = Clean(Query, 64);
    if (Q.Len() < 2) { RejectLocally(TEXT("Ən azı 2 simvol yaz.")); return; }
    auto Args = MakeShared<FJsonObject>(); Args->SetStringField(TEXT("p_query"), Q);
    Read(EDominonlineAccountRequest::AdminFindPlayers, Args, [this](const FDominonlineHttpResult& R)
    {
        DominoAdminProtocol::ParsePlayers(R.Json, SearchResults);
        bHasPlayer = false;
        SetStatus(SearchResults.IsEmpty() ? DominoText::String(TEXT("Oyunçu tapılmadı.")) : FString(), false);
    });
}

void UDominoAdminSubsystem::OpenPlayer(const FString& UserId)
{
    if (!DominoAdminProtocol::IsUuid(UserId)) { RejectLocally(TEXT("Oyunçu tapılmadı.")); return; }
    auto Args = MakeShared<FJsonObject>(); Args->SetStringField(TEXT("p_user"), UserId);
    Read(EDominonlineAccountRequest::AdminGetPlayer, Args, [this](const FDominonlineHttpResult& R)
    {
        FDominoAdminPlayerCard Card;
        if (!DominoAdminProtocol::ParsePlayerCard(R.Json, Card)) { SetStatus(DominoText::String(TEXT("Oyunçu tapılmadı.")), true); return; }
        Player = MoveTemp(Card); bHasPlayer = true;
        if (Cosmetics.IsEmpty()) LoadCosmetics();
    });
}

void UDominoAdminSubsystem::ClosePlayer() { bHasPlayer = false; Player = {}; OnAdminChanged.Broadcast(); }

void UDominoAdminSubsystem::LoadReports()
{
    auto Args = MakeShared<FJsonObject>(); Args->SetNumberField(TEXT("p_limit"), 50);
    Read(EDominonlineAccountRequest::AdminListReports, Args, [this](const FDominonlineHttpResult& R) { DominoAdminProtocol::ParseReports(R.Json, Reports); });
}

void UDominoAdminSubsystem::LoadConfig()
{
    Read(EDominonlineAccountRequest::AdminGameConfig, MakeShared<FJsonObject>(), [this](const FDominonlineHttpResult& R)
    {
        bHasConfig = DominoAdminProtocol::ParseConfig(R.Json, Config);
    });
}

void UDominoAdminSubsystem::LoadCosmetics()
{
    Read(EDominonlineAccountRequest::AdminListCosmetics, MakeShared<FJsonObject>(), [this](const FDominonlineHttpResult& R) { DominoAdminProtocol::ParseCosmetics(R.Json, Cosmetics); });
}

bool UDominoAdminSubsystem::AdjustCoins(const FString& UserId, int64 Delta, const FString& Reason)
{
    if (!DominoAdminProtocol::IsUuid(UserId)) return RejectLocally(TEXT("Oyunçu tapılmadı."));
    if (Delta == 0 || FMath::Abs(Delta) > MaxDelta) return RejectLocally(TEXT("Miqdar 1 ilə 1 000 000 arasında olmalıdır."));
    if (!ValidReason(Reason)) return RejectLocally(TEXT("Səbəb yaz (3–200 simvol)."));
    if (Delta < 0 && UserId == GetOwnUserId()) return RejectLocally(TEXT("Özündən coin ala bilməzsən."));
    auto Args = MakeShared<FJsonObject>();
    Args->SetStringField(TEXT("p_user"), UserId); Args->SetNumberField(TEXT("p_delta"), static_cast<double>(Delta)); Args->SetStringField(TEXT("p_reason"), Clean(Reason, 200));
    return Write(EDominonlineAccountRequest::AdminAdjustCoins, Args, UserId, Delta > 0 ? TEXT("Coin verildi.") : TEXT("Coin balansı düzəldildi."));
}

bool UDominoAdminSubsystem::AdjustXp(const FString& UserId, int64 Delta, const FString& Reason)
{
    if (!DominoAdminProtocol::IsUuid(UserId)) return RejectLocally(TEXT("Oyunçu tapılmadı."));
    if (Delta == 0 || FMath::Abs(Delta) > MaxDelta) return RejectLocally(TEXT("Miqdar 1 ilə 1 000 000 arasında olmalıdır."));
    if (!ValidReason(Reason)) return RejectLocally(TEXT("Səbəb yaz (3–200 simvol)."));
    auto Args = MakeShared<FJsonObject>();
    Args->SetStringField(TEXT("p_user"), UserId); Args->SetNumberField(TEXT("p_delta"), static_cast<double>(Delta)); Args->SetStringField(TEXT("p_reason"), Clean(Reason, 200));
    return Write(EDominonlineAccountRequest::AdminAdjustXp, Args, UserId, TEXT("XP verildi."));
}

bool UDominoAdminSubsystem::GrantItem(const FString& UserId, const FString& ItemKey, const FString& Reason)
{
    if (!DominoAdminProtocol::IsUuid(UserId)) return RejectLocally(TEXT("Oyunçu tapılmadı."));
    if (ItemKey.IsEmpty() || ItemKey.Len() > 80) return RejectLocally(TEXT("Belə əşya yoxdur."));
    if (!ValidReason(Reason)) return RejectLocally(TEXT("Səbəb yaz (3–200 simvol)."));
    auto Args = MakeShared<FJsonObject>();
    Args->SetStringField(TEXT("p_user"), UserId); Args->SetStringField(TEXT("p_item_key"), ItemKey); Args->SetStringField(TEXT("p_reason"), Clean(Reason, 200));
    return Write(EDominonlineAccountRequest::AdminGrantItem, Args, UserId, TEXT("Əşya verildi."));
}

bool UDominoAdminSubsystem::RevokeItem(const FString& UserId, const FString& ItemKey, const FString& Reason)
{
    if (!DominoAdminProtocol::IsUuid(UserId)) return RejectLocally(TEXT("Oyunçu tapılmadı."));
    if (ItemKey.IsEmpty() || ItemKey.Len() > 80) return RejectLocally(TEXT("Belə əşya yoxdur."));
    if (ItemKey == TEXT("name_standard")) return RejectLocally(TEXT("Bu əşyanı geri almaq olmaz."));
    if (!ValidReason(Reason)) return RejectLocally(TEXT("Səbəb yaz (3–200 simvol)."));
    auto Args = MakeShared<FJsonObject>();
    Args->SetStringField(TEXT("p_user"), UserId); Args->SetStringField(TEXT("p_item_key"), ItemKey); Args->SetStringField(TEXT("p_reason"), Clean(Reason, 200));
    return Write(EDominonlineAccountRequest::AdminRevokeItem, Args, UserId, TEXT("Əşya geri alındı."));
}

bool UDominoAdminSubsystem::UnlockAllFor(const FString& UserId)
{
    if (!DominoAdminProtocol::IsUuid(UserId)) return RejectLocally(TEXT("Oyunçu tapılmadı."));
    auto Args = MakeShared<FJsonObject>(); Args->SetStringField(TEXT("p_user"), UserId);
    return Write(EDominonlineAccountRequest::AdminUnlockAllFor, Args, UserId, TEXT("Bütün əşyalar açıldı."));
}

bool UDominoAdminSubsystem::UnlockAllMine()
{
    return Write(EDominonlineAccountRequest::AdminUnlockAllMine, MakeShared<FJsonObject>(), GetOwnUserId(), TEXT("Bütün əşyalar açıldı."));
}

bool UDominoAdminSubsystem::RenamePlayer(const FString& UserId, const FString& NewName, const FString& Reason)
{
    if (!DominoAdminProtocol::IsUuid(UserId)) return RejectLocally(TEXT("Oyunçu tapılmadı."));
    const FString Name = Clean(NewName, 64);
    if (Name.IsEmpty() || Name.Len() > 64) return RejectLocally(TEXT("Ad 1–64 simvol olmalıdır."));
    if (!ValidReason(Reason)) return RejectLocally(TEXT("Səbəb yaz (3–200 simvol)."));
    auto Args = MakeShared<FJsonObject>();
    Args->SetStringField(TEXT("p_user"), UserId); Args->SetStringField(TEXT("p_display_name"), Name); Args->SetStringField(TEXT("p_reason"), Clean(Reason, 200));
    return Write(EDominonlineAccountRequest::AdminRenamePlayer, Args, UserId, TEXT("Ad dəyişdirildi."));
}

bool UDominoAdminSubsystem::SendPlayerMessage(const FString& UserId, const FString& Title, const FString& Body)
{
    if (!DominoAdminProtocol::IsUuid(UserId)) return RejectLocally(TEXT("Oyunçu tapılmadı."));
    const FString T = Clean(Title, 80), B = Clean(Body, 500);
    if (T.IsEmpty() || T.Len() > 80 || B.Len() > 500) return RejectLocally(TEXT("Başlıq 1–80, mətn 0–500 simvol olmalıdır."));
    auto Args = MakeShared<FJsonObject>();
    Args->SetStringField(TEXT("p_user"), UserId); Args->SetStringField(TEXT("p_title"), T); Args->SetStringField(TEXT("p_body"), B);
    return Write(EDominonlineAccountRequest::AdminSendMessage, Args, UserId, TEXT("Mesaj göndərildi."));
}

bool UDominoAdminSubsystem::SetBan(const FString& UserId, bool bBanned, const FString& Reason, int32 Days)
{
    if (!DominoAdminProtocol::IsUuid(UserId)) return RejectLocally(TEXT("Oyunçu tapılmadı."));
    if (bBanned && UserId == GetOwnUserId()) return RejectLocally(TEXT("Özünü bloklaya bilməzsən."));
    if (bBanned && !ValidReason(Reason)) return RejectLocally(TEXT("Səbəb yaz (3–200 simvol)."));
    if (bBanned && Days != 0 && (Days < 1 || Days > 3650)) return RejectLocally(TEXT("Gün sayı 1–3650 olmalıdır."));
    auto Args = MakeShared<FJsonObject>();
    Args->SetStringField(TEXT("p_user"), UserId); Args->SetBoolField(TEXT("p_banned"), bBanned);
    Args->SetStringField(TEXT("p_reason"), Clean(Reason, 200));
    if (bBanned && Days > 0) Args->SetNumberField(TEXT("p_days"), Days); else Args->SetField(TEXT("p_days"), MakeShared<FJsonValueNull>());
    return Write(EDominonlineAccountRequest::AdminSetBan, Args, UserId, bBanned ? TEXT("Oyunçu bloklandı.") : TEXT("Blok açıldı."));
}

bool UDominoAdminSubsystem::PublishAnnouncement(const FString& Title, const FString& Body, const FString& Style, int32 Hours)
{
    const FString T = Clean(Title, 80), B = Clean(Body, 500);
    if (T.IsEmpty() || T.Len() > 80 || B.Len() > 500) return RejectLocally(TEXT("Başlıq 1–80, mətn 0–500 simvol olmalıdır."));
    if (Style != TEXT("info") && Style != TEXT("event") && Style != TEXT("warning") && Style != TEXT("maintenance"))
        return RejectLocally(TEXT("Elan yanlışdır: başlıq 1–80, mətn 0–500 simvol, müddət 60 günə qədər."));
    if (Hours < 1 || Hours > 60 * 24) return RejectLocally(TEXT("Elan yanlışdır: başlıq 1–80, mətn 0–500 simvol, müddət 60 günə qədər."));
    const FDateTime Now = FDateTime::UtcNow();
    auto Args = MakeShared<FJsonObject>();
    Args->SetField(TEXT("p_id"), MakeShared<FJsonValueNull>());
    Args->SetStringField(TEXT("p_title"), T); Args->SetStringField(TEXT("p_body"), B); Args->SetStringField(TEXT("p_style"), Style);
    Args->SetStringField(TEXT("p_starts_at"), Now.ToIso8601());
    Args->SetStringField(TEXT("p_ends_at"), (Now + FTimespan::FromHours(Hours)).ToIso8601());
    return Write(EDominonlineAccountRequest::AdminUpsertAnnouncement, Args, FString(), TEXT("Elan yayımlandı."));
}

bool UDominoAdminSubsystem::EndAnnouncement(const FString& Id)
{
    if (!DominoAdminProtocol::IsUuid(Id)) return RejectLocally(TEXT("Elan tapılmadı."));
    auto Args = MakeShared<FJsonObject>(); Args->SetStringField(TEXT("p_id"), Id);
    return Write(EDominonlineAccountRequest::AdminEndAnnouncement, Args, FString(), TEXT("Elan bitirildi."));
}

bool UDominoAdminSubsystem::SetWeeklyCup(bool bEnabled)
{
    auto Args = MakeShared<FJsonObject>(); Args->SetBoolField(TEXT("p_enabled"), bEnabled);
    return Write(EDominonlineAccountRequest::AdminSetWeeklyCup, Args, FString(), bEnabled ? TEXT("Həftəlik kubok açıldı.") : TEXT("Həftəlik kubok bağlandı."));
}

bool UDominoAdminSubsystem::ResolveReport(const FString& ReportId, const FString& Note)
{
    if (ReportId.IsEmpty() || ReportId.Len() > 64) return RejectLocally(TEXT("Hesabat tapılmadı."));
    auto Args = MakeShared<FJsonObject>(); Args->SetStringField(TEXT("p_report"), ReportId); Args->SetStringField(TEXT("p_note"), Clean(Note, 200));
    return Write(EDominonlineAccountRequest::AdminResolveReport, Args, FString(), TEXT("Hesabat bağlandı."));
}
