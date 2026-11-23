#include "DominonlineRewardSubsystem.h"
#include "DominoTransportSubsystem.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "DominoTelemetry.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardWidget.h"
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominonlineRewardPreviewPanel.h"
#include "DominoPlayerController.h"
#include "Engine/World.h"
#endif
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
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	ResetDeveloperPreview();
#endif
 Cancel(); CancelOffline(); HideRewardPresentation();
 if(Account) Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
 Account=nullptr; OnRewardChanged.Clear(); Super::Deinitialize();
}
#if WITH_EDITOR && !UE_BUILD_SHIPPING
bool UDominonlineRewardSubsystem::IsDeveloperPreviewContextAllowed() const
{
	UWorld* World = GetWorld();
	if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone ||
		State != EDominonlineRewardState::Idle || IsBusy() || !GetGameInstance())
	{
		return false;
	}
	const auto* Controller = Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
	return Controller && Controller->IsLocalController() && Controller->IsShowingMainMenu();
}

bool UDominonlineRewardSubsystem::OpenDeveloperPreviewPanel()
{
	if (DeveloperPanel && DeveloperPanel->IsInViewport())
	{
		DeveloperPanel->RemoveFromParent();
		DeveloperPanel = nullptr;
		return true;
	}
	if (!IsDeveloperPreviewContextAllowed() || bDeveloperPreviewActive) return false;
	DeveloperPanel = CreateWidget<UDominonlineRewardPreviewPanel>(GetGameInstance(), UDominonlineRewardPreviewPanel::StaticClass());
	if (!DeveloperPanel) return false;
	DeveloperPanel->AddToViewport(1800);
	return true;
}

bool UDominonlineRewardSubsystem::ShowDeveloperPreview(EDominonlineRewardPreviewKind Kind)
{
	if (!IsDeveloperPreviewContextAllowed()) return false;
	const bool bStarted = StartDeveloperPreview(Kind, true, true);
	if (bStarted && DeveloperPanel)
	{
		DeveloperPanel->RemoveFromParent();
		DeveloperPanel = nullptr;
	}
	return bStarted;
}

void UDominonlineRewardSubsystem::ResetDeveloperPreview()
{
	if (Presentation && bDeveloperPreviewActive)
	{
		Presentation->RemoveFromParent();
		Presentation = nullptr;
	}
	if (DeveloperPanel)
	{
		DeveloperPanel->RemoveFromParent();
		DeveloperPanel = nullptr;
	}
	bDeveloperPreviewActive = false;
	DeveloperPreviewData = {};
}

