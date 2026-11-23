#include "DominonlineAdsSubsystem.h"
#include "DominoTelemetry.h"
#include "DominonlineAccountSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Interfaces/IHttpRequest.h"
#include "Misc/ConfigCacheIni.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	const TCHAR* AdsConfigSection = TEXT("/Script/Dominonline.DominonlineAdsSettings");
	// Google's public sample units: they always fill and never pay or send SSV callbacks.
	const TCHAR* GoogleTestRewarded = TEXT("ca-app-pub-3940256099942544/5224354917");
	const TCHAR* GoogleTestInterstitial = TEXT("ca-app-pub-3940256099942544/1033173712");

	const TCHAR* MsgUnsupported = TEXT("Ads are not available on this device.");
	const TCHAR* MsgSignIn = TEXT("Sign in to earn coins from ads.");
	const TCHAR* MsgUnavailable = TEXT("Ads are unavailable right now. Try again later.");
	const TCHAR* MsgLoading = TEXT("Loading the ad…");
	const TCHAR* MsgLoadFailed = TEXT("The ad could not load. Try again later.");
	const TCHAR* MsgShowFailed = TEXT("The ad could not be shown. Try again later.");
	const TCHAR* MsgNotFinished = TEXT("Watch the whole ad to earn the coins.");
	const TCHAR* MsgChecking = TEXT("Checking the reward…");
	const TCHAR* MsgGranted = TEXT("Coins added!");
	const TCHAR* MsgPending = TEXT("Your coins will arrive in a moment.");

	/** Seconds a closed ad waits for a late "reward earned" callback. */
	constexpr double EarnedGraceSeconds = 1.0;
	/** Lost SDK callbacks must never lock the game behind an ad. */
	constexpr double StartTimeoutSeconds = 15.0;
	constexpr double RewardedShowSafetySeconds = 180.0;
	constexpr double InterstitialSafetySeconds = 90.0;
	constexpr double StatusRetrySeconds = 1.0;
	/** The account drops callbacks when it resets; never wait on one for ever. HTTP itself times out at 25 s. */
	constexpr double RequestSafetySeconds = 30.0;

	TSharedPtr<FJsonObject> ReadAdsObject(const FString& Json)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		return FJsonSerializer::Deserialize(Reader, Object) && Object.IsValid() ? Object : nullptr;
	}

	bool IsUuid(const FString& Value)
	{
		FGuid Parsed;
		return Value.Len() == 36 && FGuid::ParseExact(Value, EGuidFormats::DigitsWithHyphensLower, Parsed);
	}

	bool ReadCount(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, int64 Min, int64 Max, int64& Out)
	{
		double Value = 0.0;
		if (!Object->TryGetNumberField(Field, Value) || Value != FMath::FloorToDouble(Value) || Value < double(Min) || Value > double(Max)) return false;
		Out = int64(Value);
		return true;
	}

	FString ConfiguredUnit(const TCHAR* Key, const TCHAR* TestUnit)
	{
		FString Unit;
		if (GConfig) GConfig->GetString(AdsConfigSection, Key, Unit, GGameIni);
#if !UE_BUILD_SHIPPING
		// Development builds never request live ads unless the owner opts in for a registered test device.
		bool bRealAds = false;
		if (GConfig) GConfig->GetBool(AdsConfigSection, TEXT("bRealAdsInDevelopment"), bRealAds, GGameIni);
		if (!bRealAds) return TestUnit;
#endif
		Unit.TrimStartAndEndInline();
		return Unit.StartsWith(TEXT("ca-app-pub-")) ? Unit : FString(TestUnit);
	}
}

const TCHAR* DominonlineAdsProtocol::PlacementKey(EDominonlineAdPlacement Placement)
{
	return Placement == EDominonlineAdPlacement::DailyDouble ? TEXT("daily_double") : TEXT("free_coins");
}

