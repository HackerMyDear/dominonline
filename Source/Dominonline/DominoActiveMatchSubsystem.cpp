#include "DominoActiveMatchSubsystem.h"

#include "DominoActiveMatchBannerWidget.h"
#include "DominoPlayerController.h"
#include "DominoQuickPlaySubsystem.h"
#include "DominoText.h"
#include "DominoTransportProtocol.h"
#include "DominoTransportSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Interfaces/IHttpRequest.h"
#include "Misc/CoreDelegates.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	class FDominoLiveActiveMatchTransport final : public IDominoActiveMatchTransport
	{
	public:
		explicit FDominoLiveActiveMatchTransport(UDominoTransportSubsystem* InTransport)
			: Transport(InTransport)
		{
		}

		virtual void Send(
			const FString& Method,
			const FString& Path,
			const FString& Body,
			FDominoActiveMatchHttpCallback Callback) override
		{
			UDominoTransportSubsystem* OnlineTransport = Transport.Get();
			if (!OnlineTransport)
			{
				if (Callback) Callback({ false, 0, FString() });
				return;
			}
			const TSharedRef<FDominoActiveMatchHttpCallback> SharedCallback =
				MakeShared<FDominoActiveMatchHttpCallback>(MoveTemp(Callback));
			TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request = OnlineTransport->SendAuthenticatedWorkerRequest(
				Method,
				Path,
				Body,
				[SharedCallback](bool bConnected, int32 StatusCode, const FString& ResponseBody)
				{
					if (*SharedCallback) (*SharedCallback)({ bConnected, StatusCode, ResponseBody });
				});
			if (!Request.IsValid())
			{
				if (*SharedCallback) (*SharedCallback)({ false, 0, FString() });
				return;
			}
			InFlight.RemoveAll([](const TWeakPtr<IHttpRequest, ESPMode::ThreadSafe>& WeakReq) { return !WeakReq.IsValid(); });
			InFlight.Add(Request);
		}

		virtual void CancelAll() override
		{
			for (const TWeakPtr<IHttpRequest, ESPMode::ThreadSafe>& WeakReq : InFlight)
			{
				if (TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Req = WeakReq.Pin())
				{
					Req->OnProcessRequestComplete().Unbind();
					Req->SetHeader(TEXT("Authorization"), TEXT(""));
					Req->CancelRequest();
				}
			}
			InFlight.Reset();
		}

	private:
		TWeakObjectPtr<UDominoTransportSubsystem> Transport;
		TArray<TWeakPtr<IHttpRequest, ESPMode::ThreadSafe>> InFlight;
	};

	bool IsAllowedActiveMode(const FString& Mode)
	{
		return Mode == TEXT("quickplay") || Mode == TEXT("friends_vs_bots") || Mode == TEXT("online");
	}

	bool IsAllowedActiveStatus(const FString& Status)
	{
		return Status == TEXT("waiting") || Status == TEXT("lobby_ready") ||
			Status == TEXT("dealing") || Status == TEXT("playing") ||
			Status == TEXT("round_completed") || Status == TEXT("starting_next_round") ||
			Status == TEXT("extension_vote");
	}
}

void UDominoActiveMatchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UDominonlineAccountSubsystem>();
	Collection.InitializeDependency<UDominoTransportSubsystem>();

	if (UGameInstance* GI = GetGameInstance())
	{
		Account = GI->GetSubsystem<UDominonlineAccountSubsystem>();
		Transport = GI->GetSubsystem<UDominoTransportSubsystem>();
	}
	if (Transport)
	{
		HttpTransport = MakeShared<FDominoLiveActiveMatchTransport>(Transport);
	}
	if (Account)
	{
		Account->OnAuthStateChanged.AddUniqueDynamic(this, &ThisClass::HandleAccountState);
	}
	ForegroundHandle = FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddWeakLambda(this, [this]()
	{
		HandleApplicationForeground();
	});
	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateWeakLambda(this, [this](float DeltaSeconds)
		{
			return HandleTick(DeltaSeconds);
		}),
		0.5f);

	if (Account)
	{
		HandleAccountState(Account->GetAuthState());
	}
}

