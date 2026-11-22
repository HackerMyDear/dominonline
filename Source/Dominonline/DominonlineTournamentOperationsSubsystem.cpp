#include "DominonlineTournamentOperationsSubsystem.h"
#include "Dom/JsonObject.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardTypes.h"
#include "DominonlineTournamentSubsystem.h"
#include "DominonlineTournamentTypes.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Interfaces/IHttpRequest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
namespace DomTournamentOperationResponse
{
bool Valid(EDominonlineAccountRequest K, const FString &Body, const TSharedPtr<FJsonObject> &R)
{
    auto B = DominonlineTournamentProtocol::Object(Body);
    if (!B || !R)
        return false;
    auto Same = [&](const TCHAR *Key) {
        FString X, Y;
        return B->TryGetStringField(Key, X) && R->TryGetStringField(Key, Y) && X == Y;
    };
    FString Id;
    if (K == EDominonlineAccountRequest::TournamentTeamCreate)
        return Same(TEXT("tournament_id")) && R->TryGetStringField(TEXT("team_id"), Id) &&
               DominonlineRewardProtocol::ValidId(Id);
    if (K == EDominonlineAccountRequest::TournamentTeamInvite)
        return Same(TEXT("team_id")) && R->TryGetStringField(TEXT("invitation_id"), Id) &&
               DominonlineRewardProtocol::ValidId(Id);
    if (K == EDominonlineAccountRequest::TournamentTeamRespond)
    {
        bool Accept = false;
        FString Status;
        return Same(TEXT("invitation_id")) && B->TryGetBoolField(TEXT("accept"), Accept) &&
               R->TryGetStringField(TEXT("status"), Status) && Status == (Accept ? TEXT("accepted") : TEXT("declined"));
    }
    if (K == EDominonlineAccountRequest::TournamentTeamManage)
        return Same(TEXT("team_id")) && Same(TEXT("action"));
    if (K == EDominonlineAccountRequest::TournamentTeamRegister)
        return Same(TEXT("team_id")) && R->TryGetStringField(TEXT("tournament_id"), Id) &&
               DominonlineRewardProtocol::ValidId(Id);
    if (K == EDominonlineAccountRequest::TournamentOperationsAdmin)
        return Same(TEXT("tournament_id")) && Same(TEXT("action"));
    bool Ok = false;
    return (K == EDominonlineAccountRequest::TournamentCheckIn ? Same(TEXT("tournament_id"))
                                                               : Same(TEXT("match_id"))) &&
           R->TryGetBoolField(
               K == EDominonlineAccountRequest::TournamentCheckIn ? TEXT("checked_in") : TEXT("player_ready"), Ok) &&
           Ok;
}
} // namespace DomTournamentOperationResponse
void UDominonlineTournamentOperationsSubsystem::Initialize(FSubsystemCollectionBase &C)
{
    C.InitializeDependency<UDominonlineAccountSubsystem>();
    Super::Initialize(C);
    Account = GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
    Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominonlineTournamentOperationsSubsystem::HandleAccount);
    Account->OnProfileRefreshed.AddUniqueDynamic(this,
                                                 &UDominonlineTournamentOperationsSubsystem::HandleProfileRefreshed);
    if (Account->IsReady())
        HandleAccount(Account->GetAuthState());
}
void UDominonlineTournamentOperationsSubsystem::Deinitialize()
{
    Cancel();
    if (Account)
    {
        Account->OnAuthStateChanged.RemoveDynamic(this, &UDominonlineTournamentOperationsSubsystem::HandleAccount);
        Account->OnProfileRefreshed.RemoveDynamic(this,
                                                  &UDominonlineTournamentOperationsSubsystem::HandleProfileRefreshed);
    }
    OnOperationsChanged.Clear();
    Super::Deinitialize();
}
void UDominonlineTournamentOperationsSubsystem::Cancel()
{
    ++Generation;
    if (Request)
    {
        Request->OnProcessRequestComplete().Unbind();
        Request->CancelRequest();
        Request.Reset();
    }
    bBusy = false;
}
bool UDominonlineTournamentOperationsSubsystem::CanRequest() const
{
    return Account && Account->IsReady() && !Account->IsBusy() && !bBusy;
}
bool UDominonlineTournamentOperationsSubsystem::CanAdmin() const
{
    return CanRequest() && Account->CanOpenAdminPanel();
}
void UDominonlineTournamentOperationsSubsystem::Changed(const FString &S)
{
    Error = S;
    OnOperationsChanged.Broadcast();
}
void UDominonlineTournamentOperationsSubsystem::Send(EDominonlineAccountRequest K, const FString &Body,
                                                     FDominonlineHttpCompletion C)
{
    Cancel();
    bBusy = true;
    const uint64 Stamp = Generation;
    const TWeakObjectPtr<UDominonlineTournamentOperationsSubsystem> Weak(this);
    OnOperationsChanged.Broadcast();
    Request = Account->SendTournamentRequest(K, Body, [Weak, Stamp, C = MoveTemp(C)](const auto &R) {
        if (!Weak.IsValid() || Weak->Generation != Stamp)
            return;
        Weak->Request.Reset();
        Weak->bBusy = false;
        C(R);
    });
}
FString UDominonlineTournamentOperationsSubsystem::IntentPath() const
{
    return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Accounts"), TEXT("TournamentOps-") + Owner + TEXT(".json"));
}
bool UDominonlineTournamentOperationsSubsystem::SaveIntent() const
{
    if (!DominonlineRewardProtocol::ValidId(Owner) || PendingBody.Len() > 8192)
        return false;
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("owner"), Owner);
    O->SetNumberField(TEXT("kind"), static_cast<int32>(PendingKind));
    O->SetStringField(TEXT("body"), PendingBody);
    const FString Path = IntentPath(), Tmp = Path + TEXT(".tmp");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
    return FFileHelper::SaveStringToFile(DominonlineTournamentProtocol::Write(O), *Tmp,
                                         FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) &&
           IFileManager::Get().Move(*Path, *Tmp, true, true, false, true);
}
bool UDominonlineTournamentOperationsSubsystem::LoadIntent()
{
    PendingBody.Empty();
    if (!IFileManager::Get().FileExists(*IntentPath()))
        return true;
    FString Text, Id, Body;
    double K = 0;
    if (IFileManager::Get().FileSize(*IntentPath()) > 16384 || !FFileHelper::LoadFileToString(Text, *IntentPath()))
        return false;
    auto O = DominonlineTournamentProtocol::Object(Text);
    if (!O || !O->TryGetStringField(TEXT("owner"), Id) || Id != Owner || !O->TryGetStringField(TEXT("body"), Body) ||
        !O->TryGetNumberField(TEXT("kind"), K) || K != FMath::FloorToDouble(K) ||
        K < static_cast<int32>(EDominonlineAccountRequest::TournamentTeamCreate) ||
        K > static_cast<int32>(EDominonlineAccountRequest::TournamentOperationsAdmin) || Body.Len() > 8192 ||
        !DominonlineTournamentProtocol::Object(Body))
        return false;
    PendingKind = static_cast<EDominonlineAccountRequest>(static_cast<int32>(K));
    PendingBody = Body;
    return true;
}
void UDominonlineTournamentOperationsSubsystem::HandleAccount(EDominonlineAuthState)
{
    if (!Account || !Account->HasSession())
    {
        Cancel();
        Snapshot = {};
        Notices.Empty();
        SearchRows.Empty();
        Unread = 0;
        Owner.Empty();
        Selected.Empty();
        PendingBody.Empty();
        bBlocked = false;
        bRefreshPending = false;
        bRefreshTournament = false;
        Changed();
        return;
    }
    if (!Account->IsReady())
    {
        Cancel();
        Changed();
        return;
    }
    const FString Id = Account->GetProfile().UserId;
    if (Owner != Id)
    {
        Cancel();
        Snapshot = {};
        Notices.Empty();
        SearchRows.Empty();
        Unread = 0;
        Owner = Id;
        bBlocked = !LoadIntent();
        if (bBlocked)
            Error = TEXT("Yerli sorğu qeydi təsdiqlənmədi; yeni ödəniş aparılmır.");
        OnOperationsChanged.Broadcast();
        return;
    }
    HandleProfileRefreshed();
}
void UDominonlineTournamentOperationsSubsystem::HandleProfileRefreshed()
{
    OnOperationsChanged.Broadcast();
    if (bRefreshPending && !Selected.IsEmpty() && CanRequest())
    {
        bRefreshPending = false;
        Fetch(Selected);
    }
}
void UDominonlineTournamentOperationsSubsystem::Fetch(const FString &Id)
{
    if (!CanRequest() || !DominonlineRewardProtocol::ValidId(Id))
        return;
    Selected = Id;
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("tournament_id"), Id);
    Send(EDominonlineAccountRequest::TournamentOperations, DominonlineTournamentProtocol::Write(O),
         [this, Id](const auto &R) {
             FDomTournamentOperations D;
             if (!R.bConnected || R.Status < 200 || R.Status >= 300)
             {
                 Changed(DominonlineTournamentProtocol::SafeError(R.Status, R.Json));
                 return;
             }
             if (!DominonlineTournamentOperationsProtocol::Parse(R.Json, Id, Owner, D))
             {
                 Changed(TEXT("Komanda və hazırlıq məlumatları təsdiqlənmədi."));
                 return;
             }
             Snapshot = MoveTemp(D);
             Changed();
             if (bRefreshTournament && Account->IsReady())
             {
                 auto *T = GetGameInstance()->GetSubsystem<UDominonlineTournamentSubsystem>();
                 if (T && !T->IsBusy())
                 {
                     bRefreshTournament = false;
                     T->FetchDetails(Id);
                 }
             }
         });
}
void UDominonlineTournamentOperationsSubsystem::FetchNotifications(int32 Offset)
{
    if (!CanRequest())
        return;
    auto O = MakeShared<FJsonObject>();
    O->SetNumberField(TEXT("page_offset"), FMath::Max(0, Offset));
    Send(EDominonlineAccountRequest::TournamentNotifications, DominonlineTournamentProtocol::Write(O),
         [this, Offset](const auto &R) {
             TArray<FDomTournamentNotification> Rows;
             int32 N = 0;
             bool More = false;
             if (!R.bConnected || R.Status < 200 || R.Status >= 300)
             {
                 Changed(DominonlineTournamentProtocol::SafeError(R.Status, R.Json));
                 return;
             }
             if (!DominonlineTournamentOperationsProtocol::Notifications(R.Json, Owner, Rows, N, More))
             {
                 Changed(TEXT("Bildirişlər təsdiqlənmədi."));
                 return;
             }
             Notices = MoveTemp(Rows);
             Unread = N;
             bMore = More;
             NoticeOffset = Offset;
             Changed();
         });
}
void UDominonlineTournamentOperationsSubsystem::MarkRead(const FString &Id)
{
    if (!CanRequest() || !DominonlineRewardProtocol::ValidId(Id))
        return;
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("notification_id"), Id);
    Send(EDominonlineAccountRequest::TournamentNotificationRead, DominonlineTournamentProtocol::Write(O),
         [this](const auto &R) {
             if (!R.bConnected || R.Status < 200 || R.Status >= 300)
             {
                 Changed(DominonlineTournamentProtocol::SafeError(R.Status, R.Json));
                 return;
             }
             FetchNotifications(NoticeOffset);
         });
}
void UDominonlineTournamentOperationsSubsystem::Search(const FString &Id, const FString &Q)
{
    if (!CanRequest() || !DominonlineRewardProtocol::ValidId(Id) || Q.Len() < 3 || Q.Len() > 32)
        return;
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("tournament_id"), Id);
    O->SetStringField(TEXT("query"), Q);
    Send(EDominonlineAccountRequest::TournamentTeamSearch, DominonlineTournamentProtocol::Write(O),
         [this](const auto &R) {
             auto J = DominonlineTournamentProtocol::Object(R.Json);
             const TArray<TSharedPtr<FJsonValue>> *A = nullptr;
             if (!R.bConnected || R.Status < 200 || R.Status >= 300 || !J || !J->TryGetArrayField(TEXT("players"), A) ||
                 A->Num() > 20)
             {
                 Changed(TEXT("Oyunçu axtarışı alınmadı."));
                 return;
             }
             TArray<FDomTournamentMember> Rows;
             for (const auto &V : *A)
             {
                 auto P = V->AsObject();
                 FDomTournamentMember M;
                 if (!P || !P->TryGetStringField(TEXT("user_id"), M.UserId) ||
                     !DominonlineRewardProtocol::ValidId(M.UserId) ||
                     !P->TryGetStringField(TEXT("username"), M.Username) || M.Username.Len() > 32 ||
                     !P->TryGetStringField(TEXT("display_name"), M.DisplayName) || M.DisplayName.Len() > 80)
                 {
                     Changed(TEXT("Oyunçu məlumatları təsdiqlənmədi."));
                     return;
                 }
                 Rows.Add(M);
             }
             SearchRows = MoveTemp(Rows);
             Changed();
         });
}
void UDominonlineTournamentOperationsSubsystem::Mutate(EDominonlineAccountRequest K, const TSharedRef<FJsonObject> &O)
{
    if (!CanRequest() || HasPending() || bBlocked || K < EDominonlineAccountRequest::TournamentTeamCreate ||
        K > EDominonlineAccountRequest::TournamentOperationsAdmin ||
        (K == EDominonlineAccountRequest::TournamentOperationsAdmin && !CanAdmin()))
        return;
    const FString Req = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
    if (K == EDominonlineAccountRequest::TournamentOperationsAdmin)
    {
        const TSharedPtr<FJsonObject> *Payload = nullptr;
        if (!O->TryGetObjectField(TEXT("payload"), Payload))
            return;
        (*Payload)->SetStringField(TEXT("request_id"), Req);
    }
    else if (K != EDominonlineAccountRequest::TournamentTeamRespond)
        O->SetStringField(TEXT("request_id"), Req);
    PendingKind = K;
    PendingBody = DominonlineTournamentProtocol::Write(O);
    if (!SaveIntent())
    {
        PendingBody.Empty();
        Changed(TEXT("Sorğu saxlanmadı; əməliyyat aparılmadı."));
        return;
    }
    RetryPending();
}
void UDominonlineTournamentOperationsSubsystem::RetryPending()
{
    if (!CanRequest() || bBlocked || PendingBody.IsEmpty() ||
        (PendingKind == EDominonlineAccountRequest::TournamentOperationsAdmin && !CanAdmin()))
        return;
    Send(PendingKind, PendingBody, [this](const auto &R) {
        if (!R.bConnected || R.Status >= 500 || R.Status == 429)
        {
            Changed(TEXT("Cavab gözlənilir. Eyni sorğunu təhlükəsiz təkrar edin."));
            return;
        }
        if (R.Status < 200 || R.Status >= 300)
        {
            PendingBody.Empty();
            IFileManager::Get().Delete(*IntentPath(), false, true, true);
            Changed(DominonlineTournamentProtocol::SafeError(R.Status, R.Json));
            return;
        }
        auto J = DominonlineTournamentProtocol::Object(R.Json);
        if (!DomTournamentOperationResponse::Valid(PendingKind, PendingBody, J))
        {
            Changed(TEXT("Cavab təsdiqlənmədi; eyni sorğunu təkrar edin."));
            return;
        }
        const auto K = PendingKind;
        PendingBody.Empty();
        if (!IFileManager::Get().Delete(*IntentPath(), false, true, true))
        {
            bBlocked = true;
            Changed(TEXT("Sorğu təsdiqləndi; yerli qeydi yenidən yoxlamaq lazımdır."));
            return;
        }
        Changed();
        bRefreshTournament = true;
        bRefreshPending = !Selected.IsEmpty();
        if (K == EDominonlineAccountRequest::TournamentTeamRegister)
        {
            Account->RefreshOwnProfileSilently();
        }
        else if (bRefreshPending && CanRequest())
        {
            bRefreshPending = false;
            Fetch(Selected);
        }
    });
}
#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineTournamentOperationsSubsystem::InstallAccountForTest(UDominonlineAccountSubsystem *A)
{
    Cancel();
    if (Account)
    {
        Account->OnAuthStateChanged.RemoveDynamic(this, &UDominonlineTournamentOperationsSubsystem::HandleAccount);
        Account->OnProfileRefreshed.RemoveDynamic(this,
                                                  &UDominonlineTournamentOperationsSubsystem::HandleProfileRefreshed);
    }
    Account = A;
    Snapshot = {};
    Notices.Empty();
    SearchRows.Empty();
    Owner.Empty();
    PendingBody.Empty();
    if (Account)
    {
        Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominonlineTournamentOperationsSubsystem::HandleAccount);
        Account->OnProfileRefreshed.AddUniqueDynamic(
            this, &UDominonlineTournamentOperationsSubsystem::HandleProfileRefreshed);
        HandleAccount(Account->GetAuthState());
    }
}
#endif