FString DominonlineAdsProtocol::BeginBody(EDominonlineAdPlacement Placement)
{
	return FString::Printf(TEXT("{\"p_placement\":\"%s\"}"), PlacementKey(Placement));
}

FString DominonlineAdsProtocol::ResultBody(const FString& GrantId)
{
	return IsUuid(GrantId) ? FString::Printf(TEXT("{\"p_grant\":\"%s\"}"), *GrantId) : FString(TEXT("{}"));
}

bool DominonlineAdsProtocol::ParseStatus(const FString& Json, FDominonlineAdStatus& Out)
{
	Out = FDominonlineAdStatus();
	const TSharedPtr<FJsonObject> Object = ReadAdsObject(Json);
	if (!Object.IsValid() || Object->HasField(TEXT("error"))) return false;
	FDominonlineAdStatus Parsed;
	int64 Used = 0, Limit = 0;
	if (!Object->TryGetStringField(TEXT("day"), Parsed.Day) || Parsed.Day.Len() != 10
		|| !ReadCount(Object, TEXT("free_coins_used"), 0, 100, Used) || !ReadCount(Object, TEXT("free_coins_limit"), 0, 100, Limit)
		|| !ReadCount(Object, TEXT("next_free_coins"), 0, 100000, Parsed.NextFreeCoins)
		|| !ReadCount(Object, TEXT("daily_double_coins"), 0, 100000, Parsed.DailyDoubleCoins)
		|| !Object->TryGetBoolField(TEXT("daily_double_available"), Parsed.bDailyDoubleAvailable)
		|| !Object->TryGetBoolField(TEXT("daily_double_done"), Parsed.bDailyDoubleDone))
		return false;
	const TArray<TSharedPtr<FJsonValue>>* Ladder = nullptr;
	if (!Object->TryGetArrayField(TEXT("free_coins_ladder"), Ladder) || Ladder->Num() > 100) return false;
	for (const TSharedPtr<FJsonValue>& Step : *Ladder)
	{
		double Coins = 0.0;
		if (!Step.IsValid() || !Step->TryGetNumber(Coins) || Coins < 1.0 || Coins > 100000.0) return false;
		Parsed.FreeCoinsLadder.Add(int64(Coins));
	}
	Parsed.FreeCoinsUsed = int32(FMath::Min(Used, Limit));
	Parsed.FreeCoinsLimit = int32(Limit);
	if (Parsed.FreeCoinsUsed >= Parsed.FreeCoinsLimit) Parsed.NextFreeCoins = 0;
	if (Parsed.bDailyDoubleDone) Parsed.bDailyDoubleAvailable = false;
	Parsed.bValid = true;
	Out = MoveTemp(Parsed);
	return true;
}

bool DominonlineAdsProtocol::ParseBegin(const FString& Json, FString& OutGrantId, int64& OutCoins, FString& OutError)
{
	OutGrantId.Reset(); OutCoins = 0; OutError.Reset();
	const TSharedPtr<FJsonObject> Object = ReadAdsObject(Json);
	if (!Object.IsValid()) return false;
	if (Object->TryGetStringField(TEXT("error"), OutError)) return false;
	FString Id;
	int64 Coins = 0;
	if (!Object->TryGetStringField(TEXT("grant_id"), Id) || !IsUuid(Id.ToLower()) || !ReadCount(Object, TEXT("coins"), 1, 100000, Coins)) return false;
	OutGrantId = Id.ToLower();
	OutCoins = Coins;
	return true;
}

bool DominonlineAdsProtocol::ParseResult(const FString& Json, const FString& ExpectedGrantId, FString& OutStatus, int64& OutCoins)
{
	OutStatus.Reset(); OutCoins = 0;
	const TSharedPtr<FJsonObject> Object = ReadAdsObject(Json);
	FString Id, State;
	int64 Coins = 0;
	if (!Object.IsValid() || Object->HasField(TEXT("error")) || !Object->TryGetStringField(TEXT("grant_id"), Id)
		|| !Id.Equals(ExpectedGrantId, ESearchCase::IgnoreCase) || !Object->TryGetStringField(TEXT("status"), State)
		|| !ReadCount(Object, TEXT("coins"), 0, 100000, Coins))
		return false;
	if (State != TEXT("pending") && State != TEXT("granted") && State != TEXT("rejected") && State != TEXT("expired")) return false;
	if (State == TEXT("granted") && Coins <= 0) return false;
	OutStatus = State;
	OutCoins = Coins;
	return true;
}

