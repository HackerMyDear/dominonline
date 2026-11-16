#include "DominonlineAccountSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformTime.h"
#include "Misc/CoreDelegates.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    void EraseOAuthSecret(FString& Value)
    {
        if (!Value.IsEmpty()) FMemory::Memzero(Value.GetCharArray().GetData(), Value.GetCharArray().Num() * sizeof(TCHAR));
        Value.Empty();
    }
}

void UDominonlineAccountSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if(IsRunningDedicatedServer())return;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    // Explicit local QA launches must not restore the owner's real credentials
    // before their isolated fixtures have installed in-memory services.
    if (FParse::Param(FCommandLine::Get(), TEXT("Game002BVisual")) ||
        FParse::Param(FCommandLine::Get(), TEXT("DominoNetworkFixture")) ||
        FParse::Param(FCommandLine::Get(), TEXT("DominoDragPIE")) ||
        FParse::Param(FCommandLine::Get(), TEXT("DominoMaster6Worker")) ||
        FParse::Param(FCommandLine::Get(), TEXT("DominoMaster8Worker")))
    { bConfigured = false; return; }
#endif
    const auto* Settings = &UDominonlineAccountSettings::Get();
    bConfigured = Settings->IsValid(); MinimumPasswordLength = Settings->MinimumPasswordLength;
    SupabaseUrl = Settings->SupabaseUrl; GoogleRedirectBase = Settings->GoogleOAuthRedirect;
    Transport = DominonlineAccountServices::Http(*Settings); Store = DominonlineAccountServices::ProtectedStore();
    OAuthStore = DominonlineAccountServices::ProtectedOAuthStore(); OAuthBrowser = DominonlineAccountServices::SystemBrowser(*Settings);
#if UE_BUILD_DEVELOPMENT
    UE_LOG(LogTemp, Display,
        TEXT("DominonlineAccount: provider_initialized configured=%d transport=%d session_store=%d oauth_store=%d browser=%d"),
        bConfigured, Transport.IsValid(), Store.IsValid(), OAuthStore.IsValid(), OAuthBrowser.IsValid());
