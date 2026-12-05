// Copyright Epic Games, Inc. All Rights Reserved.

#include "DominoQuickPlaySubsystem.h"

#include "Dom/JsonObject.h"
#include "DominonlineAccountSubsystem.h"
#include "DominoOnlineEndpoint.h"
#include "DominoTelemetry.h"
#include "DominoText.h"
#include "DominoTransportSubsystem.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	TAutoConsoleVariable<int32> CVarDomQuickPlay(
		TEXT("dom.QuickPlay"),
		1,
		TEXT("Enable Quick Play client feature (1=on, 0=off). Disabled if Worker returns 404."),
		ECVF_Default);

	class FDominoHttpQuickPlayTransport final : public IDominoQuickPlayTransport, public TSharedFromThis<FDominoHttpQuickPlayTransport>
	{
	public:
		virtual void Send(
			const FString& Method,
			const FString& Url,
			const FString& AccessToken,
			const FString& Body,
			FDominoQuickPlayHttpCallback Callback) override
		{
			TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
			Request->SetURL(Url);
			Request->SetVerb(Method);
			Request->SetTimeout(12.0f);
			Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
			if (!AccessToken.IsEmpty())
			{
				Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + AccessToken);
			}
			if (!Body.IsEmpty() || Method == TEXT("POST"))
			{
				Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
				Request->SetContentAsString(Body.IsEmpty() ? TEXT("{}") : Body);
			}

			ActiveRequests.Add(Request);
			TWeakPtr<IHttpRequest, ESPMode::ThreadSafe> WeakReq = Request;
			TWeakPtr<FDominoHttpQuickPlayTransport> WeakTransport = AsShared();
			Request->OnProcessRequestComplete().BindLambda(
				[WeakTransport, WeakReq, Callback = MoveTemp(Callback)](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
				{
					if (auto Self = WeakTransport.Pin())
						if (auto Pinned = WeakReq.Pin()) Self->ActiveRequests.Remove(Pinned);
					FDominoQuickPlayHttpResponse Result;
					Result.bConnected = bConnected && Response.IsValid();
					Result.StatusCode = Response.IsValid() ? Response->GetResponseCode() : 0;
					Result.Body = Response.IsValid() ? Response->GetContentAsString() : FString();
					if (Callback)
					{
						Callback(Result);
					}
				});
			if (!Request->ProcessRequest())
			{
				auto Complete = Request->OnProcessRequestComplete();
				Request->OnProcessRequestComplete().Unbind();
				Complete.ExecuteIfBound(Request, nullptr, false);
			}
		}

		virtual void CancelAll() override
		{
			TArray<TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>> Copy = MoveTemp(ActiveRequests);
			for (const TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>& Req : Copy)
			{
				if (Req.IsValid())
				{
					Req->OnProcessRequestComplete().Unbind();
					Req->CancelRequest();
				}
			}
		}

	private:
		TArray<TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>> ActiveRequests;
	};

	bool ParseJsonObject(const FString& Body, TSharedPtr<FJsonObject>& OutObj)
	{
		if (Body.IsEmpty())
		{
			return false;
		}
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
		return FJsonSerializer::Deserialize(Reader, OutObj) && OutObj.IsValid();
	}

	void ExtractBotSeats(const TSharedPtr<FJsonObject>& Obj, TArray<int32>& OutSeats)
	{
		OutSeats.Reset();
		if (!Obj.IsValid())
		{
			return;
		}

		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj->TryGetArrayField(TEXT("bot_seats"), Arr))
		{
			const TSharedPtr<FJsonObject>* JoinObj = nullptr;
			if (Obj->TryGetObjectField(TEXT("join"), JoinObj) && JoinObj && JoinObj->IsValid())
			{
				(*JoinObj)->TryGetArrayField(TEXT("bot_seats"), Arr);
			}
		}
		if (!Arr)
		{
			return;
		}
		for (const TSharedPtr<FJsonValue>& Val : *Arr)
		{
			double SeatNum = -1.0;
			if (Val.IsValid() && Val->TryGetNumber(SeatNum))
			{
				const int32 Seat = FMath::RoundToInt(SeatNum);
				if (Seat >= 0 && Seat < 4)
				{
					OutSeats.AddUnique(Seat);
				}
			}
		}
	}
}

void UDominoQuickPlaySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Transport = MakeShared<FDominoHttpQuickPlayTransport>();
}

void UDominoQuickPlaySubsystem::Deinitialize()
{
	++RequestGeneration;
	StopTicker();
	if (Transport.IsValid())
	{
		Transport->CancelAll();
	}
	ActiveAccessToken.Empty();
	Super::Deinitialize();
}

bool UDominoQuickPlaySubsystem::IsQuickPlayAvailable() const
{
	return CVarDomQuickPlay.GetValueOnAnyThread() != 0 && !bServerDisabled404;
}

bool UDominoQuickPlaySubsystem::ResolveCredentials(FString& OutBaseUrl, FString& OutAccessToken, FString& OutError) const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (!TestBaseUrlOverride.IsEmpty())
	{
		OutBaseUrl = TestBaseUrlOverride;
		OutAccessToken = TestAccessTokenOverride;
		return true;
	}
#endif

	const UGameInstance* GI = GetGameInstance();
	const UDominonlineAccountSubsystem* Account = GI ? GI->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
	const UDominoTransportSubsystem* OnlineTransport = GI ? GI->GetSubsystem<UDominoTransportSubsystem>() : nullptr;

	if (!Account || !Account->IsReady() || Account->Session.AccessToken.IsEmpty())
	{
		OutError = DominoText::String(TEXT("Sign in to play Quick Play."));
		return false;
	}
	OutAccessToken = Account->Session.AccessToken;
	OutBaseUrl = OnlineTransport ? OnlineTransport->GetConfiguredOnlineBaseUrl() : FString(DominoOnlineEndpoint::CompiledStagingBaseUrl);
	if (OutBaseUrl.IsEmpty() || !DominoOnlineEndpoint::IsAllowedByCurrentBuild(OutBaseUrl))
	{
		OutError = DominoText::String(TEXT("Quick Play is currently unavailable."));
		return false;
	}
	while (OutBaseUrl.EndsWith(TEXT("/")))
	{
		OutBaseUrl.LeftChopInline(1);
	}
	return true;
}

bool UDominoQuickPlaySubsystem::StartQuickPlay()
{
	if (!IsQuickPlayAvailable())
	{
		SetState(EDominoQuickPlayState::Failed, DominoText::String(TEXT("Quick Play is currently unavailable.")));
		return false;
	}
	if (IsSearchingOrJoining() || State == EDominoQuickPlayState::Cancelling)
	{
		return true;
	}

	FString BaseUrl, Token, Error;
	if (!ResolveCredentials(BaseUrl, Token, Error))
	{
		SetState(EDominoQuickPlayState::Failed, Error);
		return false;
	}

	++RequestGeneration;
	StopTicker();
	if (Transport.IsValid())
	{
		Transport->CancelAll();
	}

	ActiveBaseUrl = BaseUrl;
	ActiveAccessToken = Token;
	TicketId.Empty();
	MatchedRoomId.Empty();
	ActiveBotSeats.Reset();
	WaitedSeconds = 0;
	SearchStartedSeconds = FPlatformTime::Seconds();
	TimeSinceLastPoll = 0.0;
	bPollInFlight = false;

	DominoTelemetry::LogQuickPlayStart();
	SetState(EDominoQuickPlayState::Joining, DominoText::String(TEXT("Searching for players...")));

	bRefreshedRequest = false;
	RetryAfterRefresh.Unbind();
	StartTicker();
	SendJoinRequest();
	return true;
}

