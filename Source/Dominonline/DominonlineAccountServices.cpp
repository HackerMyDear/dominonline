#include "DominonlineAccountServices.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformMisc.h"
#include "DominoOnlineEndpoint.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include <dpapi.h>
#elif PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#endif

#if PLATFORM_ANDROID
DEFINE_LOG_CATEGORY_STATIC(LogDominonlineAccountReadiness, Log, All);
#endif

namespace
{
    bool IsStagingAccountRequested()
    {
#if PLATFORM_ANDROID
        // Every Android build (Development and the Shipping beta) uses the compiled pins.
        return true;
#else
        FString Environment;
        GConfig->GetString(TEXT("Dominonline.Online"),TEXT("Environment"),Environment,GGameIni);
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if (FParse::Param(FCommandLine::Get(),TEXT("DominonlineStaging"))) return true;
        return Environment == TEXT("Staging");
#else
        return Environment == TEXT("Staging");
#endif
#endif
    }
}

const UDominonlineAccountSettings& UDominonlineAccountSettings::Get()
{
    static bool bLoaded = false;
    auto* Settings = GetMutableDefault<UDominonlineAccountSettings>();
    if (!bLoaded)
    {
#if PLATFORM_ANDROID
        // Packaged Android (Development and Shipping) must never depend on raw project INI
        // availability or platform INI merge order for account readiness.
        // These are client-safe, reviewed staging values, not private secrets.
        Settings->SupabaseUrl = DominoOnlineEndpoint::CompiledStagingSupabaseUrl;
        Settings->PublishableKey = DominoOnlineEndpoint::CompiledStagingSupabasePublishableKey;
        Settings->GoogleOAuthRedirect = DominoOnlineEndpoint::CompiledStagingGoogleOAuthRedirect;
        Settings->MinimumPasswordLength = DominoOnlineEndpoint::CompiledStagingMinimumPasswordLength;
#else
        // Read the client-safe file explicitly. It is staged as project config,
        // including in a packaged build; no generated INI contains session data.
        FConfigFile AccountIni;
        AccountIni.Read(FPaths::Combine(FPaths::ProjectConfigDir(),TEXT("DefaultAccount.ini")));
        const TCHAR* Section = TEXT("/Script/Dominonline.DominonlineAccountSettings");
        AccountIni.GetString(Section,TEXT("GoogleOAuthRedirect"),Settings->GoogleOAuthRedirect);
        AccountIni.GetInt(Section,TEXT("MinimumPasswordLength"),Settings->MinimumPasswordLength);
        if (IsStagingAccountRequested())
        {
            FString WorkerUrl;
            GConfig->GetString(TEXT("Dominonline.Online"),TEXT("BaseUrl"),WorkerUrl,GGameIni);
#if UE_BUILD_DEVELOPMENT && (PLATFORM_WINDOWS || PLATFORM_ANDROID)
#if PLATFORM_WINDOWS
            if (FParse::Param(FCommandLine::Get(),TEXT("DominonlineStaging")))
                WorkerUrl = DominoOnlineEndpoint::CompiledStagingBaseUrl;
#endif
            if (DominoOnlineEndpoint::IsAllowedByCurrentBuild(WorkerUrl))
            {
                Settings->SupabaseUrl = DominoOnlineEndpoint::CompiledStagingSupabaseUrl;
                Settings->PublishableKey = DominoOnlineEndpoint::CompiledStagingSupabasePublishableKey;
            }
            else
            {
                Settings->SupabaseUrl.Empty();
                Settings->PublishableKey.Empty();
            }
#else
            // Never let a Staging config fall back to the production provider
            // in Shipping/Test builds.
            Settings->SupabaseUrl.Empty();
            Settings->PublishableKey.Empty();
#endif
        }
        else
        {
            AccountIni.GetString(Section,TEXT("SupabaseUrl"),Settings->SupabaseUrl);
            AccountIni.GetString(Section,TEXT("PublishableKey"),Settings->PublishableKey);
        }
#endif
        bLoaded = true;
    }
    return *Settings;
}
bool UDominonlineAccountSettings::IsValid() const
{
#if PLATFORM_ANDROID
    const bool bWorkerPinned = DominoOnlineEndpoint::IsAllowedByCurrentBuild(
        DominoOnlineEndpoint::CompiledStagingBaseUrl);
    const bool bProviderPinned = DominoOnlineEndpoint::HasExactStagingProvider(SupabaseUrl,PublishableKey);
    const bool bRedirectPinned = GoogleOAuthRedirect == DominoOnlineEndpoint::CompiledStagingGoogleOAuthRedirect;
    const bool bPasswordPolicyValid = MinimumPasswordLength >= 6 && MinimumPasswordLength <= 128;
    UE_LOG(LogDominonlineAccountReadiness, Display,
        TEXT("Android Development account readiness: staging_worker_pin=%d staging_provider_pin=%d oauth_redirect_pin=%d password_policy_valid=%d"),
        bWorkerPinned, bProviderPinned, bRedirectPinned, bPasswordPolicyValid);
    return bWorkerPinned && DominoOnlineEndpoint::HasValidStagingAccountConfiguration(
        SupabaseUrl,PublishableKey,GoogleOAuthRedirect,MinimumPasswordLength);
#else
    if (IsStagingAccountRequested())
    {
#if UE_BUILD_DEVELOPMENT && (PLATFORM_WINDOWS || PLATFORM_ANDROID)
        FString WorkerUrl;
        GConfig->GetString(TEXT("Dominonline.Online"),TEXT("BaseUrl"),WorkerUrl,GGameIni);
#if PLATFORM_WINDOWS
        if (FParse::Param(FCommandLine::Get(),TEXT("DominonlineStaging")))
            WorkerUrl = DominoOnlineEndpoint::CompiledStagingBaseUrl;
#endif
        return DominoOnlineEndpoint::IsAllowedByCurrentBuild(WorkerUrl)
            && DominoOnlineEndpoint::HasExactStagingProvider(SupabaseUrl,PublishableKey)
            && GoogleOAuthRedirect == TEXT("com.poslandika.dominonline.auth://oauth/callback")
            && MinimumPasswordLength >= 6 && MinimumPasswordLength <= 128;
#else
        return false;
#endif
    }
    return SupabaseUrl == TEXT("https://cgrwidizrbruqaturueb.supabase.co")
        && PublishableKey.StartsWith(TEXT("sb_publishable_")) && !PublishableKey.Contains(TEXT("\n"))
        && !PublishableKey.Contains(TEXT("\r"))
        && GoogleOAuthRedirect == TEXT("com.poslandika.dominonline.auth://oauth/callback")
        && MinimumPasswordLength >= 6 && MinimumPasswordLength <= 128;
#endif
}

