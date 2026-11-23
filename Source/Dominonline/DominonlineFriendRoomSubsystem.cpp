#include "DominonlineFriendRoomSubsystem.h"
#include "DominoGuestFeature.h"
#include "DominoText.h"
#include "DominoBranding.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineSecureGameInstance.h"
#include "DominonlineTournamentTypes.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoGameMode.h"
#include "DominoPrototypeHUDWidget.h"
#include "DominoTransportSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/NetDriver.h"
#include "Interfaces/IHttpRequest.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    bool IsCode(const FString& Value)
    {
        if (Value.Len() != 6) return false;
        const FString Alphabet = TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");
        for (const TCHAR C : Value) if (!Alphabet.Contains(FString::Chr(C))) return false;
        return true;
    }
    bool HasControls(const FString& Value)
    {
        for (const TCHAR C : Value) if (C < 32 || C == 127) return true;
        return false;
    }
    bool IsHex(const FString& Value, int32 Count)
    {
        if (Value.Len() != Count) return false;
        for (const TCHAR C : Value) if (!((C >= 'a' && C <= 'f') || (C >= '0' && C <= '9'))) return false;
        return true;
    }
    bool IsSuccess(const FDominonlineHttpResult& Result)
    {
        auto Object = DominonlineTournamentProtocol::Object(Result.Json);
        return Result.bConnected && Result.Status == 200 && Object && !Object->HasField(TEXT("error"));
    }
}

bool DominonlineFriendRoomProtocol::ValidateInput(const FString& Name, const FString& Password, FString& Error)
{
    if (Name.TrimStartAndEnd().IsEmpty() || Name.TrimStartAndEnd().Len() > 40 || HasControls(Name))
    { Error = TEXT("Otağın adı 1–40 simvol olmalıdır."); return false; }
    const FTCHARToUTF8 Utf8(*Password);
    if (Password.Len() < 4 || Password.Len() > 32 || Utf8.Length() > 72 || HasControls(Password))
    { Error = TEXT("Otaq parolu 4–32 simvol olmalıdır. Məsələn: 1234."); return false; }
    Error.Empty(); return true;
}

bool DominonlineFriendRoomProtocol::ParseRoom(const TSharedPtr<FJsonObject>& Object, FDominonlineFriendRoom& Out)
{
    FDominonlineFriendRoom Room;
    FString Date;
    FGuid Id;
    if (!Object || !Object->TryGetStringField(TEXT("id"), Room.Id) || !FGuid::Parse(Room.Id, Id) || !Id.IsValid()
        || !Object->TryGetStringField(TEXT("code"), Room.Code) || !IsCode(Room.Code)
        || !Object->TryGetStringField(TEXT("name"), Room.Name) || Room.Name.IsEmpty() || Room.Name.Len() > 40
        || !Object->TryGetStringField(TEXT("expires_at"), Date) || !FDateTime::ParseIso8601(*Date, Room.Expires)
        || Room.Expires <= FDateTime::UtcNow() || Room.Expires > FDateTime::UtcNow() + FTimespan::FromHours(8)) return false;
    Object->TryGetStringField(TEXT("host_display_name"), Room.HostDisplayName);
    double Count = 1;
    const auto CountField = Object->TryGetField(TEXT("player_count"));
    if (CountField.IsValid() && CountField->Type != EJson::Number) return false;
    if (Object->HasField(TEXT("player_count")) && (!Object->TryGetNumberField(TEXT("player_count"), Count)
        || Count < 1 || Count > 4 || Count != FMath::FloorToDouble(Count))) return false;
    Room.Players = static_cast<int32>(Count);
    FString Status;
    Object->TryGetStringField(TEXT("status"), Status);
    Room.bInProgress = Status == TEXT("playing");
    Out = MoveTemp(Room); return true;
}

bool DominonlineFriendRoomProtocol::ParseList(const FString& Json, TArray<FDominonlineFriendRoom>& Out)
{
    auto Object = DominonlineTournamentProtocol::Object(Json);
    const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
    if (!Object || Object->HasField(TEXT("error")) || !Object->TryGetArrayField(TEXT("rooms"), Values) || Values->Num() > 100) return false;
    TArray<FDominonlineFriendRoom> Parsed;
    TSet<FString> Seen;
    for (const auto& Value : *Values)
    {
        if (!Value.IsValid() || Value->Type != EJson::Object) return false;
        const auto Row = Value->AsObject();
        FDominonlineFriendRoom Room;
        FString Status;
        if (!Row || !Row->HasField(TEXT("player_count")) || !Row->TryGetStringField(TEXT("status"), Status)
            || (Status != TEXT("open") && Status != TEXT("playing")) || !ParseRoom(Row, Room) || Seen.Contains(Room.Code)) return false;
        Seen.Add(Room.Code); Parsed.Add(MoveTemp(Room));
    }
    Out = MoveTemp(Parsed); return true;
}

