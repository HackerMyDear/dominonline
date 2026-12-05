#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineAccountTypes.h"
#include "DominonlineAccountServices.h"
#include "DominonlineTournamentTypes.h"
#include "DominonlineTournamentMatchTypes.h"
#include "DominonlineTournamentWeeklyCup.h"
#include "DominonlineTournamentSubsystem.generated.h"
class UDominonlineAccountSubsystem;
class UDominonlineTournamentWidget;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDominonlineTournamentChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDominonlineTournamentLaunchRequested,const FDominonlineTournamentGameContext&,Context);
UCLASS()
class DOMINONLINE_API UDominonlineTournamentSubsystem:public UGameInstanceSubsystem
{
 GENERATED_BODY()
public:
 void Initialize(FSubsystemCollectionBase& Collection) override;
 void Deinitialize() override;
 UFUNCTION(BlueprintCallable) void FetchList(bool AdminView=false,int32 Offset=0);
 UFUNCTION(BlueprintCallable) void FetchDetails(const FString& TournamentId,int32 Offset=0);
 UFUNCTION(BlueprintCallable) void Join();
 UFUNCTION(BlueprintCallable) void RetryJoin();
 UFUNCTION(BlueprintCallable) void Withdraw();
 UFUNCTION(BlueprintCallable) void AdminAction(const FString& Action,const FString& Payload=TEXT("{}"));
 UFUNCTION(BlueprintCallable) void FinalizeRewards();
 UFUNCTION(BlueprintCallable) void GenerateBracket();
 UFUNCTION(BlueprintCallable) void ReportDispute(const FString& MatchId,const FString& Reason);
 UFUNCTION(BlueprintCallable) void RequestAssignedMatchLaunch();
 UFUNCTION(BlueprintPure) FDominonlineTournamentGameContext GetNextMatchContext() const;
 /** Həftəsonu Çay Kuboku: summary arrives with every FetchList (get_tournaments.weekly_cup). */
 UFUNCTION(BlueprintCallable) void RefreshWeeklyCup(){FetchList(false,0);}
 UFUNCTION(BlueprintCallable) void JoinWeeklyCup();
 UFUNCTION(BlueprintCallable) void LeaveWeeklyCup();
 UFUNCTION(BlueprintPure) bool CanJoinWeeklyCup() const;
 UFUNCTION(BlueprintPure) bool CanLeaveWeeklyCup() const;
 UFUNCTION(BlueprintPure) FDominonlineWeeklyCup GetWeeklyCup() const{return WeeklyCup;}
 /** For the home screen banner: true when the cup is worth showing right now. */
 UFUNCTION(BlueprintPure) bool ShouldHighlightWeeklyCup() const;
 UFUNCTION(BlueprintPure) FString GetWeeklyCupHeadline() const;
 UFUNCTION(BlueprintPure) FString GetWeeklyCupStateLine() const;
 UFUNCTION(BlueprintCallable) void Show(bool AdminView=false);
 UFUNCTION(BlueprintCallable) void Hide();
 UFUNCTION(BlueprintPure) bool IsBusy() const{return bBusy;}
 UFUNCTION(BlueprintPure) bool CanAdmin() const;
 UFUNCTION(BlueprintPure) bool CanJoin() const;
 UFUNCTION(BlueprintPure) FString GetMessage() const{return Message;}
 UFUNCTION(BlueprintPure) TArray<FDominonlineTournament> GetTournaments() const{return Tournaments;}
 UFUNCTION(BlueprintPure) FDominonlineTournamentDetails GetTournamentDetails() const{return Details;}
 UFUNCTION(BlueprintPure) FDominonlineTournamentRegistrationResult GetRegistrationResult() const{return Receipt;}
 bool HasPendingJoin() const{return !Pending.Request.IsEmpty()||bIntentBlocked;}
 const TArray<FDominonlineTournament>& GetList() const{return Tournaments;}
 const FDominonlineTournamentDetails& GetDetails() const{return Details;}
 const FDominonlineTournamentRegistrationResult& GetReceipt() const{return Receipt;}
 const TArray<FString>& GetFormats() const{return Formats;}
 const TArray<FString>& GetModes() const{return Modes;}
 const TArray<FString>& GetRefunds() const{return Refunds;}
 bool HasMore() const{return bMore;}
 int32 ListOffset() const{return Offset;}
 UPROPERTY(BlueprintAssignable) FDominonlineTournamentChanged OnTournamentChanged;
 UPROPERTY(BlueprintAssignable) FDominonlineTournamentLaunchRequested OnTournamentMatchLaunchRequested;
#if WITH_DEV_AUTOMATION_TESTS
 void InstallAccountForTest(UDominonlineAccountSubsystem* InAccount);
 void SetWeeklyCupForTest(const FDominonlineWeeklyCup& Cup){WeeklyCup=Cup;}
 const FDominonlineTournamentJoinIntent& IntentForTest() const{return Pending;}
#endif
private:
 UPROPERTY(Transient) TObjectPtr<UDominonlineAccountSubsystem> Account;
 UPROPERTY(Transient) TObjectPtr<UDominonlineTournamentWidget> Presentation;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Request;
 TArray<FDominonlineTournament> Tournaments;TArray<FString> Formats,Modes,Refunds;
 FDominonlineTournamentDetails Details;FDominonlineTournamentRegistrationResult Receipt;FDominonlineWeeklyCup WeeklyCup;FDominonlineTournamentJoinIntent Pending;
 FString Owner,SelectedId,Message;uint64 Generation=0;int32 Offset=0;bool bBusy=false,bMore=false,bAdminList=false,bIntentBlocked=false,bRefreshDetails=false;
 bool CanRequest() const;
 void Cancel();
 void Notify(const FString& Text=FString());
 void Send(EDominonlineAccountRequest Kind,const FString& Body,FDominonlineHttpCompletion Completion);
 UFUNCTION() void HandleAccount(EDominonlineAuthState State);
 UFUNCTION() void HandleProfileRefreshed();
};
