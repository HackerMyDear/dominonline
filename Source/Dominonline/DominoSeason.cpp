#include "DominoSeason.h"

#include "Dom/JsonObject.h"
#include "DominoSeasonWidget.h"
#include "DominoTableProps.h"
#include "DominoText.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "DominonlineInventoryTypes.h"
#include "Engine/GameInstance.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool SeasonObject(const FString& Json, TSharedPtr<FJsonObject>& Out)
	{
		return Json.Len() <= 262144 && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Out) && Out.IsValid();
	}

	bool SeasonKey(const FString& Value, int32 Max = 64)
	{
		if (Value.IsEmpty() || Value.Len() > Max || Value[0] < 'a' || Value[0] > 'z') return false;
		for (TCHAR C : Value) if ((C < 'a' || C > 'z') && (C < '0' || C > '9') && C != '_') return false;
		return true;
	}

	bool SeasonText(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, FString& Out, int32 Max, bool bRequired = true)
	{
		Out.Empty();
		if (!Obj->TryGetStringField(Field, Out)) return !bRequired && (!Obj->HasField(Field) || Obj->HasTypedField<EJson::Null>(Field));
		if (Out.Len() > Max || (bRequired && Out.IsEmpty())) return false;
		for (TCHAR C : Out) if (C < 32 || C == 127) return false;
		return true;
	}

	bool SeasonInt(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, int64& Out, int64 Min, int64 Max)
	{
		double Value = 0;
		if (!Obj->TryGetNumberField(Field, Value) || !FMath::IsFinite(Value) || Value != FMath::FloorToDouble(Value)) return false;
		if (Value < (double)Min || Value > (double)Max) return false;
		Out = (int64)Value;
		return true;
	}

	bool SeasonInt32(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, int32& Out, int32 Min, int32 Max)
	{
		int64 Value = 0;
		if (!SeasonInt(Obj, Field, Value, Min, Max)) return false;
		Out = (int32)Value;
		return true;
	}

	bool SeasonTime(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, FDateTime& Out)
	{
		FString Text;
		return SeasonText(Obj, Field, Text, 64) && FDateTime::ParseIso8601(*Text, Out);
	}

	bool SeasonColor(const FString& Value, FLinearColor& Out)
	{
		if (Value.Len() != 7 || Value[0] != '#') return false;
		for (int32 I = 1; I < 7; ++I) if (!FChar::IsHexDigit(Value[I])) return false;
		Out = FLinearColor::FromSRGBColor(FColor::FromHex(Value));
		return true;
	}

	void ParseTheme(const TSharedPtr<FJsonObject>& Theme, FDominoSeasonStatus& Out)
	{
		if (!Theme.IsValid()) return;
		const TSharedPtr<FJsonObject>* Palette = nullptr;
		FString Hex;
		if (Theme->TryGetObjectField(TEXT("palette"), Palette) && Palette && Palette->IsValid())
		{
			if ((*Palette)->TryGetStringField(TEXT("primary"), Hex)) SeasonColor(Hex, Out.Primary);
			if ((*Palette)->TryGetStringField(TEXT("accent"), Hex)) SeasonColor(Hex, Out.Accent);
		}
		FString Music;
		if (Theme->TryGetStringField(TEXT("music"), Music) && SeasonKey(Music, 48)) Out.MusicCue = Music;
		FString Flourish;
		if (Theme->TryGetStringField(TEXT("win_flourish"), Flourish) && SeasonKey(Flourish, 32)) Out.WinFlourishKey = Flourish;
		FString Community;
		if (SeasonText(Theme, TEXT("community_title"), Community, 80, false) && !Community.IsEmpty()) Out.CommunityTitle = Community;
		Out.bHasCountdown = SeasonTime(Theme, TEXT("countdown_at"), Out.CountdownAt);
		const TArray<TSharedPtr<FJsonValue>>* Decor = nullptr;
		if (Theme->TryGetArrayField(TEXT("cafe_decor"), Decor) && Decor->Num() <= 16)
		{
			for (const TSharedPtr<FJsonValue>& Value : *Decor)
			{
				const TSharedPtr<FJsonObject>* Row = nullptr;
				FDominoSeasonCafeDecor Item;
				if (!Value->TryGetObject(Row) || !Row || !Row->IsValid() || !SeasonText(*Row, TEXT("key"), Item.Key, 32)
					|| !SeasonKey(Item.Key, 32) || !SeasonInt32(*Row, TEXT("stage"), Item.Stage, 0, 20)) continue;
				Out.CafeDecor.Add(Item);
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* Chapters = nullptr;
		if (!Theme->TryGetArrayField(TEXT("chapters"), Chapters) || Chapters->Num() > 16) return;
		for (const TSharedPtr<FJsonValue>& Value : *Chapters)
		{
			const TSharedPtr<FJsonObject>* Row = nullptr;
			FDominoSeasonChapter Chapter;
			if (!Value->TryGetObject(Row) || !Row || !Row->IsValid() || !SeasonText(*Row, TEXT("key"), Chapter.Key, 32) || !SeasonKey(Chapter.Key, 32)
				|| !SeasonText(*Row, TEXT("title"), Chapter.Title, 80) || !SeasonTime(*Row, TEXT("starts_at"), Chapter.StartsAt)) continue;
			Out.Chapters.Add(Chapter);
		}
		Out.Chapters.Sort([](const FDominoSeasonChapter& A, const FDominoSeasonChapter& B) { return A.StartsAt < B.StartsAt; });
	}

	bool ParseStatusObject(const TSharedPtr<FJsonObject>& Obj, FDominoSeasonStatus& Out)
	{
		FDominoSeasonStatus Parsed;
		if (!SeasonTime(Obj, TEXT("server_time"), Parsed.ServerTime)) return false;
		Parsed.ReceivedAtUtc = FDateTime::UtcNow();
		const TSharedPtr<FJsonObject>* Season = nullptr;
		if (!Obj->TryGetObjectField(TEXT("season"), Season) || !Season || !Season->IsValid())
		{
			if (Obj->HasField(TEXT("season")) && !Obj->HasTypedField<EJson::Null>(TEXT("season"))) return false;
			const TSharedPtr<FJsonObject>* Next = nullptr;
			if (Obj->TryGetObjectField(TEXT("next"), Next) && Next && Next->IsValid())
			{
				if (!SeasonText(*Next, TEXT("season_key"), Parsed.NextSeasonKey, 48) || !SeasonKey(Parsed.NextSeasonKey, 48)
					|| !SeasonText(*Next, TEXT("title"), Parsed.NextTitle, 80) || !SeasonTime(*Next, TEXT("starts_at"), Parsed.NextStartsAt)) return false;
				Parsed.bHasNext = true;
			}
			Out = MoveTemp(Parsed);
			return true;
		}
		const TSharedPtr<FJsonObject>& S = *Season;
		int64 Price = 0;
		if (!SeasonText(S, TEXT("season_key"), Parsed.SeasonKey, 48) || !SeasonKey(Parsed.SeasonKey, 48)
			|| !SeasonText(S, TEXT("title"), Parsed.Title, 80) || !SeasonText(S, TEXT("subtitle"), Parsed.Subtitle, 200, false)
			|| !SeasonTime(S, TEXT("starts_at"), Parsed.StartsAt) || !SeasonTime(S, TEXT("ends_at"), Parsed.EndsAt)
			|| !SeasonTime(S, TEXT("claim_until"), Parsed.ClaimUntil) || Parsed.StartsAt >= Parsed.EndsAt || Parsed.EndsAt > Parsed.ClaimUntil
			|| !S->TryGetBoolField(TEXT("earning"), Parsed.bEarning) || !S->TryGetBoolField(TEXT("bonus_today"), Parsed.bBonusToday)
			|| !SeasonInt32(S, TEXT("tier_xp"), Parsed.TierXp, 10, 10000) || !SeasonInt32(S, TEXT("max_tier"), Parsed.MaxTier, 1, 100)
			|| !SeasonInt32(S, TEXT("bonus_multiplier"), Parsed.BonusMultiplier, 1, 5)
			|| !SeasonText(S, TEXT("premium_item_key"), Parsed.PremiumItemKey, 64, false)
			|| (!Parsed.PremiumItemKey.IsEmpty() && !SeasonKey(Parsed.PremiumItemKey))) return false;
		if (!S->HasTypedField<EJson::Null>(TEXT("bonus_weekday")) && S->HasField(TEXT("bonus_weekday"))
			&& !SeasonInt32(S, TEXT("bonus_weekday"), Parsed.BonusWeekday, 1, 7)) return false;
		Parsed.bHasPremiumPrice = SeasonInt(S, TEXT("premium_price"), Price, 0, MAX_int64 / 2);
		Parsed.PremiumPrice = Parsed.bHasPremiumPrice ? Price : 0;
		const TSharedPtr<FJsonObject>* Theme = nullptr;
		if (S->TryGetObjectField(TEXT("theme"), Theme) && Theme) ParseTheme(*Theme, Parsed);

		const TSharedPtr<FJsonObject>* Me = nullptr;
		if (!Obj->TryGetObjectField(TEXT("me"), Me) || !Me || !Me->IsValid()) return false;
		const TSharedPtr<FJsonObject>& M = *Me;
		if (!M->TryGetBoolField(TEXT("guest"), Parsed.bGuest) || !M->TryGetBoolField(TEXT("premium"), Parsed.bPremium)
			|| !M->TryGetBoolField(TEXT("played"), Parsed.bPlayed)
			|| !SeasonInt32(M, TEXT("xp"), Parsed.Xp, 0, 1000000) || !SeasonInt32(M, TEXT("tier"), Parsed.Tier, 0, Parsed.MaxTier)
			|| !SeasonInt32(M, TEXT("matches"), Parsed.Matches, 0, MAX_int32) || !SeasonInt32(M, TEXT("wins"), Parsed.Wins, 0, MAX_int32)
			|| Parsed.Wins > Parsed.Matches
			|| !SeasonInt32(M, TEXT("today_match_xp"), Parsed.TodayMatchXp, 0, 1000000)
			|| !SeasonInt32(M, TEXT("daily_match_xp_cap"), Parsed.DailyMatchXpCap, 0, 1000000)) return false;

		const TArray<TSharedPtr<FJsonValue>>* Tiers = nullptr;
		if (!Obj->TryGetArrayField(TEXT("tiers"), Tiers) || Tiers->Num() > 400) return false;
		TSet<FString> Seen;
		for (const TSharedPtr<FJsonValue>& Value : *Tiers)
		{
			const TSharedPtr<FJsonObject>* Row = nullptr;
			FDominoSeasonReward R;
			FString Track;
			if (!Value->TryGetObject(Row) || !Row || !Row->IsValid() || !SeasonText(*Row, TEXT("track"), Track, 16)
				|| (Track != TEXT("free") && Track != TEXT("premium")) || !SeasonInt32(*Row, TEXT("tier"), R.Tier, 1, Parsed.MaxTier)
				|| !SeasonText(*Row, TEXT("item_key"), R.ItemKey, 64) || !SeasonKey(R.ItemKey)
				|| !SeasonText(*Row, TEXT("display_name"), R.DisplayName, 100) || !SeasonText(*Row, TEXT("category"), R.Category, 48)
				|| !SeasonText(*Row, TEXT("rarity"), R.Rarity, 48) || !(*Row)->TryGetBoolField(TEXT("reached"), R.bReached)
				|| !(*Row)->TryGetBoolField(TEXT("claimed"), R.bClaimed) || (R.bClaimed && !R.bReached)) return false;
			R.bPremium = Track == TEXT("premium");
			const FString Id = Track + TEXT(":") + FString::FromInt(R.Tier);
			if (Seen.Contains(Id)) return false;
			Seen.Add(Id);
			Parsed.Rewards.Add(R);
		}
		Parsed.Rewards.Sort([](const FDominoSeasonReward& A, const FDominoSeasonReward& B) { return A.Tier != B.Tier ? A.Tier < B.Tier : !A.bPremium && B.bPremium; });

		const TSharedPtr<FJsonObject>* Community = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* Stages = nullptr;
		if (!Obj->TryGetObjectField(TEXT("community"), Community) || !Community || !Community->IsValid()
			|| !SeasonInt(*Community, TEXT("progress"), Parsed.CommunityProgress, 0, MAX_int64 / 2)
			|| !(*Community)->TryGetArrayField(TEXT("stages"), Stages) || Stages->Num() > 20) return false;
		for (const TSharedPtr<FJsonValue>& Value : *Stages)
		{
			const TSharedPtr<FJsonObject>* Row = nullptr;
			FDominoSeasonStage G;
			if (!Value->TryGetObject(Row) || !Row || !Row->IsValid() || !SeasonInt32(*Row, TEXT("stage"), G.Stage, 1, 20)
				|| !SeasonInt(*Row, TEXT("target"), G.Target, 1, MAX_int64 / 2) || !SeasonText(*Row, TEXT("title"), G.Title, 120)
				|| !SeasonText(*Row, TEXT("item_key"), G.ItemKey, 64) || !SeasonKey(G.ItemKey)
				|| !SeasonText(*Row, TEXT("display_name"), G.DisplayName, 100) || !(*Row)->TryGetBoolField(TEXT("reached"), G.bReached)
				|| !(*Row)->TryGetBoolField(TEXT("claimed"), G.bClaimed) || (G.bClaimed && !G.bReached)) return false;
			Parsed.Stages.Add(G);
		}
		Parsed.Stages.Sort([](const FDominoSeasonStage& A, const FDominoSeasonStage& B) { return A.Stage < B.Stage; });
		Parsed.bHasSeason = true;
		Out = MoveTemp(Parsed);
		return true;
	}
}

bool DominoSeasonProtocol::ParseStatus(const FString& Json, FDominoSeasonStatus& Out)
{
	Out = {};
	TSharedPtr<FJsonObject> Obj;
	return SeasonObject(Json, Obj) && ParseStatusObject(Obj, Out);
}

bool DominoSeasonProtocol::ParseClaim(const FString& Json, TArray<FString>& OutGranted, FDominoSeasonStatus& OutStatus, FString& OutError)
{
	OutGranted.Reset();
	OutError.Empty();
	TSharedPtr<FJsonObject> Obj;
	if (!SeasonObject(Json, Obj)) return false;
	FString Error;
	if (Obj->TryGetStringField(TEXT("error"), Error))
	{
		if (!SeasonKey(Error, 48)) return false;
		OutError = Error;
		return true;
	}
	const TArray<TSharedPtr<FJsonValue>>* Granted = nullptr;
	const TSharedPtr<FJsonObject>* Status = nullptr;
	if (!Obj->TryGetArrayField(TEXT("granted"), Granted) || Granted->Num() > 200
		|| !Obj->TryGetObjectField(TEXT("status"), Status) || !Status || !Status->IsValid()) return false;
	TArray<FString> Keys;
	for (const TSharedPtr<FJsonValue>& Value : *Granted)
	{
		const TSharedPtr<FJsonObject>* Row = nullptr;
		FString Key;
		if (!Value->TryGetObject(Row) || !Row || !Row->IsValid() || !SeasonText(*Row, TEXT("item_key"), Key, 64) || !SeasonKey(Key)) return false;
		Keys.Add(Key);
	}
	FDominoSeasonStatus Parsed;
	if (!ParseStatusObject(*Status, Parsed)) return false;
	OutGranted = MoveTemp(Keys);
	OutStatus = MoveTemp(Parsed);
	return true;
}

FString DominoSeasonProtocol::ErrorText(const FString& Code)
{
	if (Code == TEXT("season_auth_required")) return TEXT("Sign in to collect season rewards.");
	if (Code == TEXT("season_closed")) return TEXT("The season has ended.");
	return TEXT("The season could not be loaded. Try again.");
}

float DominoSeason::TierFraction(const FDominoSeasonStatus& Status)
{
	if (!Status.bHasSeason || Status.TierXp <= 0) return 0.f;
	if (Status.Tier >= Status.MaxTier) return 1.f;
	return FMath::Clamp((float)(Status.Xp - Status.Tier * Status.TierXp) / (float)Status.TierXp, 0.f, 1.f);
}

int32 DominoSeason::XpToNextTier(const FDominoSeasonStatus& Status)
{
	if (!Status.bHasSeason || Status.Tier >= Status.MaxTier) return 0;
	return FMath::Max(0, (Status.Tier + 1) * Status.TierXp - Status.Xp);
}

int32 DominoSeason::ClaimableCount(const FDominoSeasonStatus& Status)
{
	if (!Status.bHasSeason || Status.bGuest) return 0;
	int32 Count = 0;
	for (const FDominoSeasonReward& R : Status.Rewards)
		if (R.bReached && !R.bClaimed && (!R.bPremium || Status.bPremium)) ++Count;
	if (Status.bPlayed)
		for (const FDominoSeasonStage& G : Status.Stages) if (G.bReached && !G.bClaimed) ++Count;
	return Count;
}

const FDominoSeasonChapter* DominoSeason::CurrentChapter(const FDominoSeasonStatus& Status, const FDateTime& Now)
{
	const FDominoSeasonChapter* Found = nullptr;
	for (const FDominoSeasonChapter& Chapter : Status.Chapters) if (Chapter.StartsAt <= Now) Found = &Chapter;
	return Found;
}

int32 DominoSeason::DaysLeft(const FDominoSeasonStatus& Status, const FDateTime& Now)
{
	if (!Status.bHasSeason || Now >= Status.EndsAt) return -1;
	return (int32)FMath::FloorToDouble((Status.EndsAt - Now).GetTotalDays());
}

int32 DominoSeason::CafeDecorLevel(const FDominoSeasonStatus& Status)
{
	int32 Level = 0;
	for (const FDominoSeasonStage& G : Status.Stages) if (G.bReached) ++Level;
	return Level;
}

float DominoSeason::CommunityFraction(const FDominoSeasonStatus& Status)
{
	int64 From = 0;
	for (const FDominoSeasonStage& G : Status.Stages)
	{
		if (Status.CommunityProgress < G.Target)
			return FMath::Clamp((float)(Status.CommunityProgress - From) / (float)FMath::Max<int64>(1, G.Target - From), 0.f, 1.f);
		From = G.Target;
	}
	return Status.Stages.IsEmpty() ? 0.f : 1.f;
}

const FDominoSeasonReward* DominoSeason::NextReward(const FDominoSeasonStatus& Status, bool bPremium)
{
	for (const FDominoSeasonReward& R : Status.Rewards) if (R.bPremium == bPremium && !R.bReached) return &R;
	return nullptr;
}

FDateTime DominoSeason::ServerNow(const FDominoSeasonStatus& Status)
{
	const FDateTime Utc = FDateTime::UtcNow();
	if (Status.ServerTime.GetTicks() <= 0) return Utc;
	if (Status.ReceivedAtUtc.GetTicks() <= 0 || Utc < Status.ReceivedAtUtc) return Status.ServerTime;
	return Status.ServerTime + (Utc - Status.ReceivedAtUtc);
}

int64 DominoSeason::CountdownSecondsLeft(const FDominoSeasonStatus& Status, const FDateTime& Now, int64 WindowSeconds)
{
	if (!Status.bHasSeason || !Status.bHasCountdown || Now >= Status.CountdownAt) return -1;
	const int64 Seconds = (int64)FMath::CeilToDouble((Status.CountdownAt - Now).GetTotalSeconds());
	return Seconds <= WindowSeconds ? Seconds : -1;
}

FString DominoSeason::CountdownClock(int64 Seconds)
{
	Seconds = FMath::Max<int64>(0, Seconds);
	return FString::Printf(TEXT("%02lld:%02lld:%02lld"), Seconds / 3600, (Seconds / 60) % 60, Seconds % 60);
}

FText DominoSeason::CountdownBanner(const FDominoSeasonStatus& Status, const FDateTime& Now)
{
	const int64 Left = CountdownSecondsLeft(Status, Now);
	if (Left > 0) return FText::AsCultureInvariant(DominoText::Format(TEXT("New Year in %s"), *CountdownClock(Left)));
	if (Status.bHasSeason && Status.bHasCountdown && Now >= Status.CountdownAt && Now < Status.CountdownAt + FTimespan::FromHours(1.0))
		return DominoText::Text(TEXT("Happy New Year!"));
	return FText::GetEmpty();
}

TArray<FString> DominoSeason::ActiveCafeDecor(const FDominoSeasonStatus& Status)
{
	TArray<FString> Keys;
	// Decor comes down when the season stops earning (Yeni il: 10 Jan), not at the end of the claim week.
	if (!Status.bHasSeason || !Status.bEarning) return Keys;
	const int32 Level = CafeDecorLevel(Status);
	for (const FDominoSeasonCafeDecor& Decor : Status.CafeDecor) if (Decor.Stage <= Level) Keys.AddUnique(Decor.Key);
	return Keys;
}

FString DominoSeason::WinFlourish(const FDominoSeasonStatus& Status)
{
	return Status.bHasSeason && Status.bEarning ? Status.WinFlourishKey : FString();
}

FString DominoSeason::BonusDayText(const FDominoSeasonStatus& Status)
{
	if (!Status.bHasSeason || !Status.bBonusToday) return FString();
	const TCHAR* Key = Status.BonusWeekday == 2 ? TEXT("Tuesday bonus: x%d XP")
		: Status.BonusWeekday == 7 ? TEXT("Sunday bonus: x%d XP") : TEXT("Bonus day: x%d XP");
	return DominoText::Format(Key, Status.BonusMultiplier);
}

FText DominoSeason::CommunityTitle(const FDominoSeasonStatus& Status)
{
	return Status.bHasSeason && !Status.CommunityTitle.IsEmpty() ? FText::AsCultureInvariant(Status.CommunityTitle)
		: DominoText::Text(TEXT("Let's restore the cafe together"));
}

namespace
{
	TSharedPtr<FJsonObject> ItemMetadata(const FDominonlineCosmeticItem& Item)
	{
		TSharedPtr<FJsonObject> Obj;
		if (Item.Metadata.IsEmpty() || Item.Metadata.Len() > 16384 || !SeasonObject(Item.Metadata, Obj)) return nullptr;
		return Obj;
	}
}

bool DominoSeason::IsSeasonItem(const FDominonlineCosmeticItem& Item)
{
	const TSharedPtr<FJsonObject> Meta = ItemMetadata(Item);
	FString Season;
	return Meta.IsValid() && Meta->TryGetStringField(TEXT("season"), Season) && SeasonKey(Season, 48);
}

bool DominoSeason::TintFor(const FDominonlineCosmeticItem& Item, FLinearColor& OutTint)
{
	const TSharedPtr<FJsonObject> Meta = ItemMetadata(Item);
	FString Hex;
	return Meta.IsValid() && Meta->TryGetStringField(TEXT("tint"), Hex) && SeasonColor(Hex, OutTint);
}

bool DominoSeason::BaseTablePropKey(const FDominonlineCosmeticItem& Item, FString& OutBaseKey)
{
	const TSharedPtr<FJsonObject> Meta = ItemMetadata(Item);
	FString Base;
	EDominoTablePropSlot Slot;
	if (!Meta.IsValid() || !Meta->TryGetStringField(TEXT("base_mesh"), Base) || !SeasonKey(Base) || !DominoTableProps::SlotForKey(Base, Slot)) return false;
	// A drink must stay a drink and a snack a snack.
	const bool bMatches = (Slot == EDominoTablePropSlot::Drink && Item.Category == TEXT("drink"))
		|| (Slot == EDominoTablePropSlot::Snack && Item.Category == TEXT("snack"));
	if (bMatches) OutBaseKey = Base;
	return bMatches;
}

FString DominoSeason::TileBackPattern(const FDominonlineCosmeticItem& Item)
{
	const TSharedPtr<FJsonObject> Meta = ItemMetadata(Item);
	FString Pattern;
	if (Item.Category != TEXT("tile_back") || !Meta.IsValid() || !Meta->TryGetStringField(TEXT("pattern"), Pattern) || !SeasonKey(Pattern, 24)) return FString();
	return Pattern;
}

// ---------------------------------------------------------------- subsystem

void UDominoSeasonSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UDominonlineAccountSubsystem>();
	Super::Initialize(Collection);
	UDominonlineAccountSubsystem* InAccount = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDominonlineAccountSubsystem>() : nullptr;
#if DOMINO_SEASON_ACCOUNT_KINDS
	if (InAccount)
	{
		TWeakObjectPtr<UDominonlineAccountSubsystem> WeakAccount(InAccount);
		SetSender([WeakAccount](bool bClaim, FDominonlineHttpCompletion Completion) -> TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>
		{
			if (!WeakAccount.IsValid()) { Completion({false, 0, FString()}); return nullptr; }
			return WeakAccount->SendDailyRequest(bClaim ? EDominonlineAccountRequest::SeasonClaim : EDominonlineAccountRequest::SeasonStatus,
				TEXT("{}"), MoveTemp(Completion));
		});
	}
#endif
	Bind(InAccount);
}

