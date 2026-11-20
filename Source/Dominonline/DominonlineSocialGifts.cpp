#include "DominonlineSocialSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominoTransportSubsystem.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoText.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"

namespace DominonlineSocialGiftPrivate
{
    FString Path(const FString& Owner) { return FPaths::ProjectSavedDir() / TEXT("Social") / (TEXT("TableGiftIntent_") + Owner + TEXT(".json")); }
    bool Write(const FString& Owner, const FString& Text)
    {
        if (!DominonlineSocialProtocol::ValidId(Owner)) return false;
        IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("Social")), true);
        FString Read;
        return FFileHelper::SaveStringToFile(Text, *Path(Owner), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) &&
            FFileHelper::LoadFileToString(Read, *Path(Owner)) && Read == Text;
    }
    bool Snapshot(const UDominonlineSocialSubsystem* Social, FDominoPresentationState& State, int32& Local)
    {
        auto* GI = Social->GetGameInstance();
        const auto* PC = GI ? Cast<ADominoPlayerController>(GI->GetFirstLocalPlayerController()) : nullptr;
        const auto* S = PC ? PC->GetPresentationState() : nullptr;
        const auto* P = PC ? PC->GetPresentationPlayer() : nullptr;
        if (!PC || PC->IsShowingMainMenu() || !S || !P || !P->HasValidSeat()) return false;
        State = *S; State.ApplySocial(GI); Local = P->SeatIndex;
        return !State.bMatchComplete && State.GameplayPhase != EDominoGameplayPhase::WaitingForPlayers;
    }
}

void UDominonlineSocialSubsystem::FillCloudPresentation(FDominoPresentationState& State) const
{
    State.bTableGiftsAvailable = bCloudGiftsEnabled && CloudSocialMatch == State.AuthoritativeMatchId &&
        Transport && Transport->GetRemoteMatchView().bValid && Transport->GetDiagnosticMatchId() == CloudSocialMatch;
    if (CloudSocialMatch != State.AuthoritativeMatchId) return;
    State.SocialMatchId = CloudSocialMatch;
    for (int32 Seat = 0; Seat < 4; ++Seat) { State.SocialSeatUserIds[Seat] = CloudUsers[Seat]; State.GiftedDrinkKey[Seat] = CloudGiftKeys[Seat]; }
}

bool UDominonlineSocialSubsystem::CanGiftSeat(int32 Seat) const
{
    if (!IsAvailable() || bGiftIntentBlocked || Seat < 0 || Seat > 3) return false;
    FDominoPresentationState State; int32 Local = INDEX_NONE;
    if (!DominonlineSocialGiftPrivate::Snapshot(this, State, Local) || !State.bTableGiftsAvailable || Seat == Local ||
        !DominonlineSocialProtocol::ValidId(State.SocialSeatUserIds[Seat]) || State.SocialSeatUserIds[Local] != Account->GetProfile().UserId ||
        !State.PublicSeatConnected.IsValidIndex(Seat) || !State.PublicSeatConnected[Seat] ||
        (State.PublicSeatBotControlled.IsValidIndex(Seat) && State.PublicSeatBotControlled[Seat])) return false;
    return true;
}

