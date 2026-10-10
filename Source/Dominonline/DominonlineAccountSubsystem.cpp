#include "DominonlineAccountSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "Engine/GameInstance.h"

void UDominonlineAccountSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if(IsRunningDedicatedServer())return;
    const auto* Settings = &UDominonlineAccountSettings::Get();
    bConfigured = Settings->IsValid(); MinimumPasswordLength = Settings->MinimumPasswordLength;
    Transport = DominonlineAccountServices::Http(*Settings); Store = DominonlineAccountServices::ProtectedStore();
    RestoreTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
    { RestoreSavedSession(); return false; }));
}
void UDominonlineAccountSubsystem::Deinitialize()
{
    FTSTicker::GetCoreTicker().RemoveTicker(RestoreTicker); CancelRequest(); Session.Clear(); ClearBackendPresentation();
    Transport.Reset(); Store.Reset(); OnAuthStateChanged.Clear(); Super::Deinitialize();
}
void UDominonlineAccountSubsystem::Tick(float)
{
    if (IsReady() && !IsBusy() && Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp())) RefreshSession();
}
bool UDominonlineAccountSubsystem::IsTickable() const { return !IsTemplate() && IsReady(); }
TStatId UDominonlineAccountSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UDominonlineAccountSubsystem, STATGROUP_Tickables); }
UWorld* UDominonlineAccountSubsystem::GetTickableGameObjectWorld() const { return GetWorld(); }
bool UDominonlineAccountSubsystem::IsBusy() const
{
    return bChangingPassword || State == EDominonlineAuthState::Registering || State == EDominonlineAuthState::LoggingIn
        || State == EDominonlineAuthState::Authenticated || State == EDominonlineAuthState::LoadingProfile
        || State == EDominonlineAuthState::RefreshingSession;
}
void UDominonlineAccountSubsystem::SetState(EDominonlineAuthState NewState, const FString& Message)
{
    State = NewState; UserMessage = Message; OnAuthStateChanged.Broadcast(State);
}
void UDominonlineAccountSubsystem::CancelRequest()
{
    ++Generation;
    if (ActiveRequest.IsValid()) { ActiveRequest->OnProcessRequestComplete().Unbind(); ActiveRequest->CancelRequest(); ActiveRequest->SetContent(TArray<uint8>()); ActiveRequest.Reset(); }
}
bool UDominonlineAccountSubsystem::ClearLocalSession()
{
    CancelRequest(); Session.Clear(); ClearBackendPresentation(); bChangingPassword = false; bSessionPersisted = false; RefreshAttempts = 0;
    return !Store.IsValid() || Store->Clear();
}
bool UDominonlineAccountSubsystem::CheckConfiguration()
{
    if (bConfigured && Transport.IsValid() && Store.IsValid()) return true;
    SetState(EDominonlineAuthState::AuthError, TEXT("Hesab xidməti hazır deyil. Daha sonra yenidən cəhd edin.")); return false;
}
void UDominonlineAccountSubsystem::Send(EDominonlineAccountRequest Kind, const FString& Body, FDominonlineHttpCompletion Completion)
{
    const uint64 RequestGeneration = Generation;
    const TWeakObjectPtr<UDominonlineAccountSubsystem> Weak(this);
    ActiveRequest = Transport->Send(Kind, Body, Session.AccessToken, Session.UserId,
        [Weak, RequestGeneration, Completion = MoveTemp(Completion)](const FDominonlineHttpResult& Result)
    {
        if (!Weak.IsValid() || Weak->Generation != RequestGeneration) return;
        Weak->ActiveRequest.Reset(); Completion(Result);
    });
}
void UDominonlineAccountSubsystem::Register(const FString& Username, const FString& DisplayName,
    const FString& Email, const FString& Password, const FString& Confirmation)
{
    if (IsBusy() || !CheckConfiguration()) return;
    FString Error;
    if (!DominonlineAccountProtocol::ValidateRegistration(Username, DisplayName, Email, Password, Confirmation, MinimumPasswordLength, Error))
    { SetState(EDominonlineAuthState::AuthError, Error); return; }
    if (!ClearLocalSession()) { SetState(EDominonlineAuthState::AuthError,TEXT("Cihazda saxlanmış sessiya silinmədi. Yenidən cəhd edin.")); return; }
    SetState(EDominonlineAuthState::Registering);
    AuthRequest(EDominonlineAccountRequest::Signup, DominonlineAccountProtocol::SignupBody(Username, DisplayName, Email, Password));
}
void UDominonlineAccountSubsystem::Login(const FString& Email, const FString& Password)
{
    if (IsBusy() || !CheckConfiguration()) return;
    if (!DominonlineAccountProtocol::ValidEmail(Email) || Password.IsEmpty() || Password.Len() > 1024)
    { SetState(EDominonlineAuthState::AuthError, TEXT("E-poçt və parolu daxil edin.")); return; }
    if (!ClearLocalSession()) { SetState(EDominonlineAuthState::AuthError,TEXT("Cihazda saxlanmış sessiya silinmədi. Yenidən cəhd edin.")); return; }
    SetState(EDominonlineAuthState::LoggingIn);
    AuthRequest(EDominonlineAccountRequest::Login, DominonlineAccountProtocol::LoginBody(Email, Password));
}
void UDominonlineAccountSubsystem::AuthRequest(EDominonlineAccountRequest Kind, const FString& Body)
{
    Send(Kind, Body, [this, Kind](const FDominonlineHttpResult& Result)
    {
        if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300)
        { SetState(EDominonlineAuthState::AuthError, DominonlineAccountProtocol::SafeError(Result.Status, Result.Json, Kind == EDominonlineAccountRequest::Signup)); return; }
        FDominonlineSession NewSession; bool bConfirmation = false;
        if (!DominonlineAccountProtocol::ParseSession(Result.Json, FDateTime::UtcNow().ToUnixTimestamp(), NewSession, Kind == EDominonlineAccountRequest::Signup, bConfirmation))
        { ClearLocalSession(); SetState(EDominonlineAuthState::AuthError, TEXT("Hesab cavabı oxunmadı. Yenidən cəhd edin.")); return; }
        if (bConfirmation)
        { SetState(EDominonlineAuthState::AwaitingEmailConfirmation, TEXT("Qeydiyyat qəbul edilibsə, e-poçtunuza təsdiq məktubu göndəriləcək. Təsdiqdən sonra daxil olun.")); return; }
        AcceptSession(MoveTemp(NewSession)); RefreshAttempts = 0; BeginProfileFetch();
    });
}
void UDominonlineAccountSubsystem::AcceptSession(FDominonlineSession&& NewSession)
{
    Session.Clear(); ClearBackendPresentation(); Session = MoveTemp(NewSession);
    bSessionPersisted = Store->Save(Session.RefreshToken);
    if (!bSessionPersisted) Store->Clear();
    SetState(EDominonlineAuthState::Authenticated);
}
void UDominonlineAccountSubsystem::RestoreSavedSession()
{
    if (IsBusy() || HasSession() || !CheckConfiguration()) return;
    FString RefreshToken;
    if (!Store->Load(RefreshToken)) { Store->Clear(); SetState(EDominonlineAuthState::Unauthenticated); return; }
    CancelRequest(); Session.Clear(); Session.RefreshToken = MoveTemp(RefreshToken);
    RefreshAttempts = 0; BeginRefresh(); // Never trust a persisted user ID or access token.
}
void UDominonlineAccountSubsystem::RefreshSession()
{
    if (IsBusy() || !CheckConfiguration()) return;
    RefreshAttempts = 0; BeginRefresh();
}
void UDominonlineAccountSubsystem::BeginRefresh()
{
    if (Session.RefreshToken.IsEmpty() || RefreshAttempts >= 1)
    { ClearLocalSession(); SetState(EDominonlineAuthState::AuthError, TEXT("Sessiya başa çatıb. Yenidən daxil olun.")); return; }
    ++RefreshAttempts; ClearBackendPresentation(); SetState(EDominonlineAuthState::RefreshingSession);
    Send(EDominonlineAccountRequest::Refresh, DominonlineAccountProtocol::RefreshBody(Session.RefreshToken), [this](const FDominonlineHttpResult& Result)
    {
        if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300)
        {
            if (Result.Status == 400 || Result.Status == 401 || Result.Status == 403) ClearLocalSession();
            SetState(EDominonlineAuthState::AuthError, DominonlineAccountProtocol::SafeError(Result.Status, Result.Json)); return;
        }
        FDominonlineSession NewSession; bool bConfirmation = false;
        if (!DominonlineAccountProtocol::ParseSession(Result.Json, FDateTime::UtcNow().ToUnixTimestamp(), NewSession, false, bConfirmation)
            || (!Session.UserId.IsEmpty() && !Session.UserId.Equals(NewSession.UserId, ESearchCase::IgnoreCase)))
        { ClearLocalSession(); SetState(EDominonlineAuthState::AuthError, TEXT("Sessiya təsdiqlənmədi. Yenidən daxil olun.")); return; }
        AcceptSession(MoveTemp(NewSession)); BeginProfileFetch();
    });
}
void UDominonlineAccountSubsystem::FetchOwnProfile()
{
    if (IsBusy() || !CheckConfiguration()) return;
    RefreshAttempts = 0; BeginProfileFetch();
}
void UDominonlineAccountSubsystem::BeginProfileFetch()
{
    if (!HasSession()) { SetState(EDominonlineAuthState::Unauthenticated); return; }
    if (Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp())) { BeginRefresh(); return; }
    ClearBackendPresentation(); SetState(EDominonlineAuthState::LoadingProfile);
    Send(EDominonlineAccountRequest::Profile, FString(), [this](const FDominonlineHttpResult& Result)
    {
        if (HandleReadFailure(Result)) return;
        if (!DominonlineAccountProtocol::ParseProfile(Result.Json, Session.UserId, Profile))
        { bHasProfile = false; SetState(EDominonlineAuthState::AuthError, TEXT("Profil yüklənmədi. Yenidən cəhd edin və ya hesabdan çıxın.")); return; }
        bHasProfile = true; BeginRoleFetch();
    });
}
void UDominonlineAccountSubsystem::ClearBackendPresentation()
{
    Profile = {}; Progression = {}; bHasProfile = false; bHasProgression = false;
    bRoleVerified = false; AccountRole = EDominonlineAccountRole::Player;
}
bool UDominonlineAccountSubsystem::HandleReadFailure(const FDominonlineHttpResult& Result)
{
    if (Result.Status == 401)
    {
        if (RefreshAttempts < 1) BeginRefresh();
        else { ClearLocalSession(); SetState(EDominonlineAuthState::AuthError,TEXT("Sessiya başa çatıb. Yenidən daxil olun.")); }
        return true;
    }
    if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300)
    {
        ClearBackendPresentation();
        SetState(EDominonlineAuthState::AuthError,DominonlineAccountProtocol::SafeError(Result.Status,Result.Json)); return true;
    }
    return false;
}
void UDominonlineAccountSubsystem::BeginRoleFetch()
{
    Send(EDominonlineAccountRequest::Role,TEXT("{}"),[this](const FDominonlineHttpResult& Result)
    {
        if (HandleReadFailure(Result)) return;
        if (!DominonlineAccountProtocol::ParseRole(Result.Json,AccountRole))
        {
            ClearBackendPresentation(); SetState(EDominonlineAuthState::AuthError,TEXT("Hesab rolu təsdiqlənmədi. Yenidən cəhd edin.")); return;
        }
        bRoleVerified = true; BeginProgressionFetch();
    });
}
void UDominonlineAccountSubsystem::BeginProgressionFetch()
{
    Send(EDominonlineAccountRequest::Progression,TEXT("{}"),[this](const FDominonlineHttpResult& Result)
    {
        if (HandleReadFailure(Result)) return;
        if (!DominonlineAccountProtocol::ParseProgression(Result.Json,Profile,Progression))
        {
            ClearBackendPresentation(); SetState(EDominonlineAuthState::AuthError,TEXT("Səviyyə məlumatı yüklənmədi. Yenidən cəhd edin.")); return;
        }
        bHasProgression = true; SetState(EDominonlineAuthState::Ready);
    });
}
void UDominonlineAccountSubsystem::ChangePassword(const FString& NewPassword, const FString& Confirmation)
{
    if (IsBusy()) return;
    if (!IsReady())
    { SetState(EDominonlineAuthState::AuthError,TEXT("Parolu dəyişmək üçün hesabınıza daxil olun.")); return; }
    FString Error;
    if (!DominonlineAccountProtocol::ValidatePasswordChange(NewPassword,Confirmation,MinimumPasswordLength,Error))
    { SetState(EDominonlineAuthState::Ready,Error); return; }
    if (Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp()))
    { RefreshAttempts = 0; BeginRefresh(); return; } // Do not retain a password while refreshing.
    bChangingPassword = true; SetState(EDominonlineAuthState::Ready,TEXT("Parol yenilənir…"));
    Send(EDominonlineAccountRequest::ChangePassword,DominonlineAccountProtocol::PasswordBody(NewPassword),[this](const FDominonlineHttpResult& Result)
    {
        bChangingPassword = false;
        if (Result.Status == 401 || Result.Status == 403)
        { ClearLocalSession(); SetState(EDominonlineAuthState::AuthError,DominonlineAccountProtocol::SafeError(Result.Status,Result.Json)); return; }
        if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300)
        { SetState(EDominonlineAuthState::Ready,DominonlineAccountProtocol::SafeError(Result.Status,Result.Json)); return; }
        if (!DominonlineAccountProtocol::ParsePasswordUpdate(Result.Json,Session.UserId))
        { ClearLocalSession(); SetState(EDominonlineAuthState::AuthError,TEXT("Hesab cavabı təsdiqlənmədi. Yenidən daxil olun.")); return; }
        SetState(EDominonlineAuthState::Ready,TEXT("Parol yeniləndi."));
    });
}
void UDominonlineAccountSubsystem::RetryConnection()
{
    if (HasSession()) FetchOwnProfile(); else RestoreSavedSession();
}
void UDominonlineAccountSubsystem::Logout()
{
    const FString Access = Session.AccessToken;
    const bool bCleared = ClearLocalSession();
    SetState(EDominonlineAuthState::Unauthenticated,bCleared ? FString() : TEXT("Hesabdan çıxıldı, lakin cihazda saxlanmış sessiya silinmədi. Yenidən hesabdan çıxın."));
    if (bConfigured && Transport.IsValid() && !Access.IsEmpty())
        Transport->Send(EDominonlineAccountRequest::Logout, FString(), Access, FString(), [](const FDominonlineHttpResult&) {});
}
#if WITH_DEV_AUTOMATION_TESTS
// Test-service injection continues to exercise the same production bridge.
void UDominonlineAccountSubsystem::InstallTestServices(TSharedRef<IDominonlineAccountTransport> InTransport, TSharedRef<IDominonlineSessionStore> InStore)
{
    FTSTicker::GetCoreTicker().RemoveTicker(RestoreTicker);
    CancelRequest(); Session.Clear(); ClearBackendPresentation(); bChangingPassword = false; bSessionPersisted = false;
    Transport = InTransport; Store = InStore; bConfigured = true; MinimumPasswordLength = 8; RefreshAttempts = 0;
    SetState(EDominonlineAuthState::Unauthenticated);
}
#endif

TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> UDominonlineAccountSubsystem::SendRewardRequest(
    EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion)
{
    if (!IsReady() || IsBusy() || !Transport.IsValid() || Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp())
        || (Kind!=EDominonlineAccountRequest::RewardLookup && Kind!=EDominonlineAccountRequest::RewardClaim))
    { Completion({false,0,FString()}); return nullptr; }
    const uint64 RequestGeneration=Generation;
    const TWeakObjectPtr<UDominonlineAccountSubsystem> Weak(this);
    return Transport->Send(Kind,Body,Session.AccessToken,Session.UserId,
        [Weak,RequestGeneration,Completion=MoveTemp(Completion)](const FDominonlineHttpResult& Result)
    { if (Weak.IsValid() && Weak->Generation==RequestGeneration) Completion(Result); });
}

TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> UDominonlineAccountSubsystem::SendInventoryRequest(
    EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion)
{
    const bool bAllowed=Kind==EDominonlineAccountRequest::CosmeticsSnapshot || Kind==EDominonlineAccountRequest::CosmeticsPurchase
        || Kind==EDominonlineAccountRequest::CosmeticsEquip || Kind==EDominonlineAccountRequest::CosmeticsUnequip;
    if (!bAllowed || !IsReady() || IsBusy() || !Transport.IsValid() || Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp()))
    { Completion({false,0,FString()}); return nullptr; }
    const uint64 Stamp=Generation; const TWeakObjectPtr<UDominonlineAccountSubsystem> Weak(this);
    return Transport->Send(Kind,Body,Session.AccessToken,Session.UserId,
        [Weak,Stamp,Completion=MoveTemp(Completion)](const FDominonlineHttpResult& Result)
        { if(Weak.IsValid() && Weak->Generation==Stamp) Completion(Result); });
}

TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> UDominonlineAccountSubsystem::SendTournamentRequest(
    EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion)
{
    const bool Allowed=Kind>=EDominonlineAccountRequest::TournamentList&&Kind<=EDominonlineAccountRequest::MatchJoin;
    const bool Admin=Kind==EDominonlineAccountRequest::TournamentAdmin||Kind==EDominonlineAccountRequest::TournamentFinalize||Kind==EDominonlineAccountRequest::TournamentGenerate||Kind==EDominonlineAccountRequest::TournamentRewardRetry||Kind==EDominonlineAccountRequest::TournamentDispute||Kind==EDominonlineAccountRequest::TournamentOperationsAdmin;
    if(!Allowed||!IsReady()||IsBusy()||(Admin&&!CanOpenAdminPanel())||!Transport.IsValid()||Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp()))
    {Completion({false,0,FString()});return nullptr;}
    const uint64 Stamp=Generation;const TWeakObjectPtr<UDominonlineAccountSubsystem> Weak(this);
    return Transport->Send(Kind,Body,Session.AccessToken,Session.UserId,[Weak,Stamp,Completion=MoveTemp(Completion)](const FDominonlineHttpResult& R){if(Weak.IsValid()&&Weak->Generation==Stamp)Completion(R);});
}
TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> UDominonlineAccountSubsystem::SendGiftRequest(
    EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion)
{
    const bool Allowed=Kind==EDominonlineAccountRequest::GiftLookup||Kind==EDominonlineAccountRequest::GiftSend
        ||Kind==EDominonlineAccountRequest::GiftHistory||Kind==EDominonlineAccountRequest::GiftRead;
    if(!Allowed||!IsReady()||IsBusy()||!Transport.IsValid()||Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp()))
    {Completion({false,0,FString()});return nullptr;}
    const uint64 Stamp=Generation;const TWeakObjectPtr<UDominonlineAccountSubsystem> Weak(this);
    return Transport->Send(Kind,Body,Session.AccessToken,Session.UserId,
        [Weak,Stamp,Completion=MoveTemp(Completion)](const FDominonlineHttpResult& R){if(Weak.IsValid()&&Weak->Generation==Stamp)Completion(R);});
}
