#include "DominonlineRewardSubsystem.h"
#include "DominoTransportSubsystem.h"
#include "DominoText.h"
#include "DominoPresentationStyle.h"
#include "DominonlineSecureGameInstance.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "DominoTelemetry.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SafeZone.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "UObject/UObjectGlobals.h"
#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "DominonlineRewardPreviewPanel.h"
#include "DominoPlayerController.h"
#endif
#include "Engine/GameInstance.h"
#include "Interfaces/IHttpRequest.h"

namespace
{
 bool ParsePendingNonNegInt64(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, int64& Out)
 {
  FString Text;
  if (!Obj.IsValid() || !Obj->TryGetStringField(Field, Text) || Text.IsEmpty() || Text.Len() > 19) return false;
  Out = 0;
  for (const TCHAR C : Text)
  {
   if (C < TEXT('0') || C > TEXT('9') || Out > (MAX_int64 - (C - TEXT('0'))) / 10) return false;
   Out = Out * 10 + (C - TEXT('0'));
  }
  return true;
 }
}

void UDominonlineRewardToastWidget::SetAnnouncement(const FString& InText)
{
 PendingText = InText;
 if (Caption) Caption->SetText(DominoText::Text(PendingText));
}

TSharedRef<SWidget> UDominonlineRewardToastWidget::RebuildWidget()
{
 if (WidgetTree && !WidgetTree->RootWidget) BuildTree();
 return Super::RebuildWidget();
}

void UDominonlineRewardToastWidget::BuildTree()
{
 SetVisibility(ESlateVisibility::HitTestInvisible);
 UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
 Root->SetVisibility(ESlateVisibility::HitTestInvisible);
 WidgetTree->RootWidget = Root;
 USafeZone* Safe = WidgetTree->ConstructWidget<USafeZone>();
 Safe->SetVisibility(ESlateVisibility::HitTestInvisible);
 UCanvasPanelSlot* SafeSlot = Root->AddChildToCanvas(Safe);
 SafeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
 SafeSlot->SetOffsets(FMargin(16.f, 20.f, 16.f, 0.f));
 UVerticalBox* Top = WidgetTree->ConstructWidget<UVerticalBox>();
 Top->SetVisibility(ESlateVisibility::HitTestInvisible);
 Safe->SetContent(Top);
 UBorder* Pill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PendingRewardBanner"));
 Pill->SetVisibility(ESlateVisibility::HitTestInvisible);
 Pill->SetBrush(FSlateRoundedBoxBrush(DominoPresentationStyle::GlassFillStrong, 20.f, DominoPresentationStyle::GoldGlow, 1.5f));
 Pill->SetBrushColor(FLinearColor::White);
 Pill->SetPadding(FMargin(22.f, 12.f));
 UVerticalBoxSlot* PillSlot = Top->AddChildToVerticalBox(Pill);
 PillSlot->SetHorizontalAlignment(HAlign_Center);
 Caption = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PendingRewardBannerText"));
 DominoPresentationStyle::Text(Caption, 19, DominoPresentationStyle::Gold);
 Caption->SetJustification(ETextJustify::Center);
 Caption->SetAutoWrapText(true);
 Caption->SetText(DominoText::Text(PendingText));
 Pill->SetContent(Caption);
}

void UDominonlineRewardSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
 Collection.InitializeDependency<UDominonlineAccountSubsystem>(); Super::Initialize(Collection);
 Account=GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
 Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
 PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UDominonlineRewardSubsystem::HandlePostLoadMap);
 if (Account && Account->IsReady() && !Account->IsOfflineGuest())
 {
  const FString UserId = Account->GetProfile().UserId;
  if (!UserId.IsEmpty())
  {
   PendingCheckOwner = UserId;
   SchedulePendingRewardCheck(0.f);
  }
 }
}
void UDominonlineRewardSubsystem::Deinitialize()
{
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	ResetDeveloperPreview();
#endif
 Cancel(); CancelOffline(); CancelPendingRewards(); HideRewardPresentation();
 if (PostLoadMapHandle.IsValid())
 {
  FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
  PostLoadMapHandle.Reset();
 }
 if(Account) Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
 Account=nullptr; OnRewardChanged.Clear(); OnPendingRewardAnnounced.Clear(); Super::Deinitialize();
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
void UDominonlineRewardSubsystem::BeginOfflineMatch(int32 ComputerLevel)
{
 CancelOffline();
 OfflineComputerLevel = (ComputerLevel >= 1 && ComputerLevel <= 7) ? ComputerLevel : 0;
 OfflineMatchId.Empty();
 OfflineMatchOwner.Empty();
 if(!Account || !Account->HasSession()) return;
 if(!Account->IsReady() || Account->IsBusy()) { bPendingOfflineMatchBegin=true; return; }
 const uint64 Stamp = OfflineGeneration;
 const FString Owner = Account->GetProfile().UserId;
 const TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 OfflineRequest = Account->SendRewardRequest(EDominonlineAccountRequest::OfflineMatchBegin,
  OfflineComputerLevel > 0 ? FString::Printf(TEXT("{\"p_level\":%d}"), OfflineComputerLevel) : FString(TEXT("{}")), [Weak, Stamp, Owner](const FDominonlineHttpResult& Response)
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
  else if(Response.bConnected && Response.Status == 404 && Self->OfflineComputerLevel > 0)
  {
   // Server without the per-level reward migration: fall back to the flat offline reward.
   Self->BeginOfflineMatch(0);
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

bool UDominonlineRewardSubsystem::IsOnlineRewardLookupInProgress(const FString& AuthoritativeMatchId) const
{
 return !AuthoritativeMatchId.IsEmpty()
  && AuthoritativeMatchId == LastOnlineMatchId
  && (State == EDominonlineRewardState::LoadingEvent || State == EDominonlineRewardState::Claiming);
}

void UDominonlineRewardSubsystem::NotifyLeftOnlineMatchEnd(const FString& AuthoritativeMatchId)
{
 if (!AuthoritativeMatchId.IsEmpty() && AuthoritativeMatchId == LastOnlineMatchId && State != EDominonlineRewardState::Claimed)
 {
  bPendingFollowUpAfterOnlineMatch = true;
  Cancel();
  LastOnlineMatchId.Reset();
  bOnlineLookup = false;
  SetState(EDominonlineRewardState::Idle);
 }
}

bool UDominonlineRewardSubsystem::ParsePendingMatchRewards(const FString& Json, TArray<FDominonlinePendingMatchReward>& OutRewards)
{
 OutRewards.Reset();
 if (Json.Len() > 65536) return false;
 TSharedPtr<FJsonObject> Obj;
 if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Obj, FJsonSerializer::EFlags::StoreNumbersAsStrings)
  || !Obj.IsValid() || Obj->HasField(TEXT("error")))
 {
  return false;
 }
 const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
 if (!Obj->TryGetArrayField(TEXT("rewards"), Items) || !Items) return false;
 TSet<FString> SeenIds;
 for (const TSharedPtr<FJsonValue>& Value : *Items)
 {
  if (OutRewards.Num() >= 20) break;
  const TSharedPtr<FJsonObject>* ItemObj = nullptr;
  if (!Value.IsValid() || !Value->TryGetObject(ItemObj) || !ItemObj || !ItemObj->IsValid()) continue;
  FDominonlinePendingMatchReward Item;
  if (!(*ItemObj)->TryGetStringField(TEXT("id"), Item.EventId) || !DominonlineRewardProtocol::ValidId(Item.EventId)
   || !(*ItemObj)->TryGetStringField(TEXT("match_id"), Item.MatchId) || !DominonlineRewardProtocol::ValidId(Item.MatchId)
   || !ParsePendingNonNegInt64(*ItemObj, TEXT("coins"), Item.Coins)
   || !ParsePendingNonNegInt64(*ItemObj, TEXT("xp"), Item.XP))
  {
   continue;
  }
  (*ItemObj)->TryGetStringField(TEXT("created_at"), Item.CreatedAt);
  const FString Key = Item.EventId.ToLower();
  if (SeenIds.Contains(Key)) continue;
  SeenIds.Add(Key);
  OutRewards.Add(MoveTemp(Item));
 }
 return true;
}

void UDominonlineRewardSubsystem::CancelPendingRewards()
{
 ++PendingGeneration;
 if (PendingCheckHandle.IsValid()) FTSTicker::GetCoreTicker().RemoveTicker(PendingCheckHandle);
 PendingCheckHandle.Reset();
 if (PendingRewardsRequest.IsValid())
 {
  PendingRewardsRequest->OnProcessRequestComplete().Unbind();
  PendingRewardsRequest->CancelRequest();
  PendingRewardsRequest->SetContent(TArray<uint8>());
  PendingRewardsRequest.Reset();
 }
 PendingRewardQueue.Reset();
 PendingClaimedCoins = 0;
 bPendingListInFlight = false;
 bClaimingPendingRewards = false;
 HidePendingRewardAnnouncement();
}

void UDominonlineRewardSubsystem::SchedulePendingRewardCheck(float DelaySeconds)
{
 if (PendingCheckHandle.IsValid()) FTSTicker::GetCoreTicker().RemoveTicker(PendingCheckHandle);
 PendingCheckHandle.Reset();
 const uint64 Stamp = PendingGeneration;
 const TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 PendingCheckHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak, Stamp](float)
 {
  if (Weak.IsValid() && Weak->PendingGeneration == Stamp)
  {
   Weak->PendingCheckHandle.Reset();
   Weak->CheckPendingMatchRewards();
  }
  return false;
 }), FMath::Max(0.f, DelaySeconds));
}