FString DominonlineAccountServices::Endpoint(EDominonlineAccountRequest Kind, const FString& AuthUserId)
{
    switch (Kind)
    {
    case EDominonlineAccountRequest::Signup: return TEXT("/auth/v1/signup");
    case EDominonlineAccountRequest::GuestSignup: return TEXT("/auth/v1/signup");
    case EDominonlineAccountRequest::VerifySignup: return TEXT("/auth/v1/verify");
    case EDominonlineAccountRequest::ResendSignup: return TEXT("/auth/v1/resend");
    case EDominonlineAccountRequest::Login: return TEXT("/auth/v1/token?grant_type=password");
    case EDominonlineAccountRequest::Refresh: return TEXT("/auth/v1/token?grant_type=refresh_token");
    case EDominonlineAccountRequest::GoogleCodeExchange: return TEXT("/auth/v1/token?grant_type=pkce");
    case EDominonlineAccountRequest::Logout: return TEXT("/auth/v1/logout?scope=local");
    case EDominonlineAccountRequest::Role: return TEXT("/rest/v1/rpc/get_my_role");
    case EDominonlineAccountRequest::Progression: return TEXT("/rest/v1/rpc/get_my_progression");
    case EDominonlineAccountRequest::ChangePassword: return TEXT("/auth/v1/user");
    case EDominonlineAccountRequest::DeleteAccount: return TEXT("/rest/v1/rpc/delete_my_account");
    // Social RPCs (Codex, CODEX_SOCIAL_PROMPT.md); names match its migration.
    case EDominonlineAccountRequest::FriendsList: return TEXT("/rest/v1/rpc/list_friends");
    case EDominonlineAccountRequest::FriendRequest: return TEXT("/rest/v1/rpc/send_friend_request");
    case EDominonlineAccountRequest::FriendRespond: return TEXT("/rest/v1/rpc/respond_friend_request");
    case EDominonlineAccountRequest::FriendRemove: return TEXT("/rest/v1/rpc/remove_friend");
    case EDominonlineAccountRequest::PresenceTouch: return TEXT("/rest/v1/rpc/touch_presence");
    case EDominonlineAccountRequest::RoomInviteSend: return TEXT("/rest/v1/rpc/send_room_invite");
    case EDominonlineAccountRequest::RoomInviteList: return TEXT("/rest/v1/rpc/list_my_invites");
    case EDominonlineAccountRequest::RoomInviteAccept: return TEXT("/rest/v1/rpc/accept_room_invite");
    case EDominonlineAccountRequest::MatchInviteSend: return TEXT("/rest/v1/rpc/send_match_invite");
    case EDominonlineAccountRequest::FriendRequestByNumber: return TEXT("/rest/v1/rpc/send_friend_request_by_number");
    case EDominonlineAccountRequest::BlockPlayer: return TEXT("/rest/v1/rpc/block_player");
    case EDominonlineAccountRequest::UnblockPlayer: return TEXT("/rest/v1/rpc/unblock_player");
    case EDominonlineAccountRequest::ReportPlayer: return TEXT("/rest/v1/rpc/report_player");
    case EDominonlineAccountRequest::BlockedList: return TEXT("/rest/v1/rpc/list_blocked_players");
    case EDominonlineAccountRequest::FriendRivalries: return TEXT("/rest/v1/rpc/get_friend_rivalries");
    case EDominonlineAccountRequest::FriendNewspaper: return TEXT("/rest/v1/rpc/get_friend_newspaper");
    case EDominonlineAccountRequest::FriendTablesList: return TEXT("/rest/v1/rpc/list_friend_tables");
    case EDominonlineAccountRequest::FriendTableCreate: return TEXT("/rest/v1/rpc/create_friend_table");
    case EDominonlineAccountRequest::FriendTableAdd: return TEXT("/rest/v1/rpc/add_friend_table_member");
    case EDominonlineAccountRequest::FriendTableLeave: return TEXT("/rest/v1/rpc/leave_friend_table");
    case EDominonlineAccountRequest::FriendTableRemove: return TEXT("/rest/v1/rpc/remove_friend_table_member");
    case EDominonlineAccountRequest::BringFriendRewards: return TEXT("/rest/v1/rpc/get_bring_friend_rewards");
    case EDominonlineAccountRequest::BringFriendClaim: return TEXT("/rest/v1/rpc/claim_bring_friend_reward");
    case EDominonlineAccountRequest::PendingMatchRewards: return TEXT("/rest/v1/rpc/list_my_pending_match_rewards");
    // Məhəllə klubları (20261202100000_neighbourhood_clubs.sql).
    case EDominonlineAccountRequest::ClubHome: return TEXT("/rest/v1/rpc/get_club_home");
    case EDominonlineAccountRequest::ClubList: return TEXT("/rest/v1/rpc/list_clubs");
    case EDominonlineAccountRequest::ClubMemories: return TEXT("/rest/v1/rpc/get_club_memories");
    case EDominonlineAccountRequest::ClubCreate: return TEXT("/rest/v1/rpc/create_club");
    case EDominonlineAccountRequest::ClubJoin: return TEXT("/rest/v1/rpc/join_club");
    case EDominonlineAccountRequest::ClubLeave: return TEXT("/rest/v1/rpc/leave_club");
    case EDominonlineAccountRequest::ClubKick: return TEXT("/rest/v1/rpc/kick_club_member");
    case EDominonlineAccountRequest::ProfileRename: return TEXT("/rest/v1/rpc/set_my_display_name");
    case EDominonlineAccountRequest::PasswordRecover: return TEXT("/auth/v1/recover");
    case EDominonlineAccountRequest::TableGiftSend: return TEXT("/rest/v1/rpc/send_table_gift");
    case EDominonlineAccountRequest::DailyStatus: return TEXT("/rest/v1/rpc/get_my_daily_status");
    case EDominonlineAccountRequest::DailyClaim: return TEXT("/rest/v1/rpc/claim_daily_reward");
    case EDominonlineAccountRequest::DailyTaskClaim: return TEXT("/rest/v1/rpc/claim_daily_task");
    case EDominonlineAccountRequest::AchievementClaims: return TEXT("/rest/v1/rpc/get_my_achievement_claims");
    case EDominonlineAccountRequest::AchievementClaim: return TEXT("/rest/v1/rpc/claim_achievement");
    case EDominonlineAccountRequest::SeasonStatus: return TEXT("/rest/v1/rpc/get_season_status");
    case EDominonlineAccountRequest::SeasonClaim: return TEXT("/rest/v1/rpc/claim_season_rewards");
    case EDominonlineAccountRequest::RatingMine: return TEXT("/rest/v1/rpc/get_my_rating");
    // Rewarded ads (ADS_PLAN.md): the server picks every amount; SSV alone grants coins.
    case EDominonlineAccountRequest::AdStatus: return TEXT("/rest/v1/rpc/get_my_ad_status");
    case EDominonlineAccountRequest::AdBegin: return TEXT("/rest/v1/rpc/begin_ad_reward");
    case EDominonlineAccountRequest::AdResult: return TEXT("/rest/v1/rpc/get_ad_reward");
    case EDominonlineAccountRequest::FriendRoomCreate: return TEXT("/rest/v1/rpc/create_friend_room");
    case EDominonlineAccountRequest::FriendRoomList: return TEXT("/rest/v1/rpc/list_friend_rooms");
    case EDominonlineAccountRequest::FriendRoomJoin: return TEXT("/rest/v1/rpc/join_friend_room");
    case EDominonlineAccountRequest::FriendRoomUpdate: return TEXT("/rest/v1/rpc/update_friend_room");
    case EDominonlineAccountRequest::FriendRoomClose: return TEXT("/rest/v1/rpc/close_friend_room");
    case EDominonlineAccountRequest::RewardLookup: return TEXT("/rest/v1/rpc/get_my_match_reward");
    case EDominonlineAccountRequest::RewardClaim: return TEXT("/rest/v1/rpc/claim_my_match_reward");
    case EDominonlineAccountRequest::OfflineMatchBegin: return TEXT("/rest/v1/rpc/begin_offline_match");
    case EDominonlineAccountRequest::OfflineMatchFinish: return TEXT("/rest/v1/rpc/finish_offline_match");
    case EDominonlineAccountRequest::PushRegisterDevice: return TEXT("/rest/v1/rpc/register_push_device");
    case EDominonlineAccountRequest::PushUnregisterDevice: return TEXT("/rest/v1/rpc/unregister_push_device");
    case EDominonlineAccountRequest::PushSetPrefs: return TEXT("/rest/v1/rpc/set_push_prefs");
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
    // Admin / GM (20261203100000_admin_gm_powers.sql); the server re-checks require_admin() on every call.
    case EDominonlineAccountRequest::AdminDashboard: return TEXT("/rest/v1/rpc/admin_dashboard");
    case EDominonlineAccountRequest::AdminFindPlayers: return TEXT("/rest/v1/rpc/admin_find_players");
    case EDominonlineAccountRequest::AdminGetPlayer: return TEXT("/rest/v1/rpc/admin_get_player");
    case EDominonlineAccountRequest::AdminListReports: return TEXT("/rest/v1/rpc/admin_list_reports");
    case EDominonlineAccountRequest::AdminResolveReport: return TEXT("/rest/v1/rpc/admin_resolve_report");
    case EDominonlineAccountRequest::AdminGameConfig: return TEXT("/rest/v1/rpc/admin_get_game_config");
    case EDominonlineAccountRequest::AdminAdjustCoins: return TEXT("/rest/v1/rpc/admin_adjust_coins");
    case EDominonlineAccountRequest::AdminAdjustXp: return TEXT("/rest/v1/rpc/admin_adjust_xp");
    case EDominonlineAccountRequest::AdminGrantItem: return TEXT("/rest/v1/rpc/admin_grant_item");
    case EDominonlineAccountRequest::AdminRevokeItem: return TEXT("/rest/v1/rpc/admin_revoke_item");
    case EDominonlineAccountRequest::AdminUnlockAllMine: return TEXT("/rest/v1/rpc/admin_unlock_all_cosmetics");
    case EDominonlineAccountRequest::AdminUnlockAllFor: return TEXT("/rest/v1/rpc/admin_unlock_all_cosmetics_for");
    case EDominonlineAccountRequest::AdminRenamePlayer: return TEXT("/rest/v1/rpc/admin_rename_player");
    case EDominonlineAccountRequest::AdminSendMessage: return TEXT("/rest/v1/rpc/admin_send_message");
    case EDominonlineAccountRequest::AdminSetBan: return TEXT("/rest/v1/rpc/admin_set_player_ban");
    case EDominonlineAccountRequest::AdminUpsertAnnouncement: return TEXT("/rest/v1/rpc/admin_upsert_announcement");
    case EDominonlineAccountRequest::AdminEndAnnouncement: return TEXT("/rest/v1/rpc/admin_end_announcement");
    case EDominonlineAccountRequest::AdminSetWeeklyCup: return TEXT("/rest/v1/rpc/admin_set_weekly_cup");
    case EDominonlineAccountRequest::AdminListCosmetics: return TEXT("/rest/v1/rpc/admin_list_cosmetics");
    case EDominonlineAccountRequest::AdminAuditLog: return TEXT("/rest/v1/rpc/admin_get_audit_log");
    case EDominonlineAccountRequest::AdminListRecentMatches: return TEXT("/rest/v1/rpc/admin_list_recent_matches");
    case EDominonlineAccountRequest::NewsAnnouncements: return TEXT("/rest/v1/rpc/get_announcements");
    case EDominonlineAccountRequest::NewsMyMessages: return TEXT("/rest/v1/rpc/get_my_messages");
    case EDominonlineAccountRequest::NewsMarkRead: return TEXT("/rest/v1/rpc/mark_my_messages_read");
    case EDominonlineAccountRequest::Profile:
        return TEXT("/rest/v1/profiles?select=id,username,display_name,level,xp,coins,player_number&limit=1&id=eq.") + FGenericPlatformHttp::UrlEncode(AuthUserId);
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
                if (Result.bConnected)
                {
                    Result.Status = Response->GetResponseCode(); Result.Json = Response->GetContentAsString();
                    Result.RetryAfterSeconds = FMath::Clamp(FCString::Atoi(*Response->GetHeader(TEXT("Retry-After"))),0,3600);
                }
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
#elif PLATFORM_ANDROID
        bool bStaging = false;
#endif
    public:
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
        explicit FProtectedSessionStore(const FGuid& Slot) : SlotName(TEXT("Test-") + Slot.ToString(EGuidFormats::Digits)) {}
#endif
#if PLATFORM_WINDOWS
        explicit FProtectedSessionStore(const FString& InSlotName) : SlotName(InSlotName) {}
#elif PLATFORM_ANDROID
        explicit FProtectedSessionStore(bool bInStaging) : bStaging(bInStaging) {}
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
            const char* MethodName = bStaging ? "AndroidThunkJava_DominonlineLoadStagingSession" : "AndroidThunkJava_DominonlineLoadSession";
            jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, MethodName, "()Ljava/lang/String;", false);
            if (!Method) return false;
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
            const char* MethodName = bStaging ? "AndroidThunkJava_DominonlineSaveStagingSession" : "AndroidThunkJava_DominonlineSaveSession";
            jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, MethodName, "(Ljava/lang/String;)Z", false);
            if (!Method) return false;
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
            const char* MethodName = bStaging ? "AndroidThunkJava_DominonlineClearStagingSession" : "AndroidThunkJava_DominonlineClearSession";
            jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, MethodName, "()Z", false);
            if (!Method) return false;
            return FJavaWrapper::CallBooleanMethod(Env, FJavaWrapper::GameActivityThis, Method);