bool UDominonlineRewardSubsystem::StartDeveloperPreview(
	EDominonlineRewardPreviewKind Kind, bool bRequirePIEContext, bool bPresentWidget)
{
	if ((bRequirePIEContext && !IsDeveloperPreviewContextAllowed()) || IsBusy() || State != EDominonlineRewardState::Idle)
		return false;
	DeveloperPreviewData = DominonlineRewardPreview::Build(Kind);
	bDeveloperPreviewActive = true;
	if (bPresentWidget)
	{
		if (!GetWorld() || !GetGameInstance())
		{
			bDeveloperPreviewActive = false;
			DeveloperPreviewData = {};
			return false;
		}
		Presentation = CreateWidget<UDominonlineRewardWidget>(GetGameInstance(), UDominonlineRewardWidget::StaticClass());
		if (!Presentation)
		{
			bDeveloperPreviewActive = false;
			DeveloperPreviewData = {};
			return false;
		}
		Presentation->PresentPreview(DeveloperPreviewData);
		Presentation->AddToViewport(1900);
	}
	return true;
}
#if WITH_DEV_AUTOMATION_TESTS
bool UDominonlineRewardSubsystem::StartDeveloperPreviewForTest(EDominonlineRewardPreviewKind Kind)
{
	ResetDeveloperPreview();
	return StartDeveloperPreview(Kind, false, false);
}
#endif
#endif
void UDominonlineRewardSubsystem::Cancel()
{
 ++Generation;
 if (OnlineRetryHandle.IsValid()) FTSTicker::GetCoreTicker().RemoveTicker(OnlineRetryHandle);
 OnlineRetryHandle.Reset();
 if(Request.IsValid()) { Request->OnProcessRequestComplete().Unbind(); Request->CancelRequest(); Request->SetContent(TArray<uint8>()); Request.Reset(); }
}
void UDominonlineRewardSubsystem::CancelOffline()
{
 ++OfflineGeneration;
 bPendingOfflineMatchBegin=false;
 if(OfflineRequest.IsValid()) { OfflineRequest->OnProcessRequestComplete().Unbind(); OfflineRequest->CancelRequest(); OfflineRequest->SetContent(TArray<uint8>()); OfflineRequest.Reset(); }
}
void UDominonlineRewardSubsystem::BeginOfflineMatch()
{
 CancelOffline();
 OfflineMatchId.Empty();
 OfflineMatchOwner.Empty();
 if(!Account || !Account->HasSession()) return;
 if(!Account->IsReady() || Account->IsBusy()) { bPendingOfflineMatchBegin=true; return; }
 const uint64 Stamp = OfflineGeneration;
 const FString Owner = Account->GetProfile().UserId;
 const TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 OfflineRequest = Account->SendRewardRequest(EDominonlineAccountRequest::OfflineMatchBegin, TEXT("{}"), [Weak, Stamp, Owner](const FDominonlineHttpResult& Response)
 {
  if(!Weak.IsValid() || Weak->OfflineGeneration != Stamp) return;
  auto* Self = Weak.Get();
  Self->OfflineRequest.Reset();
  FString ParsedMatchId;
  if(Response.bConnected && Response.Status >= 200 && Response.Status < 300
   && DominonlineRewardProtocol::ParseOfflineBegin(Response.Json, ParsedMatchId))
  {
   Self->OfflineMatchId = ParsedMatchId;
   Self->OfflineMatchOwner = Owner;
  }
 });
}
void UDominonlineRewardSubsystem::FinishOfflineMatch(bool bWon)
{
 CancelOffline();
 if(!Account || !Account->HasSession())
 {
  OfflineMatchId.Empty();
  OfflineMatchOwner.Empty();
  SetState(EDominonlineRewardState::Error, TEXT("Coin qazanmaq üçün hesabınıza daxil olun."));
  return;
 }
 if(!Account->IsReady() || OfflineMatchId.IsEmpty()
  || !OfflineMatchOwner.Equals(Account->GetProfile().UserId, ESearchCase::IgnoreCase))
 {
  OfflineMatchId.Empty();
  OfflineMatchOwner.Empty();
  SetState(EDominonlineRewardState::Error, TEXT("Şəbəkəsiz başlanan matç üçün coin verilmir."));
  return;
 }
 const FString ActiveMatch = OfflineMatchId;
 const uint64 Stamp = OfflineGeneration;
 const TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 OfflineRequest = Account->SendRewardRequest(
  EDominonlineAccountRequest::OfflineMatchFinish,
  DominonlineRewardProtocol::OfflineFinishBody(ActiveMatch, bWon),
  [Weak, Stamp](const FDominonlineHttpResult& Response)
 {
  if(!Weak.IsValid() || Weak->OfflineGeneration != Stamp) return;
  auto* Self = Weak.Get();
  Self->OfflineRequest.Reset();
  if(!Response.bConnected || Response.Status < 200 || Response.Status >= 300)
  {
   Self->SetState(EDominonlineRewardState::Error, DominonlineRewardProtocol::SafeError(Response.Status, Response.Json));
   return;
  }
  FDominonlineOfflineMatchFinish Parsed;
  if(!DominonlineRewardProtocol::ParseOfflineFinish(Response.Json, Parsed))
  {
   Self->SetState(EDominonlineRewardState::Error, DominonlineRewardProtocol::SafeError(Response.Status, Response.Json));
   return;
  }
  Self->OfflineMatchId.Empty();
  Self->OfflineMatchOwner.Empty();
  if(Parsed.bRewarded)
  {
   Self->RequestCompletedMatchReward(Parsed.MatchId);
  }
  else if(Parsed.bDuplicate)
  {
   Self->SetState(EDominonlineRewardState::Idle, TEXT("Bu matçın nəticəsi artıq qeydə alınıb."));
  }
  else if(Parsed.PaidToday >= Parsed.DailyPaidLimit)
  {
   Self->SetState(EDominonlineRewardState::Idle,
    FString::Printf(TEXT("Bugünkü offline coin limiti doldu (%d/%d)."), Parsed.PaidToday, Parsed.DailyPaidLimit));
  }
  else
  {
   Self->SetState(EDominonlineRewardState::Idle, TEXT("Bugünkü offline coin limiti doldu."));
  }
 });
}
void UDominonlineRewardSubsystem::SetState(EDominonlineRewardState NewState,const FString& Text)
{ State=NewState; Message=Text; OnRewardChanged.Broadcast(State); }
FString UDominonlineRewardSubsystem::FormatOnlineRewardId(const FString& AuthoritativeMatchId)
{
 FGuid Guid;
 return FGuid::ParseExact(AuthoritativeMatchId, EGuidFormats::Digits, Guid) && Guid.IsValid()
  ? Guid.ToString(EGuidFormats::DigitsWithHyphensLower) : FString();
}