void UDominoSeasonSubsystem::Deinitialize()
{
	Cancel();
	HideSeason();
	Unbind();
	OnSeasonChanged.Clear();
	Super::Deinitialize();
}

void UDominoSeasonSubsystem::Bind(UDominonlineAccountSubsystem* InAccount)
{
	Account = InAccount;
	if (!Account) return;
	Account->OnAuthStateChanged.AddUniqueDynamic(this, &UDominoSeasonSubsystem::HandleAccountState);
	Account->OnProfileRefreshed.AddUniqueDynamic(this, &UDominoSeasonSubsystem::HandleProfileRefreshed);
	if (Account->IsReady()) Refresh();
}

void UDominoSeasonSubsystem::Unbind()
{
	if (Account)
	{
		Account->OnAuthStateChanged.RemoveDynamic(this, &UDominoSeasonSubsystem::HandleAccountState);
		Account->OnProfileRefreshed.RemoveDynamic(this, &UDominoSeasonSubsystem::HandleProfileRefreshed);
	}
	Account = nullptr;
}

void UDominoSeasonSubsystem::SetSender(FSender InSender)
{
	Cancel();
	Sender = MoveTemp(InSender);
	if (State == EDominoSeasonState::Unwired) SetState(EDominoSeasonState::Idle);
}