bool DominonlineFriendRoomProtocol::ParseGrant(const FString& Json, FDominonlineFriendRoomGrant& Out)
{
    auto Object = DominonlineTournamentProtocol::Object(Json);
    FDominonlineFriendRoomGrant Grant;
    double Port;
    const auto PortField = Object.IsValid() ? Object->TryGetField(TEXT("port")) : nullptr;
    if (!PortField.IsValid() || PortField->Type != EJson::Number) return false;
    if (!Object || Object->HasField(TEXT("error")) || !ParseRoom(Object, Grant.Room)
        || !Object->TryGetStringField(TEXT("host"), Grant.Host) || !DomSessionProtocol::Host(Grant.Host)
        || !Object->TryGetNumberField(TEXT("port"), Port) || Port < 1024 || Port > 65535 || Port != FMath::FloorToDouble(Port)
        || !Object->TryGetStringField(TEXT("encryption_reference"), Grant.Reference) || !IsHex(Grant.Reference, 32)
        || !Object->TryGetStringField(TEXT("encryption_key"), Grant.KeyHex) || !IsHex(Grant.KeyHex, 64)) return false;
    Grant.Port = static_cast<int32>(Port); Out = MoveTemp(Grant); return true;
}

FString DominonlineFriendRoomProtocol::ErrorMessage(const FDominonlineHttpResult& Result)
{
    if (Result.Status == 401 || Result.Status == 403) return TEXT("Hesab sessiyası bitib. Yenidən daxil olun.");
    auto Object = DominonlineTournamentProtocol::Object(Result.Json);
    FString Code;
    if (Object) Object->TryGetStringField(TEXT("error"), Code);
    if (Code == TEXT("friend_room_wrong_password")) return TEXT("Otaq parolu yanlışdır. Yenidən yazın.");
    if (Code == TEXT("friend_room_full")) return TEXT("Otaq doludur. Dörd oyunçu artıq qoşulub.");
    if (Code == TEXT("friend_room_playing")) return TEXT("Bu otaqda oyun artıq başlayıb.");
    if (Code == TEXT("friend_room_unavailable")) return TEXT("Otaq açıq deyil. Siyahını yenilə və hostla əlaqə saxla.");
    if (Code == TEXT("friend_room_rate_limited")) return TEXT("Çox parol sınağı edildi. Bir dəqiqə sonra yenidən cəhd et.");
    if (Code == TEXT("friend_room_auth_required")) return TEXT("Hesab sessiyası bitib. Yenidən daxil olun.");
    if (Code == TEXT("friend_room_already_hosting")) return TEXT("Bu hesabın açıq otağı var. Otağı bağla və ya bir az sonra yenidən cəhd et.");
    if (Code == TEXT("friend_room_code_invalid")) return TEXT("Altı simvolluq otaq kodunu yoxla.");
    if (Code == TEXT("friend_room_address_invalid")) return TEXT("Bağlantı ünvanı düzgün IP və ya domen adı olmalıdır.");
    if (Code == TEXT("friend_room_password_invalid")) return TEXT("Otaq parolu 4–32 simvol olmalıdır.");
    if (Code == TEXT("friend_room_name_invalid")) return TEXT("Otağın adı 1–40 simvol olmalıdır.");
    return TEXT("Otaq xidməti ilə əlaqə alınmadı. İnterneti yoxla və yenidən cəhd et.");
}

FString DominonlineFriendRoomProtocol::Invitation(const FDominonlineFriendRoom& Room)
{
    if (Room.Name.IsEmpty() || !IsCode(Room.Code)) return FString();
    return DominoText::Format(TEXT("Dominonline — %s\nRoom code: %s\nOpen Join Friend in the game and enter the code and room password."), *Room.Name, *Room.Code);
}

void UDominonlineFriendRoomSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UDominonlineAccountSubsystem>();
    Account = GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
    Collection.InitializeDependency<UDominoTransportSubsystem>();
    SocialLeaveHandle = GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>()->OnProtocolMessageReceived.AddUObject(this, &ThisClass::HandleSocialLeaveFrame);
    Account->OnAuthStateChanged.AddUniqueDynamic(this, &ThisClass::AccountChanged);
    if (GEngine)
    {
        FailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &ThisClass::NetworkFailure);
        TravelHandle = GEngine->OnTravelFailure().AddUObject(this, &ThisClass::TravelFailure);
    }
    if (!IsRunningDedicatedServer()) Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::Pulse), 1.f);
}

