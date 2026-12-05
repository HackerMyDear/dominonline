#include "DominoNewsSubsystem.h"
#include "DominoInboxWidget.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Blueprint/UserWidget.h"

namespace
{
    constexpr double AnnouncementPollSeconds = 300.;
    constexpr double MessagePollSeconds = 90.;
}

void UDominoNewsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Account = Collection.InitializeDependency<UDominonlineAccountSubsystem>();
    if (Account) Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominoNewsSubsystem::HandleAuthState);
}

void UDominoNewsSubsystem::Deinitialize()
{
    HideInbox();
    if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &UDominoNewsSubsystem::HandleAuthState);
    Account = nullptr;
    Super::Deinitialize();
}

#if WITH_DEV_AUTOMATION_TESTS
void UDominoNewsSubsystem::InstallAccountForTest(UDominonlineAccountSubsystem* In)
{
    if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &UDominoNewsSubsystem::HandleAuthState);
    Account = In; Announcements.Reset(); Messages.Reset(); SeenMessageIds.Reset(); bHasMessageBaseline = false;
    bAnnouncementsInFlight = bMessagesInFlight = bMarkInFlight = false;
    if (Account) Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominoNewsSubsystem::HandleAuthState);
}
#endif

void UDominoNewsSubsystem::HandleAuthState(EDominonlineAuthState State)
{
    // A different account (or sign-out) never sees the previous player's inbox.
    if (!Account || !Account->IsReady())
    {
        if (!Messages.IsEmpty()) { Messages.Reset(); OnNewsChanged.Broadcast(); }
        SeenMessageIds.Reset(); bHasMessageBaseline = false;
        if (State != EDominonlineAuthState::Ready) HideInbox();
    }
    NextMessagePoll = 0.;
}

bool UDominoNewsSubsystem::CanUseInbox() const { return Account && Account->IsReady() && !Account->IsOfflineGuest(); }

int32 UDominoNewsSubsystem::GetUnreadCount() const
{
    int32 Count = 0;
    for (const auto& M : Messages) if (!M.bRead) ++Count;
    return Count;
}

void UDominoNewsSubsystem::Poll()
{
    if (!Account) return;
#if WITH_DEV_AUTOMATION_TESTS
    if (Account->UsesTestServices() && !bPollingForTest) return;
#endif
    const double Now = FPlatformTime::Seconds();
    if (Now >= NextAnnouncementPoll && !bAnnouncementsInFlight) { NextAnnouncementPoll = Now + AnnouncementPollSeconds; FetchAnnouncements(); }
    if (CanUseInbox() && Now >= NextMessagePoll && !bMessagesInFlight) { NextMessagePoll = Now + MessagePollSeconds; FetchMessages(); }
}

void UDominoNewsSubsystem::FetchAnnouncements()
{
    if (!Account || bAnnouncementsInFlight) return;
    bAnnouncementsInFlight = true;
    const TWeakObjectPtr<UDominoNewsSubsystem> Weak(this);
    const auto Request = Account->SendNewsRequest(EDominonlineAccountRequest::NewsAnnouncements, TEXT("{}"), [Weak](const FDominonlineHttpResult& Result)
    {
        if (!Weak.IsValid()) return;
        Weak->bAnnouncementsInFlight = false;
        TArray<FDominoAnnouncement> Parsed;
        // A failed or missing RPC keeps the banner hidden rather than showing stale or broken text.
        if (!DominoAdminProtocol::Succeeded(Result) || !DominoAdminProtocol::ParseAnnouncements(Result.Json, Parsed)) Parsed.Reset();
        Weak->Announcements = MoveTemp(Parsed);
        Weak->OnNewsChanged.Broadcast();
    });
    if (!Request.IsValid()) bAnnouncementsInFlight = false;
}

void UDominoNewsSubsystem::FetchMessages()
{
    if (!CanUseInbox() || bMessagesInFlight) return;
    bMessagesInFlight = true;
    const TWeakObjectPtr<UDominoNewsSubsystem> Weak(this);
    const auto Request = Account->SendNewsRequest(EDominonlineAccountRequest::NewsMyMessages, TEXT("{\"p_limit\":20}"), [Weak](const FDominonlineHttpResult& Result)
    {
        if (!Weak.IsValid()) return;
        UDominoNewsSubsystem* Self = Weak.Get();
        Self->bMessagesInFlight = false;
        TArray<FDominoInboxMessage> Parsed;
        if (!DominoAdminProtocol::Succeeded(Result) || !DominoAdminProtocol::ParseMessages(Result.Json, Parsed)) return;
        bool bNewUnread = false;
        for (const auto& M : Parsed)
        {
            if (!M.bRead && !Self->SeenMessageIds.Contains(M.Id)) bNewUnread = true;
            Self->SeenMessageIds.Add(M.Id);
        }
        // An admin change made on the web while this player is in the menu: show the new balance and items now.
        if (bNewUnread && Self->bHasMessageBaseline && Self->Account && Self->Account->IsReady())
        {
            Self->Account->RefreshOwnProfileSilently();
            if (auto* GI = Self->GetGameInstance())
                if (auto* Inventory = GI->GetSubsystem<UDominonlineInventorySubsystem>()) if (!Inventory->IsBusy()) Inventory->RefreshInventory();
        }
        Self->bHasMessageBaseline = true;
        Self->Messages = MoveTemp(Parsed);
        Self->OnNewsChanged.Broadcast();
    });
    if (!Request.IsValid()) bMessagesInFlight = false;
}

void UDominoNewsSubsystem::MarkAllRead()
{
    if (!CanUseInbox() || bMarkInFlight || GetUnreadCount() == 0) return;
    bMarkInFlight = true;
    // Optimistic: the badge clears now; the next poll restores it if the server did not mark.
    for (auto& M : Messages) M.bRead = true;
    OnNewsChanged.Broadcast();
    const TWeakObjectPtr<UDominoNewsSubsystem> Weak(this);
    const auto Request = Account->SendNewsRequest(EDominonlineAccountRequest::NewsMarkRead, TEXT("{}"), [Weak](const FDominonlineHttpResult&)
    {
        if (Weak.IsValid()) Weak->bMarkInFlight = false;
    });
    if (!Request.IsValid()) bMarkInFlight = false;
}

void UDominoNewsSubsystem::ShowInbox(bool bAnnouncements)
{
    if ((!bAnnouncements && !CanUseInbox()) || !GetGameInstance()) return;
    if (!Inbox) Inbox = CreateWidget<UDominoInboxWidget>(GetGameInstance(), UDominoInboxWidget::StaticClass());
    if (!Inbox) return;
    if (!Inbox->IsInViewport()) Inbox->AddToViewport(175);
    Inbox->ShowAnnouncements(bAnnouncements || !CanUseInbox());
    FetchMessages();
}

void UDominoNewsSubsystem::HideInbox()
{
    if (Inbox) Inbox->RemoveFromParent();
    Inbox = nullptr;
}

bool UDominoNewsSubsystem::IsInboxOpen() const { return Inbox && Inbox->IsInViewport(); }