void UDominonlineRewardSubsystem::CheckPendingMatchRewards()
{
 if (PendingCheckHandle.IsValid())
 {
  FTSTicker::GetCoreTicker().RemoveTicker(PendingCheckHandle);
  PendingCheckHandle.Reset();
 }
 if (!Account || !Account->IsReady() || Account->IsOfflineGuest() || !Account->HasSession() || Account->IsBusy()) return;
 if (IsBusy() || bPendingListInFlight || PendingRewardsRequest.IsValid() || bClaimingPendingRewards) return;
 const FString Owner = Account->GetProfile().UserId;
 if (Owner.IsEmpty()) return;

 const uint64 Stamp = PendingGeneration;
 const TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 bPendingListInFlight = true;
 TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Sent = Account->SendDailyRequest(
  EDominonlineAccountRequest::PendingMatchRewards, TEXT("{}"),
  [Weak, Stamp, Owner](const FDominonlineHttpResult& Response)
  {
   if (!Weak.IsValid() || Weak->PendingGeneration != Stamp) return;
   auto* Self = Weak.Get();
   Self->PendingRewardsRequest.Reset();
   Self->bPendingListInFlight = false;
   if (!Response.bConnected || Response.Status < 200 || Response.Status >= 300) return;
   TArray<FDominonlinePendingMatchReward> Parsed;
   if (!ParsePendingMatchRewards(Response.Json, Parsed)) return;
   if (Self->State != EDominonlineRewardState::Idle && !Self->Event.EventId.IsEmpty())
   {
    const FString ActiveEventId = Self->Event.EventId;
    Parsed.RemoveAll([&ActiveEventId](const FDominonlinePendingMatchReward& Item)
    {
     return Item.EventId.Equals(ActiveEventId, ESearchCase::IgnoreCase);
    });
   }
   if (Parsed.IsEmpty())
   {
    if (Self->bPendingFollowUpAfterOnlineMatch)
    {
     Self->bPendingFollowUpAfterOnlineMatch = false;
     Self->SchedulePendingRewardCheck(4.f);
    }
    return;
   }
   Self->bPendingFollowUpAfterOnlineMatch = false;
   Self->PendingRewardQueue = MoveTemp(Parsed);
   Self->PendingClaimedCoins = 0;
   Self->bClaimingPendingRewards = true;
   Self->ClaimNextPendingMatchReward(Owner);
  });
 if (bPendingListInFlight) PendingRewardsRequest = MoveTemp(Sent);
}