#endif
    ProtocolActivationHandle = FCoreDelegates::OnActivatedByProtocol.AddUObject(this,&UDominonlineAccountSubsystem::HandleActivatedByProtocol);
    ForegroundHandle = FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddUObject(this,&UDominonlineAccountSubsystem::HandleApplicationForegrounded);
    RestoreTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
    { RestoreSavedSession(); return false; }));
}
void UDominonlineAccountSubsystem::Deinitialize()
{
    FTSTicker::GetCoreTicker().RemoveTicker(RestoreTicker); FTSTicker::GetCoreTicker().RemoveTicker(GoogleReturnTicker);
    FCoreDelegates::OnActivatedByProtocol.Remove(ProtocolActivationHandle);
    FCoreDelegates::ApplicationHasEnteredForegroundDelegate.Remove(ForegroundHandle);
    CancelRequest(); Session.Clear(); ClearBackendPresentation(); ClearPendingGoogleFlow(false);
    Transport.Reset(); Store.Reset(); OAuthStore.Reset(); OAuthBrowser.Reset(); OnAuthStateChanged.Clear(); Super::Deinitialize();
}
void UDominonlineAccountSubsystem::Tick(float)
{
    if (bRefreshRetryPending && !IsBusy())
    {
        if (Session.RefreshToken.IsEmpty()) { ClearTransientRefreshRetry(); return; }
        if (FPlatformTime::Seconds() >= NextRefreshRetryTime)
        {
            bRefreshRetryPending = false;
            NextRefreshRetryTime = 0.;
            RefreshAttempts = 0;
            BeginRefresh();
        }
        return;
    }
    if (IsReady() && !IsBusy() && Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp())) RefreshSession();
}
bool UDominonlineAccountSubsystem::IsTickable() const { return !IsTemplate() && (IsReady() || bRefreshRetryPending); }
TStatId UDominonlineAccountSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UDominonlineAccountSubsystem, STATGROUP_Tickables); }
UWorld* UDominonlineAccountSubsystem::GetTickableGameObjectWorld() const { return GetWorld(); }
bool UDominonlineAccountSubsystem::IsBusy() const
{
    return bChangingPassword || bDeletingAccount || State == EDominonlineAuthState::Registering || State == EDominonlineAuthState::LoggingIn
        || State == EDominonlineAuthState::Authenticated || State == EDominonlineAuthState::LoadingProfile
        || State == EDominonlineAuthState::RefreshingSession || State == EDominonlineAuthState::VerifyingEmail
        || State == EDominonlineAuthState::ResendingEmail || State == EDominonlineAuthState::StartingGoogleSignIn
        || State == EDominonlineAuthState::ExchangingGoogleCode || State == EDominonlineAuthState::SigningInAsGuest;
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
    CancelRequest(); Session.Clear(); ClearBackendPresentation(); bChangingPassword = false; bDeletingAccount = false; bSessionPersisted = false; RefreshAttempts = 0; ClearTransientRefreshRetry();
    PendingConfirmationEmail.Empty(); NextSignupResendTime = 0.;
    bSignupVerifiedThisSession = false; bGoogleAuthenticatedThisSession = false;
    return !Store.IsValid() || Store->Clear();
}
bool UDominonlineAccountSubsystem::CheckConfiguration()
{
    if (bConfigured && Transport.IsValid() && Store.IsValid()) return true;
#if UE_BUILD_DEVELOPMENT
    UE_LOG(LogTemp, Warning,
        TEXT("DominonlineAccount: provider_unavailable configured=%d transport=%d session_store=%d"),
        bConfigured, Transport.IsValid(), Store.IsValid());
#endif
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
    ClearPendingGoogleFlow();
    if (!ClearLocalSession()) { SetState(EDominonlineAuthState::AuthError,TEXT("Cihazda saxlanmış sessiya silinmədi. Yenidən cəhd edin.")); return; }
    PendingConfirmationEmail = Email;
    SetState(EDominonlineAuthState::Registering);
    AuthRequest(EDominonlineAccountRequest::Signup, DominonlineAccountProtocol::SignupBody(Username, DisplayName, Email, Password));
}
void UDominonlineAccountSubsystem::Login(const FString& Email, const FString& Password)
{
    if (IsBusy() || !CheckConfiguration()) return;
    if (!DominonlineAccountProtocol::ValidEmail(Email) || Password.IsEmpty() || Password.Len() > 1024)
    { SetState(EDominonlineAuthState::AuthError, TEXT("E-poçt və parolu daxil edin.")); return; }
    ClearPendingGoogleFlow();
    if (!ClearLocalSession()) { SetState(EDominonlineAuthState::AuthError,TEXT("Cihazda saxlanmış sessiya silinmədi. Yenidən cəhd edin.")); return; }
    PendingConfirmationEmail = Email;
    SetState(EDominonlineAuthState::LoggingIn);
    AuthRequest(EDominonlineAccountRequest::Login, DominonlineAccountProtocol::LoginBody(Email, Password));
}
void UDominonlineAccountSubsystem::SignInAsGuest()
{
    if (IsOfflineGuest()) return;
#if UE_BUILD_DEVELOPMENT
    UE_LOG(LogTemp, Display, TEXT("DominonlineGuest: offline entry requested"));
#endif
    ClearPendingGoogleFlow();
    if (!ClearLocalSession())
    {
#if UE_BUILD_DEVELOPMENT
        UE_LOG(LogTemp, Warning, TEXT("DominonlineGuest: offline entry rejected; protected session cleanup failed"));
#endif
        SetState(EDominonlineAuthState::AuthError,TEXT("Qonaq rejimi açıla bilmədi. Cihazdakı sessiya silinmədi. Yenidən cəhd edin."));
        return;
    }
    // A pending startup restore must not replace the guest state after the menu opens.
    FTSTicker::GetCoreTicker().RemoveTicker(RestoreTicker); RestoreTicker.Reset();
#if UE_BUILD_DEVELOPMENT
    UE_LOG(LogTemp, Display, TEXT("DominonlineGuest: offline entry ready; no account session"));
#endif
    SetState(EDominonlineAuthState::OfflineGuest,TEXT("Qonaq rejimi: yalnız kompüterlə offline oyun."));
}