float UDominonlineRewardSubsystem::OnlineRetryDelay(int32 Retry)
{
 static constexpr float Delays[] = { 2.f, 5.f, 10.f, 20.f };
 return Retry >= 0 && Retry < UE_ARRAY_COUNT(Delays) ? Delays[Retry] : 0.f;
}

FString UDominonlineRewardSubsystem::GetOnlineRewardNotice(const FString& AuthoritativeMatchId) const
{
 return AuthoritativeMatchId == LastOnlineMatchId ? OnlineRewardNotice : FString();
}

void UDominonlineRewardSubsystem::RequestOnlineMatchReward(const FString& AuthoritativeMatchId, bool bFriendsVsBots)
{
 if (!Account || Account->IsOfflineGuest() || !Account->HasSession() || IsBusy() || AuthoritativeMatchId == LastOnlineMatchId) return;
 const FString Id = FormatOnlineRewardId(AuthoritativeMatchId);
 if (Id.IsEmpty()) return;
 Cancel();
 LastOnlineMatchId = AuthoritativeMatchId;
 MatchId = Id;
 OwnUser = Account->GetProfile().UserId;
 OnlineRewardNotice.Reset();
 OnlineLookupRetry = 0;
 bOnlineLookup = true;
 bFriendsVsBotsLookup = bFriendsVsBots;
 Event = {}; Result = {}; bLastRewarded = false;
 LookupMatchReward();
}

bool UDominonlineRewardSubsystem::ScheduleOnlineLookup()
{
 const float Delay = bOnlineLookup ? OnlineRetryDelay(OnlineLookupRetry) : 0.f;
 if (Delay <= 0.f) return false;
 ++OnlineLookupRetry;
 const uint64 Stamp = Generation;
 TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 OnlineRetryHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak, Stamp](float)
 {
  if (Weak.IsValid() && Weak->Generation == Stamp)
  {
   Weak->OnlineRetryHandle.Reset();
   Weak->LookupMatchReward();
  }
  return false;
 }), Delay);
 return true;
}

void UDominonlineRewardSubsystem::RequestCompletedMatchReward(const FString& CompletedMatchId)
{
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	// A real completed match always takes precedence if the local world changes
	// while a preview is being dismissed.
	if (bDeveloperPreviewActive) ResetDeveloperPreview();
#endif
 if(IsBusy()) return;
 if(!Account || !Account->IsReady() || Account->IsBusy()) { SetState(EDominonlineRewardState::Error,TEXT("Mükafat üçün hesabınıza daxil olun.")); return; }
 if(!DominonlineRewardProtocol::ValidId(CompletedMatchId)) { SetState(EDominonlineRewardState::Error,TEXT("Matç istinadı etibarlı deyil.")); return; }
 Cancel(); MatchId=CompletedMatchId; OwnUser=Account->GetProfile().UserId; Event={}; Result={}; bLastRewarded=false;
 bOnlineLookup = false;
 LookupMatchReward();
}