const TCHAR* DominonlineAdsProtocol::RefusalMessage(const FString& Code)
{
	if (Code == TEXT("ad_limit_reached")) return TEXT("No more ads today. Come back tomorrow.");
	if (Code == TEXT("daily_not_claimed")) return TEXT("Collect today's daily bonus first.");
	if (Code == TEXT("daily_already_doubled")) return TEXT("Today's bonus is already doubled.");
	if (Code == TEXT("ad_too_many_requests")) return TEXT("Too many tries today. Come back tomorrow.");
	if (Code == TEXT("ad_auth_required")) return MsgSignIn;
	return MsgUnavailable;
}

bool UDominonlineAdsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

void UDominonlineAdsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UDominonlineAccountSubsystem>();
	Super::Initialize(Collection);
	Account = GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
	if (Account) Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominonlineAdsSubsystem::HandleAccountState);
	PacingPath = GGameUserSettingsIni;
	Provider = DominonlineAdProvider::MakePlatformProvider();
	BindProvider();
	// The SDK starts on the first tick, once the game window and Java activity are up.
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UDominonlineAdsSubsystem::Tick));
}

void UDominonlineAdsSubsystem::Deinitialize()
{
	if (TickHandle.IsValid()) FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	TickHandle.Reset();
	CancelRequest();
	if (Provider.IsValid()) Provider->OnEvent = nullptr;
	if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &UDominonlineAdsSubsystem::HandleAccountState);
	AfterInterstitial = nullptr;
	Super::Deinitialize();
}

#if WITH_DEV_AUTOMATION_TESTS
void UDominonlineAdsSubsystem::InstallForTest(UDominonlineAccountSubsystem* InAccount, TSharedRef<IDominonlineAdProvider> InProvider, const FString& InPacingPath, int64 InNowUnix)
{
	if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &UDominonlineAdsSubsystem::HandleAccountState);
	Account = InAccount;
	if (Account) Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominonlineAdsSubsystem::HandleAccountState);
	Provider = InProvider;
	PacingPath = InPacingPath;
	TestNowUnix = InNowUnix;
	BindProvider();
}
#endif

void UDominonlineAdsSubsystem::BindProvider()
{
	if (!Provider.IsValid()) return;
	const TWeakObjectPtr<UDominonlineAdsSubsystem> Weak(this);
	Provider->OnEvent = [Weak](EDominonlineAdEvent Event)
	{
		if (UDominonlineAdsSubsystem* Self = Weak.Get()) Self->HandleProviderEvent(Event);
	};
}

void UDominonlineAdsSubsystem::StartProvider()
{
	bProviderStarted = true;
	if (!IsSupported()) return;
	FDominonlineAdUnits Units;
	Units.Rewarded = ConfiguredUnit(TEXT("AndroidRewardedUnit"), GoogleTestRewarded);
	Units.Interstitial = ConfiguredUnit(TEXT("AndroidInterstitialUnit"), GoogleTestInterstitial);
	// The SDK preloads both ads once consent allows it.
	Provider->Start(Units);
}

int64 UDominonlineAdsSubsystem::NowUnix() const
{
	return TestNowUnix > 0 ? TestNowUnix : FDateTime::UtcNow().ToUnixTimestamp();
}

bool UDominonlineAdsSubsystem::IsSupported() const
{
	return Provider.IsValid() && Provider->IsSupported();
}

bool UDominonlineAdsSubsystem::CanEarnCoins() const
{
	return IsSupported() && Account && Account->IsReady() && !Account->GetProfile().UserId.IsEmpty();
}

