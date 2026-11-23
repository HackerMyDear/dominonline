// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "DominoQuickPlaySubsystem.h"
#include "DominoTelemetry.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"

namespace
{
	struct FMockQuickPlayCall
	{
		FString Method;
		FString Url;
		FString Token;
		FString Body;
		FDominoQuickPlayHttpCallback Callback;
	};

	class FMockQuickPlayTransport final : public IDominoQuickPlayTransport
	{
	public:
		TArray<FMockQuickPlayCall> Calls;

		virtual void Send(
			const FString& Method,
			const FString& Url,
			const FString& AccessToken,
			const FString& Body,
			FDominoQuickPlayHttpCallback Callback) override
		{
			Calls.Add({ Method, Url, AccessToken, Body, MoveTemp(Callback) });
		}

		virtual void CancelAll() override {}

		void RespondLast(int32 StatusCode, const FString& Body, bool bConnected = true)
		{
			if (Calls.IsEmpty()) return;
			auto Cb = MoveTemp(Calls.Last().Callback);
			if (Cb)
			{
				Cb({ bConnected, StatusCode, Body });
			}
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoQuickPlayUnitTest,
	"Dominonline.QuickPlay.Unit.StateMachineAndTransport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDominoQuickPlayUnitTest::RunTest(const FString& Parameters)
{
	UGameInstance* TestGI = NewObject<UGameInstance>();
	UDominoQuickPlaySubsystem* QP = NewObject<UDominoQuickPlaySubsystem>(TestGI);
	TSharedRef<FMockQuickPlayTransport> Mock = MakeShared<FMockQuickPlayTransport>();

	FString JoinedRoomId;
	QP->InstallTestTransport(
		Mock,
		TEXT("https://worker.example.com"),
		TEXT("jwt-test-token"),
		[&JoinedRoomId](const FString&, const FString& RoomId, const FString&) { JoinedRoomId = RoomId; });

	// 1. Happy path: join -> searching -> poll -> matched with 2 bots (2 humans = rewards enabled).
	DominoTelemetry::ResetForTest();
	TestTrue(TEXT("Quick Play starts"), QP->StartQuickPlay());
	TestEqual(TEXT("State is Joining"), QP->GetState(), EDominoQuickPlayState::Joining);
	TestEqual(TEXT("One join request sent"), Mock->Calls.Num(), 1);
	TestEqual(TEXT("POST /quickplay/join"), Mock->Calls[0].Method, FString(TEXT("POST")));
	TestTrue(TEXT("Join URL matches Contract A"), Mock->Calls[0].Url.EndsWith(TEXT("/quickplay/join")));

	Mock->RespondLast(200, TEXT("{\"ticket_id\":\"t-123\",\"status\":\"searching\"}"));
	TestEqual(TEXT("State is Searching"), QP->GetState(), EDominoQuickPlayState::Searching);
	TestEqual(TEXT("Ticket ID stored"), QP->GetTicketId(), FString(TEXT("t-123")));

	// Tick 2s -> polls GET /quickplay/status?ticket=t-123
	QP->TickForTest(2.0);
	TestEqual(TEXT("Poll request sent"), Mock->Calls.Num(), 2);
	TestEqual(TEXT("GET status"), Mock->Calls[1].Method, FString(TEXT("GET")));
	TestTrue(TEXT("Status URL has ticket query"), Mock->Calls[1].Url.EndsWith(TEXT("/quickplay/status?ticket=t-123")));

	Mock->RespondLast(200, TEXT("{\"status\":\"searching\",\"waited_s\":4}"));
	TestEqual(TEXT("Waited seconds updated from server"), QP->GetWaitedSeconds(), 4);

	// Tick 2s -> matched with 2 bots
	QP->TickForTest(2.0);
	Mock->RespondLast(200, TEXT("{\"status\":\"matched\",\"room_id\":\"room-qp-42\",\"bot_seats\":[1,3],\"join\":{}}"));
	TestEqual(TEXT("State is Matched"), QP->GetState(), EDominoQuickPlayState::Matched);
	TestEqual(TEXT("Joined room id matches"), JoinedRoomId, FString(TEXT("room-qp-42")));
	TestEqual(TEXT("2 bot seats parsed"), QP->GetActiveBotSeats().Num(), 2);
	TestFalse(TEXT("2 humans -> rewards still enabled"), QP->IsBotOnlyNoRewardMatch());

	const TArray<FString> MatchedEvents = DominoTelemetry::GetSnapshotForTest().Events;
	TestTrue(TEXT("quickplay_start logged"), MatchedEvents.ContainsByPredicate([](const FString& E) { return E.StartsWith(TEXT("quickplay_start:")); }));
	TestTrue(TEXT("quickplay_matched logged"), MatchedEvents.ContainsByPredicate([](const FString& E) { return E.Contains(TEXT("quickplay_matched:waited_s=4;bots=2")); }));

	// 2. 1 human + 3 bots -> no reward match.
	TestTrue(TEXT("3 bots -> no reward"), UDominoQuickPlaySubsystem::IsBotOnlyNoRewardMatch({ 1, 2, 3 }));
	TestFalse(TEXT("2 bots -> reward allowed"), UDominoQuickPlaySubsystem::IsBotOnlyNoRewardMatch({ 1, 3 }));

	// 3. Cancel flow.
	QP->ResetToIdle();
	DominoTelemetry::ResetForTest();
	QP->StartQuickPlay();
	Mock->RespondLast(200, TEXT("{\"ticket_id\":\"t-cancel\",\"status\":\"searching\"}"));
	QP->CancelQuickPlay();
	TestEqual(TEXT("State is Cancelling"), QP->GetState(), EDominoQuickPlayState::Cancelling);
	TestTrue(TEXT("Cancel URL matches Contract A"), Mock->Calls.Last().Url.EndsWith(TEXT("/quickplay/cancel")));
	Mock->RespondLast(200, TEXT("{\"status\":\"cancelled\"}"));
	TestEqual(TEXT("State returns to Idle after cancel"), QP->GetState(), EDominoQuickPlayState::Idle);
	TestTrue(TEXT("quickplay_cancel logged"), DominoTelemetry::GetSnapshotForTest().Events.ContainsByPredicate(
		[](const FString& E) { return E.StartsWith(TEXT("quickplay_cancel:")); }));

	// 4. Busy response.
	QP->StartQuickPlay();
	Mock->RespondLast(200, TEXT("{\"status\":\"busy\"}"));
	TestEqual(TEXT("Busy sets Failed state"), QP->GetState(), EDominoQuickPlayState::Failed);
	TestFalse(TEXT("Busy status message is non-empty"), QP->GetStatusMessage().IsEmpty());

	// 5. Expired response.
	QP->ResetToIdle();
	QP->StartQuickPlay();
	Mock->RespondLast(200, TEXT("{\"ticket_id\":\"t-exp\",\"status\":\"searching\"}"));
	QP->TickForTest(2.0);
	Mock->RespondLast(200, TEXT("{\"status\":\"expired\"}"));
	TestEqual(TEXT("Expired sets Failed state"), QP->GetState(), EDominoQuickPlayState::Failed);

	// 6. HTTP 404 (QUICKPLAY=off) disables Quick Play availability.
	QP->ResetToIdle();
	TestTrue(TEXT("Available before 404"), QP->IsQuickPlayAvailable());
	QP->StartQuickPlay();
	Mock->RespondLast(404, TEXT("{\"error\":\"not_found\"}"));
	TestEqual(TEXT("404 sets Failed state"), QP->GetState(), EDominoQuickPlayState::Failed);
	TestTrue(TEXT("Server 404 flag set"), QP->IsServerDisabled404());
	TestFalse(TEXT("Quick Play disabled after 404"), QP->IsQuickPlayAvailable());

	// 7. CVar dom.QuickPlay=0 disables Quick Play availability.
	QP->ResetServerDisabledForTest();
	TestTrue(TEXT("Available when CVar=1"), QP->IsQuickPlayAvailable());
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("dom.QuickPlay")))
	{
		const int32 Prev = Var->GetInt();
		Var->Set(0);
		TestFalse(TEXT("Disabled when dom.QuickPlay=0"), QP->IsQuickPlayAvailable());
		Var->Set(Prev);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoQuickPlayWave6Test, "Dominonline.QuickPlay.Wave6.Admission",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDominoQuickPlayWave6Test::RunTest(const FString&)
{
    auto* QP = NewObject<UDominoQuickPlaySubsystem>(NewObject<UGameInstance>());
    auto Mock = MakeShared<FMockQuickPlayTransport>();
    QP->InstallTestTransport(Mock, TEXT("https://worker.example.com"), TEXT("token"));
    QP->StartQuickPlay();
    QP->TickForTest(90.0);
    TestEqual(TEXT("Joining expires after 90 seconds"), QP->GetState(), EDominoQuickPlayState::Failed);
    QP->StartQuickPlay();
    Mock->RespondLast(401, TEXT("{}"));
    TestEqual(TEXT("Unavailable refresh fails"), QP->GetState(), EDominoQuickPlayState::Failed);
    QP->StartQuickPlay();
    Mock->RespondLast(200, TEXT("{\"status\":\"matched\",\"room_id\":\"match\"}"));
    TestEqual(TEXT("A rejected room handoff fails"), QP->GetState(), EDominoQuickPlayState::Failed);
    QP->ResetToIdle();
    return true;
}
#endif
