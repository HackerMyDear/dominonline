#include "DominonlineSocialSubsystem.h"
#include "DominonlineSocialWidget.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineFriendRoomSubsystem.h"
#include "DominoPlayerController.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Interfaces/IHttpRequest.h"
#include "Misc/CoreDelegates.h"

namespace DominonlineSocialFriendsPrivate
{
    bool Success(const FDominonlineHttpResult& R)
    {
        const auto O = DominonlineSocialProtocol::Object(R.Json);
        return R.bConnected && R.Status >= 200 && R.Status < 300 && O && !O->HasField(TEXT("error"));
    }
    FString Error(const FDominonlineHttpResult& R)
    {
        auto O = DominonlineSocialProtocol::Object(R.Json); FString Code;
        if (O) O->TryGetStringField(TEXT("error"), Code);
        if (Code == TEXT("social_name_ambiguous")) return TEXT("Several players have that name. Ask your friend to use a unique display name.");
        if (Code == TEXT("social_not_found")) return TEXT("Player not found. Check the exact display name.");
        if (Code == TEXT("social_self_request")) return TEXT("You cannot add yourself.");
        if (Code == TEXT("social_friend_limit") || Code == TEXT("social_pending_limit")) return TEXT("Friend or pending request limit reached.");
        if (Code == TEXT("social_invite_limit")) return TEXT("Invite limit reached. Try again later.");
        if (Code == TEXT("social_invite_unavailable")) return TEXT("This invitation has expired or the room has closed.");
        return TEXT("Could not complete the social request. Refresh and try again.");
    }
}