bool UDominonlineAdsSubsystem::IsRewardedBusy() const
{
	return RewardedState == EDominonlineRewardedAdState::Starting || RewardedState == EDominonlineRewardedAdState::Loading
		|| RewardedState == EDominonlineRewardedAdState::Showing || RewardedState == EDominonlineRewardedAdState::Verifying;
}

bool UDominonlineAdsSubsystem::IsFullscreenAdShowing() const
{
	return bInterstitialShowing || RewardedState == EDominonlineRewardedAdState::Showing;
}

bool UDominonlineAdsSubsystem::IsPrivacyOptionsRequired() const
{
	return IsSupported() && Provider->IsPrivacyOptionsRequired();
}

void UDominonlineAdsSubsystem::ShowPrivacyOptions()
{
	if (IsSupported()) Provider->ShowPrivacyOptions();
}

void UDominonlineAdsSubsystem::ReevaluateConsent(bool bCanRequestAds)
{
	DominoTelemetry::SetAnalyticsConsent(bCanRequestAds);
	bRewardedLoaded = false;
	bInterstitialLoaded = false;
	if (bCanRequestAds && IsSupported() && bProviderStarted)
	{
		if (!IsRewardedBusy()) Provider->LoadRewarded();
		if (!bInterstitialShowing) Provider->LoadInterstitial();
	}
	Changed();
}

void UDominonlineAdsSubsystem::Changed(const FString& NewMessage)
{
	Message = NewMessage;
	++Revision;
	OnAdsChanged.Broadcast();
}

void UDominonlineAdsSubsystem::SetRewardedState(EDominonlineRewardedAdState NewState, const FString& NewMessage)
{
	RewardedState = NewState;
	StateSince = Clock;
	ClosedAt = -1.0;
	Changed(NewMessage);
}

void UDominonlineAdsSubsystem::Send(EDominonlineAccountRequest Kind, const FString& Body, TFunction<void(UDominonlineAdsSubsystem&, const FDominonlineHttpResult&)> Handler)
{
	if (!Account) { Handler(*this, {false, 0, FString()}); return; }
	const uint32 Ticket = ++RequestTicket;
	bRequestInFlight = true;
	RequestSince = Clock;
	const TWeakObjectPtr<UDominonlineAdsSubsystem> Weak(this);
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Sent = Account->SendAdRequest(Kind, Body,
		[Weak, Ticket, Handler = MoveTemp(Handler)](const FDominonlineHttpResult& Result)
		{
			UDominonlineAdsSubsystem* Self = Weak.Get();
			if (!Self || Self->RequestTicket != Ticket) return;
			Self->bRequestInFlight = false;
			Self->Request.Reset();
			Handler(*Self, Result);
		});
	// A synchronous refusal already ran the handler, which may have sent the next request.
	if (RequestTicket == Ticket && bRequestInFlight) Request = Sent;
}

void UDominonlineAdsSubsystem::CancelRequest()
{
	++RequestTicket;
	bRequestInFlight = false;
	if (Request.IsValid()) Request->CancelRequest();
	Request.Reset();
}

void UDominonlineAdsSubsystem::HandleAccountState(EDominonlineAuthState State)
{
	// Session refreshes and profile refetches keep the same account and its grant.
	if (State == EDominonlineAuthState::Authenticated || State == EDominonlineAuthState::LoadingProfile
		|| State == EDominonlineAuthState::RefreshingSession || State == EDominonlineAuthState::AuthError)
		return;
	const FString User = State == EDominonlineAuthState::Ready && Account ? Account->GetProfile().UserId : FString();
	if (State == EDominonlineAuthState::Ready && User == OwnerUserId)
	{
		// A profile refetch, for example after the daily bonus: today's offers may have changed.
		bStatusDirty = true;
		return;
	}
	// Signed out, a guest or another account: never show or finish the previous account's grant.
	OwnerUserId = User;
	CancelRequest();
	Status = FDominonlineAdStatus();
	GrantId.Reset();
	GrantCoins = 0;
	LastGrantedCoins = 0;
	bEarned = false;
	bStatusDirty = !User.IsEmpty();
	if (RewardedState != EDominonlineRewardedAdState::Idle) SetRewardedState(EDominonlineRewardedAdState::Idle, FString());
	else Changed(FString());
}

