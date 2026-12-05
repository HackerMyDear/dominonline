#include "DominoRematchSubsystem.h"

#include "DominoText.h"
#include "DominoTransportProtocol.h"
#include "DominoTransportSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UObjectGlobals.h"

namespace
{
    // A pending join is dropped when the menu shell never becomes ready.
    constexpr double PendingJoinLifetime = 30.0;
    constexpr double JoinRetrySeconds = 0.5;
}

void UDominoRematchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UDominoTransportSubsystem>();
    if (auto* T = Transport())
        FrameHandle = T->OnProtocolMessageReceived.AddUObject(this, &ThisClass::HandleFrame);
    PostLoadHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::HandlePostLoadMap);
}

void UDominoRematchSubsystem::Deinitialize()
{
    if (auto* T = Transport()) T->OnProtocolMessageReceived.Remove(FrameHandle);
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadHandle);
    if (JoinTicker.IsValid()) FTSTicker::GetCoreTicker().RemoveTicker(JoinTicker);
    JoinTicker.Reset();
    Super::Deinitialize();
}

UDominoTransportSubsystem* UDominoRematchSubsystem::Transport() const
{
    return GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
}

UDominonlineAccountSubsystem* UDominoRematchSubsystem::Account() const
{
    return GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
}

bool UDominoRematchSubsystem::ParseOffer(const TSharedPtr<FJsonObject>& Frame, FString& OutMatchId, int32& OutSeat, FString& OutRoomId)
{
    FString Type, SocialType;
    double Seat = -1;
    const TSharedPtr<FJsonObject>* Social = nullptr;
    if (!Frame || !Frame->TryGetStringField(TEXT("type"), Type) || Type != TEXT("social") ||
        !Frame->TryGetStringField(TEXT("matchId"), OutMatchId) || !Frame->TryGetNumberField(TEXT("seat"), Seat) ||
        !Frame->TryGetObjectField(TEXT("social"), Social) || !Social || !(*Social)->TryGetStringField(TEXT("type"), SocialType) ||
        SocialType != TEXT("rematch_offer") || !(*Social)->TryGetStringField(TEXT("roomId"), OutRoomId))
        return false;
    OutSeat = int32(Seat);
    return OutSeat >= 0 && OutSeat < 4 && DominoTransportProtocol::IsValidMatchId(OutRoomId) && OutRoomId != OutMatchId;
}

bool UDominoRematchSubsystem::ParseCreatedRoom(const FString& Body, FString& OutRoomId)
{
    TSharedPtr<FJsonObject> Object;
    return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body), Object) && Object &&
        Object->TryGetStringField(TEXT("matchId"), OutRoomId) && DominoTransportProtocol::IsValidMatchId(OutRoomId);
}

void UDominoRematchSubsystem::HandleFrame(const TSharedPtr<FJsonObject>& Frame)
{
    FString MatchId, RoomId;
    int32 Seat = INDEX_NONE;
    if (!ParseOffer(Frame, MatchId, Seat, RoomId)) return;
    const auto* T = Transport();
    if (!T) return;
    const auto& View = T->GetRemoteMatchView();
    // Our own echo, or an offer for a table that is no longer on screen.
    if (!View.bValid || View.MatchId != MatchId || Seat == View.LocalSeat) return;
    // The first offer wins so that every seat ends up at the same new table.
    if (OfferMatchId == MatchId && !OfferRoomId.IsEmpty()) return;
    OfferMatchId = MatchId;
    OfferRoomId = RoomId;
    OfferSeat = Seat;
}

bool UDominoRematchSubsystem::CanRematch() const
{
    const auto* T = Transport();
    const auto* A = Account();
    if (!T || !A || T->GetTransportMode() != EDominoTransportMode::CloudflareWebSocket || T->IsTournamentSession()) return false;
    const auto& View = T->GetRemoteMatchView();
    if (!View.bValid || View.Status != TEXT("completed")) return false;
    // A spectator has no seat: it can only follow an offer from the finished table.
    if (View.LocalSeat < 0) return T->IsSpectating() && HasIncomingOffer();
    // Guests may only follow an offer; creating a room needs a signed-in account.
    return HasIncomingOffer() || A->IsReady();
}

bool UDominoRematchSubsystem::HasIncomingOffer() const
{
    const auto* T = Transport();
    return T && !OfferRoomId.IsEmpty() && T->GetRemoteMatchView().MatchId == OfferMatchId;
}