#else
            return true;
#endif
        }
    };

    class FProtectedOAuthFlowStore final : public IDominonlineOAuthFlowStore
    {
#if PLATFORM_WINDOWS
        FString SlotName = TEXT("GoogleOAuth");
        FString Path() const { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Accounts"), SlotName + TEXT(".dpapi")); }
#elif PLATFORM_ANDROID
        bool bStaging = false;
#endif
    public:
#if PLATFORM_WINDOWS
        explicit FProtectedOAuthFlowStore(const FString& InSlotName) : SlotName(InSlotName) {}
#elif PLATFORM_ANDROID
        explicit FProtectedOAuthFlowStore(bool bInStaging) : bStaging(bInStaging) {}
#endif
        FProtectedOAuthFlowStore() = default;
        virtual bool Load(FString& Record) override
        {
            Record.Empty();
#if PLATFORM_WINDOWS
            TArray<uint8> Encrypted;
            if (!IFileManager::Get().FileExists(*Path()) || !FFileHelper::LoadFileToArray(Encrypted, *Path())
                || Encrypted.Num() == 0 || Encrypted.Num() > 65536) return false;
            DATA_BLOB Input{ static_cast<DWORD>(Encrypted.Num()), Encrypted.GetData() }, Output{};
            if (!CryptUnprotectData(&Input, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &Output)) return false;
            const auto Convert = FUTF8ToTCHAR(reinterpret_cast<const ANSICHAR*>(Output.pbData), Output.cbData);
            Record = FString(Convert.Length(), Convert.Get());
            SecureZeroMemory(Output.pbData, Output.cbData); LocalFree(Output.pbData);
            return !Record.IsEmpty() && Record.Len() <= 8192;
#elif PLATFORM_ANDROID
            JNIEnv* Env = FAndroidApplication::GetJavaEnv();
            const char* MethodName = bStaging ? "AndroidThunkJava_DominonlineLoadStagingOAuthFlow" : "AndroidThunkJava_DominonlineLoadOAuthFlow";
            jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID,
                MethodName, "()Ljava/lang/String;", false);
            if (!Method) return false;
            jstring Result = static_cast<jstring>(FJavaWrapper::CallObjectMethod(Env, FJavaWrapper::GameActivityThis, Method));
            if (!Result) return false;
            const char* Chars = Env->GetStringUTFChars(Result, nullptr); Record = UTF8_TO_TCHAR(Chars);
            Env->ReleaseStringUTFChars(Result, Chars); Env->DeleteLocalRef(Result);
            return !Record.IsEmpty() && Record.Len() <= 8192;
#else
            return false;
#endif
        }
        virtual bool Save(const FString& Record) override
        {
            if (Record.IsEmpty() || Record.Len() > 8192) return false;
#if PLATFORM_WINDOWS
            const FTCHARToUTF8 Utf8(*Record);
            DATA_BLOB Input{ static_cast<DWORD>(Utf8.Length()), reinterpret_cast<BYTE*>(const_cast<ANSICHAR*>(Utf8.Get())) }, Output{};
            if (!CryptProtectData(&Input, L"Dominonline Google OAuth flow", nullptr, nullptr, nullptr,
                CRYPTPROTECT_UI_FORBIDDEN, &Output)) return false;
            TArray<uint8> Encrypted; Encrypted.Append(Output.pbData, Output.cbData);
            SecureZeroMemory(Output.pbData, Output.cbData); LocalFree(Output.pbData);
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path()), true);
            const FString Temp = Path() + TEXT(".tmp");
            const bool bSaved = FFileHelper::SaveArrayToFile(Encrypted, *Temp)
                && IFileManager::Get().Move(*Path(), *Temp, true, true, false, true);
            if (!bSaved) IFileManager::Get().Delete(*Temp, false, true);
            return bSaved;
