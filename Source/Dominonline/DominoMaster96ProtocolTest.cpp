#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

#include "DominoMatchViewModel.h"
#include "DominoMockMatch.h"
#include "DominoPresentationState.h"
#include "DominoTransportProtocol.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	constexpr const TCHAR* Master96MatchId = TEXT("0123456789abcdef0123456789abcdef");

	TSharedPtr<FJsonObject> ParseMaster96Object(const FString& Json)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		return FJsonSerializer::Deserialize(Reader, Object) ? Object : nullptr;
	}

	FString WriteMaster96Object(const TSharedRef<FJsonObject>& Object)
	{
		FString Json;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
		FJsonSerializer::Serialize(Object, Writer);
		return Json;
	}

	TArray<TSharedPtr<FJsonValue>> MakeSafeResolvedPlayers()
	{
		const int32 Pips[4] = {0, 3, 5, 7};
		TArray<TSharedPtr<FJsonValue>> Players;
		for (int32 Seat = 0; Seat < 4; ++Seat)
		{
			TSharedRef<FJsonObject> Player = MakeShared<FJsonObject>();
			Player->SetNumberField(TEXT("seat"), Seat);
			Player->SetNumberField(TEXT("pips"), Pips[Seat]);
			Player->SetNumberField(TEXT("points"), Seat == 0 ? 10 : Pips[Seat]);
			Players.Add(MakeShared<FJsonValueObject>(Player));
		}
		return Players;
	}

	bool SetSafeResolvedPlayers(const TSharedPtr<FJsonObject>& Frame)
	{
		if (!Frame.IsValid()) return false;
		TSharedPtr<FJsonObject> PublicOrPatch;
		FString Type;
		if (!Frame->TryGetStringField(TEXT("type"), Type)) return false;
		if (Type == TEXT("event")) PublicOrPatch = Frame->GetObjectField(TEXT("patch"));
		else
		{
			const TSharedPtr<FJsonObject> Payload = Frame->GetObjectField(TEXT("payload"));
			PublicOrPatch = Payload.IsValid() ? Payload->GetObjectField(TEXT("public")) : nullptr;
		}
		if (!PublicOrPatch.IsValid()) return false;
		const TSharedPtr<FJsonObject> LastRound = PublicOrPatch->GetObjectField(TEXT("lastRound"));
		if (!LastRound.IsValid()) return false;
		LastRound->SetArrayField(TEXT("players"), MakeSafeResolvedPlayers());
		return true;
	}

	bool AddSyntheticRawHand(const TSharedPtr<FJsonObject>& Frame)
	{
		if (!SetSafeResolvedPlayers(Frame)) return false;
		FString Type;
		Frame->TryGetStringField(TEXT("type"), Type);
		const TSharedPtr<FJsonObject> PublicOrPatch = Type == TEXT("event")
			? Frame->GetObjectField(TEXT("patch"))
			: Frame->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("public"));
		const TArray<TSharedPtr<FJsonValue>>* Players = nullptr;
		if (!PublicOrPatch.IsValid() || !PublicOrPatch->GetObjectField(TEXT("lastRound"))->TryGetArrayField(TEXT("players"), Players) ||
			!Players || !Players->IsValidIndex(1)) return false;
		const TSharedPtr<FJsonObject> Player = (*Players)[1].IsValid() ? (*Players)[1]->AsObject() : nullptr;
		if (!Player.IsValid()) return false;
		TArray<TSharedPtr<FJsonValue>> SyntheticHand;
		SyntheticHand.Add(MakeShared<FJsonValueNumber>(1));
		Player->SetArrayField(TEXT("hand"), MoveTemp(SyntheticHand));
		return true;
	}

	bool ValidateMaster96Frame(const TSharedPtr<FJsonObject>& Frame, FString& OutType, TSharedPtr<FJsonObject>& OutMessage)
	{
		FString Error;
		return Frame.IsValid() && DominoTransportProtocol::ValidateInboundMessage(
			WriteMaster96Object(Frame.ToSharedRef()), Master96MatchId, OutMessage, OutType, Error);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster96PublicRoundPrivacy,
	"Dominonline.Master9_6.Unit.PublicRoundPrivacy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FMaster96PublicRoundPrivacy::RunTest(const FString&)
{
	FDominoMockMatch Mock;
	TestTrue(TEXT("Fixture initializes"), Mock.Reset());
	FString LegalMove;
	FString Pass;
	FString RoundCompleted;
	TestTrue(TEXT("Fixture advances to a resolved round"), Mock.AdvanceLegalMove(LegalMove) && Mock.AdvancePass(Pass) && Mock.CompleteRound(RoundCompleted));

	TSharedRef<FJsonObject> LeaveAction = MakeShared<FJsonObject>();
	LeaveAction->SetStringField(TEXT("type"), TEXT("leave_match"));
	FString LeaveEnvelope;
	FString LeaveError;
	TestTrue(TEXT("Lobby leave uses the backend's strict action contract"),
		DominoTransportProtocol::BuildActionEnvelope(Master96MatchId, 0, TEXT("11111111111111111111111111111111"), LeaveAction, LeaveEnvelope, LeaveError));
	const TSharedPtr<FJsonObject> ParsedLeave = ParseMaster96Object(LeaveEnvelope);
	const TSharedPtr<FJsonObject> LeavePayload = ParsedLeave.IsValid() ? ParsedLeave->GetObjectField(TEXT("action")) : nullptr;
	FString LeaveType;
	TestTrue(TEXT("Lobby leave sends no client-defined fields"),
		LeavePayload.IsValid() && LeavePayload->Values.Num() == 1 && LeavePayload->TryGetStringField(TEXT("type"), LeaveType) && LeaveType == TEXT("leave_match"));

	TSharedPtr<FJsonObject> SafeSnapshot = ParseMaster96Object(Mock.BuildSnapshot());
	TestTrue(TEXT("A redacted four-player round summary can be constructed"), SetSafeResolvedPlayers(SafeSnapshot));
	FString Type;
	TSharedPtr<FJsonObject> Parsed;
	TestTrue(TEXT("Snapshot accepts only seat, points, and pips summaries"), ValidateMaster96Frame(SafeSnapshot, Type, Parsed));

	FDominoMatchViewModel SnapshotModel;
	FString ModelError;
	TestEqual(TEXT("Safe snapshot reaches the view model"), SnapshotModel.ApplySnapshot(Parsed, Master96MatchId, ModelError), EDominoMatchViewApplyResult::Applied);
	TestEqual(TEXT("Authenticated local private hand remains available"), SnapshotModel.GetView().PrivateHand.Num(), 6);
	TestEqual(TEXT("All four public score summaries are retained"), SnapshotModel.GetView().ResolvedHands.Num(), 4);
	FDominoPresentationState Presentation;
	Presentation.FromWorker(SnapshotModel.GetView(), true);
	TestEqual(TEXT("Presentation shows four resolved-player summaries"), Presentation.LastHandResult.Summary.Players.Num(), 4);
	TestTrue(TEXT("Presentation never receives an opponent's final tiles"), Presentation.LastHandResult.Summary.Players[1].RemainingTiles.IsEmpty());
	TestFalse(TEXT("Presentation cannot infer lone-double-blank from public data"), Presentation.LastHandResult.Summary.Players[0].bLoneDoubleBlank);

	TSharedPtr<FJsonObject> RawSnapshot = ParseMaster96Object(Mock.BuildSnapshot());
	TestTrue(TEXT("Synthetic raw-hand snapshot is constructed"), AddSyntheticRawHand(RawSnapshot));
	TSharedPtr<FJsonObject> Ignored;
	TestFalse(TEXT("Public raw hand is rejected before snapshot application"), ValidateMaster96Frame(RawSnapshot, Type, Ignored));
	FDominoMatchViewModel DirectModel;
	TestEqual(TEXT("View model also fails closed if validation is bypassed"), DirectModel.ApplySnapshot(RawSnapshot, Master96MatchId, ModelError), EDominoMatchViewApplyResult::Rejected);

	TSharedPtr<FJsonObject> RawEvent = ParseMaster96Object(RoundCompleted);
	TestTrue(TEXT("Synthetic raw-hand event is constructed"), AddSyntheticRawHand(RawEvent));
	TestFalse(TEXT("Public raw hand is rejected from an event patch"), ValidateMaster96Frame(RawEvent, Type, Ignored));

	for (const FString& FrameJson : {LegalMove, Pass})
	{
		TSharedPtr<FJsonObject> Event = ParseMaster96Object(FrameJson);
		TestTrue(TEXT("Pre-resolution event validates"), ValidateMaster96Frame(Event, Type, Parsed));
	}
	TSharedPtr<FJsonObject> SafeEvent = ParseMaster96Object(RoundCompleted);
	TestTrue(TEXT("Redacted event summary is constructed"), SetSafeResolvedPlayers(SafeEvent));
	TestTrue(TEXT("Redacted event summary validates"), ValidateMaster96Frame(SafeEvent, Type, Parsed));
	const TSharedPtr<FJsonObject>* SafePatch = nullptr;
	const TSharedPtr<FJsonObject>* SafeLastRound = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* EventPlayers = nullptr;
	const bool bHasSafeEventPlayers = Parsed.IsValid() && Parsed->TryGetObjectField(TEXT("patch"), SafePatch) &&
		SafePatch && SafePatch->IsValid() && (*SafePatch)->TryGetObjectField(TEXT("lastRound"), SafeLastRound) &&
		SafeLastRound && SafeLastRound->IsValid() && (*SafeLastRound)->TryGetArrayField(TEXT("players"), EventPlayers) &&
		EventPlayers && EventPlayers->Num() == 4;
	TestTrue(TEXT("Redacted event keeps four public score summaries"), bHasSafeEventPlayers);
	bool bEventContainsOnlyPublicSummaries = bHasSafeEventPlayers;
	if (bEventContainsOnlyPublicSummaries)
	{
		for (const TSharedPtr<FJsonValue>& Value : *EventPlayers)
		{
			const TSharedPtr<FJsonObject> Player = Value.IsValid() ? Value->AsObject() : nullptr;
			bEventContainsOnlyPublicSummaries = Player.IsValid() && Player->Values.Num() == 3 &&
				Player->HasField(TEXT("seat")) && Player->HasField(TEXT("points")) &&
				Player->HasField(TEXT("pips")) && !Player->HasField(TEXT("hand"));
			if (!bEventContainsOnlyPublicSummaries) break;
		}
	}
	TestTrue(TEXT("Redacted event never contains a resolved raw hand"), bEventContainsOnlyPublicSummaries);
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaster96RoomModePatchAccepted,
	"Dominonline.Master9_6.Unit.RoomModePatchAccepted",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMaster96RoomModePatchAccepted::RunTest(const FString&)
{
	// Friends-vs-bots start and Quick Play bot backfill broadcast bot_seats in an event patch.
	auto Event = [](const TCHAR* PatchJson)
	{
		return FString::Printf(TEXT("{\"v\":1,\"type\":\"event\",\"matchId\":\"%s\",\"stateVersion\":7,\"moveId\":null,\"serverTime\":1,\"patch\":%s}"),
			Master96MatchId, PatchJson);
	};
	TSharedPtr<FJsonObject> Message; FString Type, Error;
	TestTrue(TEXT("bot_seats patch is accepted"), DominoTransportProtocol::ValidateInboundMessage(
		Event(TEXT("{\"version\":7,\"status\":\"lobby_ready\",\"bot_seats\":[1,3]}")), Master96MatchId, Message, Type, Error));
	TestEqual(TEXT("no protocol error"), Error, FString());
	TestTrue(TEXT("mode patch is accepted"), DominoTransportProtocol::ValidateInboundMessage(
		Event(TEXT("{\"version\":7,\"mode\":\"friends_vs_bots\"}")), Master96MatchId, Message, Type, Error));
	TestFalse(TEXT("out-of-range bot seat is rejected"), DominoTransportProtocol::ValidateInboundMessage(
		Event(TEXT("{\"version\":7,\"bot_seats\":[5]}")), Master96MatchId, Message, Type, Error));
	TestFalse(TEXT("unknown field is still rejected"), DominoTransportProtocol::ValidateInboundMessage(
		Event(TEXT("{\"version\":7,\"secret\":1}")), Master96MatchId, Message, Type, Error));
	// Chaos friend rooms (x-domino-room-modes: 2) announce the round's house rule.
	TestTrue(TEXT("chaos rule patch is accepted"), DominoTransportProtocol::ValidateInboundMessage(
		Event(TEXT("{\"version\":7,\"chaos\":true,\"chaosRule\":\"blitz\"}")), Master96MatchId, Message, Type, Error));
	TestTrue(TEXT("null chaos rule is accepted"), DominoTransportProtocol::ValidateInboundMessage(
		Event(TEXT("{\"version\":7,\"chaosRule\":null}")), Master96MatchId, Message, Type, Error));
	TestFalse(TEXT("unknown chaos rule is rejected"), DominoTransportProtocol::ValidateInboundMessage(
		Event(TEXT("{\"version\":7,\"chaosRule\":\"steal\"}")), Master96MatchId, Message, Type, Error));
	TestFalse(TEXT("non-boolean chaos flag is rejected"), DominoTransportProtocol::ValidateInboundMessage(
		Event(TEXT("{\"version\":7,\"chaos\":1}")), Master96MatchId, Message, Type, Error));
	return true;
}
#endif
