#if WITH_DEV_AUTOMATION_TESTS

#include "DominoActiveMatchSubsystem.h"
#include "DominoText.h"
#include "DominoTransportProtocol.h"
#include "DominoTransportSubsystem.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

namespace
{
	struct FMockActiveMatchCall
	{
		FString Method;
		FString Path;
		FString Body;
		FDominoActiveMatchHttpCallback Callback;
	};

	class FMockActiveMatchTransport final : public IDominoActiveMatchTransport
	{
	public:
		TArray<FMockActiveMatchCall> Calls;
		int32 CancelCount = 0;

		virtual void Send(
			const FString& Method,
			const FString& Path,
			const FString& Body,
			FDominoActiveMatchHttpCallback Callback) override
		{
			Calls.Add({ Method, Path, Body, MoveTemp(Callback) });
		}

		virtual void CancelAll() override
		{
			++CancelCount;
		}

		void RespondLast(int32 StatusCode, const FString& Body = FString(), bool bConnected = true)
		{
			if (Calls.IsEmpty()) return;
			FDominoActiveMatchHttpCallback Cb = MoveTemp(Calls.Last().Callback);
			if (Cb)
			{
				Cb({ bConnected, StatusCode, Body });
			}
		}
	};

	FString BuildMinimalPlayingSnapshot(const FString& MatchId, const FString& Status)
	{
		return FString::Printf(
			TEXT("{\"v\":1,\"type\":\"snapshot\",\"matchId\":\"%s\",\"stateVersion\":3,\"serverTime\":1700000000000,\"payload\":{\"seat\":0,\"hand\":[],\"public\":{\"id\":\"%s\",\"version\":3,\"status\":\"%s\",\"ownerSeat\":0,\"players\":[{\"seat\":0,\"ready\":true}],\"board\":[],\"ends\":null,\"handCounts\":[0,0,0,0],\"turn\":null,\"deadline\":null,\"requiredDouble\":null,\"opening\":false,\"setScores\":[0,0],\"matchWins\":[0,0],\"target\":6,\"round\":1,\"lastRound\":null,\"continued\":null,\"winner\":null,\"completedAt\":null,\"vote\":null,\"voteDeadline\":null}}}"),
			*MatchId,
			*MatchId,
			*Status);
	}
}

struct FDominoActiveMatchTestAccessor
{
	static void SetupConnectedCloudMatch(
		UDominoTransportSubsystem* Transport,
		const FString& MatchId,
		const FString& Status,
		TArray<FString>& OutSentFrames)
	{
		Transport->bTestCloudSessionActive = true;
		Transport->ConnectionOwner = TEXT("00000000-0000-4000-8000-000000000001");
		Transport->BaseUrl = TEXT("https://worker.example.com");
		Transport->MatchId = MatchId;
		Transport->Mode = EDominoTransportMode::CloudflareWebSocket;
		Transport->bOnlineFlow = true;
		Transport->bHasConnected = true;
		Transport->State = EDominoTransportState::Connected;
		Transport->ForegroundProbeDeadline = 0.0;
		Transport->bSnapshotRequested = false;
		Transport->MatchViewModel.Clear();
		Transport->TestSocketSendHook = [&OutSentFrames](const FString& Frame) { OutSentFrames.Add(Frame); };
		Transport->ProcessInboundFrame(BuildMinimalPlayingSnapshot(MatchId, Status));
	}

	static void TriggerForeground(UDominoTransportSubsystem* Transport)
	{
		Transport->HandleApplicationEnteredForeground();
	}

	static double GetProbeDeadline(const UDominoTransportSubsystem* Transport)
	{
		return Transport->ForegroundProbeDeadline;
	}

	static void SetProbeDeadline(UDominoTransportSubsystem* Transport, double Value)
	{
		Transport->ForegroundProbeDeadline = Value;
	}