void UDominonlineRewardSubsystem::ClaimNextPendingMatchReward(const FString& Owner)
{
 if (!Account || !Account->IsReady() || Account->IsOfflineGuest() || !Account->HasSession()
  || !Account->GetProfile().UserId.Equals(Owner, ESearchCase::IgnoreCase)
  || PendingRewardQueue.IsEmpty())
 {
  FinishPendingMatchRewards();
  return;
 }
 const FDominonlinePendingMatchReward Item = PendingRewardQueue[0];
 PendingRewardQueue.RemoveAt(0);
 FDominonlineRewardEvent ExpectedEvent;
 ExpectedEvent.EventId = Item.EventId;
 ExpectedEvent.MatchId = Item.MatchId;
 ExpectedEvent.UserId = Owner;
 const uint64 Stamp = PendingGeneration;
 const TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 const TSharedRef<bool> bCompletedSync = MakeShared<bool>(false);
 TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Sent = Account->SendRewardRequest(
  EDominonlineAccountRequest::RewardClaim,
  DominonlineRewardProtocol::ClaimBody(Item.EventId, false),
  [Weak, Stamp, Owner, ExpectedEvent, bCompletedSync](const FDominonlineHttpResult& Response)
  {
   *bCompletedSync = true;
   if (!Weak.IsValid() || Weak->PendingGeneration != Stamp) return;
   auto* Self = Weak.Get();
   Self->PendingRewardsRequest.Reset();
   if (Response.bConnected && Response.Status >= 200 && Response.Status < 300)
   {
    FDominonlineRewardResult ParsedResult;
    if (DominonlineRewardProtocol::ParseResult(Response.Json, Owner, ExpectedEvent, ParsedResult)
     && ParsedResult.Outcome.Equals(TEXT("normal_claimed"), ESearchCase::CaseSensitive))
    {
     if (!ParsedResult.bDuplicate)
     {
      Self->PendingClaimedCoins += ParsedResult.CoinsGained;
      DominoTelemetry::LogCoinClaim(TEXT("match_reward"), ParsedResult.CoinsGained);
     }
    }
    else
    {
     DominoTelemetry::RecordNonFatal(TEXT("pending_reward_claim_parse_failed"), ExpectedEvent.EventId);
    }
   }
   else
   {
    DominoTelemetry::RecordNonFatal(TEXT("pending_reward_claim_failed"), FString::Printf(TEXT("http_%d"), Response.Status));
   }
   Self->ClaimNextPendingMatchReward(Owner);
  });
 if (!*bCompletedSync && bClaimingPendingRewards && PendingGeneration == Stamp)
 {
  PendingRewardsRequest = MoveTemp(Sent);
 }
}

void UDominonlineRewardSubsystem::FinishPendingMatchRewards()
{
 bClaimingPendingRewards = false;
 PendingRewardQueue.Reset();
 const int64 ClaimedCoins = PendingClaimedCoins;
 PendingClaimedCoins = 0;
 if (ClaimedCoins > 0)
 {
  const FString Announcement = DominoText::Format(
   TEXT("Reward from previous match: +%lld coins"), static_cast<long long>(ClaimedCoins));
  PendingRewardAnnouncement = Announcement;
  ShowPendingRewardAnnouncement(Announcement);
  OnPendingRewardAnnounced.Broadcast(ClaimedCoins, Announcement);
  if (Account && Account->IsReady()) Account->RefreshOwnProfileSilently();
 }
}

void UDominonlineRewardSubsystem::ShowPendingRewardAnnouncement(const FString& Text)
{
 if (AnnouncementDismissHandle.IsValid())
 {
  FTSTicker::GetCoreTicker().RemoveTicker(AnnouncementDismissHandle);
  AnnouncementDismissHandle.Reset();
 }
 if (Text.IsEmpty() || !GetWorld() || !GetGameInstance() || IsRunningDedicatedServer()) return;
 if (!AnnouncementBanner)
 {
  AnnouncementBanner = CreateWidget<UDominonlineRewardToastWidget>(GetGameInstance(), UDominonlineRewardToastWidget::StaticClass());
 }
 if (!AnnouncementBanner) return;
 AnnouncementBanner->SetAnnouncement(Text);
 if (!AnnouncementBanner->IsInViewport()) AnnouncementBanner->AddToViewport(185);
 const uint64 Stamp = PendingGeneration;
 const TWeakObjectPtr<UDominonlineRewardSubsystem> Weak(this);
 AnnouncementDismissHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak, Stamp](float)
 {
  if (Weak.IsValid() && Weak->PendingGeneration == Stamp)
  {
   Weak->AnnouncementDismissHandle.Reset();
   Weak->HidePendingRewardAnnouncement();
  }
  return false;
 }), 5.f);
}