void UDominoQuickPlaySubsystem::SendJoinRequest()
{
	FString Error;
	if (!ResolveCredentials(ActiveBaseUrl, ActiveAccessToken, Error))
	{
		FailSearch(Error);
		return;
	}
	const uint64 Gen = RequestGeneration;
	const FString Url = ActiveBaseUrl + TEXT("/quickplay/join");
	TWeakObjectPtr<UDominoQuickPlaySubsystem> WeakSelf(this);
	Transport->Send(TEXT("POST"), Url, ActiveAccessToken, TEXT("{}"),
		[WeakSelf, Gen](const FDominoQuickPlayHttpResponse& Response)
		{
			if (UDominoQuickPlaySubsystem* Self = WeakSelf.Get())
			{
				Self->HandleJoinResponse(Gen, Response);
			}
		});
}

void UDominoQuickPlaySubsystem::CancelQuickPlay()
{
	if (!IsSearchingOrJoining())
	{
		ResetToIdle();
		return;
	}

	const int32 Elapsed = WaitedSeconds;
	++RequestGeneration;
	StopTicker();
	if (Transport.IsValid())
	{
		Transport->CancelAll();
	}

	DominoTelemetry::LogQuickPlayCancel(Elapsed);
	SetState(EDominoQuickPlayState::Cancelling, DominoText::String(TEXT("Cancelling search...")));

	bRefreshedRequest = false;
	RetryAfterRefresh.Unbind();
	SendCancelRequest();
}

void UDominoQuickPlaySubsystem::SendCancelRequest()
{
	FString Error;
	const uint64 Gen = RequestGeneration;
	if (Transport.IsValid() && ResolveCredentials(ActiveBaseUrl, ActiveAccessToken, Error))
	{
		const FString Url = ActiveBaseUrl + TEXT("/quickplay/cancel");
		const FString Body = TicketId.IsEmpty()
			? TEXT("{}")
			: FString::Printf(TEXT("{\"ticket_id\":\"%s\"}"), *TicketId.ReplaceCharWithEscapedChar());
		TWeakObjectPtr<UDominoQuickPlaySubsystem> WeakSelf(this);
		Transport->Send(TEXT("POST"), Url, ActiveAccessToken, Body,
			[WeakSelf, Gen](const FDominoQuickPlayHttpResponse& Response)
			{
				if (UDominoQuickPlaySubsystem* Self = WeakSelf.Get())
				{
					Self->HandleCancelResponse(Gen, Response);
				}
			});
	}
	else
	{
		ResetToIdle();
	}
}

void UDominoQuickPlaySubsystem::ResetToIdle()
{
	++RequestGeneration;
	StopTicker();
	RetryAfterRefresh.Unbind();
	TicketId.Empty();
	ActiveAccessToken.Empty();
	WaitedSeconds = 0;
	TimeSinceLastPoll = 0.0;
	bPollInFlight = false;
	SetState(EDominoQuickPlayState::Idle, FString());
}