void UDominonlineFriendRoomSubsystem::Deinitialize()
{
    if (auto* Transport = GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>()) Transport->OnProtocolMessageReceived.Remove(SocialLeaveHandle);
    LeaveRoom();
    FTSTicker::GetCoreTicker().RemoveTicker(Ticker);
    if (GEngine) { GEngine->OnNetworkFailure().Remove(FailureHandle); GEngine->OnTravelFailure().Remove(TravelHandle); }
    if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &ThisClass::AccountChanged);
    Account = nullptr; Super::Deinitialize();
}

void UDominonlineFriendRoomSubsystem::SetMessage(const FString& Message)
{ StatusMessage = Message; OnChanged.Broadcast(); }

FString UDominonlineFriendRoomSubsystem::ConsumeMenuError()
{
    FString Error = MoveTemp(PendingMenuError);
    PendingMenuError.Empty();
    return Error;
}

bool UDominonlineFriendRoomSubsystem::CanRequest()
{
    if (bBusy) return false;
    if (!Account || (!Account->IsReady() && !Account->IsOfflineGuest())) { SetMessage(TEXT("Əvvəlcə oyunçu hesabına daxil olun.")); return false; }
    if (!GetWorld() || GetWorld()->GetNetMode() != NM_Standalone)
    { SetMessage(TEXT("Otaq açmaq və ya seçmək üçün əsas menyuya qayıt.")); return false; }
    return true;
}

bool UDominonlineFriendRoomSubsystem::WaitForGuestSession(TFunction<void()> Resume)
{
    if (!Account->IsOfflineGuest() || Account->HasGuestFriendSession()) return false;
    bBusy = true;
    const uint64 Stamp = Generation;
    const TWeakObjectPtr<UDominonlineFriendRoomSubsystem> Weak(this);
    SetMessage(TEXT("Qonaq sessiyası açılır…"));
    Account->EnsureGuestFriendSession([Weak, Stamp, Resume = MoveTemp(Resume)](bool bOk)
    {
        if (!Weak.IsValid() || Weak->Generation != Stamp) return;
        Weak->bBusy = false;
        if (bOk) Resume();
        else Weak->SetMessage(TEXT("Qonaq sessiyası açılmadı. Yenidən cəhd et."));
    });
    return true;
}

void UDominonlineFriendRoomSubsystem::CreateRoom(const FString& Name, const FString& Password, const FString& HostAddressOverride)
{
    if (!CanRequest()) return;
    FString Error, Host;
    if (!DominonlineFriendRoomProtocol::ValidateInput(Name, Password, Error)) { SetMessage(Error); return; }
    if (WaitForGuestSession([this, Name, Password, HostAddressOverride]() { CreateRoom(Name, Password, HostAddressOverride); })) return;
    auto* PC = Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
    auto* Secure = Cast<UDominonlineSecureGameInstance>(GetGameInstance());
    if (!PC || !Secure || !PC->PreparePlayerHostedRoomFromMainMenu(Host, Error)) { SetMessage(Error); return; }
    if (!HostAddressOverride.TrimStartAndEnd().IsEmpty())
    {
        Host = HostAddressOverride.TrimStartAndEnd();
        if (!DomSessionProtocol::Host(Host)) { Secure->ClearPlayerHostedRoom(); SetMessage(TEXT("Bağlantı ünvanı düzgün IP və ya domen adı olmalıdır.")); return; }
    }
    auto Payload = MakeShared<FJsonObject>();
    Payload->SetStringField(TEXT("p_name"), Name.TrimStartAndEnd());
    Payload->SetStringField(TEXT("p_password"), Password);
    Payload->SetStringField(TEXT("p_host"), Host);
    Payload->SetNumberField(TEXT("p_port"), 7777);
    Payload->SetStringField(TEXT("p_encryption_reference"), Secure->GetPlayerHostedEncryptionReference());
    Payload->SetStringField(TEXT("p_encryption_key"), Secure->GetPlayerHostedEncryptionKeyHex());
    Owner = Account->GetProfile().UserId;
    bListingRooms = false; bBusy = true; SetMessage(TEXT("Otaq açılır…"));
    const uint64 Stamp = Generation;
    TWeakObjectPtr<UDominonlineFriendRoomSubsystem> Weak(this);
    Request = Account->SendFriendRoomRequest(EDominonlineAccountRequest::FriendRoomCreate, DominonlineTournamentProtocol::Write(Payload), [Weak,Stamp](const auto& Result)
    {
        if (!Weak.IsValid() || Weak->Generation != Stamp) return;
        Weak->Request.Reset();
        auto* GI = Cast<UDominonlineSecureGameInstance>(Weak->GetGameInstance());
        FDominonlineFriendRoom Room;
        if (!GI || !IsSuccess(Result) || !DominonlineFriendRoomProtocol::ParseRoom(DominonlineTournamentProtocol::Object(Result.Json), Room))
        { Weak->bBusy = false; if (GI) GI->ClearPlayerHostedRoom(); Weak->SetMessage(DominonlineFriendRoomProtocol::ErrorMessage(Result)); return; }
        Weak->CurrentRoom = Room; Weak->bHosting = true; Weak->bConnecting = true;
        GI->SetPlayerHostedRoomMetadata(Room.Name, Room.Code);
        auto* Controller = Cast<ADominoPlayerController>(Weak->GetGameInstance()->GetFirstLocalPlayerController());
        FString Failure;
        if (!Controller || !Controller->StartPreparedPlayerHostedRoom(Failure))
        { Weak->LeaveRoom(); Weak->SetMessage(Failure.IsEmpty() ? TEXT("Otağı açmaq mümkün olmadı.") : Failure); return; }
        Weak->SetMessage(TEXT("Otaq hazırlanır…"));
    });
}

