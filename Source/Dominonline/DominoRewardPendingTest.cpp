#include "Misc/AutomationTest.h"
#include "DominonlineRewardSubsystem.h"
#include "DominonlineAccountSubsystem.h"
#include "DominoMatchEndWidget.h"
#include "DominoText.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace DominoRewardPendingTestInternal
{
	const FString User = TEXT("11111111-1111-4111-8111-111111111111");
	const FString Match1 = TEXT("22222222-2222-4222-8222-222222222222");
	const FString Match2 = TEXT("22222222-2222-4222-8222-222222222223");
	const FString Match1Hex = TEXT("22222222222242228222222222222222");
	const FString Event1 = TEXT("33333333-3333-4333-8333-333333333333");
	const FString Event2 = TEXT("33333333-3333-4333-8333-333333333334");

	FString ReceiptJson(const FString& EventId, const FString& MatchId, int64 Coins, int64 Balance, bool bDuplicate = false)
	{
		return FString::Printf(
			TEXT("{\"event_id\":\"%s\",\"match_id\":\"%s\",\"user_id\":\"%s\",\"reward_state\":\"normal_claimed\",\"xp_gained\":15,\"coins_gained\":%lld,\"total_xp\":100,\"coin_balance\":%lld,\"level_before\":1,\"level\":2,\"level_up\":true,\"duplicate\":%s}"),
			*EventId, *MatchId, *User, static_cast<long long>(Coins), static_cast<long long>(Balance), bDuplicate ? TEXT("true") : TEXT("false"));
	}

	FString LookupJson(const FString& EventId, const FString& MatchId)
	{
		return FString::Printf(
			TEXT("{\"event_id\":\"%s\",\"match_id\":\"%s\",\"user_id\":\"%s\",\"reward_state\":\"pending\",\"normal_coins\":5,\"rewarded_total_coins\":5,\"xp_amount\":15,\"enabled\":true,\"ad_available\":false}"),
			*EventId, *MatchId, *User);
	}

	class FStore final : public IDominonlineSessionStore
	{
		FString Value;
	public:
		bool Load(FString& Out) override { Out = Value; return !Value.IsEmpty(); }
		bool Save(const FString& In) override { Value = In; return true; }
		bool Clear() override { Value.Empty(); return true; }
	};

	class FHttp final : public IDominonlineAccountTransport
	{
	public:
		struct FPending { EDominonlineAccountRequest Kind; FString Body; FDominonlineHttpCompletion Complete; };
		TArray<FPending> Queue;
		TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString& Body, const FString&, const FString&, FDominonlineHttpCompletion Complete) override
		{
			Queue.Add({Kind, Body, MoveTemp(Complete)});
			return nullptr;
		}
		bool Reply(EDominonlineAccountRequest ExpectedKind, const FString& Json, int32 Status = 200, bool bConnected = true)
		{
			if (Queue.IsEmpty() || Queue[0].Kind != ExpectedKind) return false;
			FPending P = MoveTemp(Queue[0]);
			Queue.RemoveAt(0);
			P.Complete({bConnected, Status, Json});
			return true;
		}
	};

	struct FFixture
	{
		TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};
		TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(Owner.Get())};
		TStrongObjectPtr<UDominonlineRewardSubsystem> Rewards{NewObject<UDominonlineRewardSubsystem>(Owner.Get())};
		TSharedRef<FHttp> Http = MakeShared<FHttp>();

		FFixture()
		{
			Account->InstallTestServices(Http, MakeShared<FStore>());
			Rewards->InstallAccountForTest(Account.Get(), false);
		}
		~FFixture()
		{
			Rewards->InstallAccountForTest(nullptr);
		}

		void Profile(int64 Coins, int64 XP)
		{
			const int32 Level = XP >= 100 ? 2 : 1;
			Http->Reply(EDominonlineAccountRequest::Profile, FString::Printf(
				TEXT("[{\"id\":\"%s\",\"username\":\"pending_qa\",\"display_name\":\"Pending QA\",\"level\":%d,\"xp\":%lld,\"coins\":%lld}]"),
				*User, Level, static_cast<long long>(XP), static_cast<long long>(Coins)));
			Http->Reply(EDominonlineAccountRequest::Role, TEXT("\"player\""));
			Http->Reply(EDominonlineAccountRequest::Progression, FString::Printf(
				TEXT("[{\"level\":%d,\"total_xp\":%lld,\"level_start_xp\":%d,\"next_level\":%d,\"next_level_xp\":%d}]"),
				Level, static_cast<long long>(XP), Level == 2 ? 100 : 0, Level + 1, Level == 2 ? 200 : 100));
		}

		void Ready()
		{
			Account->Login(TEXT("qa@example.invalid"), TEXT("fixture-password"));
			Http->Reply(EDominonlineAccountRequest::Login, FString::Printf(
				TEXT("{\"access_token\":\"fixture.token.value\",\"refresh_token\":\"fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"),
				*User));
			Profile(0, 85);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlinePendingRewardProtocolTest, "Dominonline.Reward.Unit.PendingProtocol",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominonlinePendingRewardProtocolTest::RunTest(const FString&)
{
	using namespace DominoRewardPendingTestInternal;
	TestEqual(TEXT("PendingMatchRewards endpoint"),
		DominonlineAccountServices::Endpoint(EDominonlineAccountRequest::PendingMatchRewards, User),
		FString(TEXT("/rest/v1/rpc/list_my_pending_match_rewards")));

	TArray<FDominonlinePendingMatchReward> Items;
	const FString ValidJson = FString::Printf(
		TEXT("{\"rewards\":[{\"id\":\"%s\",\"match_id\":\"%s\",\"coins\":5,\"xp\":15,\"created_at\":\"2026-11-29T12:00:00Z\"},{\"id\":\"%s\",\"match_id\":\"%s\",\"coins\":5,\"xp\":10,\"created_at\":\"2026-11-29T11:00:00Z\"},{\"id\":\"%s\",\"match_id\":\"%s\",\"coins\":5,\"xp\":15},{\"id\":\"not-a-uuid\",\"match_id\":\"%s\",\"coins\":5,\"xp\":15}]}"),
		*Event1, *Match1, *Event2, *Match2, *Event1.ToUpper(), *Match1, *Match1);
	TestTrue(TEXT("Valid list parses, deduplicates, and skips malformed entries"),
		UDominonlineRewardSubsystem::ParsePendingMatchRewards(ValidJson, Items));
	TestEqual(TEXT("Two unique valid rewards remain"), Items.Num(), 2);
	TestEqual(TEXT("First item event id"), Items[0].EventId, Event1);
	TestEqual(TEXT("First item coins"), Items[0].Coins, int64(5));
	TestEqual(TEXT("First item xp"), Items[0].XP, int64(15));
	TestEqual(TEXT("Second item match id"), Items[1].MatchId, Match2);

	TestTrue(TEXT("Empty rewards array parses cleanly"),
		UDominonlineRewardSubsystem::ParsePendingMatchRewards(TEXT("{\"rewards\":[]}"), Items) && Items.IsEmpty());
	TestFalse(TEXT("Error response rejected"),
		UDominonlineRewardSubsystem::ParsePendingMatchRewards(TEXT("{\"error\":\"reward_auth_required\"}"), Items));
	TestFalse(TEXT("Missing rewards field rejected"),
		UDominonlineRewardSubsystem::ParsePendingMatchRewards(TEXT("{}"), Items));
	TestFalse(TEXT("Malformed JSON rejected"),
		UDominonlineRewardSubsystem::ParsePendingMatchRewards(TEXT("[]"), Items));

	// Cap at 20 items.
	FString Many = TEXT("{\"rewards\":[");
	for (int32 Index = 0; Index < 25; ++Index)
	{
		if (Index > 0) Many += TEXT(",");
		Many += FString::Printf(TEXT("{\"id\":\"33333333-3333-4333-8333-33333333%04d\",\"match_id\":\"22222222-2222-4222-8222-22222222%04d\",\"coins\":5,\"xp\":10}"), Index, Index);
	}
	Many += TEXT("]}");
	TestTrue(TEXT("25-item list parses"), UDominonlineRewardSubsystem::ParsePendingMatchRewards(Many, Items));
	TestEqual(TEXT("Parsed list capped at 20"), Items.Num(), 20);

	// Bilingual text verification.
	const FString PreviousLang = DominoText::GetLanguage();
	DominoText::SetLanguage(TEXT("az"), FString());
	TestEqual(TEXT("Azerbaijani previous-match announcement"),
		DominoText::Format(TEXT("Reward from previous match: +%lld coins"), static_cast<long long>(10)),
		FString(TEXT("Əvvəlki matçdan mükafat: +10 coin")));
	TestEqual(TEXT("Azerbaijani loading state"),
		DominoText::String(TEXT("Loading reward…")),
		FString(TEXT("Mükafat yüklənir…")));
	DominoText::SetLanguage(TEXT("en"), FString());
	TestEqual(TEXT("English previous-match announcement"),
		DominoText::Format(TEXT("Reward from previous match: +%lld coins"), static_cast<long long>(10)),
		FString(TEXT("Reward from previous match: +10 coins")));
	TestEqual(TEXT("English loading state"),
		DominoText::String(TEXT("Loading reward…")),
		FString(TEXT("Loading reward…")));
	DominoText::SetLanguage(PreviousLang, FString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlinePendingRewardFlowTest, "Dominonline.Reward.Unit.PendingRecoveryFlow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominonlinePendingRewardFlowTest::RunTest(const FString&)
{
	using namespace DominoRewardPendingTestInternal;
	const FString PreviousLang = DominoText::GetLanguage();
	DominoText::SetLanguage(TEXT("az"), FString());

	FFixture F;
	F.Ready();
	TestTrue(TEXT("Account Ready schedules pending match reward check"), F.Rewards->HasScheduledPendingRewardCheckForTest());
	TestTrue(TEXT("Scheduled check runs PendingMatchRewards RPC"), F.Rewards->RunPendingRewardCheckForTest());
	TestEqual(TEXT("Exactly one request queued"), F.Http->Queue.Num(), 1);
	TestEqual(TEXT("Queued request is PendingMatchRewards"), F.Http->Queue[0].Kind, EDominonlineAccountRequest::PendingMatchRewards);

	const FString PendingList = FString::Printf(
		TEXT("{\"rewards\":[{\"id\":\"%s\",\"match_id\":\"%s\",\"coins\":5,\"xp\":15,\"created_at\":\"2026-11-29T12:00:00Z\"},{\"id\":\"%s\",\"match_id\":\"%s\",\"coins\":5,\"xp\":10,\"created_at\":\"2026-11-29T11:30:00Z\"}]}"),
		*Event1, *Match1, *Event2, *Match2);
	TestTrue(TEXT("Reply to PendingMatchRewards"), F.Http->Reply(EDominonlineAccountRequest::PendingMatchRewards, PendingList));
	TestEqual(TEXT("First pending reward claim queued"), F.Http->Queue.Num(), 1);
	TestEqual(TEXT("First claim uses RewardClaim"), F.Http->Queue[0].Kind, EDominonlineAccountRequest::RewardClaim);
	TestTrue(TEXT("First claim targets Event1 with normal choice"),
		F.Http->Queue[0].Body.Contains(Event1) && F.Http->Queue[0].Body.Contains(TEXT("normal")));

	TestTrue(TEXT("Reply to first claim"), F.Http->Reply(EDominonlineAccountRequest::RewardClaim, ReceiptJson(Event1, Match1, 5, 5)));
	TestEqual(TEXT("Second pending reward claim queued"), F.Http->Queue.Num(), 1);
	TestTrue(TEXT("Second claim targets Event2"), F.Http->Queue[0].Body.Contains(Event2));
	TestTrue(TEXT("Reply to second claim"), F.Http->Reply(EDominonlineAccountRequest::RewardClaim, ReceiptJson(Event2, Match2, 5, 10)));

	TestEqual(TEXT("Announcement reports total recovered coins"),
		F.Rewards->GetPendingRewardAnnouncement(),
		FString(TEXT("Əvvəlki matçdan mükafat: +10 coin")));
	TestEqual(TEXT("Silent profile refresh triggered after claims"), F.Http->Queue.Num(), 1);
	TestEqual(TEXT("Refresh starts with Profile"), F.Http->Queue[0].Kind, EDominonlineAccountRequest::Profile);
	F.Profile(10, 115);
	TestEqual(TEXT("Profile wallet updated from server"), F.Account->GetProfile().Coins, int64(10));

	// Leaving an online match before Worker forwarding finishes schedules a follow-up check if first check is empty.
	F.Rewards->RequestOnlineMatchReward(Match1Hex, false);
	TestTrue(TEXT("Online lookup is in progress"), F.Rewards->IsOnlineRewardLookupInProgress(Match1Hex));
	F.Rewards->NotifyLeftOnlineMatchEnd(Match1Hex);
	TestFalse(TEXT("Lookup cleared after leaving match end"), F.Rewards->IsOnlineRewardLookupInProgress(Match1Hex));
	F.Http->Queue.Reset();
	F.Rewards->CheckPendingMatchRewards();
	TestTrue(TEXT("First pending check after leaving returns empty"),
		F.Http->Reply(EDominonlineAccountRequest::PendingMatchRewards, TEXT("{\"rewards\":[]}")));
	TestTrue(TEXT("One follow-up pending check scheduled"), F.Rewards->HasScheduledPendingRewardCheckForTest());
	TestTrue(TEXT("Run follow-up pending check"), F.Rewards->RunPendingRewardCheckForTest());
	const FString SinglePending = FString::Printf(
		TEXT("{\"rewards\":[{\"id\":\"%s\",\"match_id\":\"%s\",\"coins\":5,\"xp\":15,\"created_at\":\"2026-11-29T12:05:00Z\"}]}"),
		*Event1, *Match1);
	TestTrue(TEXT("Follow-up finds delayed reward"), F.Http->Reply(EDominonlineAccountRequest::PendingMatchRewards, SinglePending));
	TestTrue(TEXT("Delayed reward claimed"), F.Http->Reply(EDominonlineAccountRequest::RewardClaim, ReceiptJson(Event1, Match1, 5, 15)));
	F.Profile(15, 130);
	TestEqual(TEXT("Follow-up announcement shows +5 coin"),
		F.Rewards->GetPendingRewardAnnouncement(),
		FString(TEXT("Əvvəlki matçdan mükafat: +5 coin")));

	// Logout cancels in-flight pending check cleanly; guest never queries pending rewards.
	F.Rewards->CheckPendingMatchRewards();
	TestEqual(TEXT("Pending request in flight"), F.Http->Queue.Num(), 1);
	auto Late = MoveTemp(F.Http->Queue[0]);
	F.Http->Queue.RemoveAt(0);
	F.Account->Logout();
	F.Http->Queue.Reset(); // Drain the fire-and-forget Logout HTTP request.
	Late.Complete({true, 200, SinglePending});
	TestTrue(TEXT("Late callback after logout sends no claim and clears announcement"),
		F.Http->Queue.IsEmpty() && F.Rewards->GetPendingRewardAnnouncement().IsEmpty());

	F.Account->SignInAsGuest();
	F.Rewards->CheckPendingMatchRewards();
	TestTrue(TEXT("Guest never calls PendingMatchRewards"), F.Http->Queue.IsEmpty());

	DominoText::SetLanguage(PreviousLang, FString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominonlineMatchEndLoadingTest, "Dominonline.Reward.Unit.MatchEndLoadingIndicator",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominonlineMatchEndLoadingTest::RunTest(const FString&)
{
	using namespace DominoRewardPendingTestInternal;
	const FString PreviousLang = DominoText::GetLanguage();
	DominoText::SetLanguage(TEXT("az"), FString());

	FFixture F;
	F.Ready();
	F.Rewards->RequestOnlineMatchReward(Match1Hex, false);
	TestTrue(TEXT("Online reward lookup is in progress"), F.Rewards->IsOnlineRewardLookupInProgress(Match1Hex));

	TStrongObjectPtr<UDominoMatchEndWidget> MatchEnd{NewObject<UDominoMatchEndWidget>(F.Owner.Get())};
	MatchEnd->SetOnlineRewardStateForTest(true, Match1Hex, F.Rewards.Get());
	TestTrue(TEXT("Match-end shows loading state while lookup runs"), MatchEnd->IsRewardLoadingVisibleForTest());
	TestEqual(TEXT("Loading label says Mükafat yüklənir…"),
		MatchEnd->GetRewardLoadingTextForTest(), FString(TEXT("Mükafat yüklənir…")));
	TestTrue(TEXT("Main menu button stays enabled while reward loads"), MatchEnd->IsMenuButtonEnabledForTest());

	// Finish lookup + auto-claim -> loading indicator disappears, menu stays enabled.
	TestTrue(TEXT("Lookup succeeds"), F.Http->Reply(EDominonlineAccountRequest::RewardLookup, LookupJson(Event1, Match1)));
	TestTrue(TEXT("Auto-claim succeeds"), F.Http->Reply(EDominonlineAccountRequest::RewardClaim, ReceiptJson(Event1, Match1, 5, 5)));
	F.Profile(5, 100);
	TestFalse(TEXT("Online reward lookup is no longer in progress"), F.Rewards->IsOnlineRewardLookupInProgress(Match1Hex));

	MatchEnd->SetOnlineRewardStateForTest(true, Match1Hex, F.Rewards.Get());
	TestFalse(TEXT("Match-end hides loading state once reward finishes"), MatchEnd->IsRewardLoadingVisibleForTest());
	TestTrue(TEXT("Main menu button remains enabled"), MatchEnd->IsMenuButtonEnabledForTest());

	DominoText::SetLanguage(PreviousLang, FString());
	return true;
}
#endif
