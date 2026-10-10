#include "DominonlineAccountServices.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformMisc.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include <dpapi.h>
#elif PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#endif

const UDominonlineAccountSettings& UDominonlineAccountSettings::Get()
{
    static bool bLoaded = false;
    auto* Settings = GetMutableDefault<UDominonlineAccountSettings>();
    if (!bLoaded)
    {
        // Read the client-safe file explicitly. It is staged as project config,
        // including in a packaged build; no generated INI contains session data.
        FConfigFile AccountIni;
        AccountIni.Read(FPaths::Combine(FPaths::ProjectConfigDir(),TEXT("DefaultAccount.ini")));
        const TCHAR* Section = TEXT("/Script/Dominonline.DominonlineAccountSettings");
        AccountIni.GetString(Section,TEXT("SupabaseUrl"),Settings->SupabaseUrl);
        AccountIni.GetString(Section,TEXT("PublishableKey"),Settings->PublishableKey);
        AccountIni.GetInt(Section,TEXT("MinimumPasswordLength"),Settings->MinimumPasswordLength);
        bLoaded = true;
    }
    return *Settings;
}
bool UDominonlineAccountSettings::IsValid() const
{
    return SupabaseUrl == TEXT("https://cgrwidizrbruqaturueb.supabase.co")
        && PublishableKey.StartsWith(TEXT("sb_publishable_")) && !PublishableKey.Contains(TEXT("\n"))
        && !PublishableKey.Contains(TEXT("\r")) && MinimumPasswordLength >= 6 && MinimumPasswordLength <= 128;
}

FString DominonlineAccountServices::Endpoint(EDominonlineAccountRequest Kind, const FString& AuthUserId)
{
    switch (Kind)
    {
    case EDominonlineAccountRequest::Signup: return TEXT("/auth/v1/signup");
    case EDominonlineAccountRequest::Login: return TEXT("/auth/v1/token?grant_type=password");
    case EDominonlineAccountRequest::Refresh: return TEXT("/auth/v1/token?grant_type=refresh_token");
    case EDominonlineAccountRequest::Logout: return TEXT("/auth/v1/logout?scope=local");
    case EDominonlineAccountRequest::Role: return TEXT("/rest/v1/rpc/get_my_role");
    case EDominonlineAccountRequest::Progression: return TEXT("/rest/v1/rpc/get_my_progression");
    case EDominonlineAccountRequest::ChangePassword: return TEXT("/auth/v1/user");
    case EDominonlineAccountRequest::RewardLookup: return TEXT("/rest/v1/rpc/get_my_match_reward");
    case EDominonlineAccountRequest::RewardClaim: return TEXT("/rest/v1/rpc/claim_my_match_reward");
    case EDominonlineAccountRequest::CosmeticsSnapshot: return TEXT("/rest/v1/rpc/get_my_cosmetics");
    case EDominonlineAccountRequest::CosmeticsPurchase: return TEXT("/rest/v1/rpc/purchase_cosmetic_with_coins");
    case EDominonlineAccountRequest::CosmeticsEquip: return TEXT("/rest/v1/rpc/equip_cosmetic");
    case EDominonlineAccountRequest::CosmeticsUnequip: return TEXT("/rest/v1/rpc/unequip_cosmetic");
    case EDominonlineAccountRequest::GiftLookup: return TEXT("/rest/v1/rpc/lookup_gift_recipient");
    case EDominonlineAccountRequest::GiftSend: return TEXT("/rest/v1/rpc/gift_cosmetic");
    case EDominonlineAccountRequest::GiftHistory: return TEXT("/rest/v1/rpc/get_my_gifts");
    case EDominonlineAccountRequest::GiftRead: return TEXT("/rest/v1/rpc/mark_gift_read");
    case EDominonlineAccountRequest::TournamentOperations: return TEXT("/rest/v1/rpc/get_tournament_operations");
    case EDominonlineAccountRequest::TournamentTeamCreate: return TEXT("/rest/v1/rpc/create_tournament_team");
    case EDominonlineAccountRequest::TournamentTeamInvite: return TEXT("/rest/v1/rpc/invite_tournament_teammate");
    case EDominonlineAccountRequest::TournamentTeamRespond: return TEXT("/rest/v1/rpc/respond_to_team_invitation");
    case EDominonlineAccountRequest::TournamentTeamManage: return TEXT("/rest/v1/rpc/manage_tournament_team");
    case EDominonlineAccountRequest::TournamentTeamRegister: return TEXT("/rest/v1/rpc/register_team_for_tournament");
    case EDominonlineAccountRequest::TournamentCheckIn: return TEXT("/rest/v1/rpc/check_in_to_tournament");
    case EDominonlineAccountRequest::TournamentMatchReady: return TEXT("/rest/v1/rpc/mark_tournament_match_ready");
    case EDominonlineAccountRequest::TournamentOperationsAdmin: return TEXT("/rest/v1/rpc/tournament_operations_admin");
    case EDominonlineAccountRequest::TournamentTeamSearch: return TEXT("/rest/v1/rpc/search_tournament_teammates");
    case EDominonlineAccountRequest::TournamentNotifications: return TEXT("/rest/v1/rpc/get_player_notifications");
    case EDominonlineAccountRequest::MatchRouting: return TEXT("/rest/v1/rpc/get_match_routing");
      case EDominonlineAccountRequest::MatchJoin: return TEXT("/rest/v1/rpc/request_match_join");
      case EDominonlineAccountRequest::TournamentNotificationRead: return TEXT("/rest/v1/rpc/mark_player_notification_read");
    case EDominonlineAccountRequest::TournamentList: return TEXT("/rest/v1/rpc/get_tournaments");
    case EDominonlineAccountRequest::TournamentDetails: return TEXT("/rest/v1/rpc/get_tournament_details");
    case EDominonlineAccountRequest::TournamentJoin: return TEXT("/rest/v1/rpc/register_for_tournament");
    case EDominonlineAccountRequest::TournamentWithdraw: return TEXT("/rest/v1/rpc/withdraw_from_tournament");
    case EDominonlineAccountRequest::TournamentAdmin: return TEXT("/rest/v1/rpc/admin_tournament_action");
    case EDominonlineAccountRequest::TournamentGenerate: return TEXT("/rest/v1/rpc/generate_tournament_bracket");
    case EDominonlineAccountRequest::TournamentRewardRetry: return TEXT("/rest/v1/rpc/retry_tournament_rewards");
    case EDominonlineAccountRequest::TournamentDispute: return TEXT("/rest/v1/rpc/report_tournament_dispute");
    case EDominonlineAccountRequest::TournamentFinalize: return TEXT("/rest/v1/rpc/finalize_tournament_rewards");
    case EDominonlineAccountRequest::Profile:
        return TEXT("/rest/v1/profiles?select=id,username,display_name,level,xp,coins&limit=1&id=eq.") + FGenericPlatformHttp::UrlEncode(AuthUserId);
    default: return FString();
    }
}