void UDominonlineFriendRoomSubsystem::FetchRooms(const FString& Search)
{
    if (!CanRequest()) return;
    if (WaitForGuestSession([this, Search]() { FetchRooms(Search); })) return;
    auto Payload = MakeShared<FJsonObject>(); Payload->SetStringField(TEXT("p_search"), Search.TrimStartAndEnd().Left(40));
    bListingRooms = true; bBusy = true; SetMessage(TEXT("Otaqlar yüklənir…"));
    const uint64 Stamp = Generation; TWeakObjectPtr<UDominonlineFriendRoomSubsystem> Weak(this);
    Request = Account->SendFriendRoomRequest(EDominonlineAccountRequest::FriendRoomList, DominonlineTournamentProtocol::Write(Payload), [Weak,Stamp](const auto& Result)
    {
        if (!Weak.IsValid() || Weak->Generation != Stamp) return;
        Weak->Request.Reset(); Weak->bListingRooms = false; Weak->bBusy = false;
        TArray<FDominonlineFriendRoom> Parsed;
        if (IsSuccess(Result) && DominonlineFriendRoomProtocol::ParseList(Result.Json, Parsed))
        { Weak->Rooms = MoveTemp(Parsed); Weak->SetMessage(Weak->Rooms.IsEmpty() ? TEXT("Açıq otaq tapılmadı. Dostundan otaq kodunu istə.") : TEXT("Dostunun otağını seç və parolu yaz.")); }
        else { Weak->Rooms.Empty(); Weak->SetMessage(DominonlineFriendRoomProtocol::ErrorMessage(Result)); }
    });
}

