#include "DominonlineRewardSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardWidget.h"
#include "Engine/GameInstance.h"
#include "Interfaces/IHttpRequest.h"
void UDominonlineRewardSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
 Collection.InitializeDependency<UDominonlineAccountSubsystem>(); Super::Initialize(Collection);
 Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
 Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
}
void UDominonlineRewardSubsystem::Deinitialize()
{
 Cancel(); HideRewardPresentation();
 if(Account) Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
 Account=nullptr; OnRewardChanged.Clear(); Super::Deinitialize();
}
void UDominonlineRewardSubsystem::Cancel()
{
 ++Generation;
 if(Request.IsValid()) { Request->OnProcessRequestComplete().Unbind(); Request->CancelRequest(); Request->SetContent(TArray<uint8>()); Request.Reset(); }
}
void UDominonlineRewardSubsystem::SetState(EDominonlineRewardState NewState,const FString& Text)
{ State=NewState; Message=Text; OnRewardChanged.Broadcast(State); }
void UDominonlineRewardSubsystem::RequestCompletedMatchReward(const FString& CompletedMatchId)
{
 if(IsBusy()) return;
 if(!Account || !Account->IsReady() || Account->IsBusy()) { SetState(EDominonlineRewardState::Error,TEXT("Mükafat üçün hesabınıza daxil olun.")); return; }
 if(!DominonlineRewardProtocol::ValidId(CompletedMatchId)) { SetState(EDominonlineRewardState::Error,TEXT("Matç istinadı etibarlı deyil.")); return; }
 Cancel(); MatchId=CompletedMatchId; OwnUser=Account->GetProfile().UserId; Event={}; Result={}; bLastRewarded=false;
 const uint64 Stamp=Generation; const TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 SetState(EDominonlineRewardState::LoadingEvent);
 Request=Account->SendRewardRequest(EDominonlineAccountRequest::RewardLookup,DominonlineRewardProtocol::LookupBody(MatchId),[Weak,Stamp](const FDominonlineHttpResult& Response)
 {
  if(!Weak.IsValid() || Weak->Generation!=Stamp) return;
  auto* Self=Weak.Get(); Self->Request.Reset();
  if(!Response.bConnected || Response.Status<200 || Response.Status>=300)
  { Self->SetState(EDominonlineRewardState::Error,DominonlineRewardProtocol::SafeError(Response.Status,Response.Json)); return; }
  if(!DominonlineRewardProtocol::ParseEvent(Response.Json,Self->OwnUser,Self->MatchId,Self->Event))
  { Self->SetState(EDominonlineRewardState::Error,TEXT("Mükafat cavabı təsdiqlənmədi.")); return; }
  Self->SetState(EDominonlineRewardState::Pending); Self->ShowRewardPresentation();
  // Reopening an already claimed event retrieves its immutable receipt. This
  // replay does not initiate an ad or award anything again.
  if(!Self->Event.Outcome.Equals(TEXT("pending"),ESearchCase::CaseSensitive))
   Self->Claim(Self->Event.Outcome.Equals(TEXT("rewarded_claimed"),ESearchCase::CaseSensitive));
 });
}
void UDominonlineRewardSubsystem::ClaimNormalReward() { Claim(false); }
void UDominonlineRewardSubsystem::ClaimRewardedAlternative() { Claim(true); }
void UDominonlineRewardSubsystem::Claim(bool bRewarded)
{
 if(IsBusy() || !Account || !Account->IsReady() || Account->IsBusy()) return;
 const bool bReplay=Event.Outcome.Equals(bRewarded?TEXT("rewarded_claimed"):TEXT("normal_claimed"),ESearchCase::CaseSensitive);
 if(Event.EventId.IsEmpty() || (!Event.bEnabled && !bReplay)) { SetState(EDominonlineRewardState::Error,TEXT("Mükafat hazırda əlçatan deyil.")); return; }
 if(bRewarded && !bReplay && !IsAdOptionAvailable()) { SetState(EDominonlineRewardState::Error,TEXT("Reklam mükafatı hazırda əlçatan deyil.")); return; }
 if(!OwnUser.Equals(Account->GetProfile().UserId,ESearchCase::IgnoreCase)) { HandleAccountState(EDominonlineAuthState::Unauthenticated); return; }
 Cancel(); bLastRewarded=bRewarded;
 const uint64 Stamp=Generation; const TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 SetState(EDominonlineRewardState::Claiming);
 Request=Account->SendRewardRequest(EDominonlineAccountRequest::RewardClaim,DominonlineRewardProtocol::ClaimBody(Event.EventId,bRewarded),[Weak,Stamp,bRewarded](const FDominonlineHttpResult& Response)
 {
  if(!Weak.IsValid() || Weak->Generation!=Stamp) return;
  auto* Self=Weak.Get(); Self->Request.Reset();
  if(!Response.bConnected || Response.Status<200 || Response.Status>=300)
  { Self->SetState(EDominonlineRewardState::Error,DominonlineRewardProtocol::SafeError(Response.Status,Response.Json)); return; }
  if(!DominonlineRewardProtocol::ParseResult(Response.Json,Self->OwnUser,Self->Event,Self->Result)
   || !Self->Result.Outcome.Equals(bRewarded?TEXT("rewarded_claimed"):TEXT("normal_claimed"),ESearchCase::CaseSensitive))
  { Self->SetState(EDominonlineRewardState::Error,TEXT("Mükafat nəticəsi təsdiqlənmədi.")); return; }
  Self->Event.Outcome=Self->Result.Outcome; Self->SetState(EDominonlineRewardState::Claimed); Self->ShowRewardPresentation();
  // A replay receipt can contain historical balances. Refetch authoritative
  // profile/progression instead of assigning the receipt into current cache.
  Self->Account->FetchOwnProfile();
 });
}
void UDominonlineRewardSubsystem::RetryRewardRequest()
{
 if(IsBusy()) return;
 if(Event.EventId.IsEmpty()) RequestCompletedMatchReward(MatchId); else Claim(bLastRewarded);
}
void UDominonlineRewardSubsystem::HandleAccountState(EDominonlineAuthState AuthState)
{
 if(!Account || !Account->HasSession() || AuthState==EDominonlineAuthState::Unauthenticated)
 { Cancel(); Event={}; Result={}; OwnUser.Empty(); MatchId.Empty(); HideRewardPresentation(); SetState(EDominonlineRewardState::Idle); }
 else if(!Account->IsReady() && IsBusy())
 { Cancel(); SetState(EDominonlineRewardState::Error,TEXT("Sessiya yoxlanılır. Daha sonra yenidən cəhd edin.")); }
}
void UDominonlineRewardSubsystem::ShowRewardPresentation()
{
 if(!GetWorld() || !GetGameInstance()) return;
 if(!Presentation) Presentation=CreateWidget<UDominonlineRewardWidget>(GetGameInstance(),UDominonlineRewardWidget::StaticClass());
 if(Presentation && !Presentation->IsInViewport()) Presentation->AddToViewport(150);
}
void UDominonlineRewardSubsystem::HideRewardPresentation()
{ if(Presentation) Presentation->RemoveFromParent(); Presentation=nullptr; }
#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineRewardSubsystem::InstallAccountForTest(UDominonlineAccountSubsystem* InAccount,bool bTestAdProvider)
{
 Cancel(); HideRewardPresentation();
 if(Account) Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
 Account=InAccount; bAdProviderIntegrated=bTestAdProvider; Event={}; Result={}; MatchId.Empty(); OwnUser.Empty();
 if(Account) Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
 SetState(EDominonlineRewardState::Idle);
}
#endif
