#include "DominonlineDailySubsystem.h"
#include "DominoTelemetry.h"
#include "DominonlineAccountSubsystem.h"
#include "DominoDailyTasks.h"
#include "DominoPlayerStats.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Interfaces/IHttpRequest.h"

namespace
{
	TSharedPtr<FJsonObject> ReadDailyObject(const FString& Json)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		return FJsonSerializer::Deserialize(Reader, Object) && Object.IsValid() ? Object : nullptr;
	}

	FString DailySafeKey(const FString& Value)
	{
		FString Escaped;
		for (const TCHAR Character : Value)
			if (FChar::IsAlnum(Character) || Character == TEXT('_')) Escaped.AppendChar(Character);
		return Escaped;
	}
}

bool DominonlineDailyProtocol::ParseStatus(const FString& Json, FDominonlineDailyStatus& Out)
{
	Out = FDominonlineDailyStatus();
	const TSharedPtr<FJsonObject> Object = ReadDailyObject(Json);
	if (!Object || Object->HasField(TEXT("error")) || !Object->TryGetStringField(TEXT("day"), Out.Day) || Out.Day.Len() != 10) return false;
	Object->TryGetBoolField(TEXT("claimed_today"), Out.bClaimedToday);
	int32 StreakDay = 1;
	Object->TryGetNumberField(TEXT("streak_day"), StreakDay);
	Out.StreakDay = FMath::Clamp(StreakDay, 1, 7);
	const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
	if (!Object->TryGetArrayField(TEXT("ladder"), Values) || Values->Num() != 7) return false;
	for (const TSharedPtr<FJsonValue>& Value : *Values) Out.Ladder.Add(FMath::Max<int64>(0, int64(Value->AsNumber())));
	if (Object->TryGetArrayField(TEXT("tasks"), Values))
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject>* Task = nullptr;
			if (!Value->TryGetObject(Task)) continue;
			FDominonlineDailyTask Parsed;
			int32 Target = 0;
			double Coins = 0.0;
			if (!(*Task)->TryGetStringField(TEXT("key"), Parsed.Key) || Parsed.Key.IsEmpty() || Parsed.Key.Len() > 40) continue;
			(*Task)->TryGetNumberField(TEXT("target"), Target);
			(*Task)->TryGetNumberField(TEXT("coins"), Coins);
			(*Task)->TryGetBoolField(TEXT("claimed"), Parsed.bClaimed);
			Parsed.Target = FMath::Clamp(Target, 1, 100);
			Parsed.Coins = FMath::Max<int64>(0, int64(Coins));
			Out.Tasks.Add(Parsed);
		}
	if (Object->TryGetArrayField(TEXT("achievements_claimed"), Values))
		for (const TSharedPtr<FJsonValue>& Value : *Values) Out.AchievementsClaimed.Add(Value->AsString());
	Out.bValid = true;
	return true;
}

bool DominonlineDailyProtocol::ParseRating(const FString& Json, FDominonlineRating& Out)
{
	Out = FDominonlineRating();
	const TSharedPtr<FJsonObject> Object = ReadDailyObject(Json);
	if (!Object || Object->HasField(TEXT("error")) || !Object->TryGetNumberField(TEXT("rating"), Out.Rating)) return false;
	Object->TryGetNumberField(TEXT("matches"), Out.Matches);
	Object->TryGetNumberField(TEXT("wins"), Out.Wins);
	Object->TryGetNumberField(TEXT("rank"), Out.Rank);
	Object->TryGetStringField(TEXT("league"), Out.League);
	Out.Rating = FMath::Clamp(Out.Rating, 0, 5000);
	Out.Matches = FMath::Max(0, Out.Matches);
	Out.Wins = FMath::Clamp(Out.Wins, 0, Out.Matches);
	Out.Rank = FMath::Max(0, Out.Rank);
	Out.bValid = true;
	return true;
}

const TCHAR* DominonlineDailyProtocol::LeagueName(const FString& League)
{
	if (League == TEXT("master")) return TEXT("Master league");
	if (League == TEXT("platinum")) return TEXT("Platinum league");
	if (League == TEXT("gold")) return TEXT("Gold league");
	if (League == TEXT("silver")) return TEXT("Silver league");
	return TEXT("Bronze league");
}