void UDominonlineAccountSubsystem::ExitOfflineGuest()
{
    if (!IsOfflineGuest()) return;
#if UE_BUILD_DEVELOPMENT
    UE_LOG(LogTemp, Display, TEXT("DominonlineGuest: returning to account sign-in"));
#endif
    SetState(EDominonlineAuthState::Unauthenticated);
}

bool UDominonlineAccountSubsystem::SavePendingGoogleFlow()
{
    if (!OAuthStore.IsValid()) return false;
    auto Root = MakeShared<FJsonObject>();
    Root->SetStringField(TEXT("state"), GoogleOAuthState);
    Root->SetStringField(TEXT("verifier"), GoogleCodeVerifier);
    Root->SetStringField(TEXT("expires_at"), LexToString(GoogleOAuthExpiresAt));
    FString Record;
    FJsonSerializer::Serialize(Root, TJsonWriterFactory<>::Create(&Record));
    return OAuthStore->Save(Record);
}

bool UDominonlineAccountSubsystem::LoadPendingGoogleFlow()
{
    if (!OAuthStore.IsValid()) return false;
    FString Record;
    if (!OAuthStore->Load(Record) || Record.Len() > 8192) return false;
    TSharedPtr<FJsonObject> Root;
    FString StateValue, VerifierValue, ExpiryText;
    const bool bParsed = FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Record), Root)
        && Root.IsValid() && Root->TryGetStringField(TEXT("state"), StateValue)
        && Root->TryGetStringField(TEXT("verifier"), VerifierValue)
        && Root->TryGetStringField(TEXT("expires_at"), ExpiryText);
    EraseOAuthSecret(Record);
    int64 Expiry = 0;
    if (bParsed && !ExpiryText.IsEmpty() && ExpiryText.Len() <= 19)
    {
        for (TCHAR Digit : ExpiryText)
        {
            if (Digit < '0' || Digit > '9' || Expiry > (MAX_int64-(Digit-'0'))/10) { Expiry = 0; break; }
            Expiry = Expiry*10 + Digit-'0';
        }
    }
    if (!bParsed || DominonlineAccountProtocol::GoogleRedirectForState(GoogleRedirectBase,StateValue).IsEmpty()
        || DominonlineAccountProtocol::GoogleCodeExchangeBody(TEXT("12345678"),VerifierValue).IsEmpty()
        || Expiry <= FDateTime::UtcNow().ToUnixTimestamp())
    {
        EraseOAuthSecret(VerifierValue); OAuthStore->Clear(); return false;
    }
    GoogleOAuthState = MoveTemp(StateValue); GoogleCodeVerifier = MoveTemp(VerifierValue); GoogleOAuthExpiresAt = Expiry;
    return true;
}

void UDominonlineAccountSubsystem::ClearPendingGoogleFlow(bool bClearProtectedStore)
{
    FTSTicker::GetCoreTicker().RemoveTicker(GoogleReturnTicker); GoogleReturnTicker.Reset();
    if (bClearProtectedStore && OAuthStore.IsValid()) OAuthStore->Clear();
    GoogleOAuthState.Empty(); EraseOAuthSecret(GoogleCodeVerifier); GoogleOAuthExpiresAt = 0; bWaitingForGoogleReturn = false;
}

void UDominonlineAccountSubsystem::StartGoogleSignIn()
{
    if (IsBusy() || !CheckConfiguration()) return;
    if (!OAuthStore.IsValid() || !OAuthBrowser.IsValid() || GoogleRedirectBase.IsEmpty())
    { SetState(EDominonlineAuthState::AuthError,TEXT("Google giriş xidməti hazır deyil. Daha sonra yenidən cəhd edin.")); return; }
    ClearPendingGoogleFlow();
    if (!ClearLocalSession())
    { SetState(EDominonlineAuthState::AuthError,TEXT("Cihazda saxlanmış sessiya silinmədi. Yenidən cəhd edin.")); return; }
    FString Challenge;
    if (!DominonlineAccountProtocol::CreateGooglePkce(GoogleOAuthState,GoogleCodeVerifier,Challenge))
    { ClearPendingGoogleFlow(); SetState(EDominonlineAuthState::AuthError,TEXT("Təhlükəsiz Google giriş sorğusu yaradıla bilmədi.")); return; }
    GoogleOAuthExpiresAt = FDateTime::UtcNow().ToUnixTimestamp()+600;
    const FString Url = DominonlineAccountProtocol::GoogleAuthorizeUrl(SupabaseUrl,GoogleRedirectBase,GoogleOAuthState,Challenge);
    if (Url.IsEmpty() || !SavePendingGoogleFlow())
    { ClearPendingGoogleFlow(); SetState(EDominonlineAuthState::AuthError,TEXT("Google giriş sorğusu təhlükəsiz saxlanmadı.")); return; }
    SetState(EDominonlineAuthState::StartingGoogleSignIn,TEXT("Google hesabı açılır…"));
    bWaitingForGoogleReturn = true;
    if (!OAuthBrowser->Open(Url))
    { ClearPendingGoogleFlow(); SetState(EDominonlineAuthState::AuthError,TEXT("Google hesabını açmaq mümkün olmadı.")); }
}

