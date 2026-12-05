#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominoRematchSubsystem.generated.h"

class UDominoTransportSubsystem;
class UDominonlineAccountSubsystem;
class FJsonObject;

/** "Bir də oynayaq" for finished online tables.
 *  The first player who asks creates a fresh room on the Worker, tells the other seats over the
 *  still-open socket of the finished match (social "rematch_offer"), then everyone who accepts
 *  returns to the menu shell and joins that room. */
UCLASS()
class DOMINONLINE_API UDominoRematchSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    void Initialize(FSubsystemCollectionBase& Collection) override;
    void Deinitialize() override;

    /** True when the finished online match on screen can lead to a new table. */
    bool CanRematch() const;
    /** Another seat already opened the next table. */
    bool HasIncomingOffer() const;
    /** Name of the seat that opened the next table (may be empty). */
    FString GetOfferName() const;
    bool IsBusy() const { return bCreating; }
    /** Short status line for the result card; empty when there is nothing to say. */
    FString GetStatus() const { return Status; }

    /** Joins the offered table, or creates one and offers it. OnLeave runs once the caller should
     *  leave the result card (the join itself happens after the menu shell reloads). */
    void Request(TFunction<void()> OnLeave);

    /** Pure parser for a "social" frame; exposed for tests. */
    static bool ParseOffer(const TSharedPtr<FJsonObject>& Frame, FString& OutMatchId, int32& OutSeat, FString& OutRoomId);
    static bool ParseCreatedRoom(const FString& Body, FString& OutRoomId);
#if WITH_DEV_AUTOMATION_TESTS
    void InjectOfferForTest(const FString& MatchId, int32 Seat, const FString& RoomId);
    FString GetPendingRoomForTest() const { return PendingRoomId; }
#endif

private:
    void HandleFrame(const TSharedPtr<FJsonObject>& Frame);
    void HandlePostLoadMap(UWorld* World);
    bool TickPendingJoin(float DeltaTime);
    void SetPending(const FString& RoomId, bool bFriendsVsBots);
    UDominoTransportSubsystem* Transport() const;
    UDominonlineAccountSubsystem* Account() const;

    FDelegateHandle FrameHandle;
    FDelegateHandle PostLoadHandle;
    FTSTicker::FDelegateHandle JoinTicker;

    FString OfferMatchId;
    FString OfferRoomId;
    int32 OfferSeat = INDEX_NONE;

    FString PendingRoomId;
    bool bPendingFriendsVsBots = false;
    double PendingSince = 0;
    double NextJoinAttempt = 0;
    bool bCreating = false;
    FString Status;
};
