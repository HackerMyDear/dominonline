#include "AESGCMHandlerComponent.h"
#include "PlatformCryptoTypes.h"
#include "Modules/ModuleManager.h"

// Epic's AES-256-GCM implementation owns cryptography and IV generation.
// Its stock handler accepts plaintext even after EnableEncryption; managed
// connections must discard that downgrade once encryption has been activated.
class FDominonlineEncryptionHandler final : public FAESGCMHandlerComponent
{
public:
    // The engine declaration omits its module export. This implementation has
    // per-connection mutable crypto state and must never be shared in parallel.
    bool SupportsParallelConnectionOutgoing() const override { return false; }
    void Incoming(FIncomingPacketRef PacketRef) override
    {
        if (IsEncryptionEnabled() && PacketRef.Packet.GetNumBytes() > 0 && PacketRef.Packet.GetData()[0] == 0)
        {
            // UE sends the encryption ACK before enabling outgoing encryption.
            // A delayed plaintext bootstrap packet can therefore arrive after
            // activation. Never process it, but avoid closing a valid encrypted
            // connection just because that old packet arrived out of order.
            PacketRef.Packet.SetData(nullptr, 0);
            return;
        }
        FAESGCMHandlerComponent::Incoming(PacketRef);
    }
};

class FDominonlineTransportModule final : public FPacketHandlerComponentModuleInterface
{
public:
    TSharedPtr<HandlerComponent> CreateComponentInstance(FString& Options) override
    {
        return MakeShared<FDominonlineEncryptionHandler>();
    }
};

IMPLEMENT_MODULE(FDominonlineTransportModule, DominonlineTransport)

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlinePacketSecurityTest, "Dominonline.Server.Unit.PacketSecurity", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominonlinePacketSecurityTest::RunTest(const FString&)
{
    FDominonlineEncryptionHandler Sender, Receiver, Wrong;
    // IsValid() is unconditional in Epic's component. Initialize() requires an
    // owning PacketHandler, which standalone packet-level tests do not have.
    FEncryptionData Data;
    // Synthetic test material; never used by a network connection or shipped key path.
    Data.Key.Init(0xA5, 32);
    Sender.SetEncryptionData(Data); Receiver.SetEncryptionData(Data);
    Data.Key.Init(0x5A, 32); Wrong.SetEncryptionData(Data);
    Sender.EnableEncryption(); Receiver.EnableEncryption(); Wrong.EnableEncryption();
    uint8 Payload[] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
    FBitWriter Packet(1024 * 8);
    Packet.Serialize(Payload, sizeof(Payload));
    FOutPacketTraits OutTraits;
    Sender.Outgoing(Packet, OutTraits);
    TestFalse(TEXT("Encryption succeeds"), Packet.IsError());
    TestEqual(TEXT("GCM IV and tag overhead"), Packet.GetNumBytes(), static_cast<int64>(sizeof(Payload) + 28));
    TestTrue(TEXT("Encrypted marker"), Packet.GetData()[0] != 0);
    TestFalse(TEXT("Ciphertext differs from plaintext"), FMemory::Memcmp(Packet.GetData() + 28, Payload, sizeof(Payload)) == 0);
    TArray<uint8> Wire;
    Wire.Append(Packet.GetData(), Packet.GetNumBytes());
    TSharedPtr<const FInternetAddr> Address;
    FInPacketTraits InTraits;
    FBitReader Good(Wire.GetData(), Wire.Num() * 8);
    Receiver.Incoming({Good, Address, InTraits});
    TestTrue(TEXT("Roundtrip integrity"), !Good.IsError() && Good.GetNumBytes() == sizeof(Payload) && FMemory::Memcmp(Good.GetData(), Payload, sizeof(Payload)) == 0);
    FBitReader Incorrect(Wire.GetData(), Wire.Num() * 8);
    AddExpectedMessagePlain(TEXT("EVP_DecryptFinal_ex failed"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2);
    Wrong.Incoming({Incorrect, Address, InTraits});
    TestTrue(TEXT("Wrong key rejected"), Incorrect.IsError());
    Wire.Last() ^= 1;
    FBitReader Tampered(Wire.GetData(), Wire.Num() * 8);
    Receiver.Incoming({Tampered, Address, InTraits});
    TestTrue(TEXT("Modified ciphertext rejected"), Tampered.IsError());
    uint8 Plaintext[] = { 0, 0x11, 0x22 };
    FBitReader Downgrade(Plaintext, sizeof(Plaintext) * 8);
    Receiver.Incoming({Downgrade, Address, InTraits});
    TestTrue(TEXT("Plaintext discarded without processing or closing the connection"), !Downgrade.IsError() && Downgrade.GetNumBytes() == 0);
    return true;
}
#endif
