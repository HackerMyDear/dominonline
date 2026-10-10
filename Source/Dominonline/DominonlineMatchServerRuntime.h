#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DominonlineMatchSessionTypes.h"
#include "DominonlineAccountServices.h"
#include "Engine/NetworkDelegates.h"
#include "DominonlineMatchServerRuntime.generated.h"
class APlayerController;
/** Exists on GameMode only. A per-session proof is read only by a dedicated process. */
UCLASS()
class DOMINONLINE_API UDominonlineMatchServerRuntime : public UActorComponent
{
 GENERATED_BODY()
public:
 void BeginPlay() override;
 void EndPlay(const EEndPlayReason::Type Reason) override;
 bool IsManaged() const{return bManaged;}
 bool IsReady() const{return bReady&&!bFailed;}
 bool CanStart() const{return IsReady()&&bStarting&&Session.Status==TEXT("in_progress")&&Controllers.Num()==4;}
 void Validate(const FString& Options,TFunction<void(const FString&)> Complete);
 bool Reserve(const FString& Options,APlayerController* Controller);
 void Connected(APlayerController* Controller);
 void Disconnected(APlayerController* Controller);
 int32 Seat(APlayerController* Controller) const;
 FString User(APlayerController* Controller) const;
 void SendResult(const FString& Body,FDominonlineHttpCompletion Completion);
 void ResolveEncryption(const FString& Reference,const FOnEncryptionKeyResponse& Delegate);
private:
 struct FAdmission{FString Id,User;int32 Seat=INDEX_NONE,Team=INDEX_NONE;FDateTime Expiry;};
 FDomServerStartup Startup;FDomMatchSession Session;TArray<FDomSessionPlayer> Players;
 FString Proof;int32 ConnectionChanges=0;bool bManaged=false,bReady=false,bFailed=false,bSendingHeartbeat=false,bStarting=false;
 TMap<FString,FAdmission> Pending;
 TSet<FString> EncryptionAdmissions;
 bool bShutdownScheduled=false;
 TMap<TWeakObjectPtr<APlayerController>,FAdmission> Controllers;
 TArray<TSharedPtr<IHttpRequest,ESPMode::ThreadSafe>> Requests;
 FTimerHandle Timer;double Began=0;
 void Register();void Pulse();void Fail();
 void Send(const FString& Action,const TSharedPtr<FJsonObject>& Payload,FDominonlineHttpCompletion Completion);
 bool ParseContext(const FString& Json);
};
