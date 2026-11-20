#include "DominonlineDailySubsystem.h"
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

bool DominonlineDailyProtocol::ParseClaim(const FString& Json, int64& OutCoins, bool& bOutAlreadyClaimed, FString& OutError)
{
	OutCoins = 0; bOutAlreadyClaimed = false; OutError.Reset();
	const TSharedPtr<FJsonObject> Object = ReadDailyObject(Json);
	if (!Object) { OutError = TEXT("unreadable"); return false; }
	if (Object->TryGetStringField(TEXT("error"), OutError)) return false;
	Object->TryGetBoolField(TEXT("already_claimed"), bOutAlreadyClaimed);
	bool bClaimed = false;
	Object->TryGetBoolField(TEXT("claimed"), bClaimed);
	double Coins = 0.0;
	Object->TryGetNumberField(TEXT("coins"), Coins);
	OutCoins = FMath::Max<int64>(0, int64(Coins));
	return bClaimed || bOutAlreadyClaimed;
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

void UDominonlineDailySubsystem::Refresh()
{
	if (IsBusy()) return;
	if (!IsAvailable()) { Changed(TEXT("Sign in to collect the daily bonus.")); return; }
	const TWeakObjectPtr<UDominonlineDailySubsystem> Weak(this);
	Request = Account->SendDailyRequest(EDominonlineAccountRequest::DailyStatus, TEXT("{}"), [Weak](const FDominonlineHttpResult& Response)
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
		Self->Changed();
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
	Request = Account->SendDailyRequest(Kind, Body, [Weak, SuccessMessage](const FDominonlineHttpResult& Response)
	{
		if (!Weak.IsValid()) return;
		UDominonlineDailySubsystem* Self = Weak.Get();
		Self->Request.Reset();
		int64 Coins = 0; bool bReplay = false; FString Error;
		if (!Response.bConnected || Response.Status < 200 || Response.Status >= 300
			|| !DominonlineDailyProtocol::ParseClaim(Response.Json, Coins, bReplay, Error))
		{
			Self->Changed(TEXT("The reward could not be collected. Try again."));
			return;
		}
		Self->Changed(bReplay ? TEXT("Already collected.") : SuccessMessage);
		// Receipts can be replays; the profile refetch is the authoritative balance.
		if (Self->Account) Self->Account->RefreshOwnProfileSilently();
		Self->Refresh();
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
