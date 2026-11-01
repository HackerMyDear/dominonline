#pragma once
#include "CoreMinimal.h"
#include "DominoReconnect.generated.h"

class ADominoGameState;
struct FDominoTile;

/** Owner-only integrity barrier across GameState and PlayerState actor channels. */
USTRUCT()
struct FDominoOwnerRevision
{
    GENERATED_BODY()
    UPROPERTY() int32 Schema = 1;
    UPROPERTY() int64 Epoch = 0;
    UPROPERTY() int64 Revision = 0;
    UPROPERTY() FString Digest;
};

namespace DominoReconnect
{
    constexpr double ReservationSeconds = 90;
    constexpr double ChallengeSeconds = 10;
    DOMINONLINE_API bool NewKey(TArray<uint8>& Private, FString& Public);
    DOMINONLINE_API FString Sign(const TArray<uint8>& Private, const FString& Message);
    DOMINONLINE_API bool Verify(const FString& Public, const FString& Message, const FString& Signature);
    DOMINONLINE_API bool Hex(const FString& Value, int32 Length);
    DOMINONLINE_API FString Digest(const ADominoGameState& State, int32 Seat, const TArray<FDominoTile>& Hand);
}

/** Server-only connection session ownership. No client-supplied seat is accepted. */
class DOMINONLINE_API FDominoReconnectRegistry
{
public:
    struct FSession
    {
        FString Id, PublicKey, Room, Match, ActiveConnection, Name;
        FString Candidate, Nonce;
        int32 Seat = INDEX_NONE;
        int64 Epoch = 1, LastAction = 0;
        double ReservedUntil = 0, ChallengeUntil = 0;
    };
    FString Enroll(int32 Seat, const FString& Connection, const FString& PublicKey,
        const FString& Room, const FString& Match, const FString& Name);
    void Disconnect(const FString& Connection, double Now);
    bool CanResume(const FString& Id, const FString& Room, const FString& Match, double Now) const;
    bool Begin(const FString& Id, const FString& Connection, const FString& Room, const FString& Match,
        double Now, FString& Challenge, int64& Epoch);
    bool Complete(const FString& Id, const FString& Connection, const FString& Signature, double Now);
    bool AcceptAction(const FString& Id, const FString& Connection, int64 Epoch, int64 Sequence,
        int64 Revision, int64 CurrentRevision);
    const FSession* Find(const FString& Id) const { return Sessions.Find(Id); }
    const FSession* ForConnection(const FString& Connection) const;
    static FString Message(const FSession& Session);
private:
    TMap<FString,FSession> Sessions;
};
