#include "Misc/AutomationTest.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineRewardSubsystem.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && !UE_BUILD_SHIPPING
namespace
{
	const FString PreviewUser = TEXT("11111111-1111-4111-8111-111111111111");

	class FPreviewStore : public IDominonlineSessionStore
	{
	public:
		FString Value;
		int32 SaveCount = 0;
		bool Load(FString& Out) override { Out = Value; return !Value.IsEmpty(); }
		bool Save(const FString& In) override { Value = In; ++SaveCount; return true; }
		bool Clear() override { Value.Empty(); return true; }
	};

	class FPreviewHttp : public IDominonlineAccountTransport
	{
		struct FPending { EDominonlineAccountRequest Kind; FDominonlineHttpCompletion Complete; };
		TArray<FPending> Queue;
	public:
		int32 SendCount = 0;
		TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Send(EDominonlineAccountRequest Kind, const FString&, const FString&, const FString&, FDominonlineHttpCompletion Complete) override
		{
			Queue.Add({Kind, MoveTemp(Complete)});
			++SendCount;
			return nullptr;
		}
		void Reply(const FString& Json)
		{
			if (Queue.IsEmpty()) return;
			auto Pending = MoveTemp(Queue[0]);
			Queue.RemoveAt(0);
			Pending.Complete({true, 200, Json});
		}
	};

	struct FPreviewFixture
	{
		TStrongObjectPtr<UGameInstance> Owner{NewObject<UGameInstance>()};
		TStrongObjectPtr<UDominonlineAccountSubsystem> Account{NewObject<UDominonlineAccountSubsystem>(Owner.Get())};
		TStrongObjectPtr<UDominonlineRewardSubsystem> Rewards{NewObject<UDominonlineRewardSubsystem>(Owner.Get())};
		TSharedRef<FPreviewHttp> Http = MakeShared<FPreviewHttp>();
		TSharedRef<FPreviewStore> Store = MakeShared<FPreviewStore>();

		FPreviewFixture()
		{
			Account->InstallTestServices(Http, Store);
			Rewards->InstallAccountForTest(Account.Get());
		}

		void MakeAccountReady()
		{
			Account->Login(TEXT("preview@example.invalid"), TEXT("fixture-password"));
			Http->Reply(FString::Printf(TEXT("{\"access_token\":\"preview.fixture.token\",\"refresh_token\":\"preview-fixture-refresh\",\"token_type\":\"bearer\",\"expires_in\":3600,\"user\":{\"id\":\"%s\"}}"), *PreviewUser));
			Http->Reply(FString::Printf(TEXT("[{\"id\":\"%s\",\"username\":\"preview_fixture\",\"display_name\":\"QA\",\"level\":5,\"xp\":425,\"coins\":2000}]"), *PreviewUser));
			Http->Reply(TEXT("\"player\""));
			Http->Reply(TEXT("[{\"level\":5,\"total_xp\":425,\"level_start_xp\":400,\"next_level\":6,\"next_level_xp\":500}]"));
		}
	};