void UDominoQuickPlaySubsystem::HandleJoinResponse(uint64 Gen, const FDominoQuickPlayHttpResponse& Response)
{
	if (Gen != RequestGeneration)
	{
		return;
	}

	if (HandleUnauthorized(Response, FSimpleDelegate::CreateUObject(this, &ThisClass::SendJoinRequest))) return;
	if (!Response.bConnected)
	{
		SetState(EDominoQuickPlayState::Failed, DominoText::String(TEXT("Could not connect to Quick Play. Check your connection.")));
		return;
	}

	if (Response.StatusCode == 404)
	{
		bServerDisabled404 = true;
		SetState(EDominoQuickPlayState::Failed, DominoText::String(TEXT("Quick Play is currently unavailable.")));
		return;
	}

	TSharedPtr<FJsonObject> Obj;
	if (!ParseJsonObject(Response.Body, Obj))
	{
		SetState(EDominoQuickPlayState::Failed, DominoText::String(TEXT("Could not connect to Quick Play. Check your connection.")));
		return;
	}

	FString Status;
	Obj->TryGetStringField(TEXT("status"), Status);

	if (Status == TEXT("busy") || Response.StatusCode == 429 || Response.StatusCode == 503)
	{
		SetState(EDominoQuickPlayState::Failed, DominoText::String(TEXT("Server is currently busy. Please try again shortly.")));
		return;
	}

	if (Status == TEXT("matched"))
	{
		FString RoomId;
		Obj->TryGetStringField(TEXT("room_id"), RoomId);
		TArray<int32> Bots;
		ExtractBotSeats(Obj, Bots);
		if (!RoomId.IsEmpty())
		{
			CompleteMatchJoin(RoomId, Bots);
			return;
		}
	}

	FString NewTicket;
	Obj->TryGetStringField(TEXT("ticket_id"), NewTicket);
	if (Response.StatusCode >= 200 && Response.StatusCode < 300 && !NewTicket.IsEmpty() && Status == TEXT("searching"))
	{
		TicketId = NewTicket;
		WaitedSeconds = 0;
		TimeSinceLastPoll = 0.0;
		bPollInFlight = false;
		SetState(EDominoQuickPlayState::Searching, DominoText::Format(TEXT("Searching for players... %ds"), WaitedSeconds));
		StartTicker();
		return;
	}

	SetState(EDominoQuickPlayState::Failed, DominoText::String(TEXT("Could not connect to Quick Play. Check your connection.")));
}

void UDominoQuickPlaySubsystem::SendStatusPoll()
{
	if (State != EDominoQuickPlayState::Searching || bPollInFlight || TicketId.IsEmpty() || !Transport.IsValid())
	{
		return;
	}

	FString Error;
	if (!ResolveCredentials(ActiveBaseUrl, ActiveAccessToken, Error))
	{
		FailSearch(Error);
		return;
	}
	bPollInFlight = true;
	const uint64 Gen = RequestGeneration;
	const FString Url = FString::Printf(TEXT("%s/quickplay/status?ticket=%s"), *ActiveBaseUrl, *TicketId);
	TWeakObjectPtr<UDominoQuickPlaySubsystem> WeakSelf(this);
	Transport->Send(TEXT("GET"), Url, ActiveAccessToken, FString(),
		[WeakSelf, Gen](const FDominoQuickPlayHttpResponse& Response)
		{
			if (UDominoQuickPlaySubsystem* Self = WeakSelf.Get())
			{
				Self->HandleStatusResponse(Gen, Response);
			}
		});
}

void UDominoQuickPlaySubsystem::HandleStatusResponse(uint64 Gen, const FDominoQuickPlayHttpResponse& Response)
{
	if (Gen != RequestGeneration)
	{
		return;
	}
	bPollInFlight = false;
	if (HandleUnauthorized(Response, FSimpleDelegate::CreateUObject(this, &ThisClass::SendStatusPoll))) return;
	if (Response.StatusCode == 403)
	{
		FailSearch(DominoText::String(TEXT("Quick Play is currently unavailable.")));
		return;
	}

	if (!Response.bConnected)
	{
		// Keep polling on transient network blips until expired or user cancels.
		return;
	}

	if (Response.StatusCode == 404)
	{
		bServerDisabled404 = true;
		StopTicker();
		SetState(EDominoQuickPlayState::Failed, DominoText::String(TEXT("Quick Play is currently unavailable.")));
		return;
	}

	TSharedPtr<FJsonObject> Obj;
	if (!ParseJsonObject(Response.Body, Obj))
	{
		return;
	}

	FString Status;
	Obj->TryGetStringField(TEXT("status"), Status);

	if (Status == TEXT("searching"))
	{
		double ServerWaited = 0.0;
		if (Obj->TryGetNumberField(TEXT("waited_s"), ServerWaited))
		{
			WaitedSeconds = FMath::Max(WaitedSeconds, FMath::RoundToInt(ServerWaited));
		}
		SetState(EDominoQuickPlayState::Searching, DominoText::Format(TEXT("Searching for players... %ds"), WaitedSeconds));
		return;
	}

	if (Status == TEXT("matched"))
	{
		FString RoomId;
		Obj->TryGetStringField(TEXT("room_id"), RoomId);
		TArray<int32> Bots;
		ExtractBotSeats(Obj, Bots);
		if (!RoomId.IsEmpty())
		{
			CompleteMatchJoin(RoomId, Bots);
			return;
		}
	}

	if (Status == TEXT("expired"))
	{
		StopTicker();
		SetState(EDominoQuickPlayState::Failed, DominoText::String(TEXT("Search timed out. Please try again.")));
		return;
	}

	if (Status == TEXT("busy"))
	{
		StopTicker();
		SetState(EDominoQuickPlayState::Failed, DominoText::String(TEXT("Server is currently busy. Please try again shortly.")));
		return;
	}

	if (Status == TEXT("cancelled"))
	{
		ResetToIdle();
		return;
	}
}