void UDominoActiveMatchSubsystem::Deinitialize()
{
	bShuttingDown = true;
	if (TickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		TickerHandle.Reset();
	}
	if (ForegroundHandle.IsValid())
	{
		FCoreDelegates::ApplicationHasEnteredForegroundDelegate.Remove(ForegroundHandle);
		ForegroundHandle.Reset();
	}
	if (Account)
	{
		Account->OnAuthStateChanged.RemoveDynamic(this, &ThisClass::HandleAccountState);
	}
	CancelRequests();
	HideBanner();
	HttpTransport.Reset();
	Account = nullptr;
	Transport = nullptr;
	OnChanged.Clear();
	Super::Deinitialize();
}

bool UDominoActiveMatchSubsystem::ParseActiveMatchResponse(
	int32 StatusCode,
	const FString& Json,
	FDominoActiveMatchInfo& OutInfo,
	bool& OutHasActive)
{
	OutInfo = {};
	OutHasActive = false;
	if (StatusCode == 204)
	{
		return true;
	}
	if (StatusCode != 200 || Json.IsEmpty() || Json.Len() > 4096)
	{
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root.IsValid())
	{
		return false;
	}
	double Version = 0.0;
	FString Type, MatchId, Mode, Status;
	if (!Root->TryGetNumberField(TEXT("v"), Version) || Version != 1.0 ||
		!Root->TryGetStringField(TEXT("type"), Type) || Type != TEXT("active_match") ||
		!Root->TryGetStringField(TEXT("matchId"), MatchId) || !DominoTransportProtocol::IsValidMatchId(MatchId) ||
		!Root->TryGetStringField(TEXT("mode"), Mode) || !IsAllowedActiveMode(Mode) ||
		!Root->TryGetStringField(TEXT("status"), Status) || !IsAllowedActiveStatus(Status))
	{
		return false;
	}
	int32 Seat = INDEX_NONE;
	if (Root->HasField(TEXT("seat")) && !Root->HasTypedField<EJson::Null>(TEXT("seat")))
	{
		double SeatNum = -1.0;
		if (!Root->TryGetNumberField(TEXT("seat"), SeatNum) ||
			!FMath::IsFinite(SeatNum) || FMath::FloorToDouble(SeatNum) != SeatNum ||
			SeatNum < 0.0 || SeatNum > 3.0)
		{
			return false;
		}
		Seat = static_cast<int32>(SeatNum);
	}
	OutInfo.bValid = true;
	OutInfo.MatchId = MatchId;
	OutInfo.Mode = Mode;
	OutInfo.Status = Status;
	OutInfo.Seat = Seat;
	OutHasActive = true;
	return true;
}

FString UDominoActiveMatchSubsystem::GetStatusMessage() const
{
	if (StatusMessage.IsEmpty()) return FString();
	if (bRejoinPending) return StatusMessage;
	return FPlatformTime::Seconds() < StatusMessageUntil ? StatusMessage : FString();
}

bool UDominoActiveMatchSubsystem::IsAccountReady() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseTestMenuOverride) return bTestAccountReady;
#endif
	return Account && Account->IsReady() && !Account->IsOfflineGuest() && Account->HasSession();
}

bool UDominoActiveMatchSubsystem::IsOnMainMenu() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseTestMenuOverride) return bTestOnMainMenu;
#endif
	if (IsRunningDedicatedServer()) return false;
	UGameInstance* GI = GetGameInstance();
	const ADominoPlayerController* PC = GI ? Cast<ADominoPlayerController>(GI->GetFirstLocalPlayerController()) : nullptr;
	return PC && PC->IsShowingMainMenu() && PC->GetNetMode() == NM_Standalone;
}

