#include "DominoSeason.h"
#include "DominoSeasonalEvents.h"
#include "DominoSeasonWidget.h"
#include "DominoText.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventoryTypes.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace DominoSeasonTestInternal
{
	// Same shape as dominonline_private.season_status_for() in 20261202300000_novruz_season.sql.
	FString Status(int32 Xp = 250, bool bPremium = false, bool bPlayed = true, bool bFreeOneClaimed = false, int64 Community = 6000)
	{
		const int32 Tier = FMath::Min(Xp / 120, 30);
		auto Reward = [&](const TCHAR* Track, int32 T, const TCHAR* Key, const TCHAR* Name, bool bClaimed)
		{
			return FString::Printf(TEXT("{\"track\":\"%s\",\"tier\":%d,\"item_key\":\"%s\",\"display_name\":\"%s\",\"category\":\"badge\",\"rarity\":\"rare\",\"reached\":%s,\"claimed\":%s}"),
				Track, T, Key, Name, T <= Tier ? TEXT("true") : TEXT("false"), bClaimed ? TEXT("true") : TEXT("false"));
		};
		const FString Tiers = Reward(TEXT("free"), 1, TEXT("badge_novruz_2027"), TEXT("Novruz 2027"), bFreeOneClaimed) + TEXT(",")
			+ Reward(TEXT("premium"), 1, TEXT("decor_novruz_xoncha"), TEXT("Bayram xonçası"), false) + TEXT(",")
			+ Reward(TEXT("free"), 3, TEXT("name_novruz_semeni"), TEXT("Səməni yaşılı"), false) + TEXT(",")
			+ Reward(TEXT("premium"), 30, TEXT("tile_back_novruz_qizil"), TEXT("Qızıl Novruz daşları"), false);
		const FString Stages = FString::Printf(
			TEXT("{\"stage\":1,\"target\":5000,\"title\":\"Qapıya səməni qoyuldu\",\"item_key\":\"badge_novruz_birlik\",\"display_name\":\"Birlik səmənisi\",\"reached\":%s,\"claimed\":false},")
			TEXT("{\"stage\":2,\"target\":15000,\"title\":\"Samovar yenidən qaynadı\",\"item_key\":\"decor_novruz_samovar\",\"display_name\":\"Birlik samovarı\",\"reached\":%s,\"claimed\":false}"),
			Community >= 5000 ? TEXT("true") : TEXT("false"), Community >= 15000 ? TEXT("true") : TEXT("false"));
		return FString::Printf(TEXT("{\"server_time\":\"2027-03-10T09:00:00+00:00\",")
			TEXT("\"season\":{\"season_key\":\"novruz_2027\",\"title\":\"Novruz\",\"subtitle\":\"Çərşənbələrdən bayrama\",")
			TEXT("\"starts_at\":\"2027-02-22T20:00:00+00:00\",\"ends_at\":\"2027-03-31T20:00:00+00:00\",\"claim_until\":\"2027-04-14T20:00:00+00:00\",")
			TEXT("\"earning\":true,\"tier_xp\":120,\"max_tier\":30,\"bonus_weekday\":2,\"bonus_multiplier\":2,\"bonus_today\":false,")
			TEXT("\"premium_item_key\":\"season_novruz_2027_pass\",\"premium_price\":2500,")
			TEXT("\"theme\":{\"palette\":{\"primary\":\"#7FB548\",\"accent\":\"#C8352B\"},\"music\":\"novruz_cafe\",\"chapters\":[")
			TEXT("{\"key\":\"od\",\"title\":\"Od çərşənbəsi\",\"starts_at\":\"2027-03-02T00:00:00+04:00\"},")
			TEXT("{\"key\":\"su\",\"title\":\"Su çərşənbəsi\",\"starts_at\":\"2027-02-23T00:00:00+04:00\"},")
			TEXT("{\"key\":\"yel\",\"title\":\"Yel çərşənbəsi\",\"starts_at\":\"2027-03-09T00:00:00+04:00\"},")
			TEXT("{\"key\":\"torpaq\",\"title\":\"Torpaq çərşənbəsi\",\"starts_at\":\"2027-03-16T00:00:00+04:00\"}]}},")
			TEXT("\"me\":{\"guest\":false,\"xp\":%d,\"tier\":%d,\"matches\":12,\"wins\":7,\"today_match_xp\":140,\"daily_match_xp_cap\":300,\"premium\":%s,\"played\":%s},")
			TEXT("\"tiers\":[%s],\"community\":{\"progress\":%lld,\"stages\":[%s]}}"),
			Xp, Tier, bPremium ? TEXT("true") : TEXT("false"), bPlayed ? TEXT("true") : TEXT("false"), *Tiers, (long long)Community, *Stages);
	}

	// Same shape as season_status_for() for new_year_2027 (20261202500000_new_year_season.sql).
	FString NewYearStatus(const TCHAR* ServerTime, int64 Community = 3000, bool bBonusToday = false, bool bEarning = true)
	{
		const FString Stages = FString::Printf(
			TEXT("{\"stage\":1,\"target\":2500,\"title\":\"Pəncərələrə qar naxışı düşdü\",\"item_key\":\"badge_new_year_birlik\",\"display_name\":\"Qar naxışı\",\"reached\":%s,\"claimed\":false},")
			TEXT("{\"stage\":2,\"target\":8000,\"title\":\"Çayxananın yolkası işıqlandı\",\"item_key\":\"name_new_year_birlik\",\"display_name\":\"Yolka işığı\",\"reached\":%s,\"claimed\":false}"),
			Community >= 2500 ? TEXT("true") : TEXT("false"), Community >= 8000 ? TEXT("true") : TEXT("false"));
		return FString::Printf(TEXT("{\"server_time\":\"%s\",")
			TEXT("\"season\":{\"season_key\":\"new_year_2027\",\"title\":\"Yeni il\",\"subtitle\":\"Qar yağır\",")
			TEXT("\"starts_at\":\"2026-12-14T20:00:00+00:00\",\"ends_at\":\"2027-01-10T20:00:00+00:00\",\"claim_until\":\"2027-01-24T20:00:00+00:00\",")
			TEXT("\"earning\":%s,\"tier_xp\":100,\"max_tier\":25,\"bonus_weekday\":7,\"bonus_multiplier\":2,\"bonus_today\":%s,")
			TEXT("\"premium_item_key\":\"season_new_year_2027_pass\",\"premium_price\":2000,")
			TEXT("\"theme\":{\"palette\":{\"primary\":\"#2F6FB3\",\"accent\":\"#C8352B\"},\"music\":\"new_year_cafe\",")
			TEXT("\"community_title\":\"Çayxananı birlikdə bəzəyək\",\"countdown_at\":\"2027-01-01T00:00:00+04:00\",\"win_flourish\":\"fireworks\",")
			TEXT("\"cafe_decor\":[{\"key\":\"snowfall\",\"stage\":0},{\"key\":\"frost_windows\",\"stage\":1},{\"key\":\"yolka\",\"stage\":2},")
			TEXT("{\"key\":\"Bad Key\",\"stage\":0},{\"key\":\"snow_globe\",\"stage\":4}],\"chapters\":[")
			TEXT("{\"key\":\"ilk_qar\",\"title\":\"İlk qar\",\"starts_at\":\"2026-12-15T00:00:00+04:00\"},")
			TEXT("{\"key\":\"hemreylik\",\"title\":\"Həmrəylik və bayram gecəsi\",\"starts_at\":\"2026-12-31T00:00:00+04:00\"},")
			TEXT("{\"key\":\"yeni_il\",\"title\":\"Yeni ilin ilk günləri\",\"starts_at\":\"2027-01-01T00:00:00+04:00\"}]}},")
			TEXT("\"me\":{\"guest\":false,\"xp\":350,\"tier\":3,\"matches\":9,\"wins\":5,\"today_match_xp\":70,\"daily_match_xp_cap\":%d,\"premium\":false,\"played\":true},")
			TEXT("\"tiers\":[{\"track\":\"free\",\"tier\":1,\"item_key\":\"badge_new_year_2027\",\"display_name\":\"Yeni il 2027\",\"category\":\"badge\",\"rarity\":\"common\",\"reached\":true,\"claimed\":false}],")
			TEXT("\"community\":{\"progress\":%lld,\"stages\":[%s]}}"),
			ServerTime, bEarning ? TEXT("true") : TEXT("false"), bBonusToday ? TEXT("true") : TEXT("false"), bBonusToday ? 600 : 300,
			(long long)Community, *Stages);
	}

	FDominonlineCosmeticItem Item(const TCHAR* Key, const TCHAR* Category, const TCHAR* Metadata)
	{
		FDominonlineCosmeticItem I;
		I.ItemKey = Key;
		I.Category = Category;
		I.Metadata = Metadata;
		return I;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSeasonProtocolTest, "Dominonline.Season.Protocol",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSeasonProtocolTest::RunTest(const FString&)
{
	using namespace DominoSeasonTestInternal;
	FDominoSeasonStatus S;
	TestTrue(TEXT("Status parses"), DominoSeasonProtocol::ParseStatus(Status(), S));
	TestTrue(TEXT("Season present"), S.bHasSeason && S.SeasonKey == TEXT("novruz_2027") && S.bEarning);
	TestEqual(TEXT("Tier from XP"), S.Tier, 2);
	TestEqual(TEXT("Rewards sorted by tier, free first"), S.Rewards.Num(), 4);
	TestTrue(TEXT("Free before premium on tier 1"), S.Rewards.Num() == 4 && !S.Rewards[0].bPremium && S.Rewards[1].bPremium);
	TestEqual(TEXT("Chapters sorted by start"), S.Chapters.Num(), 4);
	TestTrue(TEXT("First chapter is Su"), S.Chapters.Num() > 0 && S.Chapters[0].Key == TEXT("su"));
	TestEqual(TEXT("Music cue"), S.MusicCue, FString(TEXT("novruz_cafe")));
	TestTrue(TEXT("Premium price"), S.bHasPremiumPrice && S.PremiumPrice == 2500);
	TestEqual(TEXT("Bonus weekday"), S.BonusWeekday, 2);
	TestEqual(TEXT("Community stages"), S.Stages.Num(), 2);

	const FString Good = Status();
	TestFalse(TEXT("Claimed but unreached reward rejected"), DominoSeasonProtocol::ParseStatus(
		Good.Replace(TEXT("\"tier\":30,\"item_key\":\"tile_back_novruz_qizil\",\"display_name\":\"Qızıl Novruz daşları\",\"category\":\"badge\",\"rarity\":\"rare\",\"reached\":false,\"claimed\":false"),
			TEXT("\"tier\":30,\"item_key\":\"tile_back_novruz_qizil\",\"display_name\":\"Qızıl Novruz daşları\",\"category\":\"badge\",\"rarity\":\"rare\",\"reached\":false,\"claimed\":true")), S));
	TestFalse(TEXT("Wins above matches rejected"), DominoSeasonProtocol::ParseStatus(Good.Replace(TEXT("\"wins\":7"), TEXT("\"wins\":13")), S));
	TestFalse(TEXT("Bad item key rejected"), DominoSeasonProtocol::ParseStatus(Good.Replace(TEXT("badge_novruz_2027"), TEXT("Badge-Novruz")), S));
	TestFalse(TEXT("Fractional XP rejected"), DominoSeasonProtocol::ParseStatus(Good.Replace(TEXT("\"xp\":250"), TEXT("\"xp\":250.5")), S));
	TestFalse(TEXT("Tier above max rejected"), DominoSeasonProtocol::ParseStatus(Good.Replace(TEXT("\"tier\":2,\"matches\""), TEXT("\"tier\":31,\"matches\"")), S));
	TestFalse(TEXT("Not JSON rejected"), DominoSeasonProtocol::ParseStatus(TEXT("<html>"), S));

	TestTrue(TEXT("Off-season status parses"), DominoSeasonProtocol::ParseStatus(
		TEXT("{\"server_time\":\"2026-12-01T10:00:00+00:00\",\"season\":null,\"next\":{\"season_key\":\"novruz_2027\",\"title\":\"Novruz\",\"starts_at\":\"2027-02-22T20:00:00+00:00\"}}"), S));
	TestTrue(TEXT("Off-season announces next"), !S.bHasSeason && S.bHasNext && S.NextSeasonKey == TEXT("novruz_2027"));
	TestTrue(TEXT("No season and no next"), DominoSeasonProtocol::ParseStatus(TEXT("{\"server_time\":\"2026-12-01T10:00:00+00:00\",\"season\":null,\"next\":null}"), S) && !S.bHasSeason && !S.bHasNext);

	TArray<FString> Granted;
	FString Error;
	TestTrue(TEXT("Claim parses"), DominoSeasonProtocol::ParseClaim(TEXT("{\"granted\":[{\"kind\":\"free\",\"tier\":1,\"item_key\":\"badge_novruz_2027\"}],\"status\":") + Status(250, false, true, true) + TEXT("}"), Granted, S, Error));
	TestTrue(TEXT("Claim granted keys"), Granted.Num() == 1 && Granted[0] == TEXT("badge_novruz_2027") && Error.IsEmpty());
	TestTrue(TEXT("Claim status updated"), S.Rewards.Num() > 0 && S.Rewards[0].bClaimed);
	TestTrue(TEXT("Claim error parses"), DominoSeasonProtocol::ParseClaim(TEXT("{\"error\":\"season_closed\"}"), Granted, S, Error) && Error == TEXT("season_closed"));
	TestFalse(TEXT("Claim without status rejected"), DominoSeasonProtocol::ParseClaim(TEXT("{\"granted\":[]}"), Granted, S, Error));
	for (const TCHAR* Code : {TEXT("season_auth_required"), TEXT("season_closed"), TEXT("")})
		TestTrue(FString::Printf(TEXT("Error text for '%s' is translated"), Code), DominoText::HasTranslation(DominoSeasonProtocol::ErrorText(Code)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSeasonMathTest, "Dominonline.Season.TrackMath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSeasonMathTest::RunTest(const FString&)
{
	using namespace DominoSeasonTestInternal;
	FDominoSeasonStatus S;
	DominoSeasonProtocol::ParseStatus(Status(250), S);
	TestTrue(TEXT("Fraction inside tier 2"), FMath::IsNearlyEqual(DominoSeason::TierFraction(S), 10.f / 120.f));
	TestEqual(TEXT("XP to tier 3"), DominoSeason::XpToNextTier(S), 110);
	TestEqual(TEXT("Free tier 1 plus community stage 1 claimable; premium locked"), DominoSeason::ClaimableCount(S), 2);
	DominoSeasonProtocol::ParseStatus(Status(250, true), S);
	TestEqual(TEXT("Pass adds premium tier 1"), DominoSeason::ClaimableCount(S), 3);
	DominoSeasonProtocol::ParseStatus(Status(250, false, false), S);
	TestEqual(TEXT("Never played: no community reward"), DominoSeason::ClaimableCount(S), 1);
	DominoSeasonProtocol::ParseStatus(Status(3600), S);
	TestEqual(TEXT("Track end fraction"), DominoSeason::TierFraction(S), 1.f);
	TestEqual(TEXT("Track end XP"), DominoSeason::XpToNextTier(S), 0);

	DominoSeasonProtocol::ParseStatus(Status(250, false, true, false, 6000), S);
	const FDominoSeasonChapter* Chapter = DominoSeason::CurrentChapter(S, FDateTime(2027, 3, 10, 9));
	TestTrue(TEXT("10 March is Yel çərşənbəsi week"), Chapter && Chapter->Key == TEXT("yel"));
	TestNull(TEXT("Before the first chapter"), DominoSeason::CurrentChapter(S, FDateTime(2027, 2, 1)));
	TestEqual(TEXT("Days left on 10 March"), DominoSeason::DaysLeft(S, FDateTime(2027, 3, 10, 9)), 21);
	TestEqual(TEXT("Stopped earning"), DominoSeason::DaysLeft(S, FDateTime(2027, 4, 2)), -1);
	TestEqual(TEXT("One stage filled: one cafe decoration"), DominoSeason::CafeDecorLevel(S), 1);
	TestTrue(TEXT("Community fraction toward stage 2"), FMath::IsNearlyEqual(DominoSeason::CommunityFraction(S), 1000.f / 10000.f));
	const FDominoSeasonReward* NextFree = DominoSeason::NextReward(S, false);
	TestTrue(TEXT("Next free reward is tier 3"), NextFree && NextFree->Tier == 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSeasonItemsTest, "Dominonline.Season.CosmeticMetadata",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSeasonItemsTest::RunTest(const FString&)
{
	using namespace DominoSeasonTestInternal;
	const FDominonlineCosmeticItem Tea = Item(TEXT("drink_novruz_armudu"), TEXT("drink"), TEXT("{\"season\":\"novruz_2027\",\"base_mesh\":\"drink_classic_tea\",\"tint\":\"#C8352B\"}"));
	FString Base;
	FLinearColor Tint;
	TestTrue(TEXT("Season item"), DominoSeason::IsSeasonItem(Tea));
	TestTrue(TEXT("Seasonal tea draws with the tea set"), DominoSeason::BaseTablePropKey(Tea, Base) && Base == TEXT("drink_classic_tea"));
	TestTrue(TEXT("Tint"), DominoSeason::TintFor(Tea, Tint));
	TestFalse(TEXT("A snack cannot borrow a drink mesh"), DominoSeason::BaseTablePropKey(Item(TEXT("snack_x"), TEXT("snack"), TEXT("{\"base_mesh\":\"drink_classic_tea\"}")), Base));
	TestFalse(TEXT("Unknown base mesh ignored"), DominoSeason::BaseTablePropKey(Item(TEXT("drink_x"), TEXT("drink"), TEXT("{\"base_mesh\":\"drink_unknown\"}")), Base));
	TestFalse(TEXT("No path injection"), DominoSeason::BaseTablePropKey(Item(TEXT("drink_x"), TEXT("drink"), TEXT("{\"base_mesh\":\"/Game/Evil.Evil\"}")), Base));
	TestEqual(TEXT("Tile back pattern"), DominoSeason::TileBackPattern(Item(TEXT("tile_back_novruz_od"), TEXT("tile_back"), TEXT("{\"pattern\":\"od\"}"))), FString(TEXT("od")));
	TestEqual(TEXT("Pattern only on tile backs"), DominoSeason::TileBackPattern(Item(TEXT("x"), TEXT("badge"), TEXT("{\"pattern\":\"od\"}"))), FString());
	TestFalse(TEXT("Ordinary item"), DominoSeason::IsSeasonItem(Item(TEXT("name_gold"), TEXT("name_style"), TEXT("{}"))));

	FDominonlineCosmeticItem Pass;
	const TCHAR* PassMeta = TEXT("{\"season\":\"novruz_2027\",\"season_pass\":true,\"sale_from\":\"2027-02-23T00:00:00+04:00\",\"sale_to\":\"2027-03-31T23:59:59+04:00\"}");
	DominonlineInventoryProtocol::ParseSeason(PassMeta, FDateTime(2027, 3, 10), Pass);
	TestTrue(TEXT("Pass sells in March"), Pass.bSeasonPass && Pass.bSeasonSaleOpen && Pass.SeasonKey == TEXT("novruz_2027"));
	DominonlineInventoryProtocol::ParseSeason(PassMeta, FDateTime(2026, 12, 1), Pass);
	TestTrue(TEXT("Pass closed in December"), Pass.bSeasonPass && !Pass.bSeasonSaleOpen);
	DominonlineInventoryProtocol::ParseSeason(TEXT("{\"season\":\"novruz_2027\",\"season_pass\":true}"), FDateTime(2027, 3, 10), Pass);
	TestFalse(TEXT("Pass without a window never sells from the client"), Pass.bSeasonSaleOpen);
	DominonlineInventoryProtocol::ParseSeason(TEXT("{\"season\":\"novruz_2027\"}"), FDateTime(2027, 3, 10), Pass);
	TestTrue(TEXT("Season reward is not a pass"), !Pass.bSeasonPass && Pass.bSeasonSaleOpen);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSeasonClothTest, "Dominonline.Season.OwnedClothCycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSeasonClothTest::RunTest(const FString&)
{
	const int32 BaseCount = DominoTableCloth::Count();
	DominoTableCloth::SetOwnedCosmetics({{TEXT("cloth_novruz_kelaghayi"), TEXT("Kəlağayı süfrə"), FLinearColor::Red},
		{TEXT("classic"), TEXT("Spoof"), FLinearColor::Blue}, {TEXT("cloth_novruz_kelaghayi"), TEXT("Dup"), FLinearColor::Blue}});
	TestEqual(TEXT("Base keys and duplicates are dropped"), DominoTableCloth::OwnedCosmeticCount(), 1);
	TestEqual(TEXT("Base list unchanged"), DominoTableCloth::Count(), BaseCount);
	TestEqual(TEXT("Walnut moves on to the owned cloth off-season"), DominoTableCloth::Next(TEXT("walnut"), nullptr), FString(TEXT("cloth_novruz_kelaghayi")));
	TestEqual(TEXT("Owned cloth wraps to classic"), DominoTableCloth::Next(TEXT("cloth_novruz_kelaghayi"), nullptr), FString(TEXT("classic")));
	FLinearColor Color;
	TestTrue(TEXT("Owned cloth tints the felt"), DominoTableCloth::Color(TEXT("cloth_novruz_kelaghayi"), nullptr, Color) && Color.Equals(FLinearColor::Red));
	TestEqual(TEXT("Owned cloth name"), FString(DominoTableCloth::Name(TEXT("cloth_novruz_kelaghayi"), nullptr)), FString(TEXT("Kəlağayı süfrə")));
	const FDominoSeasonalEvent* Novruz = DominoSeasonalEvents::ActiveOn(3, 20);
	TestEqual(TEXT("In season the festive cloth comes before owned cloths"), DominoTableCloth::Next(TEXT("walnut"), Novruz), FString(TEXT("seasonal")));
	DominoTableCloth::SetOwnedCosmetics({});
	TestFalse(TEXT("Signed out: owned cloth no longer tints"), DominoTableCloth::Color(TEXT("cloth_novruz_kelaghayi"), nullptr, Color));
	TestEqual(TEXT("Signed out: cycle back to base"), DominoTableCloth::Next(TEXT("walnut"), nullptr), FString(TEXT("classic")));
	return true;
}

namespace DominoSeasonTestInternal
{
	const FString User = TEXT("11111111-1111-4111-8111-111111111111");
	class FStore : public IDominonlineSessionStore
	{
		FString Value;
	public:
		bool Load(FString& Out) override { Out = Value; return !Value.IsEmpty(); }
		bool Save(const FString& In) override { Value = In; return true; }
		bool Clear() override { Value.Empty(); return true; }
	};
	class FHttp : public IDominonlineAccountTransport
	{
	public:
		TArray<FDominonlineHttpCompletion> Queue;
		TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest, const FString&, const FString&, const FString&,
			FDominonlineHttpCompletion Completion) override
		{
			Queue.Add(MoveTemp(Completion));
			return nullptr;
		}
		void Reply(const FString& Json)
		{
			if (Queue.IsEmpty()) return;
			FDominonlineHttpCompletion Completion = MoveTemp(Queue[0]);
			Queue.RemoveAt(0);
			Completion({true, 200, Json});
		}
	};
	struct FPending { bool bClaim = false; FDominonlineHttpCompletion Completion; };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSeasonSubsystemTest, "Dominonline.Season.SubsystemFlow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSeasonSubsystemTest::RunTest(const FString&)
{
	using namespace DominoSeasonTestInternal;
	TSharedRef<TArray<FPending>> Queue = MakeShared<TArray<FPending>>();
	auto Reply = [Queue](const FString& Json, int32 Status = 200)
	{
		if (Queue->IsEmpty()) return false;
		FPending P = MoveTemp((*Queue)[0]);
		Queue->RemoveAt(0);
		P.Completion({true, Status, Json});
		return true;
	};
	TStrongObjectPtr<UGameInstance> Owner(NewObject<UGameInstance>());
	TStrongObjectPtr<UDominonlineAccountSubsystem> Account(NewObject<UDominonlineAccountSubsystem>(Owner.Get()));
	TStrongObjectPtr<UDominoSeasonSubsystem> Season(NewObject<UDominoSeasonSubsystem>(Owner.Get()));
	TSharedRef<FHttp> Http = MakeShared<FHttp>();
	Account->InstallTestServices(Http, MakeShared<FStore>());

	// Without a sender the screen says the season opens soon instead of failing.
	Season->InstallAccountForTest(Account.Get());
	Account->Login(TEXT("season@example.invalid"), TEXT("fixture-password"));
	Http->Reply(FString::Printf(TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *User));
	Http->Reply(FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"season_qa\",\"display_name\":\"Nərgiz\",\"level\":5,\"xp\":400,\"coins\":3000}]"), *User));
	Http->Reply(TEXT("\"player\""));
	Http->Reply(TEXT("[{\"level\":5,\"total_xp\":400,\"level_start_xp\":400,\"next_level\":null,\"next_level_xp\":null}]"));
	if (!TestTrue(TEXT("Account ready"), Account->IsReady())) return false;
	Season->Refresh();
	TestTrue(TEXT("Unwired until the account kinds exist"), Season->GetState() == EDominoSeasonState::Unwired);
	TestTrue(TEXT("Unwired message is translated"), DominoText::HasTranslation(Season->GetMessage()));

	Season->SetSender([Queue](bool bClaim, FDominonlineHttpCompletion Completion) -> TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>
	{
		Queue->Add({bClaim, MoveTemp(Completion)});
		return nullptr;
	});
	Season->Refresh();
	TestTrue(TEXT("Loading"), Season->GetState() == EDominoSeasonState::Loading);
	TestTrue(TEXT("Status request sent"), Queue->Num() == 1 && !(*Queue)[0].bClaim);
	Season->Refresh();
	TestEqual(TEXT("No duplicate request while loading"), Queue->Num(), 1);
	Reply(Status(250));
	TestTrue(TEXT("Ready"), Season->GetState() == EDominoSeasonState::Ready);
	TestEqual(TEXT("Tier shown"), Season->GetStatus().Tier, 2);
	TestTrue(TEXT("Claim available"), Season->CanClaim());

	Season->Claim();
	TestTrue(TEXT("Claim request sent"), Queue->Num() == 1 && (*Queue)[0].bClaim);
	TestFalse(TEXT("Second claim blocked while claiming"), Season->CanClaim());
	Reply(TEXT("{\"granted\":[{\"kind\":\"free\",\"tier\":1,\"item_key\":\"badge_novruz_2027\"},{\"kind\":\"community\",\"tier\":1,\"item_key\":\"badge_novruz_birlik\"}],\"status\":")
		+ Status(250, false, true, true).Replace(TEXT("\"stage\":1,\"target\":5000,\"title\":\"Qapıya səməni qoyuldu\",\"item_key\":\"badge_novruz_birlik\",\"display_name\":\"Birlik səmənisi\",\"reached\":true,\"claimed\":false"),
			TEXT("\"stage\":1,\"target\":5000,\"title\":\"Qapıya səməni qoyuldu\",\"item_key\":\"badge_novruz_birlik\",\"display_name\":\"Birlik səmənisi\",\"reached\":true,\"claimed\":true")) + TEXT("}"));
	TestEqual(TEXT("Two rewards granted"), Season->GetLastGranted().Num(), 2);
	TestEqual(TEXT("Nothing left to claim"), DominoSeason::ClaimableCount(Season->GetStatus()), 0);
	TestFalse(TEXT("Claim button off"), Season->CanClaim());

	Season->Refresh();
	Reply(TEXT("{}"), 500);
	TestTrue(TEXT("Server error"), Season->GetState() == EDominoSeasonState::Error);
	TestTrue(TEXT("Error message translated"), DominoText::HasTranslation(Season->GetMessage()));
	TestEqual(TEXT("Last good status kept"), Season->GetStatus().Tier, 2);
	Season->Refresh();
	Reply(TEXT("{\"server_time\":\"oops\"}"));
	TestTrue(TEXT("Malformed status rejected"), Season->GetState() == EDominoSeasonState::Error);

	Season->Refresh();
	Reply(Status(250));
	Season->Claim();
	Reply(TEXT("{\"error\":\"season_closed\"}"));
	TestEqual(TEXT("Closed season message"), Season->GetMessage(), FString(TEXT("The season has ended.")));

	Account->Logout();
	while (!Http->Queue.IsEmpty()) Http->Reply(TEXT("{}"));
	TestFalse(TEXT("Signed out: status cleared"), Season->GetStatus().bHasSeason);
	Queue->Reset();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSeasonWidgetTest, "Dominonline.Season.WidgetStates",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSeasonWidgetTest::RunTest(const FString&)
{
	using namespace DominoSeasonTestInternal;
	TStrongObjectPtr<UGameInstance> GI(NewObject<UGameInstance>());
	TStrongObjectPtr<UDominoSeasonWidget> Widget(NewObject<UDominoSeasonWidget>(GI.Get()));
	Widget->Initialize();
	TSharedRef<SWidget> Slate = Widget->TakeWidget();
	(void)Slate;
	Widget->Refresh();
	TestEqual(TEXT("No subsystem: generic headline"), Widget->GetHeadlineForTest(), DominoText::String(TEXT("Season")));
	TestEqual(TEXT("No season: empty ladder"), Widget->GetLadderRowsForTest(), 0);
	TestFalse(TEXT("No season: no pass button"), Widget->IsPassVisibleForTest());
	TestFalse(TEXT("No season: no claim"), Widget->IsClaimEnabledForTest());

	TStrongObjectPtr<UDominoSeasonSubsystem> Season(NewObject<UDominoSeasonSubsystem>(GI.Get()));
	FDominoSeasonStatus S;
	DominoSeasonProtocol::ParseStatus(Status(250), S);
	Season->SetStatusForTest(S);
	Widget->BindForTest(Season.Get());
	TestEqual(TEXT("Season title"), Widget->GetHeadlineForTest(), FString(TEXT("Novruz")));
	TestEqual(TEXT("Tiers 1, 3, 30 plus two community stages"), Widget->GetLadderRowsForTest(), 5);
	TestEqual(TEXT("Claim caption counts rewards"), Widget->GetClaimCaptionForTest(), DominoText::Format(TEXT("Collect (%d)"), 2));
	TestFalse(TEXT("Claim needs a signed-in account"), Widget->IsClaimEnabledForTest());
	TestTrue(TEXT("Pass offered while earning"), Widget->IsPassVisibleForTest());
	TestTrue(TEXT("Community line names the next stage"), Widget->GetCommunityTextForTest().Contains(TEXT("Samovar")));
	DominoSeasonProtocol::ParseStatus(Status(250, true), S);
	Season->SetStatusForTest(S);
	TestFalse(TEXT("Pass hidden once owned"), Widget->IsPassVisibleForTest());
	Widget->BindForTest(nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSeasonNewYearTest, "Dominonline.Season.NewYear",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSeasonNewYearTest::RunTest(const FString&)
{
	using namespace DominoSeasonTestInternal;
	FDominoSeasonStatus S;
	TestTrue(TEXT("Yeni il status parses"), DominoSeasonProtocol::ParseStatus(NewYearStatus(TEXT("2026-12-31T18:00:00+00:00")), S));
	TestTrue(TEXT("Countdown parsed"), S.bHasCountdown && S.CountdownAt == FDateTime(2026, 12, 31, 20, 0, 0));
	TestEqual(TEXT("Win flourish"), DominoSeason::WinFlourish(S), FString(TEXT("fireworks")));
	TestEqual(TEXT("Community title from theme"), DominoSeason::CommunityTitle(S).ToString(), FString(TEXT("Çayxananı birlikdə bəzəyək")));
	TestEqual(TEXT("Bad decor key dropped"), S.CafeDecor.Num(), 4);
	const TArray<FString> StageOne = DominoSeason::ActiveCafeDecor(S);
	TestTrue(TEXT("Stage 1 filled: snowfall and frost"), StageOne.Num() == 2 && StageOne[0] == TEXT("snowfall") && StageOne[1] == TEXT("frost_windows"));

	// 31 December, 22:00 Baku: two hours to midnight.
	const FDateTime Eve(2026, 12, 31, 18, 0, 0);
	TestEqual(TEXT("Seconds to midnight"), DominoSeason::CountdownSecondsLeft(S, Eve), (int64)7200);
	TestEqual(TEXT("Clock text"), DominoSeason::CountdownClock(7200 + 3 * 60 + 9), FString(TEXT("02:03:09")));
	TestEqual(TEXT("Banner counts down"), DominoSeason::CountdownBanner(S, Eve).ToString(), DominoText::Format(TEXT("New Year in %s"), TEXT("02:00:00")));
	TestEqual(TEXT("No countdown two days before"), DominoSeason::CountdownSecondsLeft(S, FDateTime(2026, 12, 29, 18, 0, 0)), (int64)-1);
	TestTrue(TEXT("No banner two days before"), DominoSeason::CountdownBanner(S, FDateTime(2026, 12, 29, 18, 0, 0)).IsEmpty());
	TestEqual(TEXT("Greeting just after midnight"), DominoSeason::CountdownBanner(S, FDateTime(2026, 12, 31, 20, 10, 0)).ToString(), DominoText::String(TEXT("Happy New Year!")));
	TestTrue(TEXT("Greeting gone after an hour"), DominoSeason::CountdownBanner(S, FDateTime(2026, 12, 31, 21, 5, 0)).IsEmpty());

	FDominoSeasonStatus Stale = S;
	Stale.ReceivedAtUtc = FDateTime::UtcNow() - FTimespan::FromMinutes(10.0);
	TestTrue(TEXT("Server clock advances with client time"), DominoSeason::ServerNow(Stale) >= S.ServerTime + FTimespan::FromMinutes(10.0));
	FDominoSeasonStatus Fixed = S;
	Fixed.ReceivedAtUtc = FDateTime();
	TestTrue(TEXT("Without a receive time the server time is used"), DominoSeason::ServerNow(Fixed) == S.ServerTime);

	FDominoSeasonStatus Bonus;
	DominoSeasonProtocol::ParseStatus(NewYearStatus(TEXT("2027-01-03T08:00:00+00:00"), 9000, true), Bonus);
	TestEqual(TEXT("Sunday bonus text"), DominoSeason::BonusDayText(Bonus), DominoText::Format(TEXT("Sunday bonus: x%d XP"), 2));
	TestEqual(TEXT("No bonus text on other days"), DominoSeason::BonusDayText(S), FString());
	TestEqual(TEXT("Stage 2 filled adds the yolka"), DominoSeason::ActiveCafeDecor(Bonus).Num(), 3);

	FDominoSeasonStatus Ended;
	DominoSeasonProtocol::ParseStatus(NewYearStatus(TEXT("2027-01-15T08:00:00+00:00"), 3000, false, false), Ended);
	TestEqual(TEXT("No fireworks once earning ends"), DominoSeason::WinFlourish(Ended), FString());
	FDominoSeasonStatus Novruz;
	DominoSeasonProtocol::ParseStatus(Status(), Novruz);
	TestFalse(TEXT("Novruz has no countdown"), Novruz.bHasCountdown);
	TestEqual(TEXT("Novruz keeps the default community title"), DominoSeason::CommunityTitle(Novruz).ToString(), DominoText::String(TEXT("Let's restore the cafe together")));
	TestTrue(TEXT("Novruz has no cafe decor keys"), DominoSeason::ActiveCafeDecor(Novruz).IsEmpty());
	TestTrue(TEXT("Off-season: nothing"), DominoSeason::ActiveCafeDecor(FDominoSeasonStatus()).IsEmpty() && DominoSeason::WinFlourish(FDominoSeasonStatus()).IsEmpty());

	FDominonlineCosmeticItem Tea = Item(TEXT("drink_new_year_shaxta"), TEXT("drink"), TEXT("{\"season\":\"new_year_2027\",\"base_mesh\":\"drink_classic_tea\",\"tint\":\"#C8352B\"}"));
	FString Base;
	TestTrue(TEXT("Şaxta Baba glass draws with the tea set"), DominoSeason::BaseTablePropKey(Tea, Base) && Base == TEXT("drink_classic_tea"));
	FDominonlineCosmeticItem Back = Item(TEXT("tile_back_new_year_qar"), TEXT("tile_back"), TEXT("{\"season\":\"new_year_2027\",\"pattern\":\"qar\",\"tint\":\"#8FC3EE\"}"));
	TestEqual(TEXT("Snowflake tile back"), DominoSeason::TileBackPattern(Back), FString(TEXT("qar")));

	// Widget: countdown line, theme community title, Sunday bonus in the chapter line.
	TStrongObjectPtr<UGameInstance> GI(NewObject<UGameInstance>());
	TStrongObjectPtr<UDominoSeasonWidget> Widget(NewObject<UDominoSeasonWidget>(GI.Get()));
	Widget->Initialize();
	TSharedRef<SWidget> Slate = Widget->TakeWidget();
	(void)Slate;
	TStrongObjectPtr<UDominoSeasonSubsystem> Season(NewObject<UDominoSeasonSubsystem>(GI.Get()));
	FDominoSeasonStatus Pinned = S;
	Pinned.ReceivedAtUtc = FDateTime();
	Season->SetStatusForTest(Pinned);
	Widget->BindForTest(Season.Get());
	TestEqual(TEXT("Widget headline"), Widget->GetHeadlineForTest(), FString(TEXT("Yeni il")));
	TestEqual(TEXT("Widget countdown"), Widget->GetCountdownTextForTest(), DominoText::Format(TEXT("New Year in %s"), TEXT("02:00:00")));
	TestEqual(TEXT("Widget community title"), Widget->GetCommunityTitleForTest(), FString(TEXT("Çayxananı birlikdə bəzəyək")));
	TestTrue(TEXT("Chapter on 31 December"), Widget->GetChapterTextForTest().Contains(TEXT("Həmrəylik")));
	Bonus.ReceivedAtUtc = FDateTime();
	Season->SetStatusForTest(Bonus);
	TestTrue(TEXT("Chapter line names the Sunday bonus"), Widget->GetChapterTextForTest().Contains(DominoText::Format(TEXT("Sunday bonus: x%d XP"), 2)));
	TestEqual(TEXT("No countdown on 3 January"), Widget->GetCountdownTextForTest(), FString());
	Widget->BindForTest(nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoSeasonStringsTest, "Dominonline.Season.Translations",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoSeasonStringsTest::RunTest(const FString&)
{
	for (const TCHAR* Key : {TEXT("Season"), TEXT("Let's restore the cafe together"), TEXT("Collect"), TEXT("Festive pass"),
		TEXT("No season is running right now."), TEXT("%s season starts in %d days."), TEXT("%d days left"),
		TEXT("Collect your rewards before the cafe closes the season."), TEXT("Tuesday bonus: x%d XP"), TEXT("Tier %d / %d"),
		TEXT("Tier %d"), TEXT("Track complete!"), TEXT("%d XP to the next tier"), TEXT("Today's match XP: %d / %d"), TEXT("Next: %s"),
		TEXT("The whole cafe is decorated. Thank you, everyone!"), TEXT("Collected"), TEXT("Ready to collect"), TEXT("Pass needed"),
		TEXT("Collect (%d)"), TEXT("Nothing to collect yet"), TEXT("Festive pass · %lld coins"), TEXT("Rewards added to your items."),
		TEXT("The season opens soon."), TEXT("Season reward · earned by playing"), TEXT("Sold only during the season"),
		TEXT("Rewards"), TEXT("Loading…"), TEXT("New Year in %s"), TEXT("Happy New Year!"), TEXT("Sunday bonus: x%d XP"),
		TEXT("Bonus day: x%d XP")})
		TestTrue(FString::Printf(TEXT("'%s' is translated"), Key), DominoText::HasTranslation(Key));
	TestEqual(TEXT("Azerbaijani community goal"), DominoText::String(TEXT("Let's restore the cafe together")).IsEmpty(), false);
	return true;
}
#endif
