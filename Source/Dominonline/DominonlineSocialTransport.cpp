#include "DominoTransportSubsystem.h"
#include "DominoTransportProtocol.h"
#include "IWebSocket.h"

bool UDominoTransportSubsystem::SendSocialReaction(uint8 Id)
{
    const auto& View = MatchViewModel.GetView();
    if (!bWorkerSupportsSocial || Mode != EDominoTransportMode::CloudflareWebSocket ||
        !WebSocket.IsValid() || !WebSocket->IsConnected() || !HasCurrentCloudOwner() ||
        !View.bValid || View.LocalSeat < 0 || View.Status == TEXT("completed") || View.Status == TEXT("abandoned")) return false;
    const FString Frame = DominoTransportProtocol::BuildSocialReactionMessage(Id);
    if (Frame.IsEmpty()) return false;
    WebSocket->Send(Frame);
    return true;
}

bool UDominoTransportSubsystem::SendSocialGift(int32 Seat, const FString& Item, const FString& Receipt)
{
    if (!bWorkerSupportsSocial || Mode != EDominoTransportMode::CloudflareWebSocket ||
        !WebSocket.IsValid() || !WebSocket->IsConnected() || !HasCurrentCloudOwner() || !MatchViewModel.GetView().bValid) return false;
    const FString Frame = DominoTransportProtocol::BuildSocialGiftMessage(Seat, Item, Receipt);
    if (Frame.IsEmpty()) return false;
    WebSocket->Send(Frame); return true;
}

bool UDominoTransportSubsystem::SendSocialRematch(const FString& RoomId)
{
    const auto& View = MatchViewModel.GetView();
    if (Mode != EDominoTransportMode::CloudflareWebSocket || !TournamentSessionId.IsEmpty() ||
        !WebSocket.IsValid() || !WebSocket->IsConnected() || !HasCurrentCloudOwner() ||
        !View.bValid || View.LocalSeat < 0 || View.Status != TEXT("completed")) return false;
    const FString Frame = DominoTransportProtocol::BuildSocialRematchMessage(RoomId);
    if (Frame.IsEmpty() || RoomId == MatchId) return false;
    WebSocket->Send(Frame);
    return true;
}
