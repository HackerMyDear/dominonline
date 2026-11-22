#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DominonlineMatchSessionTypes.h"
#include "DominonlineTournamentMatchTypes.h"
#include "DominonlineAccountTypes.h"
#include "Engine/EngineBaseTypes.h"
#include "Containers/Ticker.h"
#include "DominonlineMatchRoutingSubsystem.generated.h"
class IHttpRequest;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDomRoutingChanged);
UCLASS()
class DOMINONLINE_API UDominonlineMatchRoutingSubsystem : public UGameInstanceSubsystem
{
 GENERATED_BODY()
public:
 void Initialize(FSubsystemCollectionBase& Collection) override;
 void Deinitialize() override;
 void Fetch(const FString& MatchId);
 void JoinMatch();
 void ClearLocalRouting();
 bool Busy() const{return bBusy;}
 bool CanJoin() const;
 FString Label() const;
 FString Summary() const;
 const FDomMatchSession& Snapshot() const{return Session;}
 UPROPERTY(BlueprintAssignable) FDomRoutingChanged OnRoutingChanged;
#if WITH_DEV_AUTOMATION_TESTS
 void InstallViewFixture(const FDomMatchSession& S,const FDomSessionPlayer& P,const FString& Status){Reset();Session=S;Player=P;Owner=P.UserId;Match=S.MatchId;State=Status;}
#endif
private:
 UPROPERTY(Transient) TObjectPtr<class UDominonlineAccountSubsystem> Account;
 UPROPERTY(Transient) TObjectPtr<class UDominonlineTournamentSubsystem> Tournaments;
 FDomMatchSession Session;FDomSessionPlayer Player;FString Match,Owner,State;bool bBusy=false,bRevalidating=false,bAutoJoinAfterFetch=false;
 uint64 Generation=0;TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Request;
 FDelegateHandle FailureHandle,TravelHandle;FTSTicker::FDelegateHandle StateTicker;double NextStateFetch=0;
 void TrackConnection();
 UFUNCTION()void AccountChanged(EDominonlineAuthState Value);
 UFUNCTION()void HandleTournamentMatchLaunch(const FDominonlineTournamentGameContext& Context);
 void Reset();void InvalidateRequest();void Travel(FDomJoinAuthorization& Auth);
 void Failure(UWorld* World,class UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Error);
 void TravelFailure(UWorld* World,ETravelFailure::Type Type,const FString& Error);
#if WITH_DEV_AUTOMATION_TESTS
 friend struct FDominonlineMaster5Accessor;
 FTSTicker::FDelegateHandle HarnessTicker;FString HarnessSession,HarnessUser;int32 HarnessSeat=INDEX_NONE;bool HarnessTravelled=false,HarnessReported=false;
 void HarnessReport(const FString& Result,int32 Seat);
#endif
};
