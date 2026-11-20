#include "Misc/AutomationTest.h"
#include "DominonlineFriendRoomSubsystem.h"
#include "DominonlineSecureGameInstance.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace DominonlineFriendRoomTestInternal
{
    const FString RoomId = TEXT("11111111-1111-4111-8111-111111111111");
    const FString RoomName = TEXT("Dostların masası");
    const FString Code = TEXT("ABC234");
    const FString Reference = FString::ChrN(32, TEXT('b'));
    const FString KeyHex = FString::ChrN(64, TEXT('a'));

    FString Json(const TSharedRef<FJsonObject>& Object)
    {
        FString Result;
        const auto Writer = TJsonWriterFactory<>::Create(&Result);
        FJsonSerializer::Serialize(Object, Writer);
        return Result;
    }

    TSharedRef<FJsonObject> Room()
    {
        const auto Object = MakeShared<FJsonObject>();
        Object->SetStringField(TEXT("id"), RoomId);
        Object->SetStringField(TEXT("name"), RoomName);
        Object->SetStringField(TEXT("code"), Code);
        Object->SetStringField(TEXT("expires_at"), (FDateTime::UtcNow() + FTimespan::FromMinutes(1)).ToIso8601());
        return Object;
    }

    TSharedRef<FJsonObject> Summary()
    {
        const auto Object = Room();
        Object->SetNumberField(TEXT("player_count"), 2);
        Object->SetStringField(TEXT("status"), TEXT("open"));
        Object->SetStringField(TEXT("host_display_name"), TEXT("Rəşad"));
        return Object;
    }

    TSharedRef<FJsonObject> GrantJson()
    {
        const auto Object = Room();
        Object->SetStringField(TEXT("host"), TEXT("192.168.1.20"));
        Object->SetNumberField(TEXT("port"), 7777);
        Object->SetStringField(TEXT("encryption_reference"), Reference);
        Object->SetStringField(TEXT("encryption_key"), KeyHex);
        return Object;
    }

    FString List(const TSharedRef<FJsonObject>& SummaryObject)
    {
        const auto Object = MakeShared<FJsonObject>();
        Object->SetArrayField(TEXT("rooms"), { MakeShared<FJsonValueObject>(SummaryObject) });
        return Json(Object);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFriendRoomInputValidation,
    "Dominonline.FriendRooms.Unit.InputValidation",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FFriendRoomInputValidation::RunTest(const FString&)
{
    using namespace DominonlineFriendRoomProtocol;
    FString Error;
    TestTrue(TEXT("Unicode room names and simple passwords are accepted"),
        ValidateInput(TEXT("Dostların masası"), TEXT("1234"), Error));
    TestTrue(TEXT("Single-character room name is accepted"), ValidateInput(TEXT("Ə"), TEXT("1234"), Error));
    TestTrue(TEXT("Maximum room-name and password lengths are accepted"),
        ValidateInput(FString::ChrN(40, TEXT('x')), FString::ChrN(32, TEXT('4')), Error));
    for (const FString& Password : { FString(), FString(TEXT("123")), FString::ChrN(33, TEXT('4')), FString(TEXT("12\n34")) })
    {
        TestFalse(TEXT("Invalid password length or controls are rejected"), ValidateInput(TEXT("Dostlar"), Password, Error));
        TestFalse(TEXT("Rejected password gets a useful message"), Error.IsEmpty());
    }
    for (const FString& Name : { FString(), FString(TEXT("   ")), FString::ChrN(41, TEXT('x')), FString(TEXT("Dost\nlar")) })
        TestFalse(TEXT("Empty, oversized, and control-containing names are rejected"), ValidateInput(Name, TEXT("1234"), Error));
    // bcrypt compares only the first 72 UTF-8 bytes. This 32-character password
    // must not be accepted with a silently truncated suffix.
    TestFalse(TEXT("UTF-8 passwords above bcrypt's byte limit are rejected"),
        ValidateInput(TEXT("Dostlar"), FString::ChrN(32, TCHAR(0x754C)), Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFriendRoomSummaryParsing,
    "Dominonline.FriendRooms.Unit.SummaryParsing",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FFriendRoomSummaryParsing::RunTest(const FString&)
{
    using namespace DominonlineFriendRoomTestInternal;
    using namespace DominonlineFriendRoomProtocol;
    FDominonlineFriendRoom Parsed;
    TestTrue(TEXT("Minimal create/grant room metadata parses"), ParseRoom(Room(), Parsed));
    TArray<FDominonlineFriendRoom> Rooms;
    TestTrue(TEXT("Public summary parses its count and host display name"),
        ParseList(List(Summary()), Rooms) && Rooms.Num() == 1 && Rooms[0].Players == 2 && Rooms[0].HostDisplayName == TEXT("Rəşad"));
    auto Object = Summary();
    Object->SetStringField(TEXT("status"), TEXT("playing"));
    TestTrue(TEXT("Playing summary keeps match status"), ParseList(List(Object), Rooms) && Rooms.Num() == 1 && Rooms[0].bInProgress);
    for (const double Count : { -1.0, 0.0, 2.5, 5.0 })
    {
        Object = Summary();
        Object->SetNumberField(TEXT("player_count"), Count);
        TestFalse(TEXT("Out-of-range and fractional player counts are rejected"), ParseList(List(Object), Rooms));
    }
    Object = Summary();
    Object->SetStringField(TEXT("player_count"), TEXT("2"));
    TestFalse(TEXT("String count is not treated as a number"), ParseList(List(Object), Rooms));
    Object = Summary();
    Object->RemoveField(TEXT("player_count"));
    TestFalse(TEXT("Public summary requires a player count"), ParseList(List(Object), Rooms));
    Object = Summary();
    Object->SetStringField(TEXT("status"), TEXT("closed"));
    TestFalse(TEXT("Unavailable room status is rejected"), ParseList(List(Object), Rooms));
    Object = Summary();
    Object->RemoveField(TEXT("status"));
    TestFalse(TEXT("Public summary requires a status"), ParseList(List(Object), Rooms));
    Object = Summary();
    Object->SetStringField(TEXT("code"), TEXT("ABC0DE"));
    TestFalse(TEXT("Invitation codes reject ambiguous/outside-alphabet characters"), ParseList(List(Object), Rooms));
    Object = Summary();
    Object->SetStringField(TEXT("id"), TEXT("untrusted-room-id"));
    TestFalse(TEXT("Malformed room identities are rejected"), ParseList(List(Object), Rooms));
    Object = Summary();
    Object->SetStringField(TEXT("expires_at"), (FDateTime::UtcNow() - FTimespan::FromMinutes(1)).ToIso8601());
    TestFalse(TEXT("Expired advertisements are rejected"), ParseList(List(Object), Rooms));
    TestFalse(TEXT("Non-object entries cannot become room summaries"), ParseList(TEXT("{\"rooms\":[null]}"), Rooms));
    TestFalse(TEXT("Backend errors cannot masquerade as room lists"), ParseList(TEXT("{\"error\":\"friend_room_auth_required\"}"), Rooms));
    TestTrue(TEXT("An empty directory is valid"), ParseList(TEXT("{\"rooms\":[]}"), Rooms) && Rooms.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFriendRoomGrantParsing,
    "Dominonline.FriendRooms.Unit.GrantParsing",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FFriendRoomGrantParsing::RunTest(const FString&)
{
    using namespace DominonlineFriendRoomTestInternal;
    using namespace DominonlineFriendRoomProtocol;
    FDominonlineFriendRoomGrant Parsed;
    TestTrue(TEXT("Join response parses without list-only summary fields"),
        ParseGrant(Json(GrantJson()), Parsed) && Parsed.Room.Id == RoomId && Parsed.Port == 7777 && Parsed.Reference == Reference && Parsed.KeyHex == KeyHex);
    auto Object = GrantJson();
    Object->SetStringField(TEXT("host"), TEXT("room.example.com"));
    TestTrue(TEXT("A hostname endpoint is accepted"), ParseGrant(Json(Object), Parsed));
    for (const TCHAR* Host : { TEXT("https://room.example.com"), TEXT("192.168.1.20:7777"),
        TEXT("room.example.com/path"), TEXT("room.example.com?listen"), TEXT("host example.com"), TEXT("[::1]") })
    {
        Object = GrantJson();
        Object->SetStringField(TEXT("host"), Host);
        TestFalse(TEXT("Malformed endpoint cannot inject travel options"), ParseGrant(Json(Object), Parsed));
    }
    for (const double Port : { 0.0, 1023.0, 7777.5, 65536.0 })
    {
        Object = GrantJson();
        Object->SetNumberField(TEXT("port"), Port);
        TestFalse(TEXT("Malformed port is rejected"), ParseGrant(Json(Object), Parsed));
    }
    for (const TCHAR* Field : { TEXT("encryption_reference"), TEXT("encryption_key") })
    {
        Object = GrantJson();
        Object->RemoveField(Field);
        TestFalse(TEXT("Grant requires complete encryption material"), ParseGrant(Json(Object), Parsed));
        Object = GrantJson();
        Object->SetStringField(Field, TEXT("invalid?listen"));
        TestFalse(TEXT("Encryption material rejects travel injection"), ParseGrant(Json(Object), Parsed));
    }
    Object = GrantJson();
    Object->SetStringField(TEXT("encryption_key"), FString::ChrN(64, TEXT('A')));
    TestFalse(TEXT("Encryption key requires canonical lowercase hex"), ParseGrant(Json(Object), Parsed));
    Object = GrantJson();
    Object->SetStringField(TEXT("encryption_reference"), FString::ChrN(31, TEXT('b')));
    TestFalse(TEXT("Reference length is checked"), ParseGrant(Json(Object), Parsed));
    Object = GrantJson();
    Object->SetStringField(TEXT("expires_at"), (FDateTime::UtcNow() - FTimespan::FromSeconds(1)).ToIso8601());
    TestFalse(TEXT("Expired grants are rejected before travel"), ParseGrant(Json(Object), Parsed));
    Object = GrantJson();
    Object->SetStringField(TEXT("expires_at"), (FDateTime::UtcNow() + FTimespan::FromHours(9)).ToIso8601());
    TestFalse(TEXT("Grants cannot exceed the room lifetime"), ParseGrant(Json(Object), Parsed));
    TestFalse(TEXT("Wrong password response cannot produce a grant"), ParseGrant(TEXT("{\"error\":\"friend_room_wrong_password\"}"), Parsed));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFriendRoomInvitationDisclosure,
    "Dominonline.FriendRooms.Unit.InvitationDisclosure",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FFriendRoomInvitationDisclosure::RunTest(const FString&)
{
    using namespace DominonlineFriendRoomTestInternal;
    using namespace DominonlineFriendRoomProtocol;
    auto Object = Summary();
    Object->SetStringField(TEXT("password"), TEXT("test-private-password"));
    Object->SetStringField(TEXT("encryption_key"), KeyHex);
    Object->SetStringField(TEXT("encryption_reference"), Reference);
    Object->SetStringField(TEXT("host"), TEXT("private-host.example.com"));
    TArray<FDominonlineFriendRoom> Rooms;
    if (!TestTrue(TEXT("Public parser ignores fields outside the summary schema"), ParseList(List(Object), Rooms) && Rooms.Num() == 1)) return false;
    const FString Invite = Invitation(Rooms[0]);
    TestTrue(TEXT("Friendly invite includes the room name and short code"), Invite.Contains(RoomName) && Invite.Contains(Code));
    for (const FString& Secret : { KeyHex, Reference, FString(TEXT("test-private-password")), FString(TEXT("private-host.example.com")), RoomId })
        TestFalse(TEXT("Invitation does not disclose transport or password data"), Invite.Contains(Secret));
    TestFalse(TEXT("No legacy raw-key invite is produced"), Invite.Contains(TEXT("DML1|")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFriendRoomSecureTransportMaterial,
    "Dominonline.FriendRooms.Unit.SecureTransportMaterial",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FFriendRoomSecureTransportMaterial::RunTest(const FString&)
{
    using namespace DominonlineFriendRoomTestInternal;
    // Do not call Init(): these checks must not subscribe to global networking
    // delegates or interfere with an Editor's active connection.
    TStrongObjectPtr<UDominonlineSecureGameInstance> Instance(NewObject<UDominonlineSecureGameInstance>());
    TestTrue(TEXT("Host creates encryption material"), Instance->CreatePlayerHostedRoom(TEXT("192.168.1.20"), 7777));
    TestTrue(TEXT("Host key and reference have the expected size"),
        Instance->GetPlayerHostedEncryptionKeyHex().Len() == 64 && Instance->GetPlayerHostedEncryptionReference().Len() == 32);
    Instance->SetPlayerHostedRoomMetadata(RoomName, Code);
    TestEqual(TEXT("Stored invite is the short public code"), Instance->GetPlayerHostedRoomCode(), Code);
    TestEqual(TEXT("Stored room name supports Unicode"), Instance->GetPlayerHostedRoomName(), RoomName);
    const FString FirstKey = Instance->GetPlayerHostedEncryptionKeyHex();
    const FString FirstReference = Instance->GetPlayerHostedEncryptionReference();
    TestTrue(TEXT("A newly hosted room gets independent material"), Instance->CreatePlayerHostedRoom(TEXT("192.168.1.20"), 7777));
    TestTrue(TEXT("New room does not reuse the old key or reference"),
        Instance->GetPlayerHostedEncryptionKeyHex() != FirstKey && Instance->GetPlayerHostedEncryptionReference() != FirstReference);
    FString TravelUrl, Error;
    const FDateTime Future = FDateTime::UtcNow() + FTimespan::FromMinutes(1);
    TestTrue(TEXT("Guest prepares encrypted connection from a valid grant"),
        Instance->PreparePlayerHostedRoomJoin(TEXT("192.168.1.20"), 7777, Reference, KeyHex, Future, TravelUrl, Error));
    TestTrue(TEXT("Travel points to host and carries the encryption reference"),
        TravelUrl.StartsWith(TEXT("192.168.1.20:7777")) && TravelUrl.Contains(TEXT("?EncryptionToken=") + Reference));
    TestFalse(TEXT("Travel URL excludes the encryption key"), TravelUrl.Contains(KeyHex));
    TestTrue(TEXT("Guest is not marked as host"), Instance->IsPlayerHostedRoom() && !Instance->IsHostingPlayerRoom());
    TestFalse(TEXT("Incorrect reference cannot become a connection URL"),
        Instance->PreparePlayerHostedRoomJoin(TEXT("192.168.1.20"), 7777, TEXT("bad?listen"), KeyHex, Future, TravelUrl, Error));
    TestTrue(TEXT("Rejected travel clears pending encryption and URL"),
        TravelUrl.IsEmpty() && Instance->GetPlayerHostedEncryptionKeyHex().IsEmpty() && Instance->GetPlayerHostedEncryptionReference().IsEmpty());
    TestFalse(TEXT("Expired material cannot start travel"),
        Instance->PreparePlayerHostedRoomJoin(TEXT("192.168.1.20"), 7777, Reference, KeyHex,
            FDateTime::UtcNow() - FTimespan::FromSeconds(1), TravelUrl, Error));
    TestTrue(TEXT("Valid material can be prepared after a failed attempt"),
        Instance->PreparePlayerHostedRoomJoin(TEXT("192.168.1.20"), 7777, Reference, KeyHex, Future, TravelUrl, Error));
    Instance->SetPlayerHostedRoomMetadata(RoomName, Code);
    Instance->ClearPlayerHostedRoom();
    TestTrue(TEXT("Room clear removes credentials, invite and state"),
        Instance->GetPlayerHostedEncryptionKeyHex().IsEmpty() && Instance->GetPlayerHostedEncryptionReference().IsEmpty()
        && Instance->GetPlayerHostedRoomCode().IsEmpty() && Instance->GetPlayerHostedRoomName().IsEmpty()
        && !Instance->IsPlayerHostedRoom() && !Instance->IsHostingPlayerRoom());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFriendRoomFriendlyErrors,
    "Dominonline.FriendRooms.Unit.FriendlyErrors",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FFriendRoomFriendlyErrors::RunTest(const FString&)
{
    const TPair<const TCHAR*, const TCHAR*> Cases[] = {
        {TEXT("friend_room_wrong_password"), TEXT("parolu yanlışdır")},
        {TEXT("friend_room_full"), TEXT("doludur")},
        {TEXT("friend_room_playing"), TEXT("oyun artıq başlayıb")},
        {TEXT("friend_room_unavailable"), TEXT("açıq deyil")},
        {TEXT("friend_room_rate_limited"), TEXT("Bir dəqiqə")},
        {TEXT("friend_room_already_hosting"), TEXT("açıq otağı var")},
        {TEXT("friend_room_auth_required"), TEXT("Yenidən daxil olun")}
    };
    for (const auto& Case : Cases)
    {
        FDominonlineHttpResult Result{true, 200, FString::Printf(TEXT("{\"error\":\"%s\"}"), Case.Key)};
        TestTrue(FString::Printf(TEXT("%s explains the recovery action"), Case.Key),
            DominonlineFriendRoomProtocol::ErrorMessage(Result).Contains(Case.Value));
    }
    TestTrue(TEXT("An expired HTTP session requests login"),
        DominonlineFriendRoomProtocol::ErrorMessage({true, 401, FString()}).Contains(TEXT("Yenidən daxil olun")));
    return true;
}
#endif