	bool SameProfile(const FDominonlinePlayerProfile& A, const FDominonlinePlayerProfile& B)
	{
		return A.UserId == B.UserId && A.Username == B.Username && A.DisplayName == B.DisplayName &&
			A.Level == B.Level && A.XP == B.XP && A.Coins == B.Coins;
	}
	bool SameProgression(const FDominonlineLevelProgression& A, const FDominonlineLevelProgression& B)
	{
		return A.Level == B.Level && A.TotalXP == B.TotalXP && A.LevelStartXP == B.LevelStartXP &&
			A.bHasNextLevel == B.bHasNextLevel && A.NextLevel == B.NextLevel &&
			A.NextLevelXP == B.NextLevelXP && FMath::IsNearlyEqual(A.ProgressToNextLevel, B.ProgressToNextLevel);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRewardPreviewNoMutation,
	"Dominonline.RewardPreview.Unit.NoPersistentProfileMutation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FRewardPreviewNoMutation::RunTest(const FString&)
{
	FPreviewFixture Fixture;
	Fixture.MakeAccountReady();
	TestTrue(TEXT("Fixture account reached Ready"), Fixture.Account->IsReady());
	const FDominonlinePlayerProfile InitialProfile = Fixture.Account->GetProfile();
	const FDominonlineLevelProgression InitialProgression = Fixture.Account->GetProgression();
	const int32 InitialStoreWrites = Fixture.Store->SaveCount;
	const int32 InitialNetworkRequests = Fixture.Http->SendCount;

	struct FExpectedPreview
	{
		EDominonlineRewardPreviewKind Kind;
		int32 PlayerScore;
		int32 OpponentScore;
		int64 XP;
		int64 Coins;
		int32 Level;
		int64 ProgressXP;
	};
	const FExpectedPreview Expected[] = {
		{EDominonlineRewardPreviewKind::Victory, 107, 88, 50, 20, 1, 50},
		{EDominonlineRewardPreviewKind::Defeat, 88, 107, 20, 5, 1, 20},
		{EDominonlineRewardPreviewKind::LevelUp, 107, 88, 50, 20, 2, 40}
	};

	for (const FExpectedPreview& Item : Expected)
	{
		const FDominonlineRewardPreviewData Data = DominonlineRewardPreview::Build(Item.Kind);
		TestEqual(TEXT("Preview score is test data"), Data.PlayerScore, Item.PlayerScore);
		TestEqual(TEXT("Preview opposing score is test data"), Data.OpponentScore, Item.OpponentScore);
		TestEqual(TEXT("Preview XP award is test data"), Data.XPGained, Item.XP);
		TestEqual(TEXT("Preview Coin award is test data"), Data.CoinsGained, Item.Coins);
		TestEqual(TEXT("Preview resulting level is simulated"), Data.LevelAfter, Item.Level);
		TestEqual(TEXT("Preview progress is remainder within the displayed level"),
			static_cast<int64>(FMath::RoundToInt(Data.ProgressToNextLevel * 100.f)), Item.ProgressXP);
		if (Item.Kind == EDominonlineRewardPreviewKind::LevelUp)
		{
			TestEqual(TEXT("Level-up starts at the requested simulated XP"), Data.XPBefore, static_cast<int64>(90));
			TestEqual(TEXT("Level-up uses the actual pre-transition level range"), Data.NextLevelXPBefore - Data.LevelStartXPBefore, static_cast<int64>(100));
			TestEqual(TEXT("Level-up shows 60 XP remaining after overflow"), Data.XPRemainingToNextLevel, static_cast<int64>(60));
		}

		TestTrue(TEXT("Developer preview started"), Fixture.Rewards->StartDeveloperPreviewForTest(Item.Kind));
		TestTrue(TEXT("Preview mode is active"), Fixture.Rewards->IsDeveloperPreviewActive());
		TestEqual(TEXT("Reward state remains unchanged"), Fixture.Rewards->GetRewardState(), EDominonlineRewardState::Idle);
		TestTrue(TEXT("Persistent profile remains unchanged"), SameProfile(InitialProfile, Fixture.Account->GetProfile()));
		TestTrue(TEXT("Persistent XP progression remains unchanged"), SameProgression(InitialProgression, Fixture.Account->GetProgression()));
		TestEqual(TEXT("Preview issues no network request"), Fixture.Http->SendCount, InitialNetworkRequests);
		TestEqual(TEXT("Preview writes no session or SaveGame data"), Fixture.Store->SaveCount, InitialStoreWrites);

		Fixture.Rewards->ResetDeveloperPreview();
		Fixture.Rewards->ResetDeveloperPreview();
		TestFalse(TEXT("Reset is idempotent"), Fixture.Rewards->IsDeveloperPreviewActive());
		TestTrue(TEXT("Reset leaves profile untouched"), SameProfile(InitialProfile, Fixture.Account->GetProfile()));
	}
	return true;
}
#endif
