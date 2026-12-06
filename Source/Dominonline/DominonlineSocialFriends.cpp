#include "DominonlineSocialSubsystem.h"
#include "DominonlineSocialWidget.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineFriendRoomSubsystem.h"
#include "DominoPlayerController.h"
#include "DominoTransportSubsystem.h"
#include "DominoTransportProtocol.h"
#include "DominoQuickPlaySubsystem.h"
#include "DominoText.h"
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
        // Codes must match supabase/migrations/20261105120000_social_friends.sql.
        if (Code == TEXT("social_user_not_found") || Code == TEXT("social_not_found")) return TEXT("Player not found. Check the exact display name.");
        if (Code == TEXT("social_self_denied") || Code == TEXT("social_self_request")) return TEXT("You cannot add yourself.");
        if (Code == TEXT("social_name_invalid")) return TEXT("Player not found. Check the exact display name.");
        if (Code == TEXT("social_friend_limit") || Code == TEXT("social_pending_limit")) return TEXT("Friend or pending request limit reached.");
        if (Code == TEXT("social_invite_limit")) return TEXT("Invite limit reached. Try again later.");
        if (Code == TEXT("social_lookup_limit")) return TEXT("Too many ID attempts. Try again in an hour.");
        if (Code == TEXT("social_invite_unavailable") || Code == TEXT("social_invite_denied") || Code == TEXT("social_invite_expired")
            || Code == TEXT("friend_room_unavailable")) return TEXT("This invitation has expired or the room has closed.");
        if (Code == TEXT("social_blocked")) return TEXT("This player is blocked.");
        if (Code == TEXT("social_block_limit")) return TEXT("Blocked player limit reached.");
        if (Code == TEXT("social_report_duplicate")) return TEXT("You have already reported this player today.");
        if (Code == TEXT("social_report_limit")) return TEXT("Daily report limit reached. Try again tomorrow.");
        if (Code == TEXT("social_report_reason_invalid")) return TEXT("Please select a report reason.");
        if (Code == TEXT("social_report_details_invalid")) return TEXT("Report details are too long.");
        if (Code == TEXT("friend_room_full")) return TEXT("The room is full. Four players have already joined.");
        if (Code == TEXT("friend_room_playing")) return TEXT("The game in this room has already started.");
        if (Code == TEXT("social_friend_required")) return TEXT("This player is no longer in your friends list.");
        if (Code == TEXT("social_room_owner_required")) return TEXT("Open your own room first to send an invitation.");
        if (Code == TEXT("social_auth_required") || Code == TEXT("table_auth_required")) return TEXT("Your session has expired. Please sign in again.");
        // "Bizim stol" codes: supabase/migrations/20261206120000_friend_tables.sql.
        if (Code == TEXT("table_name_invalid")) return TEXT("Table name: 3-24 letters or digits.");
        if (Code == TEXT("table_limit")) return TEXT("You can sit at three tables at most.");
        if (Code == TEXT("table_friend_limit")) return TEXT("This friend already sits at three tables.");
        if (Code == TEXT("table_full")) return TEXT("The table is full: four seats.");
        if (Code == TEXT("table_not_friend")) return TEXT("Only your friends can be seated.");
        if (Code == TEXT("table_already_seated")) return TEXT("This friend is already at the table.");
        if (Code == TEXT("table_owner_only")) return TEXT("Only the table owner can do this.");
        if (Code == TEXT("table_not_found")) return TEXT("This table no longer exists.");
        if (Code == TEXT("social_match_invalid")) return TEXT("The room is not ready yet. Try inviting again shortly.");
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
        CancelSocialRequests(); SocialOwner = Owner; Friends.Reset(); FriendRivalries.Reset(); Newspaper.Reset(); bNewspaperLoaded = false; Tables.Reset(); bTablesLoaded = false; TableCallQueue.Reset(); BringFriendRewards.Reset(); BlockedPlayers.Reset(); Invites.Reset(); SocialMessage.Empty();
        QueuedMatchInviteFriend.Empty(); QueuedMatchInviteDeadline = 0; bMatchInviteJoinPending = false; InviteStatusUntil = 0;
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
void UDominonlineSocialSubsystem::RefreshFriends(const FString& DoneMessage)
{
    SendSocial(EDominonlineAccountRequest::FriendsList, MakeShared<FJsonObject>(), [this, DoneMessage](const auto& R)
    {
        TArray<FDominonlineSocialFriend> Rows;
        if (!DominonlineSocialFriendsPrivate::Success(R) || !DominonlineSocialProtocol::ParseFriends(R.Json, Rows)) { Notify(DominonlineSocialFriendsPrivate::Error(R)); return; }
        Friends = MoveTemp(Rows); FriendRivalries.Reset(); BringFriendRewards.Reset(); Notify(DoneMessage);
        // "Hesab kitabı": head-to-head counts load after the list; any failure just leaves them hidden.
        SendSocial(EDominonlineAccountRequest::FriendRivalries, MakeShared<FJsonObject>(), [this, DoneMessage](const auto& Rivalry)
        {
            TMap<FString, FDominonlineFriendRivalry> Parsed;
            if (Rivalry.bConnected && Rivalry.Status == 200 && DominonlineSocialProtocol::ParseFriendRivalries(Rivalry.Json, Parsed))
            { FriendRivalries = MoveTemp(Parsed); Notify(DoneMessage); }
            // Rewards remain optional even when the rivalry endpoint is unavailable.
            SendSocial(EDominonlineAccountRequest::BringFriendRewards, MakeShared<FJsonObject>(), [this, DoneMessage](const auto& Reward)
            {
                TMap<FString, FDominonlineBringFriendReward> Rewards;
                if (!Reward.bConnected || Reward.Status != 200 || !DominonlineSocialProtocol::ParseBringFriendRewards(Reward.Json, Rewards)) return;
                BringFriendRewards = MoveTemp(Rewards); Notify(DoneMessage);
            });
        });
    });
}
void UDominonlineSocialSubsystem::ClaimBringFriendReward(const FString& FriendUserId)
{
    if (!DominonlineSocialProtocol::ValidId(FriendUserId)) return;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("p_friend_id"), FriendUserId);
    SendSocial(EDominonlineAccountRequest::BringFriendClaim, O, [this](const auto& R)
    {
        bool bAlready = false;
        if (!R.bConnected || R.Status != 200 || !DominonlineSocialProtocol::ParseBringFriendClaim(R.Json, bAlready))
        {
            FString Code; if (const auto Body = DominonlineSocialProtocol::Object(R.Json)) Body->TryGetStringField(TEXT("error"), Code);
            if (Code == TEXT("bring_friend_limit")) RefreshFriends(TEXT("Bring-a-friend reward limit reached."));
            else if (Code == TEXT("bring_friend_not_eligible")) RefreshFriends(TEXT("This friend reward is not available yet."));
            else Notify(DominonlineSocialFriendsPrivate::Error(R));
            return;
        }
        RefreshFriends(bAlready ? TEXT("Friend reward already claimed.") : TEXT("Friend reward claimed: 100 coins."));
        if (Account) Account->RefreshOwnProfileSilently();
    });
}
void UDominonlineSocialSubsystem::AddFriend(const FString& Name)
{
    // Digits (spaces allowed, e.g. "1234 5678") mean a player ID; anything else is a display name.
    FString Digits;
    for (const TCHAR C : Name)
        if (!FChar::IsWhitespace(C) && C != TEXT('-') && C != TCHAR(0x00A0)) Digits.AppendChar(C);
    bool bAllDigits = !Digits.IsEmpty();
    for (const TCHAR C : Digits) bAllDigits &= FChar::IsDigit(C);
    if (bAllDigits)
    {
        if (Digits.Len() != 8 || Digits.StartsWith(TEXT("0"))) { Notify(TEXT("Player ID must be 8 digits.")); return; }
        auto O = MakeShared<FJsonObject>(); O->SetNumberField(TEXT("target_player_number"), FCString::Atod(*Digits));
        SendSocial(EDominonlineAccountRequest::FriendRequestByNumber, O, [this](const auto& R)
        {
            FString Code;
            if (const auto Body = DominonlineSocialProtocol::Object(R.Json)) Body->TryGetStringField(TEXT("error"), Code);
            if (Code == TEXT("social_user_not_found") || Code == TEXT("social_number_invalid")) { Notify(TEXT("No player with this ID.")); return; }
            if (!DominonlineSocialFriendsPrivate::Success(R)) { Notify(DominonlineSocialFriendsPrivate::Error(R)); return; }
            RefreshFriends(TEXT("Friend request sent."));
        });
        return;
    }
    const FString Clean = Name.TrimStartAndEnd();
    if (!DominonlineSocialProtocol::ValidName(Clean)) { Notify(TEXT("Enter the exact display name (1–64 characters).")); return; }
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("target_display_name"), Clean);
    SendSocial(EDominonlineAccountRequest::FriendRequest, O, [this](const auto& R)
    { if (!DominonlineSocialFriendsPrivate::Success(R)) Notify(DominonlineSocialFriendsPrivate::Error(R)); else RefreshFriends(TEXT("Friend request sent.")); });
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
void UDominonlineSocialSubsystem::FetchBlocked(const FString& DoneMessage)
{
    SendSocial(EDominonlineAccountRequest::BlockedList, MakeShared<FJsonObject>(), [this, DoneMessage](const auto& R)
    {
        TArray<FDominonlineBlockedPlayer> Rows;
        if (!DominonlineSocialFriendsPrivate::Success(R) || !DominonlineSocialProtocol::ParseBlocked(R.Json, Rows)) { Notify(DominonlineSocialFriendsPrivate::Error(R)); return; }
        BlockedPlayers = MoveTemp(Rows); Notify(DoneMessage);
    });
}
void UDominonlineSocialSubsystem::FetchNewspaper()
{
    SendSocial(EDominonlineAccountRequest::FriendNewspaper, MakeShared<FJsonObject>(), [this](const auto& R)
    {
        TArray<FDominonlineNewsItem> Items;
        if (!DominonlineSocialFriendsPrivate::Success(R) || !DominonlineSocialProtocol::ParseFriendNewspaper(R.Json, Items)) { Notify(DominonlineSocialFriendsPrivate::Error(R)); return; }
        Newspaper = MoveTemp(Items); bNewspaperLoaded = true; Notify(FString());
    });
}
void UDominonlineSocialSubsystem::FetchTables(const FString& DoneMessage)
{
    SendSocial(EDominonlineAccountRequest::FriendTablesList, MakeShared<FJsonObject>(), [this, DoneMessage](const auto& R)
    {
        TArray<FDominonlineFriendTable> Rows;
        if (!DominonlineSocialFriendsPrivate::Success(R) || !DominonlineSocialProtocol::ParseFriendTables(R.Json, Rows)) { Notify(DominonlineSocialFriendsPrivate::Error(R)); return; }
        Tables = MoveTemp(Rows); bTablesLoaded = true; Notify(DoneMessage);
    });
}
void UDominonlineSocialSubsystem::CreateTable(const FString& Name)
{
    const FString Clean = DominonlineSocialProtocol::CleanTableName(Name);
    if (Clean.IsEmpty()) { Notify(TEXT("Table name: 3-24 letters or digits.")); return; }
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("p_name"), Clean);
    SendSocial(EDominonlineAccountRequest::FriendTableCreate, O, [this](const auto& R)
    { if (!DominonlineSocialFriendsPrivate::Success(R)) Notify(DominonlineSocialFriendsPrivate::Error(R)); else FetchTables(TEXT("Your table is ready. Seat your friends.")); });
}
void UDominonlineSocialSubsystem::AddToTable(const FString& TableId, const FString& FriendUserId)
{
    if (!DominonlineSocialProtocol::ValidId(TableId) || !DominonlineSocialProtocol::ValidId(FriendUserId)) return;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("p_table_id"), TableId); O->SetStringField(TEXT("p_friend_id"), FriendUserId);
    SendSocial(EDominonlineAccountRequest::FriendTableAdd, O, [this](const auto& R)
    { if (!DominonlineSocialFriendsPrivate::Success(R)) Notify(DominonlineSocialFriendsPrivate::Error(R)); else FetchTables(TEXT("Friend seated at the table.")); });
}
void UDominonlineSocialSubsystem::LeaveTable(const FString& TableId)
{
    if (!DominonlineSocialProtocol::ValidId(TableId)) return;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("p_table_id"), TableId);
    SendSocial(EDominonlineAccountRequest::FriendTableLeave, O, [this](const auto& R)
    { if (!DominonlineSocialFriendsPrivate::Success(R)) Notify(DominonlineSocialFriendsPrivate::Error(R)); else FetchTables(TEXT("You left the table.")); });
}
void UDominonlineSocialSubsystem::RemoveFromTable(const FString& TableId, const FString& UserId)
{
    if (!DominonlineSocialProtocol::ValidId(TableId) || !DominonlineSocialProtocol::ValidId(UserId)) return;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("p_table_id"), TableId); O->SetStringField(TEXT("p_user_id"), UserId);
    SendSocial(EDominonlineAccountRequest::FriendTableRemove, O, [this](const auto& R)
    { if (!DominonlineSocialFriendsPrivate::Success(R)) Notify(DominonlineSocialFriendsPrivate::Error(R)); else FetchTables(); });
}
void UDominonlineSocialSubsystem::CallTable(const FString& TableId)
{
    if (!CanInvite()) { Notify(TEXT("Open a room first to invite")); return; }
    const FDominonlineFriendTable* Table = Tables.FindByPredicate([&TableId](const auto& T) { return T.Id == TableId; });
    if (!Table) return;
    TableCallQueue.Reset(); TableCallSent = 0;
    for (const auto& Member : Table->Members) if (!Member.bMe) TableCallQueue.Add(Member.UserId);
    if (TableCallQueue.IsEmpty()) { Notify(TEXT("Seat a friend at the table first.")); return; }
    SendNextTableCall();
}
void UDominonlineSocialSubsystem::SendNextTableCall()
{
    // One request at a time (SendSocial is serial): each completed invite sends the next.
    if (TableCallQueue.IsEmpty() || !CanInvite())
    {
        if (TableCallSent > 0) Notify(DominoText::Format(TEXT("%d friends called to the table."), TableCallSent));
        TableCallQueue.Reset(); return;
    }
    const FString FriendId = TableCallQueue[0]; TableCallQueue.RemoveAt(0);
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("friend_id"), FriendId);
    const bool bMatch = CanInviteToMatch();
    if (bMatch) O->SetStringField(TEXT("match_id"), GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>()->GetRemoteMatchView().MatchId);
    else O->SetStringField(TEXT("room_code"), GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>()->GetHostedRoom().Code);
    SendSocial(bMatch ? EDominonlineAccountRequest::MatchInviteSend : EDominonlineAccountRequest::RoomInviteSend, O, [this](const auto& R)
    {
        if (DominonlineSocialFriendsPrivate::Success(R)) ++TableCallSent;
        // Friends who are not friends any more or already invited are skipped quietly.
        SendNextTableCall();
    });
}
void UDominonlineSocialSubsystem::BlockPlayer(const FString& TargetUserId)
{
    if (!DominonlineSocialProtocol::ValidId(TargetUserId)) return;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("target"), TargetUserId);
    SendSocial(EDominonlineAccountRequest::BlockPlayer, O, [this, TargetUserId](const auto& R)
    {
        if (!DominonlineSocialFriendsPrivate::Success(R)) { Notify(DominonlineSocialFriendsPrivate::Error(R)); return; }
        Friends.RemoveAll([&TargetUserId](const auto& F) { return F.FriendId == TargetUserId; });
        Invites.RemoveAll([&TargetUserId](const auto& I) { return I.FromUser == TargetUserId; });
        RefreshFriends(TEXT("Player blocked."));
    });
}
void UDominonlineSocialSubsystem::UnblockPlayer(const FString& TargetUserId)
{
    if (!DominonlineSocialProtocol::ValidId(TargetUserId)) return;
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("target"), TargetUserId);
    SendSocial(EDominonlineAccountRequest::UnblockPlayer, O, [this, TargetUserId](const auto& R)
    {
        if (!DominonlineSocialFriendsPrivate::Success(R)) { Notify(DominonlineSocialFriendsPrivate::Error(R)); return; }
        BlockedPlayers.RemoveAll([&TargetUserId](const auto& B) { return B.UserId == TargetUserId; });
        FetchBlocked(TEXT("Player unblocked."));
    });
}
void UDominonlineSocialSubsystem::ReportPlayer(const FString& TargetUserId, const FString& Reason, const FString& Details)
{
    if (!DominonlineSocialProtocol::ValidId(TargetUserId)) return;
    const FString CleanReason = Reason.TrimStartAndEnd().ToLower();
    if (!DominonlineSocialProtocol::ValidReportReason(CleanReason)) { Notify(TEXT("Please select a report reason.")); return; }
    const FString CleanDetails = Details.TrimStartAndEnd();
    if (CleanDetails.Len() > 300) { Notify(TEXT("Report details are too long.")); return; }
    for (TCHAR C : CleanDetails) if (C < 32 || C == 127) { Notify(TEXT("Report details are too long.")); return; }
    auto O = MakeShared<FJsonObject>();
    O->SetStringField(TEXT("target"), TargetUserId);
    O->SetStringField(TEXT("reason"), CleanReason);
    if (!CleanDetails.IsEmpty()) O->SetStringField(TEXT("details"), CleanDetails);
    SendSocial(EDominonlineAccountRequest::ReportPlayer, O, [this](const auto& R)
    { Notify(DominonlineSocialFriendsPrivate::Success(R) ? TEXT("Report submitted. Thank you.") : DominonlineSocialFriendsPrivate::Error(R)); });
}
bool UDominonlineSocialSubsystem::CanInvite() const
{
    const auto* Rooms = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>() : nullptr;
    return IsAvailable() && !bSocialBusy && ((Rooms && Rooms->IsHosting()) || CanInviteToMatch());
}
bool UDominonlineSocialSubsystem::CanInviteToMatch() const
{
    const auto* MatchTransport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
    if (!IsAvailable() || !MatchTransport || MatchTransport->GetTransportMode() != EDominoTransportMode::CloudflareWebSocket) return false;
    const auto& View = MatchTransport->GetRemoteMatchView();
    return View.bValid && View.bFriendsVsBots && View.bLocalOwner && View.Status == TEXT("waiting")
        && DominoTransportProtocol::IsValidMatchId(View.MatchId);
}
void UDominonlineSocialSubsystem::QueueMatchInvite(const FString& FriendId)
{
    if (!IsAvailable() || !DominonlineSocialProtocol::ValidId(FriendId)) return;
    QueuedMatchInviteFriend = FriendId;
    QueuedMatchInviteDeadline = FPlatformTime::Seconds() + 60.0;
    OnChanged.Broadcast();
}
void UDominonlineSocialSubsystem::SendMatchInvite(const FString& FriendId, const FString& MatchId)
{
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("friend_id"), FriendId); O->SetStringField(TEXT("match_id"), MatchId);
    SendSocial(EDominonlineAccountRequest::MatchInviteSend, O, [this](const auto& R)
    { Notify(DominonlineSocialFriendsPrivate::Success(R) ? TEXT("Invitation sent. Press \"Start\" when your friend joins.") : DominonlineSocialFriendsPrivate::Error(R)); });
}
void UDominonlineSocialSubsystem::InviteFriend(const FString& FriendId)
{
    if (!CanInvite() || !DominonlineSocialProtocol::ValidId(FriendId)) return;
    if (CanInviteToMatch())
    {
        SendMatchInvite(FriendId, GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>()->GetRemoteMatchView().MatchId);
        return;
    }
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
bool UDominonlineSocialSubsystem::CanJoinInviteNow(const FDominonlineSocialInvite& Invite) const
{
    if (!Invite.bFriendsVsBots) return true;
    const auto* PC = GetGameInstance() ? Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController()) : nullptr;
    const auto* MatchTransport = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>() : nullptr;
    return PC && PC->IsShowingMainMenu() && PC->GetNetMode() == NM_Standalone
        && MatchTransport && MatchTransport->GetTransportMode() == EDominoTransportMode::Udp && !bMatchInviteJoinPending;
}
void UDominonlineSocialSubsystem::SetInviteStatus(const FString& Status)
{
    InviteStatus = Status; InviteStatusUntil = FPlatformTime::Seconds() + 6.0; Notify(Status);
}
FString UDominonlineSocialSubsystem::GetInviteStatus() const
{
    return FPlatformTime::Seconds() < InviteStatusUntil ? InviteStatus : FString();
}
void UDominonlineSocialSubsystem::AcceptInvite(const FString& Id)
{
    if (!CanShowInvites() || !DominonlineSocialProtocol::ValidId(Id)) return;
    // Check every local precondition BEFORE redeeming: accept marks the invite used on the server.
    const auto* Pending = Invites.FindByPredicate([&Id](const auto& I) { return I.Id == Id; });
    if (!Pending) return;
    if (!CanJoinInviteNow(*Pending)) { SetInviteStatus(TEXT("Leave this room first to accept the invitation.")); return; }
    if (Pending->bFriendsVsBots)
        if (auto* QuickPlay = GetGameInstance()->GetSubsystem<UDominoQuickPlaySubsystem>(); QuickPlay && QuickPlay->IsSearchingOrJoining())
            QuickPlay->CancelQuickPlay();
    auto O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("id"), Id);
    SendSocial(EDominonlineAccountRequest::RoomInviteAccept, O, [this](const auto& R)
    {
        FString Kind, MatchId;
        if (const auto Body = DominonlineSocialProtocol::Object(R.Json)) { Body->TryGetStringField(TEXT("kind"), Kind); Body->TryGetStringField(TEXT("match_id"), MatchId); }
        if (Kind == TEXT("friends_vs_bots"))
        {
            const auto* Controller = Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
            if (!DominonlineSocialFriendsPrivate::Success(R) || !DominoTransportProtocol::IsValidMatchId(MatchId)
                || !Controller || !Controller->IsShowingMainMenu() || !Account->BeginFriendsVsBots(MatchId, false))
            { SetInviteStatus(DominonlineSocialFriendsPrivate::Success(R) ? TEXT("Could not join your friend's room. Try again.") : DominonlineSocialFriendsPrivate::Error(R)); return; }
            bMatchInviteJoinPending = true;
            Invites.Reset(); HideFriends(); SetInviteStatus(TEXT("Joining your friend's room…"));
            return;
        }
        auto* Rooms = GetGameInstance()->GetSubsystem<UDominonlineFriendRoomSubsystem>();
        if (!DominonlineSocialFriendsPrivate::Success(R) || !Rooms || !CanShowInvites() || !Rooms->JoinWithSocialGrant(R.Json))
        { SetInviteStatus(DominonlineSocialFriendsPrivate::Error(R)); return; }
        Invites.Reset(); HideFriends(); OnChanged.Broadcast();
    });
}
void UDominonlineSocialSubsystem::FetchInvites()
{
    if (!IsAvailable() || Account->IsBusy() || bInvitesBusy || !CanShowInvites()) return;
    bInvitesBusy = true; const uint64 Stamp = SocialGeneration; const TWeakObjectPtr<UDominonlineSocialSubsystem> Weak(this);
    // Opt in to code-free friends-vs-bots invites (older clients call without it and never see them).
    InviteRequest = Account->SendSocialRequest(EDominonlineAccountRequest::RoomInviteList, TEXT("{\"include_match_invites\":true}"), [Weak, Stamp](const auto& R)
    {
        if (!Weak.IsValid() || Weak->SocialGeneration != Stamp || !Weak->IsAvailable()) return;
        Weak->InviteRequest.Reset(); Weak->bInvitesBusy = false; TArray<FDominonlineSocialInvite> Rows;
        if (DominonlineSocialFriendsPrivate::Success(R) && DominonlineSocialProtocol::ParseInvites(R.Json, Rows, FPlatformTime::Seconds()))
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
    if (!QueuedMatchInviteFriend.IsEmpty())
    {
        if (Now > QueuedMatchInviteDeadline)
        { QueuedMatchInviteFriend.Empty(); Notify(TEXT("Room did not open; invitation was not sent. Try again.")); }
        else if (CanInviteToMatch() && !bSocialBusy && !Account->IsBusy())
        {
            // Keep the invite queued until a request is really in flight (a token refresh
            // makes SendSocialRequest fail without sending).
            SendMatchInvite(QueuedMatchInviteFriend, GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>()->GetRemoteMatchView().MatchId);
            if (SocialRequest.IsValid()) CancelQueuedMatchInvite();
        }
    }
    if (bMatchInviteJoinPending)
    {
        // An invite join that fails before reaching the lobby must not leave the transport
        // stuck in WebSocket mode on the main menu (every online mode would then refuse).
        auto* MatchTransport = GetGameInstance()->GetSubsystem<UDominoTransportSubsystem>();
        const auto State = MatchTransport ? MatchTransport->GetTransportState() : EDominoTransportState::Disconnected;
        if (!MatchTransport || MatchTransport->GetTransportMode() != EDominoTransportMode::CloudflareWebSocket || MatchTransport->GetRemoteMatchView().bValid)
            bMatchInviteJoinPending = false;
        else if ((State == EDominoTransportState::ConnectionFailed && !MatchTransport->CanRetryOnlineConnection())
            || State == EDominoTransportState::AuthenticationExpired)
        {
            bMatchInviteJoinPending = false;
            const FText Why = MatchTransport->GetTransportStatusText();
            MatchTransport->DisconnectTransport();
            SetInviteStatus(Why.IsEmpty() ? TEXT("Your friend's room is no longer open.") : Why.ToString());
        }
    }
    if (CanShowInvites())
    {
        // Short poll: a friend waiting in a friends-vs-bots lobby should not wait long.
        if (Now >= NextInvites) { NextInvites = Now + 10; FetchInvites(); }
        Invites.RemoveAll([Now](const auto& I) { return I.IsExpired(Now); });
        if (!Invites.IsEmpty() || !GetInviteStatus().IsEmpty())
        {
            if (!InviteBanner) InviteBanner = CreateWidget<UDominonlineSocialInviteWidget>(GetGameInstance(), UDominonlineSocialInviteWidget::StaticClass());
            if (InviteBanner) { InviteBanner->Configure(this); if (!InviteBanner->IsInViewport()) InviteBanner->AddToViewport(179); }
        }
        else if (InviteBanner) { InviteBanner->RemoveFromParent(); InviteBanner = nullptr; }
    }
    else if (InviteBanner) { InviteBanner->RemoveFromParent(); InviteBanner = nullptr; }
}