bool UDominonlineSocialSubsystem::SavePendingGift(const FDominonlineTableGiftIntent& Intent)
{
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("owner"), Intent.Owner); O->SetStringField(TEXT("match"), Intent.Match);
    O->SetStringField(TEXT("recipient"), Intent.Recipient); O->SetStringField(TEXT("item"), Intent.Item); O->SetStringField(TEXT("request"), Intent.Request);
    O->SetStringField(TEXT("receipt"), PendingGiftReceipt);
    return DominonlineSocialGiftPrivate::Write(Intent.Owner, DominonlineSocialProtocol::Write(O));
}
bool UDominonlineSocialSubsystem::ClearPendingGift()
{
    if (!DominonlineSocialGiftPrivate::Write(PendingGift.Owner, TEXT("{}"))) { bGiftIntentBlocked = true; return false; }
    PendingGift = {}; PendingGiftReceipt.Empty(); return true;
}
bool UDominonlineSocialSubsystem::AcknowledgeGift(const FString& Receipt, const FString& Match, const FString& From, const FString& To, const FString& Item)
{
    if (Receipt.IsEmpty() || Receipt != PendingGiftReceipt || Match != PendingGift.Match || From != PendingGift.Owner ||
        To != PendingGift.Recipient || Item != PendingGift.Item) return false;
    if (!ClearPendingGift()) return false;
    Notify(TEXT("Table gift sent.")); return true;
}
void UDominonlineSocialSubsystem::LoadPendingGift()
{
    PendingGift = {}; PendingGiftReceipt.Empty(); bGiftIntentBlocked = false;
    const FString Path = DominonlineSocialGiftPrivate::Path(SocialOwner);
    if (!IFileManager::Get().FileExists(*Path)) return;
    FString Json; if (!FFileHelper::LoadFileToString(Json, *Path)) { bGiftIntentBlocked = true; return; }
    const auto O = DominonlineSocialProtocol::Object(Json); FDominonlineTableGiftIntent I;
    if (O && O->Values.IsEmpty()) return;
    if (!O || !O->TryGetStringField(TEXT("owner"), I.Owner) || I.Owner != SocialOwner ||
        !O->TryGetStringField(TEXT("match"), I.Match) || !DominonlineSocialProtocol::ValidId(I.Match) ||
        !O->TryGetStringField(TEXT("recipient"), I.Recipient) || !DominonlineSocialProtocol::ValidId(I.Recipient) ||
        !O->TryGetStringField(TEXT("item"), I.Item) || !DominonlineSocialProtocol::GiftCost(I.Item) ||
        !O->TryGetStringField(TEXT("request"), I.Request) || !DominonlineSocialProtocol::ValidId(I.Request))
    { bGiftIntentBlocked = true; return; }
    O->TryGetStringField(TEXT("receipt"), PendingGiftReceipt);
    if (!PendingGiftReceipt.IsEmpty() && !DominonlineSocialProtocol::ValidId(PendingGiftReceipt)) { bGiftIntentBlocked = true; return; }
    PendingGift = MoveTemp(I);
}

void UDominonlineSocialSubsystem::SendTableGift(int32 Seat, const FString& Item)
{
    if (!CanGiftSeat(Seat) || IsBusy() || !DominonlineSocialProtocol::GiftCost(Item)) return;
    FDominoPresentationState State; int32 Local = INDEX_NONE;
    if (!DominonlineSocialGiftPrivate::Snapshot(this, State, Local)) return;
    FGuid Match;
    if (!FGuid::Parse(State.SocialMatchId, Match) || !Match.IsValid()) return;
    const FDominonlineTableGiftIntent Intent {SocialOwner, Match.ToString(EGuidFormats::DigitsWithHyphens).ToLower(),
        State.SocialSeatUserIds[Seat], Item, FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens).ToLower()};
    if (HasPendingTableGift())
    {
        if (PendingGift.Match == Intent.Match && PendingGift.Recipient == Intent.Recipient && PendingGift.Item == Intent.Item) RetryPendingTableGift();
        else Notify(TEXT("A table gift is still pending. Retry it before sending another."));
        return;
    }
    PendingGiftReceipt.Empty();
    if (!SavePendingGift(Intent)) { Notify(TEXT("The gift request could not be saved. No coins were spent.")); return; }
    PendingGift = Intent; RetryPendingTableGift();
}

