#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "DominonlineAccountServices.generated.h"

class IHttpRequest;

UCLASS(Config=Account, DefaultConfig)
class DOMINONLINE_API UDominonlineAccountSettings : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(Config) FString SupabaseUrl;
    UPROPERTY(Config) FString PublishableKey;
    UPROPERTY(Config) FString GoogleOAuthRedirect;
    UPROPERTY(Config) int32 MinimumPasswordLength = 8;
    static const UDominonlineAccountSettings& Get();
    bool IsValid() const;
};

enum class EDominonlineAccountRequest : uint8 { Signup, Login, Refresh, Profile, Logout, Role, Progression, ChangePassword, RewardLookup, RewardClaim, CosmeticsSnapshot, CosmeticsPurchase, CosmeticsEquip, CosmeticsUnequip, GiftLookup, GiftSend, GiftHistory, GiftRead, TournamentList, TournamentDetails, TournamentJoin, TournamentWithdraw, TournamentAdmin, TournamentFinalize, TournamentGenerate, TournamentRewardRetry, TournamentDispute, TournamentOperations, TournamentTeamCreate, TournamentTeamInvite, TournamentTeamRespond, TournamentTeamManage, TournamentTeamRegister, TournamentCheckIn, TournamentMatchReady, TournamentOperationsAdmin, TournamentTeamSearch, TournamentNotifications, TournamentNotificationRead, MatchRouting, MatchJoin, VerifySignup, ResendSignup, GoogleCodeExchange, GuestSignup, FriendRoomCreate, FriendRoomList, FriendRoomJoin, FriendRoomUpdate, FriendRoomClose, DeleteAccount,
    FriendsList, FriendRequest, FriendRespond, FriendRemove, PresenceTouch, RoomInviteSend, RoomInviteList, RoomInviteAccept, MatchInviteSend, FriendRequestByNumber, BlockPlayer, UnblockPlayer, ReportPlayer, BlockedList, FriendRivalries, BringFriendRewards, BringFriendClaim, TableGiftSend, FriendNewspaper,
    FriendTablesList, FriendTableCreate, FriendTableAdd, FriendTableLeave, FriendTableRemove,
    DailyStatus, DailyClaim, DailyTaskClaim, AchievementClaims, AchievementClaim, PendingMatchRewards, SeasonStatus, SeasonClaim, RatingMine,
    AdStatus, AdBegin, AdResult,
    OfflineMatchBegin, OfflineMatchFinish,
    PushRegisterDevice, PushUnregisterDevice, PushSetPrefs,
    ClubHome, ClubList, ClubCreate, ClubJoin, ClubLeave, ClubKick, ClubMemories,
    ProfileRename, PasswordRecover,
    // Admin / GM powers (Docs/ADMIN_GM_PLAN.md). Keep AdminDashboard first and AdminListRecentMatches last:
    // UDominonlineAccountSubsystem::SendAdminRequest allows exactly this range, and only for a verified admin.
    AdminDashboard, AdminFindPlayers, AdminGetPlayer, AdminListReports, AdminResolveReport, AdminGameConfig,
    AdminAdjustCoins, AdminAdjustXp, AdminGrantItem, AdminRevokeItem, AdminUnlockAllMine, AdminUnlockAllFor,
    AdminRenamePlayer, AdminSendMessage, AdminSetBan, AdminUpsertAnnouncement, AdminEndAnnouncement,
    AdminSetWeeklyCup, AdminListCosmetics, AdminAuditLog, AdminListRecentMatches,
    // What every player sees of admin actions: global banner (also anon) and the personal inbox.
    NewsAnnouncements, NewsMyMessages, NewsMarkRead };
struct FDominonlineHttpResult { bool bConnected = false; int32 Status = 0; FString Json; int32 RetryAfterSeconds = 0; };
using FDominonlineHttpCompletion = TFunction<void(const FDominonlineHttpResult&)>;

class IDominonlineAccountTransport
{
public:
    virtual ~IDominonlineAccountTransport() = default;
    virtual TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString& Body,
        const FString& AccessToken, const FString& AuthUserId, FDominonlineHttpCompletion Completion) = 0;
};
// Only refresh tokens cross the persistence boundary. No password or chosen UUID.
class IDominonlineSessionStore
{
public:
    virtual ~IDominonlineSessionStore() = default;
    virtual bool Load(FString& RefreshToken) = 0;
    virtual bool Save(const FString& RefreshToken) = 0;
    virtual bool Clear() = 0;
};
// Short-lived OAuth state and PKCE verifier use a separate protected slot.
class IDominonlineOAuthFlowStore
{
public:
    virtual ~IDominonlineOAuthFlowStore() = default;
    virtual bool Load(FString& Record) = 0;
    virtual bool Save(const FString& Record) = 0;
    virtual bool Clear() = 0;
};
class IDominonlineOAuthBrowser
{
public:
    virtual ~IDominonlineOAuthBrowser() = default;
    virtual bool Open(const FString& AuthorizationUrl) = 0;
};

namespace DominonlineAccountServices
{
    DOMINONLINE_API TSharedRef<IDominonlineAccountTransport> Http(const UDominonlineAccountSettings& Settings);
    DOMINONLINE_API TSharedRef<IDominonlineSessionStore> ProtectedStore();
    DOMINONLINE_API TSharedRef<IDominonlineOAuthFlowStore> ProtectedOAuthStore();
    DOMINONLINE_API TSharedRef<IDominonlineOAuthBrowser> SystemBrowser(const UDominonlineAccountSettings& Settings);
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
    // An isolated encrypted slot; tests never read or overwrite the player's session.
    DOMINONLINE_API TSharedRef<IDominonlineSessionStore> ProtectedTestStore(const FGuid& Slot);
#endif
    DOMINONLINE_API FString Endpoint(EDominonlineAccountRequest Kind, const FString& AuthUserId);
}