bool DominonlineDailyProtocol::ParseClaim(const FString& Json, int64& OutCoins, bool& bOutAlreadyClaimed, FString& OutError, bool* OutGraceUsed)
{
	OutCoins = 0; bOutAlreadyClaimed = false; OutError.Reset();
	if (OutGraceUsed) *OutGraceUsed = false;
	const TSharedPtr<FJsonObject> Object = ReadDailyObject(Json);
	if (!Object) { OutError = TEXT("unreadable"); return false; }
	if (Object->TryGetStringField(TEXT("error"), OutError)) return false;
	Object->TryGetBoolField(TEXT("already_claimed"), bOutAlreadyClaimed);
	bool bClaimed = false;
	Object->TryGetBoolField(TEXT("claimed"), bClaimed);
	if (OutGraceUsed && bClaimed) Object->TryGetBoolField(TEXT("grace_used"), *OutGraceUsed);
	double Coins = 0.0;
	Object->TryGetNumberField(TEXT("coins"), Coins);
	OutCoins = FMath::Max<int64>(0, int64(Coins));
	return bClaimed || bOutAlreadyClaimed;
}

FString DominonlineDailyProtocol::FormatClaimError(const FString& Json)
{
	const TSharedPtr<FJsonObject> Object = ReadDailyObject(Json);
	FString Code;
	if (!Object || (!Object->TryGetStringField(TEXT("error"), Code) && !Object->TryGetStringField(TEXT("message"), Code)))
		return TEXT("The reward could not be collected. Try again.");

	if (Code == TEXT("achievement_not_earned"))
	{
		int32 Matches = 0, MatchesNeeded = 0, Wins = 0, WinsNeeded = 0;
		bool bOnlineOnly = false;
		Object->TryGetNumberField(TEXT("matches"), Matches);
		Object->TryGetNumberField(TEXT("matches_needed"), MatchesNeeded);
		Object->TryGetNumberField(TEXT("wins"), Wins);
		Object->TryGetNumberField(TEXT("wins_needed"), WinsNeeded);
		Object->TryGetBoolField(TEXT("online_only"), bOnlineOnly);
		Matches = FMath::Max(0, Matches);
		MatchesNeeded = FMath::Max(0, MatchesNeeded);
		Wins = FMath::Max(0, Wins);
		WinsNeeded = FMath::Max(0, WinsNeeded);
		const TCHAR* MatchWord = bOnlineOnly ? TEXT("online matç") : TEXT("matç");
		const TCHAR* WinWord = bOnlineOnly ? TEXT("online qələbə") : TEXT("qələbə");
		const bool bNeedMatches = MatchesNeeded > 0 && Matches < MatchesNeeded;
		const bool bNeedWins = WinsNeeded > 0 && Wins < WinsNeeded;
		if (bNeedMatches && bNeedWins)
			return FString::Printf(TEXT("Bu mükafat üçün %d %s (%d/%d) və %d %s (%d/%d) lazımdır."),
				MatchesNeeded, MatchWord, Matches, MatchesNeeded, WinsNeeded, WinWord, Wins, WinsNeeded);
		if (bNeedWins)
			return FString::Printf(TEXT("Bu mükafat üçün %d %s lazımdır (%d/%d)."), WinsNeeded, WinWord, Wins, WinsNeeded);
		if (bNeedMatches)
			return FString::Printf(TEXT("Bu mükafat üçün %d %s lazımdır (%d/%d)."), MatchesNeeded, MatchWord, Matches, MatchesNeeded);
		// Streak badges count consecutive wins only (20261129170000_economy_hardening.sql).
		int32 Streak = 0, StreakNeeded = 0;
		Object->TryGetNumberField(TEXT("streak"), Streak);
		Object->TryGetNumberField(TEXT("streak_needed"), StreakNeeded);
		if (StreakNeeded > 0 && Streak < StreakNeeded)
			return FString::Printf(TEXT("Bu mükafat üçün ardıcıl %d %s lazımdır (ən yaxşı seriya: %d)."),
				StreakNeeded, WinWord, FMath::Max(0, Streak));
		return bOnlineOnly
			? TEXT("Bu mükafat üçün daha çox online matç lazımdır.")
			: TEXT("Bu mükafatın şərti hələ tamamlanmayıb.");
	}

	if (Code == TEXT("daily_task_not_earned"))
	{
		int32 MatchesToday = 0, MatchesNeeded = 0, WinsToday = 0, WinsNeeded = 0;
		bool bOnlineOnly = false;
		Object->TryGetNumberField(TEXT("matches_today"), MatchesToday);
		Object->TryGetNumberField(TEXT("matches_needed"), MatchesNeeded);
		Object->TryGetNumberField(TEXT("wins_today"), WinsToday);
		Object->TryGetNumberField(TEXT("wins_needed"), WinsNeeded);
		Object->TryGetBoolField(TEXT("online_only"), bOnlineOnly);
		MatchesToday = FMath::Max(0, MatchesToday);
		MatchesNeeded = FMath::Max(0, MatchesNeeded);
		WinsToday = FMath::Max(0, WinsToday);
		WinsNeeded = FMath::Max(0, WinsNeeded);
		const TCHAR* MatchWord = bOnlineOnly ? TEXT("online matç") : TEXT("matç");
		const TCHAR* WinWord = bOnlineOnly ? TEXT("online qələbə") : TEXT("qələbə");
		const bool bNeedMatches = MatchesNeeded > 0 && MatchesToday < MatchesNeeded;
		const bool bNeedWins = WinsNeeded > 0 && WinsToday < WinsNeeded;
		if (bNeedMatches && bNeedWins)
			return FString::Printf(TEXT("Bu tapşırıq üçün bu gün %d %s (%d/%d) və %d %s (%d/%d) lazımdır."),
				MatchesNeeded, MatchWord, MatchesToday, MatchesNeeded, WinsNeeded, WinWord, WinsToday, WinsNeeded);
		if (bNeedWins)
			return FString::Printf(TEXT("Bu tapşırıq üçün bu gün %d %s lazımdır (%d/%d)."), WinsNeeded, WinWord, WinsToday, WinsNeeded);
		if (bNeedMatches)
			return FString::Printf(TEXT("Bu tapşırıq üçün bu gün %d %s lazımdır (%d/%d)."), MatchesNeeded, MatchWord, MatchesToday, MatchesNeeded);
		return bOnlineOnly
			? TEXT("Bu tapşırıq üçün bu gün daha çox online matç lazımdır.")
			: TEXT("Bu tapşırığın şərti bu gün hələ tamamlanmayıb.");
	}

	return TEXT("The reward could not be collected. Try again.");
}

void UDominonlineDailySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UDominonlineAccountSubsystem>();
	Super::Initialize(Collection);
	Account = GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>();
	if (Account) Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominonlineDailySubsystem::HandleAccountState);
}

void UDominonlineDailySubsystem::Deinitialize()
{
	if (Request.IsValid()) Request->CancelRequest();
	Request.Reset();
	if (Account) Account->OnAuthStateChanged.RemoveDynamic(this, &UDominonlineDailySubsystem::HandleAccountState);
	Super::Deinitialize();
}

bool UDominonlineDailySubsystem::IsAvailable() const
{
	return Account && Account->IsReady();
}

void UDominonlineDailySubsystem::Changed(const FString& NewMessage)
{
	Message = NewMessage;
	++Revision;
}

void UDominonlineDailySubsystem::HandleAccountState(EDominonlineAuthState State)
{
	if (Request.IsValid()) Request->CancelRequest();
	Request.Reset();
	// Another account must never see the previous account's claims.
	Status = FDominonlineDailyStatus();
	Rating = FDominonlineRating();
	Changed();
}

void UDominonlineDailySubsystem::Refresh(bool bPreserveMessage)
{
	if (IsBusy()) return;
	if (!IsAvailable()) { Changed(TEXT("Sign in to collect the daily bonus.")); return; }
	const TWeakObjectPtr<UDominonlineDailySubsystem> Weak(this);
	Request = Account->SendDailyRequest(EDominonlineAccountRequest::DailyStatus, TEXT("{}"), [Weak, bPreserveMessage](const FDominonlineHttpResult& Response)
	{
		if (!Weak.IsValid()) return;
		UDominonlineDailySubsystem* Self = Weak.Get();
		Self->Request.Reset();
		FDominonlineDailyStatus Parsed;
		if (!Response.bConnected || Response.Status < 200 || Response.Status >= 300 || !DominonlineDailyProtocol::ParseStatus(Response.Json, Parsed))
		{
			Self->Changed(TEXT("Daily rewards are unavailable right now."));
			return;
		}
		Self->Status = MoveTemp(Parsed);
		TArray<FString> Keys;
		for (const FDominonlineDailyTask& Task : Self->Status.Tasks) Keys.Add(Task.Key);
		DominoDailyTasks::RememberBaseline(Self->Status.Day, Keys, DominoPlayerStats::Load(GGameUserSettingsIni), GGameUserSettingsIni);
		Self->Changed(bPreserveMessage ? Self->Message : FString());
		Self->RefreshRating();
	});
}

