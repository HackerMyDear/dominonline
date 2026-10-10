#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "DominonlineMatchSessionTypes.h"
#include "DominonlineSecureGameInstance.generated.h"

class UPendingNetGame;

UCLASS()
class DOMINONLINE_API UDominonlineSecureGameInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    void Init() override;
    void Shutdown() override;
    bool PrepareEncryptedTravel(const FDomJoinAuthorization& Authorization);
    void ClearEncryptionMaterial();
    void ReceivedNetworkEncryptionToken(const FString& Token, const FOnEncryptionKeyResponse& Delegate) override;
    void ReceivedNetworkEncryptionAck(const FOnEncryptionKeyResponse& Delegate) override;
    EEncryptionFailureAction ReceivedNetworkEncryptionFailure(UNetConnection* Connection) override;
private:
    void PendingConnectionCreated(UPendingNetGame* Pending);
    FString Reference;
    TArray<uint8> Key;
    FDateTime Expires;
    FDelegateHandle PendingHandle;
};