void UDominonlineSocialSubsystem::RetryPendingTableGift()
{
    if (!IsAvailable() || IsBusy() || bGiftIntentBlocked || !HasPendingTableGift() || PendingGift.Owner != SocialOwner) return;
    const FDominonlineTableGiftIntent Intent = PendingGift;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("match_id"), Intent.Match); O->SetStringField(TEXT("to_user"), Intent.Recipient);
    O->SetStringField(TEXT("item_key"), Intent.Item); O->SetStringField(TEXT("idempotency_key"), Intent.Request);
    SendSocial(EDominonlineAccountRequest::TableGiftSend, O, [this, Intent](const FDominonlineHttpResult& R)
    {
        const auto Response = DominonlineSocialProtocol::Object(R.Json); FString BusinessError;
        if (Response) Response->TryGetStringField(TEXT("error"), BusinessError);
        FString Receipt;
        if (!R.bConnected || R.Status < 200 || R.Status >= 300 || !DominonlineSocialProtocol::ParseGiftReceipt(R.Json, Intent, Receipt))
        {
            if (R.bConnected && ((R.Status >= 400 && R.Status < 500 && R.Status != 408 && R.Status != 429) ||
                (R.Status == 200 && BusinessError.StartsWith(TEXT("social_")))))
            {
                ClearPendingGift();
                Notify(BusinessError == TEXT("social_insufficient_coins") ? TEXT("Not enough coins for this drink.") :
                    BusinessError == TEXT("social_gift_daily_limit") ? TEXT("You can send at most 10 table gifts a day.") : TEXT("Table gift declined. The match or recipient is unavailable."));
                return;
            }
            Notify(TEXT("The table gift is unconfirmed. Retry uses the same request and cannot charge twice.")); return;
        }
        PendingGiftReceipt = Receipt;
        if (!SavePendingGift(Intent)) { bGiftIntentBlocked = true; Notify(TEXT("The paid gift receipt could not be saved. Keep this session open.")); return; }
        FDominoPresentationState State; int32 Local = INDEX_NONE; int32 To = INDEX_NONE; FGuid Match;
        const bool SameMatch = DominonlineSocialGiftPrivate::Snapshot(this, State, Local) && FGuid::Parse(State.SocialMatchId, Match) &&
            Match.ToString(EGuidFormats::DigitsWithHyphens).Equals(Intent.Match, ESearchCase::IgnoreCase);
        if (SameMatch) for (int32 Seat = 0; Seat < 4; ++Seat) if (State.SocialSeatUserIds[Seat] == Intent.Recipient) To = Seat;
        bool Sent = false;
        if (SameMatch && To != INDEX_NONE)
        {
            if (State.bCloudflare) Sent = Transport && Transport->SendSocialGift(To, Intent.Item, Receipt);
            else if (auto* PC = GetGameInstance()->GetFirstLocalPlayerController())
                if (auto* PS = PC->GetPlayerState<ADominoPlayerState>()) { PS->ServerSendTableGift(To, Intent.Item, Receipt); Sent = true; }
        }
        if (!SameMatch)
        {
            ClearPendingGift(); Notify(TEXT("The gift was paid in the previous match."));
        }
        else if (HasPendingTableGift()) Notify(Sent ? TEXT("The gift was paid. Waiting for table delivery confirmation.") : TEXT("The gift was paid. Reconnect and retry delivery with the same request."));
        Account->RefreshOwnProfileSilently(); // Never replace a fresh wallet with the historical receipt balance.
    });
}

void UDominonlineSocialSubsystem::ReceiveTableGift(int32 From, int32 To, const FString& Item, const FString& Receipt)
{
    if (From < 0 || From > 3 || To < 0 || To > 3 || From == To || !DominonlineSocialProtocol::GiftCost(Item) || !DominonlineSocialProtocol::ValidId(Receipt)) return;
    ObservePresentation();
    auto* PC = Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
    const auto* State = PC ? PC->GetPresentationState() : nullptr;
    if (State)
    {
        FDominoPresentationState View = *State; View.ApplySocial(GetGameInstance()); FGuid Match;
        if (FGuid::Parse(View.SocialMatchId, Match)) AcknowledgeGift(Receipt, Match.ToString(EGuidFormats::DigitsWithHyphens).ToLower(),
            View.SocialSeatUserIds[From], View.SocialSeatUserIds[To], Item);
    }
    if (SeenGiftReceipts.Contains(Receipt) || SeenGiftReceipts.Num() >= 256) return;
    SeenGiftReceipts.Add(Receipt);
    if (Transport && Transport->GetTransportMode() == EDominoTransportMode::CloudflareWebSocket) CloudGiftKeys[To] = Item;
    auto Name = [State](int32 Seat) { return State && State->LobbySeatNames.IsValidIndex(Seat) && !State->LobbySeatNames[Seat].IsEmpty()
        ? State->LobbySeatNames[Seat] : DominoText::Format(TEXT("Seat %d"), Seat + 1); };
    const TCHAR* Format = Item == TEXT("drink_turkish_coffee") ? TEXT("%s sent coffee to %s") : TEXT("%s sent tea to %s");
    Bubbles[To] = {DominoText::Format(Format, *Name(From), *Name(To)), FPlatformTime::Seconds() + 2.5, 7, true};
    PlayCupTap();
}
