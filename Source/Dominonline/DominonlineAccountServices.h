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
    UPROPERTY(Config) int32 MinimumPasswordLength = 8;
    static const UDominonlineAccountSettings& Get();
    bool IsValid() const;
};

enum class EDominonlineAccountRequest : uint8 { Signup, Login, Refresh, Profile, Logout, Role, Progression, ChangePassword, RewardLookup, RewardClaim, CosmeticsSnapshot, CosmeticsPurchase, CosmeticsEquip, CosmeticsUnequip, GiftLookup, GiftSend, GiftHistory, GiftRead, TournamentList, TournamentDetails, TournamentJoin, TournamentWithdraw, TournamentAdmin, TournamentFinalize, TournamentGenerate, TournamentRewardRetry, TournamentDispute, TournamentOperations, TournamentTeamCreate, TournamentTeamInvite, TournamentTeamRespond, TournamentTeamManage, TournamentTeamRegister, TournamentCheckIn, TournamentMatchReady, TournamentOperationsAdmin, TournamentTeamSearch, TournamentNotifications, TournamentNotificationRead, MatchRouting, MatchJoin };
struct FDominonlineHttpResult { bool bConnected = false; int32 Status = 0; FString Json; };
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

namespace DominonlineAccountServices
{
    DOMINONLINE_API TSharedRef<IDominonlineAccountTransport> Http(const UDominonlineAccountSettings& Settings);
    DOMINONLINE_API TSharedRef<IDominonlineSessionStore> ProtectedStore();
#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS
    // An isolated encrypted slot; tests never read or overwrite the player's session.
    DOMINONLINE_API TSharedRef<IDominonlineSessionStore> ProtectedTestStore(const FGuid& Slot);
#endif
    DOMINONLINE_API FString Endpoint(EDominonlineAccountRequest Kind, const FString& AuthUserId);
}
