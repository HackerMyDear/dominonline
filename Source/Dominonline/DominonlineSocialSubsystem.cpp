#include "DominonlineSocialSubsystem.h"
#include "DominoTransportSubsystem.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoPresentationAudio.h"
#include "DominoCharacterPresentation.h"
#include "DominoText.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Misc/ConfigCacheIni.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

void UDominonlineSocialSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UDominoTransportSubsystem>();
    Transport = GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
    TransportHandle = Transport->OnProtocolMessageReceived.AddUObject(this, &ThisClass::HandleSocialFrame);
    InitializeFriends(Collection);
    if (GConfig) GConfig->GetBool(TEXT("Dominonline.Social"), TEXT("HideReactions"), bHideReactions, GGameUserSettingsIni);
    if (!IsRunningDedicatedServer()) Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::Pulse), .1f);
}

void UDominonlineSocialSubsystem::Deinitialize()
{
    DeinitializeFriends();
    FTSTicker::GetCoreTicker().RemoveTicker(Ticker);
    if (Transport) Transport->OnProtocolMessageReceived.Remove(TransportHandle);
    Transport = nullptr; CupSound = nullptr;
    Super::Deinitialize();
}

const TCHAR* UDominonlineSocialSubsystem::ReactionText(uint8 Id)
{
    static const TCHAR* Texts[] = { TEXT("Well done!"), TEXT("Hurry up"), TEXT("Thanks, partner"), TEXT("What was that?"),
        TEXT("Good luck!"), TEXT("Yeah, yeah…"), TEXT("Nice move"), TEXT("Tea time!") };
    return DominoQuickReaction::IsValidId(Id) ? Texts[Id] : TEXT("");
}

bool UDominonlineSocialSubsystem::SendReaction(uint8 Id)
{
    if (!DominoQuickReaction::IsValidId(Id) || GetReactionCooldown() > 0 || bHideReactions) return false;
    auto* PC = Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
    const auto* Player = PC ? PC->GetPresentationPlayer() : nullptr;
    const auto* State = PC ? PC->GetPresentationState() : nullptr;
    if (!Player || !Player->HasValidSeat() || !State || PC->IsShowingMainMenu() || State->bMatchComplete) return false;
    ObservePresentation();
    if (State->bCloudflare)
    {
        if (!Transport || !Transport->SendSocialReaction(Id)) return false;
    }
    else if (GetWorld()->GetNetMode() != NM_Standalone)
    {
        auto* PS = PC->GetPlayerState<ADominoPlayerState>();
        if (!PS || !PS->bSeatConnected || PS->bBotControlled) return false;
        PS->ServerSendQuickReaction(PS->SeatIndex, Id);
    }
    else ReceiveReaction(Player->SeatIndex, Id);
    NextReaction = FPlatformTime::Seconds() + 3.;
    return true;
}