	static bool ReceiveFrame(UDominoTransportSubsystem* Transport, const FString& Frame)
	{
		return Transport->ProcessInboundFrame(Frame);
	}
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoActiveMatchParseTest,
	"Dominonline.ActiveMatch.Unit.ParseResponse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDominoActiveMatchParseTest::RunTest(const FString&)
{
	const FString ValidId = TEXT("0123456789abcdef0123456789abcdef");
	FDominoActiveMatchInfo Info;
	bool bHasActive = true;

	TestTrue(TEXT("204 parses as no active match"),
		UDominoActiveMatchSubsystem::ParseActiveMatchResponse(204, FString(), Info, bHasActive));
	TestFalse(TEXT("204 hasActive is false"), bHasActive);
	TestFalse(TEXT("204 info is invalid"), Info.bValid);

	const FString QuickPlayJson = FString::Printf(
		TEXT("{\"v\":1,\"type\":\"active_match\",\"matchId\":\"%s\",\"mode\":\"quickplay\",\"status\":\"playing\",\"seat\":2}"),
		*ValidId);
	TestTrue(TEXT("Valid Quick Play response parses"),
		UDominoActiveMatchSubsystem::ParseActiveMatchResponse(200, QuickPlayJson, Info, bHasActive));
	TestTrue(TEXT("Quick Play hasActive"), bHasActive);
	TestTrue(TEXT("Quick Play info valid"), Info.bValid);
	TestEqual(TEXT("MatchId"), Info.MatchId, ValidId);
	TestEqual(TEXT("Mode"), Info.Mode, FString(TEXT("quickplay")));
	TestEqual(TEXT("Status"), Info.Status, FString(TEXT("playing")));
	TestEqual(TEXT("Seat"), Info.Seat, 2);

	const FString OnlineNullSeatJson = FString::Printf(
		TEXT("{\"v\":1,\"type\":\"active_match\",\"matchId\":\"%s\",\"mode\":\"online\",\"status\":\"waiting\",\"seat\":null}"),
		*ValidId);
	TestTrue(TEXT("Online lobby with null seat parses"),
		UDominoActiveMatchSubsystem::ParseActiveMatchResponse(200, OnlineNullSeatJson, Info, bHasActive));
	TestTrue(TEXT("Online lobby hasActive"), bHasActive);
	TestEqual(TEXT("Null seat maps to INDEX_NONE"), Info.Seat, INDEX_NONE);

	// Reject terminal statuses, invalid match IDs, unknown modes, invalid seats, and error HTTP codes.
	TestFalse(TEXT("Rejects completed status"),
		UDominoActiveMatchSubsystem::ParseActiveMatchResponse(200,
			FString::Printf(TEXT("{\"v\":1,\"type\":\"active_match\",\"matchId\":\"%s\",\"mode\":\"quickplay\",\"status\":\"completed\",\"seat\":0}"), *ValidId),
			Info, bHasActive));
	TestFalse(TEXT("Rejects abandoned status"),
		UDominoActiveMatchSubsystem::ParseActiveMatchResponse(200,
			FString::Printf(TEXT("{\"v\":1,\"type\":\"active_match\",\"matchId\":\"%s\",\"mode\":\"friends_vs_bots\",\"status\":\"abandoned\",\"seat\":0}"), *ValidId),
			Info, bHasActive));
	TestFalse(TEXT("Rejects invalid matchId"),
		UDominoActiveMatchSubsystem::ParseActiveMatchResponse(200,
			TEXT("{\"v\":1,\"type\":\"active_match\",\"matchId\":\"BAD_ID\",\"mode\":\"online\",\"status\":\"playing\",\"seat\":0}"),
			Info, bHasActive));
	TestFalse(TEXT("Rejects unknown mode"),
		UDominoActiveMatchSubsystem::ParseActiveMatchResponse(200,
			FString::Printf(TEXT("{\"v\":1,\"type\":\"active_match\",\"matchId\":\"%s\",\"mode\":\"tournament\",\"status\":\"playing\",\"seat\":0}"), *ValidId),
			Info, bHasActive));
	TestFalse(TEXT("Rejects seat out of range"),
		UDominoActiveMatchSubsystem::ParseActiveMatchResponse(200,
			FString::Printf(TEXT("{\"v\":1,\"type\":\"active_match\",\"matchId\":\"%s\",\"mode\":\"online\",\"status\":\"playing\",\"seat\":4}"), *ValidId),
			Info, bHasActive));
	TestFalse(TEXT("Rejects 500 error"),
		UDominoActiveMatchSubsystem::ParseActiveMatchResponse(500, QuickPlayJson, Info, bHasActive));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoActiveMatchLifecycleTest,
	"Dominonline.ActiveMatch.Unit.LifecycleAndDismiss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDominoActiveMatchLifecycleTest::RunTest(const FString&)
{
	UGameInstance* TestGI = NewObject<UGameInstance>();
	UDominoActiveMatchSubsystem* Subsystem = NewObject<UDominoActiveMatchSubsystem>(TestGI);
	TSharedRef<FMockActiveMatchTransport> Mock = MakeShared<FMockActiveMatchTransport>();

	FString RejoinedId, RejoinedMode;
	bool bRejoinResult = true;
	Subsystem->InstallTestTransport(Mock, [&](const FString& Id, const FString& Mode)
	{
		RejoinedId = Id;
		RejoinedMode = Mode;
		return bRejoinResult;
	});

	// Rising edge into main menu triggers GET /my-active-match.
	Subsystem->TickForTest();
	TestEqual(TEXT("Initial check sent"), Mock->Calls.Num(), 1);
	TestEqual(TEXT("GET verb"), Mock->Calls[0].Method, FString(TEXT("GET")));
	TestEqual(TEXT("GET path"), Mock->Calls[0].Path, FString(TEXT("/my-active-match")));

	const FString MatchId = TEXT("abcdef0123456789abcdef0123456789");
	const FString ActiveJson = FString::Printf(
		TEXT("{\"v\":1,\"type\":\"active_match\",\"matchId\":\"%s\",\"mode\":\"friends_vs_bots\",\"status\":\"playing\",\"seat\":2}"),
		*MatchId);
	Mock->RespondLast(200, ActiveJson);
	TestTrue(TEXT("Active match populated"), Subsystem->HasActiveMatch());
	TestEqual(TEXT("Active match ID"), Subsystem->GetActiveMatch().MatchId, MatchId);
	TestEqual(TEXT("Active match mode"), Subsystem->GetActiveMatch().Mode, FString(TEXT("friends_vs_bots")));
	TestEqual(TEXT("Active match seat"), Subsystem->GetActiveMatch().Seat, 2);

	// Rejoin failure clears busy state and surfaces a status message.
	bRejoinResult = false;
	TestFalse(TEXT("Failed rejoin returns false"), Subsystem->RejoinActiveMatch());
	TestFalse(TEXT("Not busy after failed rejoin"), Subsystem->IsBusy());
	TestFalse(TEXT("Error status populated"), Subsystem->GetStatusMessage().IsEmpty());

	// Dismiss clears immediately and calls POST /my-active-match/leave.
	Subsystem->DismissActiveMatch();
	TestFalse(TEXT("Active match cleared on dismiss"), Subsystem->HasActiveMatch());
	TestEqual(TEXT("Leave request sent"), Mock->Calls.Num(), 2);
	TestEqual(TEXT("POST verb"), Mock->Calls[1].Method, FString(TEXT("POST")));
	TestEqual(TEXT("POST leave path"), Mock->Calls[1].Path, FString(TEXT("/my-active-match/leave")));
	TestTrue(TEXT("Leave body includes matchId"), Mock->Calls[1].Body.Contains(MatchId));
	Mock->RespondLast(200, TEXT("{\"v\":1,\"type\":\"active_match_left\",\"cleared\":true}"));
	TestFalse(TEXT("Not busy after leave response"), Subsystem->IsBusy());

	// Foreground check returning the same dismissed matchId is ignored.
	Subsystem->HandleForegroundForTest();
	TestEqual(TEXT("Foreground triggered fresh GET"), Mock->Calls.Num(), 3);
	Mock->RespondLast(200, ActiveJson);
	TestFalse(TEXT("Dismissed match stays suppressed"), Subsystem->HasActiveMatch());

	// A 204 clears suppression, then a new match can be rejoined.
	Subsystem->HandleForegroundForTest();
	Mock->RespondLast(204);
	Subsystem->HandleForegroundForTest();
	const FString SecondMatchId = TEXT("11111111222222223333333344444444");
	Mock->RespondLast(200, FString::Printf(
		TEXT("{\"v\":1,\"type\":\"active_match\",\"matchId\":\"%s\",\"mode\":\"quickplay\",\"status\":\"playing\",\"seat\":1}"),
		*SecondMatchId));
	TestTrue(TEXT("Second active match shown"), Subsystem->HasActiveMatch());

	bRejoinResult = true;
	TestTrue(TEXT("Rejoin succeeds"), Subsystem->RejoinActiveMatch());
	TestEqual(TEXT("Rejoined matchId"), RejoinedId, SecondMatchId);
	TestEqual(TEXT("Rejoined mode"), RejoinedMode, FString(TEXT("quickplay")));

	// Logout clears all active match state.
	Subsystem->SetTestMenuReady(false, true);
	TestFalse(TEXT("State cleared on sign-out"), Subsystem->HasActiveMatch());
	TestFalse(TEXT("Not busy after sign-out"), Subsystem->IsBusy());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoForegroundProbeTest,
	"Dominonline.ActiveMatch.Unit.ForegroundLivenessProbe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDominoForegroundProbeTest::RunTest(const FString&)
{
	UGameInstance* TestGI = NewObject<UGameInstance>();
	UDominoTransportSubsystem* Transport = NewObject<UDominoTransportSubsystem>(TestGI);
	const FString MatchId = TEXT("0123456789abcdef0123456789abcdef");
	TArray<FString> SentFrames;

	// 1. Disconnected / UDP foreground is a no-op.
	FDominoActiveMatchTestAccessor::TriggerForeground(Transport);
	TestEqual(TEXT("No frames sent while disconnected"), SentFrames.Num(), 0);
	TestEqual(TEXT("No probe deadline while disconnected"), FDominoActiveMatchTestAccessor::GetProbeDeadline(Transport), 0.0);

	// 2. Connected Cloudflare match -> foreground sends ping + get_snapshot and arms 5s timer.
	FDominoActiveMatchTestAccessor::SetupConnectedCloudMatch(Transport, MatchId, TEXT("playing"), SentFrames);
	FDominoActiveMatchTestAccessor::TriggerForeground(Transport);
	TestEqual(TEXT("Sent ping and get_snapshot"), SentFrames.Num(), 2);
	if (SentFrames.Num() == 2)
	{
		TestEqual(TEXT("First frame is ping"), SentFrames[0], FString(TEXT("ping")));
		TestEqual(TEXT("Second frame is get_snapshot"), SentFrames[1], DominoTransportProtocol::BuildGetSnapshotMessage());
	}
	TestTrue(TEXT("Probe deadline armed"), FDominoActiveMatchTestAccessor::GetProbeDeadline(Transport) > FPlatformTime::Seconds());

	// Rapid duplicate foreground does not spam duplicate frames.
	FDominoActiveMatchTestAccessor::TriggerForeground(Transport);
	TestEqual(TEXT("No duplicate probe while in flight"), SentFrames.Num(), 2);

	// 3. Receiving pong clears the liveness deadline and stays Connected.
	TestTrue(TEXT("Pong processed"), FDominoActiveMatchTestAccessor::ReceiveFrame(Transport, TEXT("pong")));
	TestEqual(TEXT("Probe deadline cleared on pong"), FDominoActiveMatchTestAccessor::GetProbeDeadline(Transport), 0.0);
	TestEqual(TEXT("Remains Connected"), Transport->GetTransportState(), EDominoTransportState::Connected);

	// 4. Expiring the 5s probe deadline with no server message triggers ReconnectOnline -> MatchRecoveryPending.
	FDominoActiveMatchTestAccessor::TriggerForeground(Transport);
	TestTrue(TEXT("Probe re-armed"), FDominoActiveMatchTestAccessor::GetProbeDeadline(Transport) > 0.0);
	FDominoActiveMatchTestAccessor::SetProbeDeadline(Transport, FPlatformTime::Seconds() - 0.1);
	Transport->TickOnlineRecovery();
	TestEqual(TEXT("Probe deadline cleared on timeout"), FDominoActiveMatchTestAccessor::GetProbeDeadline(Transport), 0.0);
	TestEqual(TEXT("Reconnect started"), Transport->GetTransportState(), EDominoTransportState::MatchRecoveryPending);
	TestEqual(TEXT("Error code set to connection_closed"), Transport->GetLastNetworkErrorCode(), FString(TEXT("connection_closed")));

	// 5. Completed match does not probe on foreground.
	SentFrames.Reset();
	FDominoActiveMatchTestAccessor::SetupConnectedCloudMatch(Transport, MatchId, TEXT("completed"), SentFrames);
	FDominoActiveMatchTestAccessor::TriggerForeground(Transport);
	TestEqual(TEXT("No probe on completed match"), SentFrames.Num(), 0);
	TestEqual(TEXT("No probe deadline on completed match"), FDominoActiveMatchTestAccessor::GetProbeDeadline(Transport), 0.0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDominoActiveMatchLocalizationTest,
	"Dominonline.ActiveMatch.Unit.LocalizationCatalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDominoActiveMatchLocalizationTest::RunTest(const FString&)
{
	const FString PreviousLanguage = DominoText::GetLanguage();
	DominoText::SetLanguage(TEXT("az"), FString());

	const TArray<TPair<FString, FString>> Expected = {
		{ TEXT("You have an active match"), TEXT("Davam edən matçın var") },
		{ TEXT("Return"), TEXT("Qayıt") },
		{ TEXT("Dismiss"), TEXT("İmtina") },
		{ TEXT("Returning to match…"), TEXT("Matça qayıdılır…") },
		{ TEXT("Could not return to match."), TEXT("Matça qayıtmaq mümkün olmadı.") },
	};
	for (const auto& Pair : Expected)
	{
		TestTrue(FString::Printf(TEXT("Catalog contains '%s'"), *Pair.Key), DominoText::HasTranslation(Pair.Key));
		const FString Translated = DominoText::String(Pair.Key);
		TestEqual(FString::Printf(TEXT("Azerbaijani translation for '%s'"), *Pair.Key), Translated, Pair.Value);
		TestFalse(FString::Printf(TEXT("No corrupted '?' in '%s'"), *Pair.Key), Translated.Contains(TEXT("?")));
	}

	DominoText::SetLanguage(PreviousLanguage, FString());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
