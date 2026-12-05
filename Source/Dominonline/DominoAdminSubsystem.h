#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominoAdminProtocol.h"
#include "DominonlineAccountServices.h"
#include "DominonlineAccountTypes.h"
#include "DominoAdminSubsystem.generated.h"

class UDominonlineAccountSubsystem;
class UDominoAdminPanelWidget;

/**
 * In-game admin / GM powers (Docs/ADMIN_GM_PLAN.md): auditor reads and GM
 * writes over the admin RPCs. The client only gates who may *send*; every RPC
 * re-checks require_admin() on the server, which is the real security.
 * The panel UI confirms every write before it reaches this subsystem.
 */
UCLASS()
class DOMINONLINE_API UDominoAdminSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    enum class ESection : uint8 { Dashboard, Players, Announcements, Reports, Settings };

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    bool CanAdmin() const;
    void Show(ESection Section = ESection::Dashboard);
    void Hide();
    bool IsOpen() const;
    UDominoAdminPanelWidget* GetPanel() const { return Panel; }

    // Auditor (read only)
    void LoadDashboard();
    void SearchPlayers(const FString& Query);
    void OpenPlayer(const FString& UserId);
    void ClosePlayer();
    void LoadReports();
    void LoadConfig();
    void LoadCosmetics();

    // GM (writes). Each returns false with a status message when the input is rejected locally.
    bool AdjustCoins(const FString& UserId, int64 Delta, const FString& Reason);
    bool AdjustXp(const FString& UserId, int64 Delta, const FString& Reason);
    bool GrantItem(const FString& UserId, const FString& ItemKey, const FString& Reason);
    bool RevokeItem(const FString& UserId, const FString& ItemKey, const FString& Reason);
    bool UnlockAllFor(const FString& UserId);
    bool UnlockAllMine();
    bool RenamePlayer(const FString& UserId, const FString& NewName, const FString& Reason);
    bool SendPlayerMessage(const FString& UserId, const FString& Title, const FString& Body);
    bool SetBan(const FString& UserId, bool bBanned, const FString& Reason, int32 Days);
    bool PublishAnnouncement(const FString& Title, const FString& Body, const FString& Style, int32 Hours);
    bool EndAnnouncement(const FString& Id);
    bool SetWeeklyCup(bool bEnabled);
    bool ResolveReport(const FString& ReportId, const FString& Note);

    const TArray<FDominoAdminStat>& GetDashboard() const { return Dashboard; }
    const TArray<FDominoAdminLine>& GetAuditLog() const { return AuditLog; }
    const TArray<FDominoAdminPlayerRow>& GetSearchResults() const { return SearchResults; }
    const FDominoAdminPlayerCard& GetPlayer() const { return Player; }
    bool HasPlayer() const { return bHasPlayer; }
    const TArray<FDominoAdminReport>& GetReports() const { return Reports; }
    const FDominoAdminConfig& GetConfig() const { return Config; }
    bool HasConfig() const { return bHasConfig; }
    const TArray<FDominoAdminCosmetic>& GetCosmetics() const { return Cosmetics; }
    FString GetStatus() const { return Status; }
    bool IsStatusError() const { return bStatusError; }
    bool IsWriting() const { return bWriteInFlight; }
    bool IsLoading() const { return ReadsInFlight > 0; }
    FString GetOwnUserId() const;
    FSimpleMulticastDelegate OnAdminChanged;

#if WITH_DEV_AUTOMATION_TESTS
    void InstallAccountForTest(UDominonlineAccountSubsystem* In);
#endif
private:
    UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
    UPROPERTY(Transient) TObjectPtr<UDominoAdminPanelWidget> Panel;
    TArray<FDominoAdminStat> Dashboard;
    TArray<FDominoAdminLine> AuditLog;
    TArray<FDominoAdminPlayerRow> SearchResults;
    FDominoAdminPlayerCard Player;
    TArray<FDominoAdminReport> Reports;
    FDominoAdminConfig Config;
    TArray<FDominoAdminCosmetic> Cosmetics;
    FString Status;
    bool bStatusError = false, bHasPlayer = false, bHasConfig = false, bWriteInFlight = false;
    int32 ReadsInFlight = 0;
    void SetStatus(const FString& Text, bool bError);
    void Read(EDominonlineAccountRequest Kind, const TSharedRef<FJsonObject>& Args, TFunction<void(const FDominonlineHttpResult&)> OnOk);
    bool Write(EDominonlineAccountRequest Kind, const TSharedRef<FJsonObject>& Args, const FString& TargetUserId, const TCHAR* SuccessText);
    bool RejectLocally(const TCHAR* Text);
    void AfterWrite(EDominonlineAccountRequest Kind, const FString& TargetUserId);
    UFUNCTION() void HandleAuthState(EDominonlineAuthState State);
};