namespace
{
    class FAccountHttp final : public IDominonlineAccountTransport
    {
        FString Url, Key;
    public:
        explicit FAccountHttp(const UDominonlineAccountSettings& Settings) : Url(Settings.SupabaseUrl), Key(Settings.PublishableKey) {}
        virtual TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString& Body,
            const FString& AccessToken, const FString& AuthUserId, FDominonlineHttpCompletion Completion) override
        {
            const auto Request = FHttpModule::Get().CreateRequest();
            Request->SetURL(Url + DominonlineAccountServices::Endpoint(Kind, AuthUserId));
            Request->SetVerb(Kind == EDominonlineAccountRequest::Profile ? TEXT("GET")
                : Kind == EDominonlineAccountRequest::ChangePassword ? TEXT("PUT") : TEXT("POST"));
            Request->SetHeader(TEXT("apikey"), Key);
            Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
            Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
            if (!AccessToken.IsEmpty()) Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + AccessToken);
            Request->SetContentAsString(Body);
            Request->SetTimeout(25.f);
            Request->SetDelegateThreadPolicy(EHttpRequestDelegateThreadPolicy::CompleteOnGameThread);
            Request->OnProcessRequestComplete().BindLambda([Completion = MoveTemp(Completion)](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bSuccess)
            {
                FDominonlineHttpResult Result;
                Result.bConnected = bSuccess && Response.IsValid();
                if (Result.bConnected) { Result.Status = Response->GetResponseCode(); Result.Json = Response->GetContentAsString(); }
                // No body, headers, credentials, or backend errors are logged here.
                Req->SetContent(TArray<uint8>());
                Completion(Result);
            });
            if (!Request->ProcessRequest())
            {
                auto Callback = Request->OnProcessRequestComplete();
                Request->OnProcessRequestComplete().Unbind();
                Callback.ExecuteIfBound(Request, nullptr, false);
            }
            return Request;
        }
    };

    class FProtectedSessionStore final : public IDominonlineSessionStore
    {
#if PLATFORM_WINDOWS
        FString SlotName = TEXT("Session");
        FString Path() const { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Accounts"), SlotName + TEXT(".dpapi")); }
#endif
    public:
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
        explicit FProtectedSessionStore(const FGuid& Slot) : SlotName(TEXT("Test-") + Slot.ToString(EGuidFormats::Digits)) {}
#endif
        FProtectedSessionStore() = default;
        virtual bool Load(FString& RefreshToken) override
        {
            RefreshToken.Empty();
#if PLATFORM_WINDOWS
            TArray<uint8> Encrypted;
            if (!IFileManager::Get().FileExists(*Path()) || !FFileHelper::LoadFileToArray(Encrypted, *Path()) || Encrypted.Num() == 0 || Encrypted.Num() > 65536) return false;
            DATA_BLOB Input{ static_cast<DWORD>(Encrypted.Num()), Encrypted.GetData() }, Output{};
            if (!CryptUnprotectData(&Input, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &Output)) return false;
            const auto Convert = FUTF8ToTCHAR(reinterpret_cast<const ANSICHAR*>(Output.pbData), Output.cbData);
            RefreshToken = FString(Convert.Length(), Convert.Get());
            SecureZeroMemory(Output.pbData, Output.cbData); LocalFree(Output.pbData);
            return !RefreshToken.IsEmpty() && RefreshToken.Len() <= 32768;
#elif PLATFORM_ANDROID
            JNIEnv* Env = FAndroidApplication::GetJavaEnv();
            jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_DominonlineLoadSession", "()Ljava/lang/String;", false);
            jstring Result = static_cast<jstring>(FJavaWrapper::CallObjectMethod(Env, FJavaWrapper::GameActivityThis, Method));
            if (!Result) return false;
            const char* Chars = Env->GetStringUTFChars(Result, nullptr);
            RefreshToken = UTF8_TO_TCHAR(Chars);
            Env->ReleaseStringUTFChars(Result, Chars); Env->DeleteLocalRef(Result);
            return !RefreshToken.IsEmpty() && RefreshToken.Len() <= 32768;
#else
            return false; // Unsupported platforms never fall back to plaintext.
#endif
        }
        virtual bool Save(const FString& RefreshToken) override
        {
            if (RefreshToken.IsEmpty() || RefreshToken.Len() > 32768) return false;
#if PLATFORM_WINDOWS
            const FTCHARToUTF8 Utf8(*RefreshToken);
            DATA_BLOB Input{ static_cast<DWORD>(Utf8.Length()), reinterpret_cast<BYTE*>(const_cast<ANSICHAR*>(Utf8.Get())) }, Output{};
            if (!CryptProtectData(&Input, L"Dominonline refresh token", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &Output)) return false;
            TArray<uint8> Encrypted; Encrypted.Append(Output.pbData, Output.cbData); LocalFree(Output.pbData);
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path()), true);
            const FString Temp = Path() + TEXT(".tmp");
            const bool bSaved = FFileHelper::SaveArrayToFile(Encrypted, *Temp)
                && IFileManager::Get().Move(*Path(), *Temp, true, true, false, true);
            if (!bSaved) IFileManager::Get().Delete(*Temp, false, true);
            return bSaved;
#elif PLATFORM_ANDROID
            JNIEnv* Env = FAndroidApplication::GetJavaEnv();
            jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_DominonlineSaveSession", "(Ljava/lang/String;)Z", false);
            jstring Text = Env->NewStringUTF(TCHAR_TO_UTF8(*RefreshToken));
            const bool bSaved = FJavaWrapper::CallBooleanMethod(Env, FJavaWrapper::GameActivityThis, Method, Text);
            Env->DeleteLocalRef(Text); return bSaved;
#else
            return false;
#endif
        }
        virtual bool Clear() override
        {
#if PLATFORM_WINDOWS
            IFileManager::Get().Delete(*(Path() + TEXT(".tmp")), false, true);
            if (!IFileManager::Get().FileExists(*Path()) || IFileManager::Get().Delete(*Path(), false, true)) return true;
            // If deletion is denied but writing is possible, remove all encrypted
            // credential bytes. An empty file cannot restore a session.
            return FFileHelper::SaveArrayToFile(TArray<uint8>(),*Path());
#elif PLATFORM_ANDROID
            JNIEnv* Env = FAndroidApplication::GetJavaEnv();
            jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_DominonlineClearSession", "()Z", false);
            return FJavaWrapper::CallBooleanMethod(Env, FJavaWrapper::GameActivityThis, Method);
#else
            return true;
#endif
        }
    };
}

TSharedRef<IDominonlineAccountTransport> DominonlineAccountServices::Http(const UDominonlineAccountSettings& Settings) { return MakeShared<FAccountHttp>(Settings); }
TSharedRef<IDominonlineSessionStore> DominonlineAccountServices::ProtectedStore()
{
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
    // Isolate even the startup restore ticker, before the live test injects its services.
    const FString FixtureSlot=FPlatformMisc::GetEnvironmentVariable(TEXT("DOMINONLINE_TEST_SLOT"));
    if(!FixtureSlot.IsEmpty())
    {
        FGuid Slot;
        if(!FGuid::ParseExact(FixtureSlot,EGuidFormats::DigitsWithHyphens,Slot) || !Slot.IsValid()) Slot=FGuid::NewGuid();
        return MakeShared<FProtectedSessionStore>(Slot);
    }
#endif
    return MakeShared<FProtectedSessionStore>();
}
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
TSharedRef<IDominonlineSessionStore> DominonlineAccountServices::ProtectedTestStore(const FGuid& Slot) { return MakeShared<FProtectedSessionStore>(Slot); }
#endif
