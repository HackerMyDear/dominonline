#include "DominonlineSecureGameInstance.h"
#include "DominonlineMatchServerRuntime.h"
#include "DominoGameMode.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/NetworkDelegates.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"

void UDominonlineSecureGameInstance::Init()
{
    Super::Init();
    PendingHandle = FNetDelegates::OnPendingNetGameConnectionCreated.AddUObject(this, &ThisClass::PendingConnectionCreated);
    DomSessionProtocol::ProtectTravelLogs();
}

void UDominonlineSecureGameInstance::Shutdown()
{
    FNetDelegates::OnPendingNetGameConnectionCreated.Remove(PendingHandle);
    ClearEncryptionMaterial();
    Super::Shutdown();
}

void UDominonlineSecureGameInstance::ClearEncryptionMaterial()
{
    if (!Key.IsEmpty()) FMemory::Memzero(Key.GetData(), Key.Num());
    Key.Empty();
    Reference.Empty();
    Expires = FDateTime();
}

bool UDominonlineSecureGameInstance::PrepareEncryptedTravel(const FDomJoinAuthorization& Authorization)
{
    ClearEncryptionMaterial();
    if (!DomSessionProtocol::EncryptionReference(Authorization.EncryptionReference, Authorization.SessionId) ||
        !DomSessionProtocol::Token(Authorization.EncryptionKey) || Authorization.Expiry <= FDateTime::UtcNow()) return false;
    Key.SetNumUninitialized(32);
    HexToBytes(Authorization.EncryptionKey, Key.GetData());
    Reference = Authorization.EncryptionReference;
    Expires = Authorization.Expiry;
    return true;
}

void UDominonlineSecureGameInstance::PendingConnectionCreated(UPendingNetGame* Pending)
{
    // Preload decryption before the server can send an encrypted challenge
    // (Epic UE-95508). Only EncryptionAck enables client-side outgoing encryption.
    if (Pending && Pending->NetDriver && Pending->NetDriver->ServerConnection && Key.Num() == 32 &&
        Expires > FDateTime::UtcNow() && Pending->URL.GetOption(TEXT("EncryptionToken="), TEXT("")) == Reference)
    {
        FEncryptionData Data;
        Data.Key = Key;
        Pending->NetDriver->ServerConnection->SetEncryptionData(Data);
    }
}

void UDominonlineSecureGameInstance::ReceivedNetworkEncryptionToken(const FString& Token, const FOnEncryptionKeyResponse& Delegate)
{
    auto* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ADominoGameMode>() : nullptr;
    auto* Runtime = Mode ? Mode->GetMatchServerRuntime() : nullptr;
    if (!Runtime || !Runtime->IsManaged())
    {
        Delegate.ExecuteIfBound(FEncryptionKeyResponse(EEncryptionResponse::Failure, TEXT("MATCH_ENCRYPTION_REQUIRED")));
        return;
    }
    Runtime->ResolveEncryption(Token, Delegate);
}

void UDominonlineSecureGameInstance::ReceivedNetworkEncryptionAck(const FOnEncryptionKeyResponse& Delegate)
{
    FEncryptionKeyResponse Response(EEncryptionResponse::Failure, TEXT("MATCH_ENCRYPTION_EXPIRED"));
    if (Key.Num() == 32 && Expires > FDateTime::UtcNow())
    {
        Response.Response = EEncryptionResponse::Success;
        Response.ErrorMsg.Empty();
        Response.EncryptionData.Key = Key;
    }
    Delegate.ExecuteIfBound(Response);
    ClearEncryptionMaterial();
}

EEncryptionFailureAction UDominonlineSecureGameInstance::ReceivedNetworkEncryptionFailure(UNetConnection* Connection)
{
    return EEncryptionFailureAction::RejectConnection;
}