void UDominonlineAccountSubsystem::CancelGoogleSignIn()
{
    if (State != EDominonlineAuthState::StartingGoogleSignIn) return;
    ClearPendingGoogleFlow(); SetState(EDominonlineAuthState::Unauthenticated,TEXT("Google ilə giriş ləğv edildi."));
}

void UDominonlineAccountSubsystem::HandleApplicationForegrounded()
{
    if (bRefreshRetryPending && !IsBusy() && HasSession()) NextRefreshRetryTime = 0.;
    if (!bWaitingForGoogleReturn || State != EDominonlineAuthState::StartingGoogleSignIn) return;
    FTSTicker::GetCoreTicker().RemoveTicker(GoogleReturnTicker);
    GoogleReturnTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,[this](float)
    {
        GoogleReturnTicker.Reset();
        if (bWaitingForGoogleReturn && State == EDominonlineAuthState::StartingGoogleSignIn) CancelGoogleSignIn();
        return false;
    }),1.25f);
}

void UDominonlineAccountSubsystem::HandleActivatedByProtocol(const FString& Uri, FPlatformUserId)
{
    // A late OAuth deep link must never replace an explicit local guest session.
    if (IsOfflineGuest()) return;
    if (!Uri.StartsWith(GoogleRedirectBase+TEXT("/"),ESearchCase::CaseSensitive)) return;
    if (State == EDominonlineAuthState::ExchangingGoogleCode) return;
    if (GoogleOAuthState.IsEmpty() && !LoadPendingGoogleFlow())
    { SetState(EDominonlineAuthState::AuthError,TEXT("Google giriş sorğusu tapılmadı. Yenidən cəhd edin.")); return; }
    FString AuthorizationCode; bool bCancelled = false, bProviderError = false;
    if (!DominonlineAccountProtocol::ParseGoogleCallback(Uri,GoogleRedirectBase,GoogleOAuthState,
        AuthorizationCode,bCancelled,bProviderError))
    { ClearPendingGoogleFlow(); SetState(EDominonlineAuthState::AuthError,TEXT("Google giriş cavabı təsdiqlənmədi.")); return; }
    if (bCancelled || bProviderError)
    {
        ClearPendingGoogleFlow();
        SetState(bCancelled ? EDominonlineAuthState::Unauthenticated : EDominonlineAuthState::AuthError,
            bCancelled ? TEXT("Google ilə giriş ləğv edildi.") : TEXT("Google hesabına qoşulmaq mümkün olmadı."));
        return;
    }
    FString Verifier = GoogleCodeVerifier;
    const FString Body = DominonlineAccountProtocol::GoogleCodeExchangeBody(AuthorizationCode,Verifier);
    ClearPendingGoogleFlow(); EraseOAuthSecret(Verifier);
    if (Body.IsEmpty()) { SetState(EDominonlineAuthState::AuthError,TEXT("Google giriş cavabı təsdiqlənmədi.")); return; }
    SetState(EDominonlineAuthState::ExchangingGoogleCode,TEXT("Google girişi tamamlanır…"));
    Send(EDominonlineAccountRequest::GoogleCodeExchange,Body,[this](const FDominonlineHttpResult& Result)
    {
        if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300)
        { ClearLocalSession(); SetState(EDominonlineAuthState::AuthError,DominonlineAccountProtocol::SafeGoogleExchangeError(Result.Status,Result.Json)); return; }
        FDominonlineSession NewSession; bool bConfirmation = false;
        if (!DominonlineAccountProtocol::ParseSession(Result.Json,FDateTime::UtcNow().ToUnixTimestamp(),NewSession,false,bConfirmation))
        { ClearLocalSession(); SetState(EDominonlineAuthState::AuthError,TEXT("Google sessiyası təsdiqlənmədi. Yenidən cəhd edin.")); return; }
        bGoogleAuthenticatedThisSession = true; AcceptSession(MoveTemp(NewSession)); RefreshAttempts = 0; BeginProfileFetch();
    });
}
void UDominonlineAccountSubsystem::AuthRequest(EDominonlineAccountRequest Kind, const FString& Body)
{
    Send(Kind, Body, [this, Kind](const FDominonlineHttpResult& Result)
    {
        if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300)
        {
            if (Kind == EDominonlineAccountRequest::Login && DominonlineAccountProtocol::RequiresEmailConfirmation(Result.Json))
            {
                SetState(EDominonlineAuthState::AwaitingEmailConfirmation,TEXT("E-poçtunuzu təsdiqləyin. Əvvəlki məktubun kodunu daxil edin və ya yeni kod istəyin.")); return;
            }
            PendingConfirmationEmail.Empty();
            SetState(EDominonlineAuthState::AuthError, DominonlineAccountProtocol::SafeError(Result.Status, Result.Json, Kind == EDominonlineAccountRequest::Signup)); return;
        }
        FDominonlineSession NewSession; bool bConfirmation = false;
        if (!DominonlineAccountProtocol::ParseSession(Result.Json, FDateTime::UtcNow().ToUnixTimestamp(), NewSession, Kind == EDominonlineAccountRequest::Signup, bConfirmation))
        { ClearLocalSession(); SetState(EDominonlineAuthState::AuthError, TEXT("Hesab cavabı oxunmadı. Yenidən cəhd edin.")); return; }
        if (bConfirmation)
        {
            NextSignupResendTime = FPlatformTime::Seconds()+60.;
            SetState(EDominonlineAuthState::AwaitingEmailConfirmation,TEXT("Qeydiyyat qəbul edilibsə, e-poçtunuza kod göndərilib. Məktubdakı altırəqəmli kodu daxil edin. Hesab artıq təsdiqlənibsə, geri qayıdıb daxil olun.")); return;
        }
        AcceptSession(MoveTemp(NewSession)); RefreshAttempts = 0; BeginProfileFetch();
    });
}
int32 UDominonlineAccountSubsystem::GetSignupResendSecondsRemaining() const
{
    return HasPendingEmailConfirmation() ? FMath::Max(0,FMath::CeilToInt(NextSignupResendTime-FPlatformTime::Seconds())) : 0;
}
void UDominonlineAccountSubsystem::VerifySignupCode(const FString& Code)
{
    if (IsBusy() || !HasPendingEmailConfirmation() || !CheckConfiguration()) return;
    const FString TrimmedCode = Code.TrimStartAndEnd();
    if (!DominonlineAccountProtocol::ValidSignupCode(TrimmedCode))
    { SetState(EDominonlineAuthState::AwaitingEmailConfirmation,TEXT("E-poçtdakı altırəqəmli kodu daxil edin.")); return; }
    SetState(EDominonlineAuthState::VerifyingEmail,TEXT("Kod yoxlanılır…"));
    Send(EDominonlineAccountRequest::VerifySignup,DominonlineAccountProtocol::VerifySignupBody(PendingConfirmationEmail,TrimmedCode),[this](const FDominonlineHttpResult& Result)
    {
        if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300)
        {
            if (Result.Status == 429) NextSignupResendTime = FPlatformTime::Seconds()+FMath::Max(60,Result.RetryAfterSeconds);
            SetState(EDominonlineAuthState::AwaitingEmailConfirmation,DominonlineAccountProtocol::SafeSignupCodeError(Result.bConnected ? Result.Status : 0,Result.Json)); return;
        }
        FDominonlineSession NewSession; bool bConfirmation = false;
        if (!DominonlineAccountProtocol::ParseSession(Result.Json,FDateTime::UtcNow().ToUnixTimestamp(),NewSession,false,bConfirmation))
        { SetState(EDominonlineAuthState::AwaitingEmailConfirmation,TEXT("Təsdiq cavabı oxunmadı. Kodu yoxlayın və ya e-poçt və parolunuzla daxil olun.")); return; }
        bSignupVerifiedThisSession = true;
        AcceptSession(MoveTemp(NewSession)); RefreshAttempts = 0; BeginProfileFetch();
    });
}
void UDominonlineAccountSubsystem::ResendSignupCode()
{
    if (IsBusy() || !HasPendingEmailConfirmation() || GetSignupResendSecondsRemaining()>0 || !CheckConfiguration()) return;
    // Reserve the cooldown before sending so rapid taps and offline retries do
    // not issue multiple emails. The server remains authoritative for limits.
    NextSignupResendTime = FPlatformTime::Seconds()+60.;
    SetState(EDominonlineAuthState::ResendingEmail,TEXT("Yeni kod istənilir…"));
    Send(EDominonlineAccountRequest::ResendSignup,DominonlineAccountProtocol::ResendSignupBody(PendingConfirmationEmail),[this](const FDominonlineHttpResult& Result)
    {
        if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300)
        {
            if (Result.Status == 429) NextSignupResendTime = FPlatformTime::Seconds()+FMath::Max(60,Result.RetryAfterSeconds);
            SetState(EDominonlineAuthState::AwaitingEmailConfirmation,DominonlineAccountProtocol::SafeSignupCodeError(Result.bConnected ? Result.Status : 0,Result.Json)); return;
        }
        SetState(EDominonlineAuthState::AwaitingEmailConfirmation,TEXT("Hesab təsdiq gözləyirsə, yeni kod göndərildi. Son məktubu və spam qovluğunu yoxlayın."));
    });
}
void UDominonlineAccountSubsystem::CancelEmailConfirmation()
{
    if (!HasPendingEmailConfirmation()) return;
    CancelRequest(); PendingConfirmationEmail.Empty(); NextSignupResendTime = 0.;
    SetState(EDominonlineAuthState::Unauthenticated);
}
void UDominonlineAccountSubsystem::AcceptSession(FDominonlineSession&& NewSession)
{
    PendingConfirmationEmail.Empty(); NextSignupResendTime = 0.;
    ClearTransientRefreshRetry(); Session.Clear(); ClearBackendPresentation(); Session = MoveTemp(NewSession);
    bSessionPersisted = Store->Save(Session.RefreshToken);
    if (!bSessionPersisted) Store->Clear();
    SetState(EDominonlineAuthState::Authenticated);
}
void UDominonlineAccountSubsystem::RestoreSavedSession()
{
    if (IsOfflineGuest() || IsBusy() || HasSession() || HasPendingEmailConfirmation() || !CheckConfiguration()) return;
    FString RefreshToken;
    if (!Store->Load(RefreshToken)) { Store->Clear(); SetState(EDominonlineAuthState::Unauthenticated); return; }
    ClearTransientRefreshRetry(); CancelRequest(); Session.Clear(); Session.RefreshToken = MoveTemp(RefreshToken);
    RefreshAttempts = 0; BeginRefresh(); // Never trust a persisted user ID or access token.
}
void UDominonlineAccountSubsystem::RefreshSession()
{
    if (IsBusy() || !CheckConfiguration()) return;
    ClearTransientRefreshRetry(); RefreshAttempts = 0; BeginRefresh();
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
            if (Result.Status == 400 || Result.Status == 401 || Result.Status == 403)
            {
                ClearLocalSession();
                SetState(EDominonlineAuthState::AuthError, DominonlineAccountProtocol::SafeError(Result.Status, Result.Json));
                return;
            }
            if (!Result.bConnected || Result.Status >= 500)
            {
                ScheduleTransientRefreshRetry(Result.RetryAfterSeconds);
                SetState(EDominonlineAuthState::AuthError,
                    DominonlineAccountProtocol::SafeError(Result.Status, Result.Json)
                    + TEXT(" Bağlantı bərpa olunanda sessiya avtomatik yenidən yoxlanacaq."));
                return;
            }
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
void UDominonlineAccountSubsystem::ScheduleTransientRefreshRetry(int32 RetryAfterSeconds)
{
    constexpr double InitialDelaySeconds = 3.;
    constexpr double MaximumDelaySeconds = 30.;
    const int32 Exponent = FMath::Min(TransientRefreshRetryCount, 4);
    const double Backoff = FMath::Min(InitialDelaySeconds * static_cast<double>(1 << Exponent), MaximumDelaySeconds);
    const double Delay = RetryAfterSeconds > 0
        ? FMath::Clamp(static_cast<double>(RetryAfterSeconds), InitialDelaySeconds, MaximumDelaySeconds)
        : Backoff;
    ++TransientRefreshRetryCount;
    bRefreshRetryPending = true;
    NextRefreshRetryTime = FPlatformTime::Seconds() + Delay;
}
void UDominonlineAccountSubsystem::ClearTransientRefreshRetry()
{
    bRefreshRetryPending = false;
    NextRefreshRetryTime = 0.;
    TransientRefreshRetryCount = 0;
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
        bHasProgression = true;
        SetState(EDominonlineAuthState::Ready,bGoogleAuthenticatedThisSession ? TEXT("Giriş uğurla tamamlandı.")
            : bSignupVerifiedThisSession ? TEXT("E-poçt təsdiqləndi. Xoş gəlmisiniz!") : FString());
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
void UDominonlineAccountSubsystem::DeleteAccount()
{
    if (IsBusy()) return;
    if (!IsReady())
    { SetState(EDominonlineAuthState::AuthError,TEXT("Hesabı silmək üçün hesabınıza daxil olun.")); return; }
    if (Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp()))
    { RefreshAttempts = 0; BeginRefresh(); return; }
    bDeletingAccount = true; SetState(EDominonlineAuthState::Ready,TEXT("Hesab silinir…"));
    // The fixed confirmation token makes the server refuse any call that did not come from the confirm step.
    Send(EDominonlineAccountRequest::DeleteAccount,TEXT("{\"confirmation\":\"DELETE_MY_ACCOUNT\"}"),[this](const FDominonlineHttpResult& Result)
    {
        bDeletingAccount = false;
        if (Result.Status == 401)
        { ClearLocalSession(); SetState(EDominonlineAuthState::AuthError,DominonlineAccountProtocol::SafeError(Result.Status,Result.Json)); return; }
        if (Result.bConnected && Result.Json.Contains(TEXT("admin_account")))
        { SetState(EDominonlineAuthState::Ready,TEXT("Admin hesabı buradan silinmir. Əvvəlcə admin rolunu başqa adminə ötürün.")); return; }
        if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300 || !Result.Json.Contains(TEXT("\"deleted\"")))
        { SetState(EDominonlineAuthState::Ready,TEXT("Hesab silinmədi. İnternet bağlantısını yoxlayıb yenidən cəhd edin.")); return; }
        ClearPendingGoogleFlow();
        const bool bCleared = ClearLocalSession();
        SetState(EDominonlineAuthState::Unauthenticated,bCleared ? TEXT("Hesabınız və bütün məlumatlarınız silindi.")
            : TEXT("Hesab silindi, lakin cihazdakı sessiya silinmədi. Tətbiqi yenidən açın."));
    });
}
void UDominonlineAccountSubsystem::RetryConnection()
{
    ClearTransientRefreshRetry();
    if (HasSession()) FetchOwnProfile(); else RestoreSavedSession();
}
void UDominonlineAccountSubsystem::Logout()
{
    const FString Access = Session.AccessToken;
    ClearPendingGoogleFlow();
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
    CancelRequest(); ClearPendingGoogleFlow(false); Session.Clear(); ClearBackendPresentation(); bChangingPassword = false; bSessionPersisted = false;
    PendingConfirmationEmail.Empty(); NextSignupResendTime = 0.;
    bSignupVerifiedThisSession = false; bGoogleAuthenticatedThisSession = false;
    Transport = InTransport; Store = InStore; bConfigured = true; MinimumPasswordLength = 8; RefreshAttempts = 0; ClearTransientRefreshRetry();
    SetState(EDominonlineAuthState::Unauthenticated);
}
void UDominonlineAccountSubsystem::InstallGoogleTestServices(TSharedRef<IDominonlineOAuthFlowStore> InStore,
    TSharedRef<IDominonlineOAuthBrowser> InBrowser)
{
    ClearPendingGoogleFlow(false); OAuthStore = InStore; OAuthBrowser = InBrowser;
    SupabaseUrl = TEXT("https://cgrwidizrbruqaturueb.supabase.co");
    GoogleRedirectBase = TEXT("com.poslandika.dominonline.auth://oauth/callback");
}
void UDominonlineAccountSubsystem::RunTransientRefreshRetryForTest()
{
    if (!bRefreshRetryPending) return;
    NextRefreshRetryTime = 0.;
    Tick(0.f);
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

TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> UDominonlineAccountSubsystem::SendSocialRequest(
    EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion)
{
    const bool bAllowed=Kind>=EDominonlineAccountRequest::FriendsList && Kind<=EDominonlineAccountRequest::TableGiftSend;
    if (!bAllowed || !IsReady() || IsBusy() || !Transport.IsValid() || Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp()))
    { Completion({false,0,FString()}); return nullptr; }
    const uint64 Stamp=Generation; const TWeakObjectPtr<UDominonlineAccountSubsystem> Weak(this);
    return Transport->Send(Kind,Body,Session.AccessToken,Session.UserId,
        [Weak,Stamp,Completion=MoveTemp(Completion)](const FDominonlineHttpResult& Result)
        { if(Weak.IsValid() && Weak->Generation==Stamp) Completion(Result); });
}

TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> UDominonlineAccountSubsystem::SendDailyRequest(
    EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion)
{
    const bool bAllowed=Kind>=EDominonlineAccountRequest::DailyStatus && Kind<=EDominonlineAccountRequest::RatingMine;
    if (!bAllowed || !IsReady() || IsBusy() || !Transport.IsValid() || Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp()))
    { Completion({false,0,FString()}); return nullptr; }
    const uint64 Stamp=Generation; const TWeakObjectPtr<UDominonlineAccountSubsystem> Weak(this);
    return Transport->Send(Kind,Body,Session.AccessToken,Session.UserId,
        [Weak,Stamp,Completion=MoveTemp(Completion)](const FDominonlineHttpResult& Result)
        { if(Weak.IsValid() && Weak->Generation==Stamp) Completion(Result); });
}

TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> UDominonlineAccountSubsystem::SendAdRequest(
    EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion)
{
    const bool bAllowed=Kind>=EDominonlineAccountRequest::AdStatus && Kind<=EDominonlineAccountRequest::AdResult;
    if (!bAllowed || !IsReady() || IsBusy() || !Transport.IsValid() || Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp()))
    { Completion({false,0,FString()}); return nullptr; }
    const uint64 Stamp=Generation; const TWeakObjectPtr<UDominonlineAccountSubsystem> Weak(this);
    return Transport->Send(Kind,Body,Session.AccessToken,Session.UserId,
        [Weak,Stamp,Completion=MoveTemp(Completion)](const FDominonlineHttpResult& Result)
        { if(Weak.IsValid() && Weak->Generation==Stamp) Completion(Result); });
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

TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> UDominonlineAccountSubsystem::SendFriendRoomRequest(
    EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion)
{
    const bool Allowed = Kind == EDominonlineAccountRequest::FriendRoomCreate || Kind == EDominonlineAccountRequest::FriendRoomList
        || Kind == EDominonlineAccountRequest::FriendRoomJoin || Kind == EDominonlineAccountRequest::FriendRoomUpdate
        || Kind == EDominonlineAccountRequest::FriendRoomClose;
    if (!Allowed || !IsReady() || IsBusy() || !Transport.IsValid() || Session.NeedsRefresh(FDateTime::UtcNow().ToUnixTimestamp()))
    { Completion({false,0,FString()}); return nullptr; }
    const uint64 Stamp = Generation;
    const TWeakObjectPtr<UDominonlineAccountSubsystem> Weak(this);
    return Transport->Send(Kind, Body, Session.AccessToken, Session.UserId,
        [Weak,Stamp,Completion=MoveTemp(Completion)](const FDominonlineHttpResult& Result)
        { if (Weak.IsValid() && Weak->Generation == Stamp) Completion(Result); });
}
