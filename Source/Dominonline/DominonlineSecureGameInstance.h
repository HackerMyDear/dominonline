#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "DominonlineMatchSessionTypes.h"
#include "Engine/EngineBaseTypes.h"
#include "Containers/Ticker.h"
#include "DominonlineSecureGameInstance.generated.h"

class UPendingNetGame;

UCLASS()
class DOMINONLINE_API UDominonlineSecureGameInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    FString GetUdpPublicKey();
    FString SignUdpChallenge(const FString& Challenge) const;
    void AcceptUdpEnrollment(const FString& Session,const FString& Room,const FString& Match,int64 Epoch,const FString& Connection);
    bool BeginUdpRecovery(UWorld* World,ENetworkFailure::Type Type,const FString& Error);
    void FailUdpRecovery(const FString& Code);
    void UdpSnapshotApplied(int64 Revision);
    bool HasUdpBinding() const { return !UdpSession.IsEmpty(); }
    bool IsUdpRecovering() const { return bUdpRecovering; }
    bool CanConfirmUdpSnapshot() const { return !bUdpRecovering || UdpEpoch>UdpRecoveryEpoch; }
    int64 GetUdpEpoch() const { return UdpEpoch; }
    int64 GetUdpRevision() const { return UdpRevision; }
    const FString& GetUdpConnectionId() const { return UdpConnection; }
    const FString& GetUdpMatchId() const { return UdpMatch; }
    const FString& GetUdpRoomId() const { return UdpRoom; }
    const FString& GetUdpStatus() const { return UdpStatus; }
    const FString& GetUdpError() const { return UdpError; }
    int32 GetUdpReconnectAttempts() const { return UdpAttempts; }
    double GetUdpRecoveryRemaining() const;
    void Init() override;
    void Shutdown() override;
    bool PrepareEncryptedTravel(const FDomJoinAuthorization& Authorization);
    bool CreatePlayerHostedRoom(const FString& Host, int32 Port);
    bool PreparePlayerHostedRoomJoin(const FString& Host, int32 Port, const FString& EncryptionReference,
        const FString& EncryptionKeyHex, const FDateTime& Expiry, FString& OutTravelUrl, FString& OutError);
    void SetPlayerHostedRoomMetadata(const FString& Name, const FString& Code);
    const FString& GetPlayerHostedRoomName() const { return PlayerHostedRoomName; }
    const FString& GetPlayerHostedEncryptionReference() const { return Reference; }
    FString GetPlayerHostedEncryptionKeyHex() const;
    bool IsPlayerHostedRoom() const { return bPlayerHostedRoom; }
    bool IsHostingPlayerRoom() const { return bHostingPlayerRoom; }
    const FString& GetPlayerHostedRoomCode() const { return PlayerHostedRoomCode; }
    void ClearPlayerHostedRoom();
    void ClearEncryptionMaterial();
    /** Set by the match-end screen; the reloaded menu starts a fresh computer match once. */
    bool bRematchVsComputerPending = false;
    void ReceivedNetworkEncryptionToken(const FString& Token, const FOnEncryptionKeyResponse& Delegate) override;
    void ReceivedNetworkEncryptionAck(const FOnEncryptionKeyResponse& Delegate) override;
    EEncryptionFailureAction ReceivedNetworkEncryptionFailure(UNetConnection* Connection) override;
private:
    TArray<uint8> UdpPrivateKey;
    FString UdpPublicKey,UdpSession,UdpRoom,UdpMatch,UdpEndpoint,UdpConnection,UdpAccountOwner;
    FString UdpStatus,UdpError;
    int64 UdpEpoch=0,UdpRevision=0,UdpRecoveryEpoch=0;
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FDominoMaster7Accessor;
#endif
    int32 UdpAttempts=0;
    bool bUdpRecovering=false,bUdpAttemptInFlight=false;
    double UdpRecoveryDeadline=0,UdpNextAttempt=0,UdpAttemptDeadline=0;
    FTSTicker::FDelegateHandle UdpTicker;
    bool TickUdpRecovery(float Delta);
    void ForgetUdpReconnect();
    void PendingConnectionCreated(UPendingNetGame* Pending);
    FString Reference;
    TArray<uint8> Key;
    FDateTime Expires;
    FString PlayerHostedRoomCode;
    FString PlayerHostedRoomName;
    bool bPlayerHostedRoom = false;
    bool bHostingPlayerRoom = false;
    FDelegateHandle PendingHandle;
};