void UDominonlineAdsSubsystem::RefreshStatus()
{
	if (!CanEarnCoins())
	{
		bStatusDirty = false;
		if (Status.bValid) { Status = FDominonlineAdStatus(); Changed(); }
		return;
	}
	bStatusDirty = true;
	TryRefreshStatus();
}

void UDominonlineAdsSubsystem::TryRefreshStatus()
{
	if (!bStatusDirty || bRequestInFlight || RewardedState == EDominonlineRewardedAdState::Starting) return;
	if (!CanEarnCoins()) { bStatusDirty = false; return; }
	NextStatusTryAt = Clock + StatusRetrySeconds;
	Send(EDominonlineAccountRequest::AdStatus, TEXT("{}"), [](UDominonlineAdsSubsystem& Self, const FDominonlineHttpResult& Result)
	{
		// An account that was busy refuses at once: the tick tries again.
		if (!Result.bConnected) return;
		Self.bStatusDirty = false;
		FDominonlineAdStatus Parsed;
		if (Result.Status >= 200 && Result.Status < 300 && DominonlineAdsProtocol::ParseStatus(Result.Json, Parsed)) Self.Status = MoveTemp(Parsed);
		else Self.Status = FDominonlineAdStatus();
		Self.Changed();
	});
}

void UDominonlineAdsSubsystem::ShowRewarded(EDominonlineAdPlacement Placement)
{
	if (IsRewardedBusy()) return;
	ActivePlacement = Placement;
	LastGrantedCoins = 0;
	GrantId.Reset();
	GrantCoins = 0;
	bEarned = false;
	if (!IsSupported()) { Fail(MsgUnsupported); return; }
	if (!CanEarnCoins()) { Fail(MsgSignIn); return; }
	if (Status.bValid && Placement == EDominonlineAdPlacement::FreeCoins && Status.NextFreeCoins <= 0)
	{
		Fail(DominonlineAdsProtocol::RefusalMessage(TEXT("ad_limit_reached")));
		return;
	}
	if (Status.bValid && Placement == EDominonlineAdPlacement::DailyDouble && Status.bDailyDoubleDone)
	{
		Fail(DominonlineAdsProtocol::RefusalMessage(TEXT("daily_already_doubled")));
		return;
	}
	// The grant matters more than a status refresh; the tick refreshes afterwards.
	if (bRequestInFlight) { CancelRequest(); bStatusDirty = true; }
	SetRewardedState(EDominonlineRewardedAdState::Starting, FString());
	// Load the video while the server opens the grant. The SDK ignores a second load request.
	if (!bRewardedLoaded) Provider->LoadRewarded();
	Send(EDominonlineAccountRequest::AdBegin, DominonlineAdsProtocol::BeginBody(Placement), [](UDominonlineAdsSubsystem& Self, const FDominonlineHttpResult& Result)
	{
		if (Self.RewardedState != EDominonlineRewardedAdState::Starting) return;
		if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300) { Self.Fail(MsgUnavailable); return; }
		FString Id, Error;
		int64 Coins = 0;
		if (!DominonlineAdsProtocol::ParseBegin(Result.Json, Id, Coins, Error))
		{
			Self.Fail(DominonlineAdsProtocol::RefusalMessage(Error));
			Self.bStatusDirty = !Error.IsEmpty();
			return;
		}
		Self.GrantId = Id;
		Self.GrantCoins = Coins;
		if (Self.bRewardedLoaded) Self.ShowLoadedRewarded();
		else
		{
			Self.SetRewardedState(EDominonlineRewardedAdState::Loading, MsgLoading);
			Self.Provider->LoadRewarded();
		}
	});
}

