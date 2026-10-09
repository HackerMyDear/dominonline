#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DominonlineTournamentMatchTypes.h"
#include "DominonlineAccountServices.h"
#include "DominonlineTournamentServerBridge.generated.h"
class ADominoGameMode;
struct FDominoMatchState;
/** Dedicated-server-only integration. No replicated methods, Blueprint setters or player token transport. */
UCLASS()
class DOMINONLINE_API UDominonlineTournamentServerBridge:public UActorComponent
{
 GENERATED_BODY()
public:
 UDominonlineTournamentServerBridge();
 void EndPlay(const EEndPlayReason::Type Reason) override;
 /** Trusted allocator calls this after binding verified Auth identities to Domino sides A/B. */
 bool AssignAndBind(const FString& TournamentId,const FString& MatchId,const FString& TeamMode);
 /** Restore the same server assignment after reconnect; never accept client travel options as authority. */
 bool BindAssignedContext(const FDominonlineTournamentGameContext& Assigned);
 void RetryPendingResult();
 const FDominonlineTournamentResultReceipt& Receipt() const{return LastReceipt;}
 const FDominonlineTournamentGameContext& GameContext() const{return Context;}
 bool HasPendingResult() const{return !PendingPayload.IsEmpty();}
 bool HasConflict() const{return LastReceipt.Conflict;}
 bool CanLaunchAssignedMatch() const{return Context.IsValid()&&!bRemoteCompleted&&!bBlocked&&!HasPendingResult()&&!LastReceipt.Accepted;}
#if WITH_DEV_AUTOMATION_TESTS
 using FTestSender=TFunction<void(const FString&,const FString&,FDominonlineHttpCompletion)>;
 bool InstallTrustedFixture(const FDominonlineTournamentGameContext& Assigned,FTestSender Sender);
 bool InstallFixtureTransport(FTestSender Sender);
 int32 ForwardedForTest() const{return Forwarded;}
#endif
private:
 FDominonlineTournamentGameContext Context;
 FDominonlineTournamentResultReceipt LastReceipt;
 FString PendingPayload,ServerSecret;
 TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> Request;
 FTimerHandle RetryTimer;
 bool bSending=false,bBlocked=false,bRemoteCompleted=false;int32 Attempts=0,AssignmentAttempts=0;uint64 Generation=0;
#if WITH_DEV_AUTOMATION_TESTS
 bool bTrustedFixture=false;int32 Forwarded=0;FTestSender FixtureSender;
#endif
 bool TrustedRuntime() const;
 bool Bind(const FDominonlineTournamentGameContext& Assigned);
 void OnDominoComplete(ADominoGameMode* Mode,const FDominoMatchState& State);
 void Send(const FString& Endpoint,const FString& Body,FDominonlineHttpCompletion Completion);
 FString OutboxPath() const;
 bool SaveOutbox() const;
 bool LoadOutbox();
};