FString UDominoRematchSubsystem::GetOfferName() const
{
    const auto* T = Transport();
    if (!T || !HasIncomingOffer()) return FString();
    const auto& Seats = T->GetRemoteMatchView().Seats;
    return Seats.IsValidIndex(OfferSeat) ? Seats[OfferSeat].DisplayName : FString();
}

void UDominoRematchSubsystem::SetPending(const FString& RoomId, bool bFriendsVsBots)
{
    PendingRoomId = RoomId;
    bPendingFriendsVsBots = bFriendsVsBots;
    PendingSince = FPlatformTime::Seconds();
    NextJoinAttempt = 0;
}

void UDominoRematchSubsystem::Request(TFunction<void()> OnLeave)
{
    auto* T = Transport();
    if (!T || bCreating || !CanRematch()) return;
    const bool bFriendsVsBots = T->GetRemoteMatchView().bFriendsVsBots;
    if (HasIncomingOffer())
    {
        SetPending(OfferRoomId, bFriendsVsBots);
        if (OnLeave) OnLeave();
        return;
    }
    bCreating = true;
    Status = DominoText::String(TEXT("Opening a new table…"));
    const FString Body = bFriendsVsBots ? TEXT("{\"mode\":\"friends_vs_bots\"}") : TEXT("{}");
    const FString FinishedMatch = T->GetRemoteMatchView().MatchId;
    const auto Sent = T->SendAuthenticatedWorkerRequest(TEXT("POST"), TEXT("/matches"), Body,
        [WeakThis = TWeakObjectPtr<UDominoRematchSubsystem>(this), FinishedMatch, bFriendsVsBots, OnLeave = MoveTemp(OnLeave)]
        (bool bConnected, int32 StatusCode, const FString& Response)
        {
            auto* Self = WeakThis.Get();
            if (!Self) return;
            Self->bCreating = false;
            FString RoomId;
            auto* T = Self->Transport();
            if (!bConnected || StatusCode != 200 || !ParseCreatedRoom(Response, RoomId) || !T ||
                T->GetRemoteMatchView().MatchId != FinishedMatch)
            {
                Self->Status = DominoText::String(TEXT("Could not open a new table. Try again."));
                return;
            }
            // A lost offer is not fatal: the creator still reaches the new lobby and can invite.
            T->SendSocialRematch(RoomId);
            Self->Status.Reset();
            Self->SetPending(RoomId, bFriendsVsBots);
            // Give the socket a moment to flush the offer before the shell reload closes it.
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([OnLeave](float)
            {
                if (OnLeave) OnLeave();
                return false;
            }), 0.4f);
        });
    if (!Sent)
    {
        bCreating = false;
        Status = DominoText::String(TEXT("Could not open a new table. Try again."));
    }
}

void UDominoRematchSubsystem::HandlePostLoadMap(UWorld* World)
{
    OfferMatchId.Reset();
    OfferRoomId.Reset();
    OfferSeat = INDEX_NONE;
    Status.Reset();
    if (PendingRoomId.IsEmpty() || JoinTicker.IsValid()) return;
    JoinTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::TickPendingJoin), JoinRetrySeconds);
}

bool UDominoRematchSubsystem::TickPendingJoin(float)
{
    const double Now = FPlatformTime::Seconds();
    if (PendingRoomId.IsEmpty() || Now - PendingSince > PendingJoinLifetime)
    {
        PendingRoomId.Reset();
        JoinTicker.Reset();
        return false;
    }
    auto* T = Transport();
    auto* A = Account();
    if (!T || !A || T->GetTransportMode() != EDominoTransportMode::Udp) return true;
    const bool bStarted = bPendingFriendsVsBots
        ? A->BeginFriendsVsBots(PendingRoomId, false)
        : A->BeginCloudflareOnline(T->GetConfiguredOnlineBaseUrl(), PendingRoomId, false);
    if (!bStarted) return true;
    PendingRoomId.Reset();
    JoinTicker.Reset();
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
void UDominoRematchSubsystem::InjectOfferForTest(const FString& MatchId, int32 Seat, const FString& RoomId)
{
    OfferMatchId = MatchId;
    OfferSeat = Seat;
    OfferRoomId = RoomId;
}
#endif