void UDominonlineSocialSubsystem::SetReactionsHidden(bool Hidden)
{
    bHideReactions = Hidden;
    if (Hidden) for (auto& Bubble : Bubbles) if (!Bubble.bGift) Bubble = {};
    if (GConfig)
    {
        GConfig->SetBool(TEXT("Dominonline.Social"), TEXT("HideReactions"), Hidden, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
}

void UDominonlineSocialSubsystem::MuteSeat(int32 Seat)
{
    if (Seat < 0 || Seat > 3) return;
    MutedSeats[Seat] = true; Bubbles[Seat] = {};
}

const FDominoSocialBubble* UDominonlineSocialSubsystem::GetBubble(int32 Seat) const
{
    return Seat >= 0 && Seat < 4 && (Bubbles[Seat].bGift || (!bHideReactions && !MutedSeats[Seat])) &&
        Bubbles[Seat].Until > FPlatformTime::Seconds() ? &Bubbles[Seat] : nullptr;
}

void UDominonlineSocialSubsystem::ReceiveReaction(int32 Seat, uint8 Id)
{
    if (Seat < 0 || Seat > 3 || !DominoQuickReaction::IsValidId(Id)) return;
    ObservePresentation();
    if (bHideReactions || MutedSeats[Seat]) return;
    Bubbles[Seat] = {DominoText::String(ReactionText(Id)), FPlatformTime::Seconds() + 2.5, Id};
    if (UWorld* World = GetWorld())
        for (TActorIterator<ADominoCharacterPresentation> It(World); It; ++It)
            if (It->GetAssignedSeatIndex() == Seat) It->TriggerSocialReaction(Id);
    if (Id == 7) PlayCupTap();
}

void UDominonlineSocialSubsystem::HandleSocialFrame(const TSharedPtr<FJsonObject>& Frame)
{
    FString Type;
    if (!Frame || !Frame->TryGetStringField(TEXT("type"), Type)) return;
    if (Type == TEXT("social_state"))
    {
        ObservePresentation();
        Frame->TryGetStringField(TEXT("matchId"), CloudSocialMatch);
        Frame->TryGetBoolField(TEXT("giftsEnabled"), bCloudGiftsEnabled);
        for (int32 Seat = 0; Seat < 4; ++Seat) { CloudUsers[Seat].Empty(); CloudGiftKeys[Seat].Empty(); }
        const TArray<TSharedPtr<FJsonValue>>* Seats = nullptr;
        if (Frame->TryGetArrayField(TEXT("seats"), Seats)) for (const auto& V : *Seats)
        {
            const auto O = V->AsObject(); const int32 Seat = int32(O->GetNumberField(TEXT("seat")));
            if (Seat >= 0 && Seat < 4) { CloudUsers[Seat] = O->GetStringField(TEXT("userId")); CloudGiftKeys[Seat] = O->GetStringField(TEXT("giftedDrinkKey")); }
        }
        return;
    }
    if (Type != TEXT("social")) return;
    const TSharedPtr<FJsonObject>* Social = nullptr;
    double Seat = 0, Id = 0;
    if (Frame->TryGetNumberField(TEXT("seat"), Seat) && Frame->TryGetObjectField(TEXT("social"), Social) && Social && (*Social)->TryGetStringField(TEXT("type"), Type))
    {
        if (Type == TEXT("reaction") && (*Social)->TryGetNumberField(TEXT("reactionId"), Id)) ReceiveReaction(int32(Seat), uint8(Id));
        else if (Type == TEXT("table_gift")) ReceiveTableGift(int32(Seat), int32((*Social)->GetNumberField(TEXT("toSeat"))), (*Social)->GetStringField(TEXT("itemKey")), (*Social)->GetStringField(TEXT("eventId")));
    }
}

void UDominonlineSocialSubsystem::ResetMatchScope()
{
    for (int32 Seat = 0; Seat < 4; ++Seat) { Bubbles[Seat] = {}; MutedSeats[Seat] = false; BotObservations[Seat] = {}; }
    NextReaction = 0; bObserved = false; ObservedPass = 0; ObservedTurn = INDEX_NONE; ObservedResult = 0;
    bCloudGiftsEnabled = false; CloudSocialMatch.Empty(); SeenGiftReceipts.Reset();
    for (int32 Seat = 0; Seat < 4; ++Seat) { CloudUsers[Seat].Empty(); CloudGiftKeys[Seat].Empty(); }
}

bool UDominonlineSocialSubsystem::Pulse(float)
{
    ObservePresentation();
    TickFriends();
    return true;
}

void UDominonlineSocialSubsystem::ObservePresentation()
{
    auto* PC = Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
    const auto* S = PC ? PC->GetPresentationState() : nullptr;
    if (!S || PC->IsShowingMainMenu()) { if (bObserved) ResetMatchScope(); return; }
    const FString Key = !S->AuthoritativeMatchId.IsEmpty() ? S->AuthoritativeMatchId : S->ReconnectRoomId;
    if (MatchWorld.Get() != GetWorld() || MatchScope != Key)
    { ResetMatchScope(); MatchWorld = GetWorld(); MatchScope = Key; }
    // Bot chatter is derived from confirmed local presentation changes only.
    if (GetWorld()->GetNetMode() == NM_Standalone && !S->bCloudflare && bObserved)
    {
        const bool Passed = S->ConfirmedPassSerial > ObservedPass;
        const bool Finished = S->LastHandResult.Serial > ObservedResult && S->LastHandResult.Summary.Reason == EDominoHandEndReason::NormalFinish;
        for (int32 Seat = 0; Seat < 4; ++Seat)
        {
            if (!S->PublicSeatBotControlled.IsValidIndex(Seat) || !S->PublicSeatBotControlled[Seat]) continue;
            const bool PartnerClosed = Finished && S->LastHandResult.Summary.ResolvingSeat == (Seat + 2) % 4;
            const bool OpponentPassed = Passed && ObservedTurn >= 0 && ObservedTurn % 2 != Seat % 2;
            // A stable subset of hands makes reactions occasional and reproducible.
            if ((S->LastHandResult.Serial + Seat) % 3 == 0 && BotObservations[Seat].Observe(
                S->LastHandResult.Serial + (Finished ? 0 : 1), S->ConfirmedPassSerial, S->LastHandResult.Serial,
                ObservedTurn, PartnerClosed, OpponentPassed))
            {
                const uint8 Id = PartnerClosed ? 0 : 5;
                // Avoid recursively observing the same transition in ReceiveReaction.
                Bubbles[Seat] = {DominoText::String(ReactionText(Id)), FPlatformTime::Seconds() + 2.5, Id};
                if (!bHideReactions && !MutedSeats[Seat])
                    for (TActorIterator<ADominoCharacterPresentation> It(GetWorld()); It; ++It)
                        if (It->GetAssignedSeatIndex() == Seat) It->TriggerSocialReaction(Id);
            }
        }
    }
    ObservedPass = S->ConfirmedPassSerial; ObservedTurn = S->CurrentPlayerIndex; ObservedResult = S->LastHandResult.Serial; bObserved = true;
}

void UDominonlineSocialSubsystem::PlayCupTap()
{
    if (!UDominoPresentationAudio::IsSoundEnabled(this)) return;
    const float Volume = UDominoPresentationAudio::GetMasterVolume(this) * UDominoPresentationAudio::GetUIVolume(this);
    if (Volume <= 0) return;
    // Original damped partials, synthesized locally. No downloaded/licensed audio asset.
    CupSound = NewObject<USoundWaveProcedural>(this);
    constexpr int32 Rate = 22050, Samples = Rate / 5;
    CupSound->SetSampleRate(Rate); CupSound->NumChannels = 1; CupSound->Duration = .2f;
    TArray<int16> PCM; PCM.SetNumUninitialized(Samples);
    for (int32 I = 0; I < Samples; ++I)
    {
        const double T = double(I) / Rate;
        PCM[I] = int16(10000 * FMath::Exp(-T * 32) * (FMath::Sin(2 * PI * 2800 * T) + .35 * FMath::Sin(2 * PI * 4300 * T)));
    }
    CupSound->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()), PCM.Num() * sizeof(int16));
    UGameplayStatics::PlaySound2D(this, CupSound, Volume);
}
