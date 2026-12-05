#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominoAdminProtocol.h"
#include "DominonlineAccountTypes.h"
#include "DominoNewsSubsystem.generated.h"

class UDominonlineAccountSubsystem;
class UDominoInboxWidget;

/**
 * What every player sees of admin actions (Docs/ADMIN_GM_PLAN.md): the active
 * global announcements (also for guests) and the signed-in player's personal
 * inbox ("Admin sənə 500 coin verdi."). The main menu polls through Poll().
 */
UCLASS()
class DOMINONLINE_API UDominoNewsSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** Throttled refresh, called by the menu while it is visible. Quiet while automation fixtures own the network. */
    void Poll();
    void FetchAnnouncements();
    void FetchMessages();
    void MarkAllRead();
    /** Opens the inbox (signed-in) or the announcements page (anyone). */
    void ShowInbox(bool bAnnouncements = false);
    void HideInbox();
    bool IsInboxOpen() const;

    const TArray<FDominoAnnouncement>& GetAnnouncements() const { return Announcements; }
    const TArray<FDominoInboxMessage>& GetMessages() const { return Messages; }
    int32 GetUnreadCount() const;
    bool CanUseInbox() const;
    FSimpleMulticastDelegate OnNewsChanged;

#if WITH_DEV_AUTOMATION_TESTS
    void SetPollingForTest(bool bEnabled) { bPollingForTest = bEnabled; NextAnnouncementPoll = NextMessagePoll = 0.; }
    void InstallAccountForTest(UDominonlineAccountSubsystem* In);
    UDominoInboxWidget* GetInboxForTest() const { return Inbox; }
#endif
private:
    UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
    UPROPERTY(Transient) TObjectPtr<UDominoInboxWidget> Inbox;
    TArray<FDominoAnnouncement> Announcements;
    TArray<FDominoInboxMessage> Messages;
    TSet<FString> SeenMessageIds;
    bool bAnnouncementsInFlight = false, bMessagesInFlight = false, bMarkInFlight = false, bHasMessageBaseline = false;
    bool bPollingForTest = false;
    double NextAnnouncementPoll = 0., NextMessagePoll = 0.;
    UFUNCTION() void HandleAuthState(EDominonlineAuthState State);
};