void UDominonlineRewardSubsystem::HidePendingRewardAnnouncement()
{
 if (AnnouncementDismissHandle.IsValid())
 {
  FTSTicker::GetCoreTicker().RemoveTicker(AnnouncementDismissHandle);
  AnnouncementDismissHandle.Reset();
 }
 if (AnnouncementBanner) AnnouncementBanner->RemoveFromParent();
 AnnouncementBanner = nullptr;
}

void UDominonlineRewardSubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
 if (!LoadedWorld || LoadedWorld != GetWorld() || IsRunningDedicatedServer()) return;
 if (LoadedWorld->GetNetMode() != NM_Standalone) return;
 if (const auto* Runtime = Cast<UDominonlineSecureGameInstance>(GetGameInstance()); Runtime && Runtime->bRematchVsComputerPending)
 {
  return;
 }
 HideRewardPresentation();
 if (bOnlineLookup && State != EDominonlineRewardState::Claimed)
 {
  bPendingFollowUpAfterOnlineMatch = true;
  Cancel();
  LastOnlineMatchId.Reset();
  bOnlineLookup = false;
  SetState(EDominonlineRewardState::Idle);
 }
 if (Account && Account->IsReady() && !Account->IsOfflineGuest() && Account->HasSession())
 {
  SchedulePendingRewardCheck(0.5f);
 }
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
  Self->bPendingFollowUpAfterOnlineMatch = false;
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
 { Cancel(); CancelOffline(); CancelPendingRewards(); PendingCheckOwner.Empty(); PendingRewardAnnouncement.Empty(); bPendingFollowUpAfterOnlineMatch=false; LastOnlineMatchId.Reset(); OnlineRewardNotice.Reset(); Event={}; Result={}; OwnUser.Empty(); MatchId.Empty(); OfflineMatchId.Empty(); OfflineMatchOwner.Empty(); HideRewardPresentation(); SetState(EDominonlineRewardState::Idle); }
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
 else if(AuthState==EDominonlineAuthState::Ready && Account->IsReady() && !Account->IsBusy())
 {
  if (bPendingOfflineMatchBegin)
  {
   bPendingOfflineMatchBegin=false;
   BeginOfflineMatch(OfflineComputerLevel);
  }
  const FString UserId = Account->GetProfile().UserId;
  if (!Account->IsOfflineGuest() && !UserId.IsEmpty() && PendingCheckOwner != UserId)
  {
   PendingCheckOwner = UserId;
   SchedulePendingRewardCheck(0.f);
  }
 }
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

bool UDominonlineRewardSubsystem::RunPendingRewardCheckForTest()
{
 if (!PendingCheckHandle.IsValid()) return false;
 FTSTicker::GetCoreTicker().RemoveTicker(PendingCheckHandle);
 PendingCheckHandle.Reset();
 CheckPendingMatchRewards();
 return true;
}

void UDominonlineRewardSubsystem::InstallAccountForTest(UDominonlineAccountSubsystem* InAccount,bool bTestAdProvider)
{
 Cancel(); CancelOffline(); CancelPendingRewards(); HideRewardPresentation();
 if(Account) Account->OnAuthStateChanged.RemoveDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
 LastOnlineMatchId.Reset(); OnlineRewardNotice.Reset(); bOnlineLookup = false;
 PendingCheckOwner.Empty(); PendingRewardAnnouncement.Empty(); bPendingFollowUpAfterOnlineMatch = false;
 Account=InAccount; bAdProviderIntegrated=bTestAdProvider; Event={}; Result={}; MatchId.Empty(); OwnUser.Empty(); OfflineMatchId.Empty(); OfflineMatchOwner.Empty();
 if(Account) Account->OnAuthStateChanged.AddUniqueDynamic(this,&UDominonlineRewardSubsystem::HandleAccountState);
 SetState(EDominonlineRewardState::Idle);
}
#endif