bool UDominoActiveMatchSubsystem::IsTransportIdle() const
{
	return !Transport || Transport->GetTransportMode() == EDominoTransportMode::Udp;
}

void UDominoActiveMatchSubsystem::CancelRequests()
{
	++RequestGeneration;
	if (HttpTransport)
	{
		HttpTransport->CancelAll();
	}
	bCheckInFlight = false;
	bLeaveInFlight = false;
}

void UDominoActiveMatchSubsystem::ClearState()
{
	CancelRequests();
	ActiveMatch = {};
	DismissedMatchId.Reset();
	StatusMessage.Reset();
	StatusMessageUntil = 0.0;
	bRejoinPending = false;
	bPendingCheck = false;
	HideBanner();
	OnChanged.Broadcast();
}

void UDominoActiveMatchSubsystem::SetTransientStatus(const FString& Message)
{
	StatusMessage = Message;
	StatusMessageUntil = Message.IsEmpty() ? 0.0 : FPlatformTime::Seconds() + StatusMessageDurationSeconds;
	OnChanged.Broadcast();
	UpdateBannerVisibility();
}

void UDominoActiveMatchSubsystem::HandleAccountState(EDominonlineAuthState)
{
	if (bShuttingDown) return;
	const FString Owner = (Account && IsAccountReady()) ? Account->GetProfile().UserId : FString();
	if (!IsAccountReady() || Owner != CurrentOwner)
	{
		CurrentOwner = Owner;
		ClearState();
	}
	if (IsAccountReady())
	{
		bPendingCheck = true;
		EvaluateState();
	}
}

void UDominoActiveMatchSubsystem::HandleApplicationForeground()
{
	if (bShuttingDown || !IsAccountReady()) return;
	if (IsOnMainMenu() && IsTransportIdle())
	{
		bPendingCheck = true;
		RequestCheck(true);
	}
}

bool UDominoActiveMatchSubsystem::HandleTick(float)
{
	if (bShuttingDown) return false;
	EvaluateState();
	return true;
}

void UDominoActiveMatchSubsystem::EvaluateState()
{
	if (bShuttingDown) return;

	if (!StatusMessage.IsEmpty() && !bRejoinPending && FPlatformTime::Seconds() >= StatusMessageUntil)
	{
		StatusMessage.Reset();
		StatusMessageUntil = 0.0;
		OnChanged.Broadcast();
	}

	if (bRejoinPending && Transport)
	{
		const EDominoTransportState TransportState = Transport->GetTransportState();
		if (Transport->GetTransportMode() != EDominoTransportMode::CloudflareWebSocket ||
			Transport->GetRemoteMatchView().bValid)
		{
			bRejoinPending = false;
			if (Transport->GetRemoteMatchView().bValid)
			{
				ActiveMatch = {};
				StatusMessage.Reset();
				StatusMessageUntil = 0.0;
				HideBanner();
			}
			OnChanged.Broadcast();
		}
		else if ((TransportState == EDominoTransportState::ConnectionFailed && !Transport->CanRetryOnlineConnection()) ||
			TransportState == EDominoTransportState::AuthenticationExpired)
		{
			bRejoinPending = false;
			const FString LastError = Transport->GetLastNetworkErrorCode();
			const FText Why = Transport->GetTransportStatusText();
			Transport->DisconnectTransport();
			if (LastError == TEXT("not_member") || LastError == TEXT("online_room_unavailable") ||
				LastError == TEXT("not_found") || LastError == TEXT("match_expired"))
			{
				ActiveMatch = {};
			}
			SetTransientStatus(Why.IsEmpty() ? DominoText::String(TEXT("Could not return to match.")) : Why.ToString());
		}
	}

	const bool bOnMenuNow = IsOnMainMenu();
	if (bOnMenuNow && !bWasOnMainMenu && IsAccountReady())
	{
		bPendingCheck = true;
	}
	bWasOnMainMenu = bOnMenuNow;

	if (bPendingCheck && IsAccountReady() && bOnMenuNow && IsTransportIdle() && !bCheckInFlight && !bLeaveInFlight && !bRejoinPending)
	{
		bPendingCheck = false;
		RequestCheck(false);
	}

	UpdateBannerVisibility();
}