void UDominonlineFriendRoomSubsystem::JoinRoom(const FString& Code, const FString& Password)
{
    if (!CanRequest()) return;
    const FString NormalCode = Code.TrimStartAndEnd().ToUpper();
    FString Error;
    if (!IsCode(NormalCode)) { SetMessage(TEXT("Altı simvolluq otaq kodunu yaz və ya siyahıdan otaq seç.")); return; }
    if (!DominonlineFriendRoomProtocol::ValidateInput(TEXT("room"), Password, Error)) { SetMessage(Error); return; }
    if (WaitForGuestSession([this, Code, Password]() { JoinRoom(Code, Password); })) return;
    auto Payload = MakeShared<FJsonObject>(); Payload->SetStringField(TEXT("p_code"), NormalCode); Payload->SetStringField(TEXT("p_password"), Password);
    Owner = Account->GetProfile().UserId;
    bListingRooms = false; bBusy = true; SetMessage(TEXT("Parol yoxlanılır…"));
    const uint64 Stamp = Generation; TWeakObjectPtr<UDominonlineFriendRoomSubsystem> Weak(this);
    Request = Account->SendFriendRoomRequest(EDominonlineAccountRequest::FriendRoomJoin, DominonlineTournamentProtocol::Write(Payload), [Weak,Stamp](const auto& Result)
    {
        if (!Weak.IsValid() || Weak->Generation != Stamp) return;
        Weak->Request.Reset();
        FDominonlineFriendRoomGrant Grant;
        auto* Secure = Cast<UDominonlineSecureGameInstance>(Weak->GetGameInstance());
        auto* PC = Weak->GetGameInstance()->GetFirstLocalPlayerController();
        FString TravelUrl, Error;
        if (!IsSuccess(Result) || !DominonlineFriendRoomProtocol::ParseGrant(Result.Json, Grant))
        { Weak->bBusy = false; Weak->SetMessage(DominonlineFriendRoomProtocol::ErrorMessage(Result)); return; }
        if (!PC || !Secure || !Secure->PreparePlayerHostedRoomJoin(Grant.Host, Grant.Port, Grant.Reference, Grant.KeyHex, Grant.Room.Expires, TravelUrl, Error))
        { Weak->bBusy = false; Weak->SetMessage(TEXT("Otağın bağlantısı təsdiqlənmədi. Yenidən cəhd et.")); return; }
        Grant.KeyHex.Empty();
        Weak->CurrentRoom = Grant.Room; Weak->bHosting = false; Weak->bConnecting = true;
        Secure->SetPlayerHostedRoomMetadata(Grant.Room.Name, Grant.Room.Code);
        Weak->SetMessage(TEXT("Dostunun otağına qoşulursan…"));
        if(auto* Brand=Weak->GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>())Brand->Begin(EDominoBrandDestination::Lobby,true);
        PC->ClientTravel(TravelUrl, TRAVEL_Absolute);
    });
}

bool UDominonlineFriendRoomSubsystem::CancelRoomListRequest()
{
    if (!bBusy || !bListingRooms) return false;
    ++Generation;
    if (Request.IsValid())
    {
        Request->OnProcessRequestComplete().Unbind();
        Request->CancelRequest();
        Request.Reset();
    }
    bListingRooms = false;
    bBusy = false;
    StatusMessage.Empty();
    OnChanged.Broadcast();
    return true;
}

bool UDominonlineFriendRoomSubsystem::JoinWithSocialGrant(const FString& Json)
{
    if (!Account || !Account->IsReady() || Account->IsOfflineGuest() || !GetWorld()) return false;
    auto* PC = Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
    const auto* State = PC ? PC->GetPresentationState() : nullptr;
    if (!PC || (!PC->IsShowingMainMenu() && (!State || State->GameplayPhase != EDominoGameplayPhase::WaitingForPlayers))) return false;
    FDominonlineFriendRoomGrant Grant;
    if (!DominonlineFriendRoomProtocol::ParseGrant(Json, Grant)) return false;
    auto* Transport = GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
    if (Transport && Transport->GetTransportMode() == EDominoTransportMode::CloudflareWebSocket)
    {
        if (!PendingSocialGrant.IsEmpty() || bBusy) return false;
        PendingSocialGrant = Json; PendingSocialGrantOwner = Account->GetProfile().UserId;
        SocialLeaveDeadline = FPlatformTime::Seconds() + 30.;
        FString LeaveError;
        if (!Transport->RequestOnlineLobbyLeave(LeaveError)) { ClearPendingSocialGrant(); return false; }
        bBusy = true; SetMessage(DominoText::String(TEXT("Leaving the current lobby before joining your friend…")));
        return true;
    }
    auto* Secure = Cast<UDominonlineSecureGameInstance>(GetGameInstance());
    if (!Secure) return false;
    if (!CurrentRoom.Id.IsEmpty()) LeaveRoom(); else CancelPending();
    FString TravelUrl, Error;
    if (!Secure->PreparePlayerHostedRoomJoin(Grant.Host, Grant.Port, Grant.Reference, Grant.KeyHex, Grant.Room.Expires, TravelUrl, Error)) return false;
    Grant.KeyHex.Empty(); Owner = Account->GetProfile().UserId; CurrentRoom = Grant.Room;
    bBusy = true; bHosting = false; bConnecting = true;
    Secure->SetPlayerHostedRoomMetadata(Grant.Room.Name, Grant.Room.Code);
    SetMessage(TEXT("Dostunun otağına qoşulursan…"));
    if (auto* Brand = GetGameInstance()->GetSubsystem<UDominoBrandTransitionSubsystem>()) Brand->Begin(EDominoBrandDestination::Lobby, true);
    PC->ClientTravel(TravelUrl, TRAVEL_Absolute);
    return true;
}

