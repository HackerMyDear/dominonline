#include "DominoPlayerController.h"
#include "DominoTransportSubsystem.h"
#include "DominoPlayerState.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

bool ADominoPlayerController::IsCloudOnline() const
{
    const auto* T=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>():nullptr;
    return T&&T->GetTransportMode()==EDominoTransportMode::CloudflareWebSocket;
}
void ADominoPlayerController::DispatchCharacterPresentationEvents(const ADominoGameState& State)
{
    FDominoPresentationState V;V.FromUdp(State);DispatchCharacterPresentationEvents(V);
}
const FDominoPresentationState* ADominoPlayerController::GetPresentationState() const
{
    if (VariantWidget) return nullptr;
    if(IsCloudOnline())
    {
        const auto* T=GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
        PresentationState.FromWorker(T->GetRemoteMatchView(),T->CanSubmitOnlineAction());
    }
    else if(const auto* S=GetWorld()?GetWorld()->GetGameState<ADominoGameState>():nullptr)PresentationState.FromUdp(*S);
    else return nullptr;
    return &PresentationState;
}
const FDominoPresentationPlayer* ADominoPlayerController::GetPresentationPlayer() const
{
    if (VariantWidget) return nullptr;
    if(IsCloudOnline())
    {
        const auto* T=GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
        PresentationPlayer.FromWorker(T->GetRemoteMatchView());
        // A spectator watches from seat 0's chair with no hand and no input ("İzlə").
        if(T->IsSpectating()){PresentationPlayer.SeatIndex=0;PresentationPlayer.DominoTeamIndex=0;PresentationPlayer.PrivateHand.Reset();}
    }
    else if(const auto* P=GetPlayerState<ADominoPlayerState>())PresentationPlayer.FromUdp(*P);
    else return nullptr;
    return &PresentationPlayer;
}
bool ADominoPlayerController::SubmitCloudAction(const TSharedRef<FJsonObject>& Action)
{
    auto* T=GetGameInstance()?GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>():nullptr;
    if(!IsCloudOnline()||!T)return false;
    FString Error;
    const bool Sent=T->SubmitAction(T->GetRemoteMatchView().StateVersion,FGuid::NewGuid().ToString(EGuidFormats::Digits),Action,Error);
    if(!Sent)ClientReceiveDominoActionFeedback(TEXT("Gediş göndərilmədi. Bağlantı və növbəni yoxlayın."),false);
    return Sent;
}