void UDominoActiveMatchSubsystem::RequestCheck(bool bForce)
{
	if (bShuttingDown || !HttpTransport || !IsAccountReady() || !IsOnMainMenu() || !IsTransportIdle() ||
		bCheckInFlight || bLeaveInFlight || bRejoinPending)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (!bForce && Now - LastCheckSeconds < MinCheckIntervalSeconds)
	{
		return;
	}
	LastCheckSeconds = Now;
	bCheckInFlight = true;
	const uint64 Gen = RequestGeneration;
	const TWeakObjectPtr<UDominoActiveMatchSubsystem> WeakThis(this);
	HttpTransport->Send(
		TEXT("GET"),
		TEXT("/my-active-match"),
		FString(),
		[WeakThis, Gen](const FDominoActiveMatchHttpResponse& Response)
		{
			if (UDominoActiveMatchSubsystem* Self = WeakThis.Get())
			{
				Self->HandleCheckResponse(Gen, Response);
			}
		});
}

void UDominoActiveMatchSubsystem::HandleCheckResponse(uint64 Gen, const FDominoActiveMatchHttpResponse& Response)
{
	if (bShuttingDown || Gen != RequestGeneration) return;
	bCheckInFlight = false;
	if (!IsAccountReady()) return;

	FDominoActiveMatchInfo Parsed;
	bool bHasActive = false;
	if (!Response.bConnected || !ParseActiveMatchResponse(Response.StatusCode, Response.Body, Parsed, bHasActive))
	{
		return;
	}
	if (!bHasActive)
	{
		DismissedMatchId.Reset();
		if (ActiveMatch.bValid)
		{
			ActiveMatch = {};
			OnChanged.Broadcast();
			UpdateBannerVisibility();
		}
		return;
	}
	if (!DismissedMatchId.IsEmpty() && Parsed.MatchId == DismissedMatchId)
	{
		return;
	}
	DismissedMatchId.Reset();
	ActiveMatch = MoveTemp(Parsed);
	OnChanged.Broadcast();
	UpdateBannerVisibility();
}

bool UDominoActiveMatchSubsystem::RejoinActiveMatch()
{
	if (bShuttingDown || !ActiveMatch.bValid || bRejoinPending || bLeaveInFlight || !IsAccountReady() || !IsOnMainMenu())
	{
		return false;
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UDominoQuickPlaySubsystem* QuickPlay = GI->GetSubsystem<UDominoQuickPlaySubsystem>();
			QuickPlay && QuickPlay->IsSearchingOrJoining())
		{
			QuickPlay->CancelQuickPlay();
		}
	}

	bRejoinPending = true;
	StatusMessage = DominoText::String(TEXT("Returning to match…"));
	StatusMessageUntil = 0.0;
	OnChanged.Broadcast();

	bool bStarted = false;
#if WITH_DEV_AUTOMATION_TESTS
	if (TestRejoinHook)
	{
		bStarted = TestRejoinHook(ActiveMatch.MatchId, ActiveMatch.Mode);
	}
	else
#endif
	if (Transport)
	{
		bStarted = Transport->RejoinActiveMatch(ActiveMatch.MatchId, ActiveMatch.Mode);
	}

	if (!bStarted)
	{
		bRejoinPending = false;
		SetTransientStatus(DominoText::String(TEXT("Could not return to match.")));
		return false;
	}
	return true;
}