void UDominonlineFriendRoomSubsystem::ClearPendingSocialGrant()
{
    if (!PendingSocialGrant.IsEmpty()) FMemory::Memzero(PendingSocialGrant.GetCharArray().GetData(), PendingSocialGrant.GetCharArray().Num() * sizeof(TCHAR));
    PendingSocialGrant.Empty(); PendingSocialGrantOwner.Empty(); SocialLeaveDeadline = 0;
}

void UDominonlineFriendRoomSubsystem::HandleSocialLeaveFrame(const TSharedPtr<FJsonObject>&)
{
    if (PendingSocialGrant.IsEmpty()) return;
    auto* Transport = GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
    // Consume before the controller's next tick, which otherwise routes a normal leave to the main menu.
    if (!Transport || !Transport->ConsumeOnlineLobbyLeaveConfirmed()) return;
    if (!Account || !Account->IsReady()) return; // Pulse completes after a transient refresh.
    FString Grant = MoveTemp(PendingSocialGrant);
    const FString GrantOwner = PendingSocialGrantOwner;
    ClearPendingSocialGrant(); bBusy = false;
    if (Account->GetProfile().UserId != GrantOwner || !JoinWithSocialGrant(Grant)) SetMessage(DominoText::String(TEXT("Could not join the invited room. Request a new invitation.")));
    if (!Grant.IsEmpty()) FMemory::Memzero(Grant.GetCharArray().GetData(), Grant.GetCharArray().Num() * sizeof(TCHAR));
}

void UDominonlineFriendRoomSubsystem::CancelPending()
{
    ClearPendingSocialGrant();
    ++Generation;
    for (auto* Pending : { &Request, &HeartbeatRequest }) if (Pending->IsValid())
    { (*Pending)->OnProcessRequestComplete().Unbind(); (*Pending)->CancelRequest(); Pending->Reset(); }
    bBusy = false; bListingRooms = false; bHeartbeatBusy = false;
}

void UDominonlineFriendRoomSubsystem::LeaveRoom()
{
    const FString ClosingId = bHosting ? CurrentRoom.Id : FString();
    CancelPending();
    CurrentRoom = {}; bHosting = false; bConnecting = false; bDirectoryClosed = false;
    LastAdvertisedPlayers = 0; bLastAdvertisedPlaying = false; Owner.Empty(); StatusMessage.Empty();
    if (auto* Secure = Cast<UDominonlineSecureGameInstance>(GetGameInstance())) Secure->ClearPlayerHostedRoom();
    if (!ClosingId.IsEmpty() && Account && (Account->IsReady() || Account->HasGuestFriendSession()))
    {
        auto Payload = MakeShared<FJsonObject>(); Payload->SetStringField(TEXT("p_room_id"), ClosingId);
        Account->SendFriendRoomRequest(EDominonlineAccountRequest::FriendRoomClose, DominonlineTournamentProtocol::Write(Payload), [](const auto&) {});
    }
    OnChanged.Broadcast();
}

void UDominonlineFriendRoomSubsystem::OnLocalLobbyReady()
{
    if (!CurrentRoom.Id.IsEmpty() && IsHosting() && GetWorld() && GetWorld()->GetNetMode() == NM_ListenServer)
    { bConnecting = false; bBusy = false; NextHeartbeat = 0; SetMessage(TEXT("Otaq açıqdır. Dostlarına adı və qısa kodu göndər.")); Heartbeat(); }
}

bool UDominonlineFriendRoomSubsystem::Pulse(float)
{
    if (!PendingSocialGrant.IsEmpty())
    {
        auto* Transport = GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
        if (!Account || !Account->HasSession() || (Account->IsReady() && Account->GetProfile().UserId != PendingSocialGrantOwner) || FPlatformTime::Seconds() > SocialLeaveDeadline)
        { ClearPendingSocialGrant(); bBusy = false; SetMessage(DominoText::String(TEXT("Could not join the invited room. Request a new invitation."))); }
        else if (Account->IsReady() && Transport && Transport->GetTransportMode() == EDominoTransportMode::Udp)
        {
            Transport->ConsumeOnlineLobbyLeaveConfirmed();
            FString Grant = MoveTemp(PendingSocialGrant); ClearPendingSocialGrant(); bBusy = false;
            if (!JoinWithSocialGrant(Grant)) SetMessage(DominoText::String(TEXT("Could not join the invited room. Request a new invitation.")));
            if (!Grant.IsEmpty()) FMemory::Memzero(Grant.GetCharArray().GetData(), Grant.GetCharArray().Num() * sizeof(TCHAR));
        }
    }
    if (bConnecting && !bHosting && GetWorld() && GetWorld()->GetNetMode() == NM_Client)
    {
        auto* PC = GetGameInstance()->GetFirstLocalPlayerController();
        auto* PS = PC ? PC->GetPlayerState<ADominoPlayerState>() : nullptr;
        const auto* State=GetWorld()->GetGameState<ADominoGameState>();
        if (PS && ((PS->SeatIndex >= 0 && PS->SeatIndex < 4) || (State && State->bSeatSelectionLobby)))
        { bConnecting = false; bBusy = false; SetMessage(TEXT("Otağa qoşuldunuz. Host matçı başladacaq.")); }
    }
    if (IsHosting() && !bDirectoryClosed && GetWorld() && GetWorld()->GetNetMode() == NM_ListenServer)
    {
        const auto* Mode = GetWorld()->GetAuthGameMode<ADominoGameMode>();
        const bool Changed = Mode && (Mode->GetLobbyPlayerCount() != LastAdvertisedPlayers
            || (Mode->GetGameplayPhase() != EDominoGameplayPhase::WaitingForPlayers) != bLastAdvertisedPlaying);
        if (Changed || FPlatformTime::Seconds() >= NextHeartbeat) Heartbeat();
    }
    return true;
}