void UDominonlineAdsSubsystem::ShowLoadedRewarded()
{
	bRewardedLoaded = false;
	bEarned = false;
	SetRewardedState(EDominonlineRewardedAdState::Showing, FString());
	Provider->ShowRewarded(Account->GetProfile().UserId, GrantId);
}

void UDominonlineAdsSubsystem::PollGrant()
{
	if (bRequestInFlight || GrantId.IsEmpty()) return;
	Send(EDominonlineAccountRequest::AdResult, DominonlineAdsProtocol::ResultBody(GrantId), [](UDominonlineAdsSubsystem& Self, const FDominonlineHttpResult& Result)
	{
		if (Self.RewardedState != EDominonlineRewardedAdState::Verifying && Self.RewardedState != EDominonlineRewardedAdState::Pending) return;
		FString State;
		int64 Coins = 0;
		// Offline or busy: the next poll asks again.
		if (!Result.bConnected || Result.Status < 200 || Result.Status >= 300
			|| !DominonlineAdsProtocol::ParseResult(Result.Json, Self.GrantId, State, Coins))
			return;
		if (State == TEXT("granted"))
		{
			Self.LastGrantedCoins = Coins;
			Self.bStatusDirty = true;
			Self.SetRewardedState(EDominonlineRewardedAdState::Granted, MsgGranted);
			// The profile refetch is the authoritative balance.
			if (Self.Account) Self.Account->RefreshOwnProfileSilently();
		}
		else if (State == TEXT("rejected"))
		{
			Self.bStatusDirty = true;
			Self.Fail(DominonlineAdsProtocol::RefusalMessage(TEXT("ad_limit_reached")));
		}
		else if (State == TEXT("expired")) Self.Fail(MsgUnavailable);
	});
}

void UDominonlineAdsSubsystem::HandleProviderEvent(EDominonlineAdEvent Event)
{
	switch (Event)
	{
	case EDominonlineAdEvent::Ready:
		// AdMob SDK only initializes after UMP consent allows ads; mirror consent to Firebase Analytics.
		DominoTelemetry::SetAnalyticsConsent(true);
		Changed();
		break;
	case EDominonlineAdEvent::RewardedLoaded:
		bRewardedLoaded = true;
		if (RewardedState == EDominonlineRewardedAdState::Loading) ShowLoadedRewarded();
		break;
	case EDominonlineAdEvent::RewardedLoadFailed:
		bRewardedLoaded = false;
		if (RewardedState == EDominonlineRewardedAdState::Loading) Fail(MsgLoadFailed);
		break;
	case EDominonlineAdEvent::RewardedEarned:
		if (RewardedState == EDominonlineRewardedAdState::Showing)
		{
			bEarned = true;
			// A reward that lands just after the close still counts.
			if (ClosedAt >= 0.0) { SetRewardedState(EDominonlineRewardedAdState::Verifying, MsgChecking); NextPollAt = Clock + PollSeconds; }
		}
		break;
	case EDominonlineAdEvent::RewardedClosed:
		// The SDK reloads the next ad after every close and reports it with RewardedLoaded.
		if (RewardedState != EDominonlineRewardedAdState::Showing) break;
		if (bEarned) { SetRewardedState(EDominonlineRewardedAdState::Verifying, MsgChecking); NextPollAt = Clock + PollSeconds; }
		else ClosedAt = Clock;
		break;
	case EDominonlineAdEvent::RewardedShowFailed:
		bRewardedLoaded = false;
		if (RewardedState == EDominonlineRewardedAdState::Showing || RewardedState == EDominonlineRewardedAdState::Loading) Fail(MsgShowFailed);
		break;
	case EDominonlineAdEvent::InterstitialLoaded:
		bInterstitialLoaded = true;
		break;
	case EDominonlineAdEvent::InterstitialLoadFailed:
		bInterstitialLoaded = false;
		break;
	case EDominonlineAdEvent::InterstitialClosed:
	case EDominonlineAdEvent::InterstitialShowFailed:
		FinishInterstitial();
		break;
	}
}