void UDominoQuickPlaySubsystem::HandleCancelResponse(uint64 Gen, const FDominoQuickPlayHttpResponse& Response)
{
	if (Gen != RequestGeneration)
	{
		return;
	}
	if (HandleUnauthorized(Response, FSimpleDelegate::CreateUObject(this, &ThisClass::SendCancelRequest))) return;
	TSharedPtr<FJsonObject> Body;
	FString Status;
	if (ParseJsonObject(Response.Body, Body) && Body->TryGetStringField(TEXT("status"), Status)
		&& Status == TEXT("already_matched"))
	{
		FailSearch(TEXT("Matç artıq təyin edilib."));
		return;
	}
	ResetToIdle();
}

bool UDominoQuickPlaySubsystem::HandleUnauthorized(const FDominoQuickPlayHttpResponse& Response, FSimpleDelegate Retry)
{
	if (Response.StatusCode != 401)
	{
		bRefreshedRequest = false;
		return false;
	}
	auto* GI = GetGameInstance();
	auto* Account = GI ? GI->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
	if (bRefreshedRequest || !Account || !Account->HasSession())
	{
		FailSearch(TEXT("Sessiya başa çatıb. Yenidən daxil olun."));
		return true;
	}
	bRefreshedRequest = true;
	RejectedToken = ActiveAccessToken;
	RetryAfterRefresh = MoveTemp(Retry);
	RefreshDeadline = FPlatformTime::Seconds() + 10.0;
	if (Account->Session.AccessToken == RejectedToken) Account->RefreshSession();
	StartTicker();
	return true;
}

void UDominoQuickPlaySubsystem::FailSearch(const FString& Message)
{
	++RequestGeneration;
	StopTicker();
	RetryAfterRefresh.Unbind();
	if (Transport) Transport->CancelAll();
	SetState(EDominoQuickPlayState::Failed, Message);
}

void UDominoQuickPlaySubsystem::FailMatchedJoin(const FString& Message)
{
	if (State == EDominoQuickPlayState::Matched)
		FailSearch(Message.IsEmpty() ? TEXT("Matça qoşulmaq mümkün olmadı.") : Message);
}

void UDominoQuickPlaySubsystem::CompleteMatchJoin(const FString& RoomId, const TArray<int32>& BotSeats)
{
	StopTicker();
	MatchedRoomId = RoomId;
	ActiveBotSeats = BotSeats;

	DominoTelemetry::LogQuickPlayMatched(WaitedSeconds, ActiveBotSeats.Num());
	SetState(EDominoQuickPlayState::Matched, DominoText::String(TEXT("Match found! Connecting...")));

#if WITH_DEV_AUTOMATION_TESTS
	if (TestJoinHook)
	{
		TestJoinHook(ActiveBaseUrl, MatchedRoomId, ActiveAccessToken);
		return;
	}
#endif

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UDominoTransportSubsystem* OnlineTransport = GI->GetSubsystem<UDominoTransportSubsystem>())
		{
			FString Error;
			if (ResolveCredentials(ActiveBaseUrl, ActiveAccessToken, Error)
				&& OnlineTransport->BeginOnlineRoom(ActiveBaseUrl, MatchedRoomId, ActiveAccessToken, false))
				return;
		}
	}
	FailSearch(TEXT("Matça qoşulmaq mümkün olmadı."));
}