void UDominoSeasonSubsystem::Cancel()
{
	++Generation;
	if (Request.IsValid())
	{
		Request->OnProcessRequestComplete().Unbind();
		Request->CancelRequest();
		Request.Reset();
	}
	if (IsBusy()) State = EDominoSeasonState::Idle;
}

void UDominoSeasonSubsystem::SetState(EDominoSeasonState Value, const FString& Text)
{
	State = Value;
	Message = Text;
	OnSeasonChanged.Broadcast();
}

bool UDominoSeasonSubsystem::CanClaim() const
{
	return Sender && !IsBusy() && Account && Account->IsReady() && Status.bHasSeason
		&& DominoSeason::ClaimableCount(Status) > 0;
}

void UDominoSeasonSubsystem::Refresh()
{
	if (!Account || !Account->IsReady() || IsBusy()) return;
	Send(false);
}

void UDominoSeasonSubsystem::Claim()
{
	if (!CanClaim()) return;
	Send(true);
}

void UDominoSeasonSubsystem::Send(bool bClaim)
{
	if (!Sender)
	{
		SetState(EDominoSeasonState::Unwired, TEXT("The season opens soon."));
		return;
	}
	Cancel();
	const uint64 Stamp = Generation;
	const TWeakObjectPtr<UDominoSeasonSubsystem> Weak(this);
	SetState(bClaim ? EDominoSeasonState::Claiming : EDominoSeasonState::Loading);
	Request = Sender(bClaim, [Weak, Stamp, bClaim](const FDominonlineHttpResult& Response)
	{
		if (!Weak.IsValid() || Weak->Generation != Stamp) return;
		UDominoSeasonSubsystem* Self = Weak.Get();
		Self->Request.Reset();
		if (!Response.bConnected || Response.Status < 200 || Response.Status >= 300)
		{
			Self->SetState(EDominoSeasonState::Error, DominoSeasonProtocol::ErrorText(FString()));
			return;
		}
		if (!bClaim)
		{
			FDominoSeasonStatus Parsed;
			if (!DominoSeasonProtocol::ParseStatus(Response.Json, Parsed))
			{
				Self->SetState(EDominoSeasonState::Error, DominoSeasonProtocol::ErrorText(FString()));
				return;
			}
			Self->Status = MoveTemp(Parsed);
			Self->SetState(EDominoSeasonState::Ready);
			return;
		}
		TArray<FString> Granted;
		FDominoSeasonStatus Parsed;
		FString Error;
		if (!DominoSeasonProtocol::ParseClaim(Response.Json, Granted, Parsed, Error))
		{
			Self->SetState(EDominoSeasonState::Error, DominoSeasonProtocol::ErrorText(FString()));
			return;
		}
		if (!Error.IsEmpty())
		{
			Self->SetState(EDominoSeasonState::Error, DominoSeasonProtocol::ErrorText(Error));
			return;
		}
		Self->Status = MoveTemp(Parsed);
		Self->LastGranted = MoveTemp(Granted);
		Self->SetState(EDominoSeasonState::Ready, Self->LastGranted.IsEmpty() ? FString() : FString(TEXT("Rewards added to your items.")));
		// New cosmetics live in the inventory; fetch it again instead of guessing locally.
		if (UGameInstance* GI = Self->GetGameInstance())
			if (UDominonlineInventorySubsystem* Inventory = GI->GetSubsystem<UDominonlineInventorySubsystem>()) Inventory->RefreshInventory();
	});
}