void UDominonlineAdsSubsystem::RunAfterComputerMatch(TFunction<void()> Continue)
{
	FDominoInterstitialPacing Pacing = DominoInterstitialPolicy::Load(PacingPath);
	DominoInterstitialPolicy::NoteComputerMatch(Pacing);
	const int64 Now = NowUnix();
	const bool bShow = IsSupported() && bInterstitialLoaded && !bInterstitialShowing && !IsRewardedBusy()
		&& DominoInterstitialPolicy::IsDue(Pacing, Now);
	if (bShow) DominoInterstitialPolicy::NoteShown(Pacing, Now);
	DominoInterstitialPolicy::Save(Pacing, PacingPath);
	if (!bShow)
	{
		// Not loaded yet: get one ready for the next due match. The SDK ignores a second load request.
		if (IsSupported() && bProviderStarted && !bInterstitialLoaded) Provider->LoadInterstitial();
		if (Continue) Continue();
		return;
	}
	AfterInterstitial = MoveTemp(Continue);
	bInterstitialShowing = true;
	bInterstitialLoaded = false;
	InterstitialSince = Clock;
	Changed();
	Provider->ShowInterstitial();
}

void UDominonlineAdsSubsystem::FinishInterstitial()
{
	if (!bInterstitialShowing) return;
	// The SDK reloads the next ad after every close or failure and reports it with InterstitialLoaded.
	bInterstitialShowing = false;
	TFunction<void()> Next = MoveTemp(AfterInterstitial);
	AfterInterstitial = nullptr;
	Changed();
	if (Next) Next();
}

bool UDominonlineAdsSubsystem::Tick(float DeltaSeconds)
{
	Clock += FMath::Max(0.f, DeltaSeconds);
	if (!bProviderStarted && Provider.IsValid()) StartProvider();
	const double InState = Clock - StateSince;
	switch (RewardedState)
	{
	case EDominonlineRewardedAdState::Starting:
		if (InState > StartTimeoutSeconds) { CancelRequest(); Fail(MsgUnavailable); }
		break;
	case EDominonlineRewardedAdState::Loading:
		if (InState > LoadTimeoutSeconds) Fail(MsgLoadFailed);
		break;
	case EDominonlineRewardedAdState::Showing:
		if (ClosedAt >= 0.0 && Clock - ClosedAt > EarnedGraceSeconds) SetRewardedState(EDominonlineRewardedAdState::Idle, MsgNotFinished);
		else if (InState > RewardedShowSafetySeconds) { SetRewardedState(EDominonlineRewardedAdState::Verifying, MsgChecking); NextPollAt = Clock; }
		break;
	case EDominonlineRewardedAdState::Verifying:
		if (InState > VerifyTimeoutSeconds)
		{
			SetRewardedState(EDominonlineRewardedAdState::Pending, MsgPending);
			LateChecksLeft = LateChecks;
			NextPollAt = Clock + LateCheckSeconds;
		}
		else if (Clock >= NextPollAt) { NextPollAt = Clock + PollSeconds; PollGrant(); }
		break;
	case EDominonlineRewardedAdState::Pending:
		if (LateChecksLeft > 0 && Clock >= NextPollAt) { --LateChecksLeft; NextPollAt = Clock + LateCheckSeconds; PollGrant(); }
		break;
	default:
		break;
	}
	if (bRequestInFlight && Clock - RequestSince > RequestSafetySeconds)
	{
		CancelRequest();
		if (RewardedState == EDominonlineRewardedAdState::Starting) Fail(MsgUnavailable);
	}
	if (bInterstitialShowing && Clock - InterstitialSince > InterstitialSafetySeconds) FinishInterstitial();
	if (bStatusDirty && Clock >= NextStatusTryAt) TryRefreshStatus();
	return true;
}