void UDominoQuickPlaySubsystem::SetState(EDominoQuickPlayState NewState, const FString& NewMessage)
{
	State = NewState;
	StatusMessage = NewMessage;
	OnStateChanged.Broadcast(State, StatusMessage);
}

void UDominoQuickPlaySubsystem::StartTicker()
{
	StopTicker();
	PollTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UDominoQuickPlaySubsystem::HandleTick), 0.25f);
}

void UDominoQuickPlaySubsystem::StopTicker()
{
	if (PollTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(PollTickerHandle);
		PollTickerHandle.Reset();
	}
}

bool UDominoQuickPlaySubsystem::HandleTick(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	if (IsSearchingOrJoining() && Now - SearchStartedSeconds >= 90.0)
	{
		FailSearch(DominoText::String(TEXT("Search timed out. Please try again.")));
		return false;
	}
	if (RetryAfterRefresh.IsBound())
	{
		FString Base, Token, Error;
		if (ResolveCredentials(Base, Token, Error) && Token != RejectedToken)
		{
			auto Retry = MoveTemp(RetryAfterRefresh);
			RetryAfterRefresh.Unbind();
			Retry.ExecuteIfBound();
		}
		else if (Now >= RefreshDeadline)
		{
			FailSearch(TEXT("Sessiya yenilənmədi. Yenidən daxil olun."));
			return false;
		}
		return IsSearchingOrJoining() || RetryAfterRefresh.IsBound();
	}
	if (State != EDominoQuickPlayState::Searching) return State == EDominoQuickPlayState::Joining;

	const int32 Elapsed = FMath::Max(0, FMath::FloorToInt(FPlatformTime::Seconds() - SearchStartedSeconds));
	if (Elapsed > WaitedSeconds)
	{
		WaitedSeconds = Elapsed;
		SetState(EDominoQuickPlayState::Searching, DominoText::Format(TEXT("Searching for players... %ds"), WaitedSeconds));
	}

	TimeSinceLastPoll += static_cast<double>(DeltaTime);
	if (TimeSinceLastPoll >= PollIntervalSeconds && !bPollInFlight)
	{
		TimeSinceLastPoll = 0.0;
		SendStatusPoll();
	}
	return true;
}

#if WITH_DEV_AUTOMATION_TESTS
void UDominoQuickPlaySubsystem::InstallTestTransport(
	TSharedRef<IDominoQuickPlayTransport> InTransport,
	const FString& InBaseUrl,
	const FString& InAccessToken,
	TFunction<void(const FString&, const FString&, const FString&)> InJoinHook)
{
	StopTicker();
	Transport = InTransport;
	TestBaseUrlOverride = InBaseUrl;
	TestAccessTokenOverride = InAccessToken;
	TestJoinHook = MoveTemp(InJoinHook);
	bServerDisabled404 = false;
}

void UDominoQuickPlaySubsystem::TickForTest(double DeltaSeconds)
{
	if (DeltaSeconds >= 90.0)
	{
		SearchStartedSeconds -= DeltaSeconds;
		HandleTick(0.f);
		return;
	}
	if (State != EDominoQuickPlayState::Searching)
	{
		return;
	}
	TimeSinceLastPoll += DeltaSeconds;
	if (TimeSinceLastPoll >= PollIntervalSeconds && !bPollInFlight)
	{
		TimeSinceLastPoll = 0.0;
		SendStatusPoll();
	}
}
#endif
