#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineAccountServices.h"
#include "Engine/EngineBaseTypes.h"
#include "Containers/Ticker.h"
#include "DominonlineFriendRoomSubsystem.generated.h"

class IHttpRequest;
class UDominonlineAccountSubsystem;

struct DOMINONLINE_API FDominonlineFriendRoom
{
    FString Id, Code, Name, HostDisplayName;
    int32 Players = 1;
    bool bInProgress = false;
    FDateTime Expires;
};

// Join credentials exist only while preparing the encrypted connection.
struct DOMINONLINE_API FDominonlineFriendRoomGrant
{
    FDominonlineFriendRoom Room;
    FString Host, Reference, KeyHex;
    int32 Port = 0;
};

namespace DominonlineFriendRoomProtocol
{
    DOMINONLINE_API bool ValidateInput(const FString& Name, const FString& Password, FString& Error);
    DOMINONLINE_API bool ParseRoom(const TSharedPtr<class FJsonObject>& Object, FDominonlineFriendRoom& Out);
    DOMINONLINE_API bool ParseList(const FString& Json, TArray<FDominonlineFriendRoom>& Out);
    DOMINONLINE_API bool ParseGrant(const FString& Json, FDominonlineFriendRoomGrant& Out);
    DOMINONLINE_API FString ErrorMessage(const FDominonlineHttpResult& Result);
    DOMINONLINE_API FString Invitation(const FDominonlineFriendRoom& Room);
}

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDominonlineFriendRoomsChanged);

UCLASS()
class DOMINONLINE_API UDominonlineFriendRoomSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    void Initialize(FSubsystemCollectionBase& Collection) override;
    void Deinitialize() override;
    void CreateRoom(const FString& Name, const FString& Password, const FString& HostAddressOverride = FString());
    void FetchRooms(const FString& Search = FString());
    void JoinRoom(const FString& Code, const FString& Password);
    /** Consumes an authenticated accept_room_invite grant through the existing encrypted join path. */
    bool JoinWithSocialGrant(const FString& GrantJson);
    void LeaveRoom();
    void OnLocalLobbyReady();
    bool IsBusy() const { return bBusy; }
    bool CanCancelRoomListRequest() const { return bBusy && bListingRooms; }
    bool CancelRoomListRequest();
    bool IsHosting() const { return bHosting && !CurrentRoom.Id.IsEmpty(); }
    const FString& GetStatusMessage() const { return StatusMessage; }
    FString ConsumeMenuError();
    const TArray<FDominonlineFriendRoom>& GetRooms() const { return Rooms; }
    const FDominonlineFriendRoom& GetHostedRoom() const { return CurrentRoom; }
    FString GetInvitation() const { return DominonlineFriendRoomProtocol::Invitation(CurrentRoom); }
    UPROPERTY(BlueprintAssignable) FDominonlineFriendRoomsChanged OnChanged;
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FDominoAutonomousPerfectionAccessor;
#endif
private:
    UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
    TArray<FDominonlineFriendRoom> Rooms;
    FDominonlineFriendRoom CurrentRoom;
    FString Owner, StatusMessage, PendingMenuError;
    bool bBusy = false, bListingRooms = false, bHosting = false, bConnecting = false, bHeartbeatBusy = false, bDirectoryClosed = false;
    int32 LastAdvertisedPlayers = 0;
    bool bLastAdvertisedPlaying = false;
    uint64 Generation = 0;
    double NextHeartbeat = 0;
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request, HeartbeatRequest;
    FTSTicker::FDelegateHandle Ticker;
    FDelegateHandle FailureHandle, TravelHandle;
    FDelegateHandle SocialLeaveHandle;
    FString PendingSocialGrant, PendingSocialGrantOwner;
    double SocialLeaveDeadline = 0;
    void ClearPendingSocialGrant();
    void HandleSocialLeaveFrame(const TSharedPtr<class FJsonObject>& Frame);
    UFUNCTION() void AccountChanged(EDominonlineAuthState State);
    bool Pulse(float DeltaTime);
    bool CanRequest();
    bool WaitForGuestSession(TFunction<void()> Resume);
    void Heartbeat();
    void SetMessage(const FString& Message);
    void CancelPending();
    void NetworkFailure(UWorld* World, class UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Error);
    void TravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error);
};
