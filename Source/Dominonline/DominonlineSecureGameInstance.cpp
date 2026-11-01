#include "DominonlineSecureGameInstance.h"
#include "DominoText.h"
#include "Misc/ConfigCacheIni.h"
#include "DominonlineMatchServerRuntime.h"
#include "DominoGameMode.h"
#include "DominoReconnect.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/NetworkDelegates.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "Misc/SecureHash.h"
#define UI UI_ST
THIRD_PARTY_INCLUDES_START
#include <openssl/rand.h>
THIRD_PARTY_INCLUDES_END
#undef UI

namespace
{
    bool IsLowerHex(const FString& Value, int32 ExpectedLength)
    {
        if (Value.Len() != ExpectedLength) return false;
        for (const TCHAR Character : Value)
        {
            if (!((Character >= TEXT('0') && Character <= TEXT('9')) ||
                (Character >= TEXT('a') && Character <= TEXT('f')))) return false;
        }
        return true;
    }

    bool IsRoomHost(const FString& Host)
    {
        if (Host.IsEmpty() || Host.Len() > 253 || Host.StartsWith(TEXT(".")) || Host.EndsWith(TEXT("."))) return false;
        for (const TCHAR Character : Host)
        {
            if (!((Character >= TEXT('a') && Character <= TEXT('z')) ||
                (Character >= TEXT('A') && Character <= TEXT('Z')) ||
                (Character >= TEXT('0') && Character <= TEXT('9')) ||
                Character == TEXT('.') || Character == TEXT('-'))) return false;
        }
        return true;
    }
}

void UDominonlineSecureGameInstance::Init()
{
    Super::Init();
    DominoText::Initialize(GGameUserSettingsIni);
    PendingHandle = FNetDelegates::OnPendingNetGameConnectionCreated.AddUObject(this, &ThisClass::PendingConnectionCreated);
    DomSessionProtocol::ProtectTravelLogs();
    UdpTicker=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this,&ThisClass::TickUdpRecovery),.25f);
}

void UDominonlineSecureGameInstance::Shutdown()
{
    FTSTicker::GetCoreTicker().RemoveTicker(UdpTicker);
    FNetDelegates::OnPendingNetGameConnectionCreated.Remove(PendingHandle);
    ClearPlayerHostedRoom();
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
    ClearPlayerHostedRoom();
    ClearEncryptionMaterial();
    if (!DomSessionProtocol::EncryptionReference(Authorization.EncryptionReference, Authorization.SessionId) ||
        !DomSessionProtocol::Token(Authorization.EncryptionKey) || Authorization.Expiry <= FDateTime::UtcNow()) return false;
    Key.SetNumUninitialized(32);
    HexToBytes(Authorization.EncryptionKey, Key.GetData());
    Reference = Authorization.EncryptionReference;
    Expires = Authorization.Expiry;
    return true;
}

bool UDominonlineSecureGameInstance::CreatePlayerHostedRoom(const FString& Host, int32 Port)
{
    ClearPlayerHostedRoom();
    ClearEncryptionMaterial();
    if (!IsRoomHost(Host) || Port < 1024 || Port > 65535) return false;

    Key.SetNumUninitialized(32);
    // Generate the complete AES key with the existing OpenSSL CSPRNG and
    // fail closed if the platform cannot provide secure random bytes.
    if (RAND_bytes(Key.GetData(), Key.Num()) != 1)
    {
        ClearEncryptionMaterial();
        return false;
    }

    Reference = FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
    Expires = FDateTime::UtcNow() + FTimespan::FromHours(8);
    bPlayerHostedRoom = true;
    bHostingPlayerRoom = true;
    return true;
}

bool UDominonlineSecureGameInstance::PreparePlayerHostedRoomJoin(
    const FString& Host, int32 Port, const FString& EncryptionReference, const FString& EncryptionKeyHex,
    const FDateTime& Expiry, FString& OutTravelUrl, FString& OutError)
{
    ClearPlayerHostedRoom();
    ClearEncryptionMaterial();
    OutTravelUrl.Empty();
    OutError.Empty();

    if (!IsRoomHost(Host) || Port < 1024 || Port > 65535 || !IsLowerHex(EncryptionReference, 32)
        || !IsLowerHex(EncryptionKeyHex, 64) || Expiry <= FDateTime::UtcNow()
        || Expiry > FDateTime::UtcNow() + FTimespan::FromHours(8))
    {
        OutError = TEXT("Otağın bağlantısı təsdiqlənmədi. Otağı yenidən seçin.");
        return false;
    }

    Reference = EncryptionReference;
    Key.SetNumUninitialized(32);
    HexToBytes(EncryptionKeyHex, Key.GetData());
    Expires = Expiry;
    bPlayerHostedRoom = true;
    bHostingPlayerRoom = false;
    UdpEndpoint=FString::Printf(TEXT("%s:%d"),*Host,Port);
    DomSessionProtocol::ProtectTravelLogs();
    OutTravelUrl = FString::Printf(TEXT("%s:%d?EncryptionToken=%s?DominoReconnectProtocol=1"), *Host, Port, *Reference);
    return true;
}

void UDominonlineSecureGameInstance::SetPlayerHostedRoomMetadata(const FString& Name, const FString& Code)
{
    PlayerHostedRoomName = Name;
    PlayerHostedRoomCode = Code;
}

FString UDominonlineSecureGameInstance::GetPlayerHostedEncryptionKeyHex() const
{
    return bHostingPlayerRoom && Key.Num() == 32 ? BytesToHexLower(Key.GetData(), Key.Num()) : FString();
}

void UDominonlineSecureGameInstance::ClearPlayerHostedRoom()
{
    ForgetUdpReconnect();
    PlayerHostedRoomCode.Empty();
    PlayerHostedRoomName.Empty();
    bPlayerHostedRoom = false;
    bHostingPlayerRoom = false;
    ClearEncryptionMaterial();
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
    if (Runtime && Runtime->IsManaged())
    {
        Runtime->ResolveEncryption(Token, Delegate);
        return;
    }

    if (bHostingPlayerRoom && PlayerHostedRoomCode.Len() == 6 && GetWorld() && GetWorld()->GetNetMode() == NM_ListenServer &&
        Token == Reference && Key.Num() == 32 && Expires > FDateTime::UtcNow())
    {
        FEncryptionKeyResponse Response(EEncryptionResponse::Success, FString());
        Response.EncryptionData.Key = Key;
        Delegate.ExecuteIfBound(Response);
        return;
    }

    Delegate.ExecuteIfBound(FEncryptionKeyResponse(EEncryptionResponse::Failure, TEXT("MATCH_ENCRYPTION_REQUIRED")));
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
    // Player-room recovery retains encryption only in memory until leave/expiry.
    if(!bPlayerHostedRoom)ClearEncryptionMaterial();
}

EEncryptionFailureAction UDominonlineSecureGameInstance::ReceivedNetworkEncryptionFailure(UNetConnection* Connection)
{
    return EEncryptionFailureAction::RejectConnection;
}