#elif PLATFORM_ANDROID
            JNIEnv* Env = FAndroidApplication::GetJavaEnv();
            const char* MethodName = bStaging ? "AndroidThunkJava_DominonlineSaveStagingOAuthFlow" : "AndroidThunkJava_DominonlineSaveOAuthFlow";
            jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID,
                MethodName, "(Ljava/lang/String;)Z", false);
            if (!Method) return false;
            jstring Text = Env->NewStringUTF(TCHAR_TO_UTF8(*Record));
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
            return !IFileManager::Get().FileExists(*Path()) || IFileManager::Get().Delete(*Path(), false, true)
                || FFileHelper::SaveArrayToFile(TArray<uint8>(), *Path());
#elif PLATFORM_ANDROID
            JNIEnv* Env = FAndroidApplication::GetJavaEnv();
            const char* MethodName = bStaging ? "AndroidThunkJava_DominonlineClearStagingOAuthFlow" : "AndroidThunkJava_DominonlineClearOAuthFlow";
            jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID,
                MethodName, "()Z", false);
            if (!Method) return false;
            return FJavaWrapper::CallBooleanMethod(Env, FJavaWrapper::GameActivityThis, Method);
#else
            return true;
#endif
        }
    };

    class FSystemOAuthBrowser final : public IDominonlineOAuthBrowser
    {
        FString ExpectedPrefix;
    public:
        explicit FSystemOAuthBrowser(const FString& SupabaseUrl)
            : ExpectedPrefix(SupabaseUrl + TEXT("/auth/v1/authorize?")) {}
        virtual bool Open(const FString& AuthorizationUrl) override
        {
            if (!AuthorizationUrl.StartsWith(ExpectedPrefix, ESearchCase::CaseSensitive)) return false;
            FString Error;
            FPlatformProcess::LaunchURL(*AuthorizationUrl, nullptr, &Error);
            return Error.IsEmpty();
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
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
    if (IsStagingAccountRequested())
        return MakeShared<FProtectedSessionStore>(TEXT("Session-Staging"));
#elif PLATFORM_ANDROID
    if (IsStagingAccountRequested()) return MakeShared<FProtectedSessionStore>(true);
#endif
    return MakeShared<FProtectedSessionStore>();
}
TSharedRef<IDominonlineOAuthFlowStore> DominonlineAccountServices::ProtectedOAuthStore()
{
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
    if (IsStagingAccountRequested()) return MakeShared<FProtectedOAuthFlowStore>(TEXT("GoogleOAuth-Staging"));
#elif PLATFORM_ANDROID
    if (IsStagingAccountRequested()) return MakeShared<FProtectedOAuthFlowStore>(true);
#endif
    return MakeShared<FProtectedOAuthFlowStore>();
}
TSharedRef<IDominonlineOAuthBrowser> DominonlineAccountServices::SystemBrowser(const UDominonlineAccountSettings& Settings)
{
    return MakeShared<FSystemOAuthBrowser>(Settings.SupabaseUrl);
}
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
TSharedRef<IDominonlineSessionStore> DominonlineAccountServices::ProtectedTestStore(const FGuid& Slot) { return MakeShared<FProtectedSessionStore>(Slot); }
#endif