void UDominonlineFriendRoomSubsystem::Heartbeat()
{
    if (bDirectoryClosed || bHeartbeatBusy || !Account || !GetWorld() || GetWorld()->GetNetMode() != NM_ListenServer) return;
    if (Account->IsOfflineGuest() && !Account->HasGuestFriendSession())
    {
        NextHeartbeat = FPlatformTime::Seconds() + 20;
        auto Weak = TWeakObjectPtr<UDominonlineFriendRoomSubsystem>(this);
        Account->EnsureGuestFriendSession([Weak](bool bOk) { if (bOk && Weak.IsValid() && Weak->IsHosting()) Weak->Heartbeat(); });
        return;
    }
    if (!Account->IsReady() && !Account->HasGuestFriendSession()) return;
    auto* Mode = GetWorld()->GetAuthGameMode<ADominoGameMode>();
    if (!Mode || !GetWorld()->GetNetDriver()) return;
    NextHeartbeat = FPlatformTime::Seconds() + 20;
    LastAdvertisedPlayers = FMath::Clamp(Mode->GetLobbyPlayerCount(), 1, 4);
    bLastAdvertisedPlaying = Mode->GetGameplayPhase() != EDominoGameplayPhase::WaitingForPlayers;
    auto Payload = MakeShared<FJsonObject>(); Payload->SetStringField(TEXT("p_room_id"), CurrentRoom.Id);
    Payload->SetNumberField(TEXT("p_player_count"), LastAdvertisedPlayers);
    Payload->SetStringField(TEXT("p_status"), bLastAdvertisedPlaying ? TEXT("playing") : TEXT("open"));
    bHeartbeatBusy = true;
    const uint64 Stamp = Generation; TWeakObjectPtr<UDominonlineFriendRoomSubsystem> Weak(this);
    HeartbeatRequest = Account->SendFriendRoomRequest(EDominonlineAccountRequest::FriendRoomUpdate, DominonlineTournamentProtocol::Write(Payload), [Weak,Stamp](const auto& Result)
    {
        if (!Weak.IsValid() || Weak->Generation != Stamp) return;
        Weak->bHeartbeatBusy = false; Weak->HeartbeatRequest.Reset();
        if (!IsSuccess(Result))
        {
            FString Code;
            if (auto Object = DominonlineTournamentProtocol::Object(Result.Json)) Object->TryGetStringField(TEXT("error"), Code);
            if (Code == TEXT("friend_room_unavailable") || Code == TEXT("friend_room_owner_required"))
            {
                Weak->bDirectoryClosed = true; Weak->CurrentRoom.Code.Empty();
                if (auto* Secure = Cast<UDominonlineSecureGameInstance>(Weak->GetGameInstance()))
                    Secure->SetPlayerHostedRoomMetadata(Weak->CurrentRoom.Name, FString());
                const FString Message = TEXT("Otaq siyahıda bağlanıb. Yeni dost çağırmaq üçün menyuya qayıdıb otağı yenidən aç.");
                Weak->SetMessage(Message);
                if (auto* PC = Cast<ADominoPlayerController>(Weak->GetGameInstance()->GetFirstLocalPlayerController()))
                    if (auto* HUD = PC->GetPrototypeHUDWidget())
                    { HUD->SetRoomInviteCode(FString()); HUD->SetFeedbackText(Message); }
            }
            else { Weak->NextHeartbeat = FPlatformTime::Seconds() + 5; Weak->SetMessage(TEXT("Otaq siyahısı yenilənmədi. İnternet bağlantısını yoxla.")); }
        }
    });
}