void UDominoSeasonSubsystem::HandleAccountState(EDominonlineAuthState AuthState)
{
	if (!Account || !Account->HasSession() || AuthState == EDominonlineAuthState::Unauthenticated)
	{
		Cancel();
		Status = {};
		LastGranted.Reset();
		HideSeason();
		SetState(EDominoSeasonState::Idle);
	}
	else if (Account->IsReady()) Refresh();
}

void UDominoSeasonSubsystem::HandleProfileRefreshed()
{
	Refresh();
}

void UDominoSeasonSubsystem::ShowSeason()
{
	if (!GetGameInstance()) return;
	if (!Presentation) Presentation = CreateWidget<UDominoSeasonWidget>(GetGameInstance(), UDominoSeasonWidget::StaticClass());
	if (Presentation && !Presentation->IsInViewport()) Presentation->AddToViewport(160);
	if (State == EDominoSeasonState::Idle || State == EDominoSeasonState::Error) Refresh();
}

void UDominoSeasonSubsystem::HideSeason()
{
	if (Presentation) Presentation->RemoveFromParent();
	Presentation = nullptr;
}

#if WITH_DEV_AUTOMATION_TESTS
void UDominoSeasonSubsystem::InstallAccountForTest(UDominonlineAccountSubsystem* InAccount)
{
	Cancel();
	HideSeason();
	Unbind();
	Status = {};
	LastGranted.Reset();
	State = EDominoSeasonState::Idle;
	Bind(InAccount);
}
#endif