void UDominonlineDailySubsystem::RefreshRating()
{
	if (IsBusy() || !IsAvailable()) return;
	const TWeakObjectPtr<UDominonlineDailySubsystem> Weak(this);
	Request = Account->SendDailyRequest(EDominonlineAccountRequest::RatingMine, TEXT("{}"), [Weak](const FDominonlineHttpResult& Response)
	{
		if (!Weak.IsValid()) return;
		UDominonlineDailySubsystem* Self = Weak.Get();
		Self->Request.Reset();
		FDominonlineRating Parsed;
		// The rating is extra: a failure leaves the daily panel as it is.
		if (Response.bConnected && Response.Status >= 200 && Response.Status < 300 && DominonlineDailyProtocol::ParseRating(Response.Json, Parsed))
			Self->Rating = Parsed;
		Self->Changed(Self->Message);
	});
}

void UDominonlineDailySubsystem::SendClaim(EDominonlineAccountRequest Kind, const FString& Body, const FString& SuccessMessage)
{
	if (IsBusy() || !IsAvailable()) return;
	const TWeakObjectPtr<UDominonlineDailySubsystem> Weak(this);
	Request = Account->SendDailyRequest(Kind, Body, [Weak, Kind, SuccessMessage](const FDominonlineHttpResult& Response)
	{
		if (!Weak.IsValid()) return;
		UDominonlineDailySubsystem* Self = Weak.Get();
		Self->Request.Reset();
		int64 Coins = 0; bool bReplay = false; bool bGraceUsed = false; FString Error;
		if (!Response.bConnected || Response.Status < 200 || Response.Status >= 300
			|| !DominonlineDailyProtocol::ParseClaim(Response.Json, Coins, bReplay, Error, &bGraceUsed))
		{
			DominoTelemetry::RecordNonFatal(TEXT("daily_claim_failed"), Error.IsEmpty() ? FString::Printf(TEXT("http_%d"), Response.Status) : Error);
			Self->Changed(Response.bConnected ? DominonlineDailyProtocol::FormatClaimError(Response.Json) : TEXT("The reward could not be collected. Try again."));
			return;
		}
		if (!bReplay && Coins > 0) DominoTelemetry::LogCoinClaim(TEXT("daily"), Coins);
		FString ClaimMessage = bReplay ? TEXT("Already collected.") : SuccessMessage;
		if (Kind == EDominonlineAccountRequest::DailyClaim && !bReplay && bGraceUsed)
			ClaimMessage += TEXT("\nYou missed a day, but your streak was kept!");
		Self->Changed(ClaimMessage);
		// Receipts can be replays; the profile refetch is the authoritative balance.
		if (Self->Account) Self->Account->RefreshOwnProfileSilently();
		Self->Refresh(true);
	});
}

void UDominonlineDailySubsystem::ClaimDailyReward()
{
	if (Status.bValid && !Status.bClaimedToday)
		SendClaim(EDominonlineAccountRequest::DailyClaim, TEXT("{}"), TEXT("Daily bonus collected!"));
}

void UDominonlineDailySubsystem::ClaimTask(const FString& Key)
{
	SendClaim(EDominonlineAccountRequest::DailyTaskClaim, FString::Printf(TEXT("{\"p_task_key\":\"%s\"}"), *DailySafeKey(Key)), TEXT("Task reward collected!"));
}

void UDominonlineDailySubsystem::ClaimAchievement(const FString& Key)
{
	SendClaim(EDominonlineAccountRequest::AchievementClaim, FString::Printf(TEXT("{\"p_achievement_key\":\"%s\"}"), *DailySafeKey(Key)), TEXT("Achievement coins collected!"));
}

int32 UDominonlineDailySubsystem::GetTaskProgress(const FString& Key) const
{
	return Status.bValid ? DominoDailyTasks::Progress(Status.Day, Key, DominoPlayerStats::Load(GGameUserSettingsIni), GGameUserSettingsIni) : 0;
}