void UDominonlineRewardSubsystem::LookupMatchReward()
{
 SetState(EDominonlineRewardState::LoadingEvent);
 if (!Account || !Account->IsReady() || Account->IsBusy())
 {
  if (!ScheduleOnlineLookup()) SetState(EDominonlineRewardState::Error, TEXT("Mükafat hazırda əlçatan deyil."));
  return;
 }
 if (OwnUser.IsEmpty()) OwnUser = Account->GetProfile().UserId;
 if (OwnUser != Account->GetProfile().UserId) { Cancel(); SetState(EDominonlineRewardState::Idle); return; }
 const uint64 Stamp=Generation; const TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 Request=Account->SendRewardRequest(EDominonlineAccountRequest::RewardLookup,DominonlineRewardProtocol::LookupBody(MatchId),[Weak,Stamp](const FDominonlineHttpResult& Response)
 {
  if(!Weak.IsValid() || Weak->Generation!=Stamp) return;
  auto* Self=Weak.Get(); Self->Request.Reset();
  if(!Response.bConnected || Response.Status<200 || Response.Status>=300)
  {
   FString Code;
   TSharedPtr<FJsonObject> Error;
   if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response.Json), Error) && Error)
      if (!Error->TryGetStringField(TEXT("message"), Code)) Error->TryGetStringField(TEXT("error"), Code);
   const bool bNotReady = Code == TEXT("reward_completion_unverified");
   const bool bRetryScheduled = (bNotReady || !Response.bConnected || Response.Status >= 500) && Self->ScheduleOnlineLookup();
   if (bNotReady && Self->bOnlineLookup && Self->bFriendsVsBotsLookup)
    if (auto* GI = Self->GetGameInstance())
     if (auto* Transport = GI->GetSubsystem<UDominoTransportSubsystem>())
      Transport->RequestFriendsVsBotsRewardStatus([Weak, Stamp](bool bUnpaid)
      {
       if (bUnpaid && Weak.IsValid() && Weak->Generation == Stamp && Weak->Event.EventId.IsEmpty())
       {
        Weak->Cancel();
        Weak->OnlineRewardNotice = TEXT("Bugünkü mükafat limiti doldu");
        Weak->SetState(EDominonlineRewardState::Idle, Weak->OnlineRewardNotice);
       }
      });
   if (bRetryScheduled) return;
   if (bNotReady && Self->bOnlineLookup)
    Self->OnlineRewardNotice = TEXT("Mükafat hələ əlçatan deyil.");
   Self->SetState(EDominonlineRewardState::Error,DominonlineRewardProtocol::SafeError(Response.Status,Response.Json));
   return;
  }
  if(!DominonlineRewardProtocol::ParseEvent(Response.Json,Self->OwnUser,Self->MatchId,Self->Event))
  { Self->SetState(EDominonlineRewardState::Error,TEXT("Mükafat cavabı təsdiqlənmədi.")); return; }
  Self->SetState(EDominonlineRewardState::Pending); Self->ShowRewardPresentation();
  // Reopening an already claimed event retrieves its immutable receipt. This
  // replay does not initiate an ad or award anything again.
  if(!Self->Event.Outcome.Equals(TEXT("pending"),ESearchCase::CaseSensitive))
   Self->Claim(Self->Event.Outcome.Equals(TEXT("rewarded_claimed"),ESearchCase::CaseSensitive));
  else if (Self->bOnlineLookup && Self->Event.bEnabled && !Self->IsAdOptionAvailable())
   Self->ClaimNormalReward();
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
  { DominoTelemetry::RecordNonFatal(TEXT("reward_claim_failed"), FString::Printf(TEXT("http_%d"), Response.Status)); Self->SetState(EDominonlineRewardState::Error,DominonlineRewardProtocol::SafeError(Response.Status,Response.Json)); return; }
  if(!DominonlineRewardProtocol::ParseResult(Response.Json,Self->OwnUser,Self->Event,Self->Result)
   || !Self->Result.Outcome.Equals(bRewarded?TEXT("rewarded_claimed"):TEXT("normal_claimed"),ESearchCase::CaseSensitive))
  { Self->SetState(EDominonlineRewardState::Error,TEXT("Mükafat nəticəsi təsdiqlənmədi.")); return; }
  Self->Event.Outcome=Self->Result.Outcome; Self->SetState(EDominonlineRewardState::Claimed); Self->ShowRewardPresentation();
  if(!Self->Result.bDuplicate) DominoTelemetry::LogCoinClaim(TEXT("match_reward"), Self->Result.CoinsGained);
  // A replay receipt can contain historical balances. Refetch authoritative
  // profile/progression instead of assigning the receipt into current cache.
  Self->Account->RefreshOwnProfileSilently();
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
 { Cancel(); CancelOffline(); LastOnlineMatchId.Reset(); OnlineRewardNotice.Reset(); Event={}; Result={}; OwnUser.Empty(); MatchId.Empty(); OfflineMatchId.Empty(); OfflineMatchOwner.Empty(); HideRewardPresentation(); SetState(EDominonlineRewardState::Idle); }
 else if (!Account->IsReady() && State == EDominonlineRewardState::LoadingEvent && bOnlineLookup)
 {
  if (!OnlineRetryHandle.IsValid())
  {
   Cancel();
   if (!ScheduleOnlineLookup()) SetState(EDominonlineRewardState::Error, TEXT("Sessiya yoxlanılır. Daha sonra yenidən cəhd edin."));
  }
 }
 else if(!Account->IsReady() && IsBusy())
 { Cancel(); SetState(EDominonlineRewardState::Error,TEXT("Sessiya yoxlanılır. Daha sonra yenidən cəhd edin.")); }
 else if(AuthState==EDominonlineAuthState::Ready && Account->IsReady() && !Account->IsBusy() && bPendingOfflineMatchBegin)
 { bPendingOfflineMatchBegin=false; BeginOfflineMatch(); }
}
void UDominonlineRewardSubsystem::ShowRewardPresentation()
{
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (bDeveloperPreviewActive) ResetDeveloperPreview();
#endif
 if(!GetWorld() || !GetGameInstance()) return;
 if(!Presentation) Presentation=CreateWidget<UDominonlineRewardWidget>(GetGameInstance(),UDominonlineRewardWidget::StaticClass());
 if(Presentation && !Presentation->IsInViewport()) Presentation->AddToViewport(150);
}
void UDominonlineRewardSubsystem::HideRewardPresentation()
{
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	if (bDeveloperPreviewActive)
	{
		ResetDeveloperPreview();
		return;
	}
#endif
	if(Presentation) Presentation->RemoveFromParent(); Presentation=nullptr;
}
#if WITH_DEV_AUTOMATION_TESTS
bool UDominonlineRewardSubsystem::RunOnlineRetryForTest()
{
 if (!OnlineRetryHandle.IsValid()) return false;
 FTSTicker::GetCoreTicker().RemoveTicker(OnlineRetryHandle);
 OnlineRetryHandle.Reset();
 LookupMatchReward();
 return true;
}

void UDominonlineRewardSubsystem::InstallAccountForTest(UDominonlineAccountSubsystem* InAccount,bool bTestAdProvider)
{
 Cancel(); CancelOffline(); HideRewardPresentation();
 if(Account) Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
 LastOnlineMatchId.Reset(); OnlineRewardNotice.Reset(); bOnlineLookup = false;
 Account=InAccount; bAdProviderIntegrated=bTestAdProvider; Event={}; Result={}; MatchId.Empty(); OwnUser.Empty(); OfflineMatchId.Empty(); OfflineMatchOwner.Empty();
 if(Account) Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
 SetState(EDominonlineRewardState::Idle);
}
#endif