void UDominonlineSocialSubsystem::InitializeFriends(FSubsystemCollectionBase& Collection)
{
    Collection.InitializeDependency<UDominonlineAccountSubsystem>();
    Collection.InitializeDependency<UDominonlineFriendRoomSubsystem>();
    Account = GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
    Account->OnAuthStateChanged.AddUniqueDynamic(this, &ThisClass::AccountChanged);
    BackgroundHandle = FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddUObject(this, &ThisClass::AppBackgrounded);
    ForegroundHandle = FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddUObject(this, &ThisClass::AppForegrounded);
    AccountChanged(Account->GetAuthState());
}
void UDominonlineSocialSubsystem::DeinitializeFriends()
{
    CancelSocialRequests(); HideFriends();
    if (InviteBanner) InviteBanner->RemoveFromParent(); InviteBanner = nullptr;
    FCoreDelegates::ApplicationWillEnterBackgroundDelegate.Remove(BackgroundHandle);
    FCoreDelegates::ApplicationHasEnteredForegroundDelegate.Remove(ForegroundHandle);
    if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &ThisClass::AccountChanged);
    OnChanged.Clear(); Account = nullptr;
}
bool UDominonlineSocialSubsystem::IsAvailable() const
{
    return Account && Account->IsReady() && !Account->IsOfflineGuest() && Account->HasSession();
}
void UDominonlineSocialSubsystem::CancelSocialRequests()
{
    ++SocialGeneration;
    for (auto* Request : {&SocialRequest, &PresenceRequest, &InviteRequest})
        if (Request->IsValid()) { (*Request)->OnProcessRequestComplete().Unbind(); (*Request)->CancelRequest(); Request->Reset(); }
    bSocialBusy = bPresenceBusy = bInvitesBusy = false;
}
void UDominonlineSocialSubsystem::AccountChanged(EDominonlineAuthState)
{
    const FString Owner = IsAvailable() ? Account->GetProfile().UserId : FString();
    if (Owner != SocialOwner || !IsAvailable())
    {
        CancelSocialRequests(); SocialOwner = Owner; Friends.Reset(); Invites.Reset(); SocialMessage.Empty();
        ResetMatchScope();
        HideFriends(); if (InviteBanner) InviteBanner->RemoveFromParent(); InviteBanner = nullptr;
        NextPresence = NextInvites = 0; OnChanged.Broadcast();
        PendingGift = {}; PendingGiftReceipt.Empty(); bGiftIntentBlocked = false;
        if (!Owner.IsEmpty()) LoadPendingGift();
    }
}
void UDominonlineSocialSubsystem::Notify(const FString& Message) { SocialMessage = Message; OnChanged.Broadcast(); }
void UDominonlineSocialSubsystem::SendSocial(EDominonlineAccountRequest Kind, const TSharedRef<FJsonObject>& Body, FDominonlineHttpCompletion Completion)
{
    if (!IsAvailable() || Account->IsBusy() || bSocialBusy) return;
    const uint64 Stamp = SocialGeneration; const FString Owner = SocialOwner;
    const TWeakObjectPtr<UDominonlineSocialSubsystem> Weak(this);
    bSocialBusy = true; OnChanged.Broadcast();
    SocialRequest = Account->SendSocialRequest(Kind, DominonlineSocialProtocol::Write(Body),
        [Weak, Stamp, Owner, Complete = MoveTemp(Completion)](const FDominonlineHttpResult& Result)
        {
            if (!Weak.IsValid() || Weak->SocialGeneration != Stamp || Weak->SocialOwner != Owner || !Weak->IsAvailable()) return;
            Weak->SocialRequest.Reset(); Weak->bSocialBusy = false;
            Complete(Result); Weak->OnChanged.Broadcast();
        });
}
void UDominonlineSocialSubsystem::ShowFriends()
{
    if (!IsAvailable() || !GetWorld()) return;
    if (!FriendsSheet) FriendsSheet = CreateWidget<UDominonlineSocialWidget>(GetGameInstance(), UDominonlineSocialWidget::StaticClass());
    if (!FriendsSheet) return;
    FriendsSheet->Configure(this);
    if (!FriendsSheet->IsInViewport()) FriendsSheet->AddToViewport(180);
    RefreshFriends();
}
void UDominonlineSocialSubsystem::HideFriends()
{
    if (FriendsSheet) FriendsSheet->RemoveFromParent(); FriendsSheet = nullptr;
}
void UDominonlineSocialSubsystem::RefreshFriends()
{
    SendSocial(EDominonlineAccountRequest::FriendsList, MakeShared<FJsonObject>(), [this](const auto& R)
    {
        TArray<FDominonlineSocialFriend> Rows;
        if (!DominonlineSocialFriendsPrivate::Success(R) || !DominonlineSocialProtocol::ParseFriends(R.Json, Rows)) { Notify(DominonlineSocialFriendsPrivate::Error(R)); return; }
        Friends = MoveTemp(Rows); Notify();
    });
}
void UDominonlineSocialSubsystem::AddFriend(const FString& Name)
{
    const FString Clean = Name.TrimStartAndEnd();
    if (!DominonlineSocialProtocol::ValidName(Clean)) { Notify(TEXT("Enter the exact display name (1–64 characters).")); return; }
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("target_display_name"), Clean);
    SendSocial(EDominonlineAccountRequest::FriendRequest, O, [this](const auto& R)
    { if (!DominonlineSocialFriendsPrivate::Success(R)) Notify(DominonlineSocialFriendsPrivate::Error(R)); else RefreshFriends(); });
}
void UDominonlineSocialSubsystem::RespondFriend(const FString& Id, bool Accept)
{
    if (!DominonlineSocialProtocol::ValidId(Id)) return;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("id"), Id); O->SetBoolField(TEXT("accept"), Accept);
    SendSocial(EDominonlineAccountRequest::FriendRespond, O, [this](const auto& R)
    { if (!DominonlineSocialFriendsPrivate::Success(R)) Notify(DominonlineSocialFriendsPrivate::Error(R)); else RefreshFriends(); });
}
void UDominonlineSocialSubsystem::RemoveFriend(const FString& Id)
{
    if (!DominonlineSocialProtocol::ValidId(Id)) return;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("id"), Id);
    SendSocial(EDominonlineAccountRequest::FriendRemove, O, [this](const auto& R)
    { if (!DominonlineSocialFriendsPrivate::Success(R)) Notify(DominonlineSocialFriendsPrivate::Error(R)); else RefreshFriends(); });
}
bool UDominonlineSocialSubsystem::CanInvite() const
{
    const auto* Rooms = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>() : nullptr;
    return IsAvailable() && !bSocialBusy && Rooms && Rooms->IsHosting();
}
void UDominonlineSocialSubsystem::InviteFriend(const FString& FriendId)
{
    if (!CanInvite() || !DominonlineSocialProtocol::ValidId(FriendId)) return;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("friend_id"), FriendId);
    O->SetStringField(TEXT("room_code"), GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>()->GetHostedRoom().Code);
    SendSocial(EDominonlineAccountRequest::RoomInviteSend, O, [this](const auto& R)
    { Notify(DominonlineSocialFriendsPrivate::Success(R) ? TEXT("Invitation sent.") : DominonlineSocialFriendsPrivate::Error(R)); });
}
bool UDominonlineSocialSubsystem::CanShowInvites() const
{
    const auto* PC = GetGameInstance() ? Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController()) : nullptr;
    if (!PC) return false;
    if (PC->IsShowingMainMenu()) return true;
    const auto* State = PC->GetPresentationState();
    return State && State->bSeatSelectionLobby && State->GameplayPhase == EDominoGameplayPhase::WaitingForPlayers;
}
void UDominonlineSocialSubsystem::AcceptInvite(const FString& Id)
{
    if (!CanShowInvites() || !DominonlineSocialProtocol::ValidId(Id)) return;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("id"), Id);
    SendSocial(EDominonlineAccountRequest::RoomInviteAccept, O, [this](const auto& R)
    {
        auto* Rooms = GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>();
        if (!DominonlineSocialFriendsPrivate::Success(R) || !Rooms || !CanShowInvites() || !Rooms->JoinWithSocialGrant(R.Json))
        { Notify(DominonlineSocialFriendsPrivate::Error(R)); return; }
        Invites.Reset(); HideFriends(); OnChanged.Broadcast();
    });
}
void UDominonlineSocialSubsystem::FetchInvites()
{
    if (!IsAvailable() || Account->IsBusy() || bInvitesBusy || !CanShowInvites()) return;
    bInvitesBusy = true; const uint64 Stamp = SocialGeneration; const TWeakObjectPtr<UDominonlineSocialSubsystem> Weak(this);
    InviteRequest = Account->SendSocialRequest(EDominonlineAccountRequest::RoomInviteList, TEXT("{}"), [Weak, Stamp](const auto& R)
    {
        if (!Weak.IsValid() || Weak->SocialGeneration != Stamp || !Weak->IsAvailable()) return;
        Weak->InviteRequest.Reset(); Weak->bInvitesBusy = false; TArray<FDominonlineSocialInvite> Rows;
        if (DominonlineSocialFriendsPrivate::Success(R) && DominonlineSocialProtocol::ParseInvites(R.Json, Rows))
        { Weak->Invites = MoveTemp(Rows); Weak->OnChanged.Broadcast(); }
    });
}
void UDominonlineSocialSubsystem::AppBackgrounded() { bAppActive = false; }
void UDominonlineSocialSubsystem::AppForegrounded() { bAppActive = true; NextPresence = NextInvites = 0; }
void UDominonlineSocialSubsystem::TickFriends()
{
    if (!IsAvailable() || !bAppActive || IsRunningDedicatedServer()) return;
    const double Now = FPlatformTime::Seconds();
    if (Now >= NextPresence && !bPresenceBusy && !Account->IsBusy())
    {
        NextPresence = Now + 60; bPresenceBusy = true; const uint64 Stamp = SocialGeneration;
        const TWeakObjectPtr<UDominonlineSocialSubsystem> Weak(this);
        PresenceRequest = Account->SendSocialRequest(EDominonlineAccountRequest::PresenceTouch, TEXT("{}"), [Weak, Stamp](const auto&)
        { if (Weak.IsValid() && Weak->SocialGeneration == Stamp) { Weak->PresenceRequest.Reset(); Weak->bPresenceBusy = false; } });
    }
    if (CanShowInvites())
    {
        if (Now >= NextInvites) { NextInvites = Now + 20; FetchInvites(); }
        Invites.RemoveAll([](const auto& I) { return I.Expires <= FDateTime::UtcNow(); });
        if (!Invites.IsEmpty())
        {
            if (!InviteBanner) InviteBanner = CreateWidget<UDominonlineSocialInviteWidget>(GetGameInstance(), UDominonlineSocialInviteWidget::StaticClass());
            if (InviteBanner) { InviteBanner->Configure(this); if (!InviteBanner->IsInViewport()) InviteBanner->AddToViewport(179); }
        }
        else if (InviteBanner) { InviteBanner->RemoveFromParent(); InviteBanner = nullptr; }
    }
    else if (InviteBanner) { InviteBanner->RemoveFromParent(); InviteBanner = nullptr; }
}