void UDominoActiveMatchSubsystem::DismissActiveMatch()
{
	if (bShuttingDown || !ActiveMatch.bValid || bRejoinPending || bLeaveInFlight)
	{
		return;
	}
	const FString MatchId = ActiveMatch.MatchId;
	DismissedMatchId = MatchId;
	ActiveMatch = {};
	StatusMessage.Reset();
	StatusMessageUntil = 0.0;
	HideBanner();
	OnChanged.Broadcast();

	if (!HttpTransport || !IsAccountReady())
	{
		return;
	}
	bLeaveInFlight = true;
	const uint64 Gen = RequestGeneration;
	const TWeakObjectPtr<UDominoActiveMatchSubsystem> WeakThis(this);
	HttpTransport->Send(
		TEXT("POST"),
		TEXT("/my-active-match/leave"),
		FString::Printf(TEXT("{\"matchId\":\"%s\"}"), *MatchId),
		[WeakThis, Gen](const FDominoActiveMatchHttpResponse& Response)
		{
			if (UDominoActiveMatchSubsystem* Self = WeakThis.Get())
			{
				Self->HandleLeaveResponse(Gen, Response);
			}
		});
}

void UDominoActiveMatchSubsystem::HandleLeaveResponse(uint64 Gen, const FDominoActiveMatchHttpResponse&)
{
	if (bShuttingDown || Gen != RequestGeneration) return;
	bLeaveInFlight = false;
	OnChanged.Broadcast();
}

void UDominoActiveMatchSubsystem::MarkMatchDismissed(const FString& InMatchId)
{
	if (bShuttingDown || InMatchId.IsEmpty()) return;
	DismissedMatchId = InMatchId;
	if (ActiveMatch.bValid && ActiveMatch.MatchId == InMatchId)
	{
		ActiveMatch = {};
		StatusMessage.Reset();
		StatusMessageUntil = 0.0;
		HideBanner();
		OnChanged.Broadcast();
	}
}

void UDominoActiveMatchSubsystem::UpdateBannerVisibility()
{
	const bool bShouldShow = !bShuttingDown && IsAccountReady() && IsOnMainMenu() &&
		(ActiveMatch.bValid || !GetStatusMessage().IsEmpty());
	if (!bShouldShow)
	{
		HideBanner();
		return;
	}
	if (!GetWorld() || IsRunningDedicatedServer()) return;
	if (!BannerWidget)
	{
		BannerWidget = CreateWidget<UDominoActiveMatchBannerWidget>(
			GetGameInstance(),
			UDominoActiveMatchBannerWidget::StaticClass());
	}
	if (BannerWidget)
	{
		BannerWidget->Configure(this);
		if (!BannerWidget->IsInViewport())
		{
			BannerWidget->AddToViewport(178);
		}
	}
}

void UDominoActiveMatchSubsystem::HideBanner()
{
	if (BannerWidget)
	{
		BannerWidget->RemoveFromParent();
		BannerWidget = nullptr;
	}
}

#if WITH_DEV_AUTOMATION_TESTS
void UDominoActiveMatchSubsystem::InstallTestTransport(
	TSharedRef<IDominoActiveMatchTransport> InTransport,
	TFunction<bool(const FString&, const FString&)> InRejoinHook)
{
	CancelRequests();
	HttpTransport = InTransport;
	TestRejoinHook = MoveTemp(InRejoinHook);
	bUseTestMenuOverride = true;
	bTestAccountReady = true;
	bTestOnMainMenu = true;
	LastCheckSeconds = -100.0;
}

void UDominoActiveMatchSubsystem::SetTestMenuReady(bool bReady, bool bOnMenu)
{
	bUseTestMenuOverride = true;
	bTestAccountReady = bReady;
	bTestOnMainMenu = bOnMenu;
	if (!bReady)
	{
		ClearState();
	}
}

void UDominoActiveMatchSubsystem::HandleForegroundForTest()
{
	HandleApplicationForeground();
}

void UDominoActiveMatchSubsystem::TickForTest()
{
	EvaluateState();
}
#endif