void UDominonlineFriendRoomSubsystem::AccountChanged(EDominonlineAuthState State)
{
    if (!Account || !Account->HasSession() || (State == EDominonlineAuthState::Ready && !Owner.IsEmpty() && Owner != Account->GetProfile().UserId))
    {
        const bool HadActivity = bBusy || bConnecting || !CurrentRoom.Id.IsEmpty() || !Owner.IsEmpty();
        const bool WasConnected = GetWorld() && (bConnecting || (!CurrentRoom.Id.IsEmpty()
            && (GetWorld()->GetNetMode() == NM_ListenServer || GetWorld()->GetNetMode() == NM_Client)));
        LeaveRoom(); Rooms.Empty();
        if (HadActivity) SetMessage(TEXT("Otağa daxil olmaq üçün hesabına giriş et."));
        if (WasConnected)
        {
            PendingMenuError = StatusMessage;
            UGameplayStatics::OpenLevel(GetGameInstance(), FName(TEXT("/Game/Maps/CafeGameplay_V2")));
        }
    }
    else if (State != EDominonlineAuthState::Ready)
    {
        // Account refresh invalidates its pending callbacks. Cancel the old
        // heartbeat as well so the next refresh can advertise the active room.
        if (HeartbeatRequest.IsValid())
        { HeartbeatRequest->OnProcessRequestComplete().Unbind(); HeartbeatRequest->CancelRequest(); HeartbeatRequest.Reset(); }
        bHeartbeatBusy = false; NextHeartbeat = 0;
        if (bBusy && !bConnecting)
        {
            CancelPending();
            if (!IsHosting()) if (auto* Secure = Cast<UDominonlineSecureGameInstance>(GetGameInstance())) Secure->ClearPlayerHostedRoom();
            SetMessage(TEXT("Hesab sessiyası yenilənir. Bir az sonra yenidən cəhd et."));
        }
    }
}

void UDominonlineFriendRoomSubsystem::NetworkFailure(UWorld* World, UNetDriver*, ENetworkFailure::Type Type, const FString& Error)
{
    if (World && World->GetGameInstance() != GetGameInstance()) return;
    const auto* Runtime=Cast<UDominonlineSecureGameInstance>(GetGameInstance());
    const bool TransportRoom=Runtime && Runtime->IsPlayerHostedRoom();
    if(!bConnecting && CurrentRoom.Id.IsEmpty() && !TransportRoom)return;
    const bool LocalHost=IsHosting() || (Runtime && Runtime->IsHostingPlayerRoom());
    if (LocalHost && World && World->GetNetMode() == NM_ListenServer
        && (Type == ENetworkFailure::ConnectionLost || Type == ENetworkFailure::ConnectionTimeout || Type == ENetworkFailure::NetGuidMismatch || Type == ENetworkFailure::NetChecksumMismatch)) return;
    const bool HostFailed = LocalHost;
    if(!LocalHost)
        if(auto* Secure=Cast<UDominonlineSecureGameInstance>(GetGameInstance());Secure&&Secure->BeginUdpRecovery(World,Type,Error))
        {bConnecting=false;SetMessage(Secure->GetUdpStatus());return;}
    LeaveRoom();
    SetMessage(Error.Contains(TEXT("FRIEND_ROOM_FULL")) ? TEXT("Otaq doludur. Başqa otaq açın.")
        : Error.Contains(TEXT("FRIEND_ROOM_STARTED")) ? TEXT("Bu otaqda oyun artıq başlayıb.")
        : TEXT("Host otağı bağladı və ya bağlantı kəsildi. Otaq sessiyası bağlandı."));
    PendingMenuError = StatusMessage;
    if (HostFailed && World) UGameplayStatics::OpenLevel(GetGameInstance(), FName(TEXT("/Game/Maps/CafeGameplay_V2")));
}

void UDominonlineFriendRoomSubsystem::TravelFailure(UWorld* World, ETravelFailure::Type, const FString&)
{
    if ((World && World->GetGameInstance() != GetGameInstance()) || (!bConnecting && CurrentRoom.Id.IsEmpty())) return;
    LeaveRoom(); SetMessage(TEXT("Otağın xəritəsi açılmadı. Əsas menyudan yenidən cəhd et."));
    PendingMenuError = StatusMessage;
}
