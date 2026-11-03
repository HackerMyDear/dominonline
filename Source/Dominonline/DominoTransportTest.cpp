#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DominoMockMatch.h"
#include "DominoMatchViewModel.h"
#include "DominoPresentationState.h"
#include "DominoTransportProtocol.h"
#include "DominoSeatCosmetics.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	TSharedPtr<FJsonObject> ParseObject(const FString& Json)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		FJsonSerializer::Deserialize(Reader, Object);
		return Object;
	}

	FString WriteObject(const TSharedRef<FJsonObject>& Object)
	{
		FString Json;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
		FJsonSerializer::Serialize(Object, Writer);
		return Json;
	}

	bool ReadObject(const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key, TSharedPtr<FJsonObject>& OutObject)
	{
		const TSharedPtr<FJsonObject>* Value = nullptr;
		if (!Parent.IsValid() || !Parent->TryGetObjectField(Key, Value) || !Value || !Value->IsValid()) return false;
		OutObject = *Value;
		return true;
	}

	bool ValidateFrame(const FString& Json, FString& OutType, TSharedPtr<FJsonObject>& OutObject)
	{
		FString Error;
		return DominoTransportProtocol::ValidateInboundMessage(
			Json, TEXT("0123456789abcdef0123456789abcdef"), OutObject, OutType, Error);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoTablePropsProtocolTest, "Dominonline.Transport.TableProps",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoTablePropsProtocolTest::RunTest(const FString&)
{
	const FString MatchId = TEXT("0123456789abcdef0123456789abcdef");
	const FDominoTablePropLoadout Equipped{TEXT("drink_cola"), TEXT("snack_nuts"), TEXT("prop_hookah_copper")};
	auto Action = MakeShared<FJsonObject>();
	Action->SetStringField(TEXT("type"), TEXT("set_table_props"));
	DominoTransportProtocol::WriteTableProps(Action, Equipped);
	FString Envelope, Error, Type;
	if (!TestTrue(TEXT("Loadout action serializes"), DominoTransportProtocol::BuildActionEnvelope(
		MatchId, 1, TEXT("unit_props_0001"), Action, Envelope, Error))) return false;
	TSharedPtr<FJsonObject> ParsedAction;
	if (!TestTrue(TEXT("Serialized action parses"), ReadObject(ParseObject(Envelope), TEXT("action"), ParsedAction))) return false;
	FDominoTablePropLoadout Parsed;
	TestTrue(TEXT("Three slots round-trip"), DominoTransportProtocol::ReadTableProps(ParsedAction, Parsed) && Parsed == Equipped);
	TestTrue(TEXT("Unknown, cross-slot and overlong keys clear"), SanitizeDominoTableProps(
		{TEXT("drink_unknown"), TEXT("drink_ayran"), FString::ChrN(65, TEXT('x'))}) == FDominoTablePropLoadout{});

	FDominoMockMatch Mock;
	if (!Mock.Reset()) return false;
	const auto Snapshot = ParseObject(Mock.BuildSnapshot());
	const auto Public = Snapshot->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("public"));
	const auto& Players = Public->GetArrayField(TEXT("players"));
	TSharedPtr<FJsonObject> Message;
	if (!TestTrue(TEXT("Legacy snapshot validates"), ValidateFrame(WriteObject(Snapshot.ToSharedRef()), Type, Message))) return false;
	FDominoMatchViewModel View;
	if (!TestTrue(TEXT("Fresh client applies snapshot"), View.ApplySnapshot(Message, MatchId, Error) == EDominoMatchViewApplyResult::Applied)) return false;
	TestTrue(TEXT("Tile can be selected before a cosmetic update"), View.SelectPlayTile(0, TEXT("right"), Error));
	const int64 Revision = View.GetView().StateVersion;
	DominoTransportProtocol::WriteTableProps(Players[1]->AsObject().ToSharedRef(), Equipped);
	Snapshot->SetStringField(TEXT("type"), TEXT("private_snapshot"));
	if (!TestTrue(TEXT("Public snapshot accepts a seat loadout"), ValidateFrame(WriteObject(Snapshot.ToSharedRef()), Type, Message))) return false;
	TestTrue(TEXT("Same-revision cosmetic update applies"), View.ApplySnapshot(Message, MatchId, Error) == EDominoMatchViewApplyResult::Applied);
	TestEqual(TEXT("Cosmetics preserve gameplay revision"), View.GetView().StateVersion, Revision);
	TestTrue(TEXT("Tile remains selected after the update"), View.BuildSelectedActionEnvelope(Envelope, Error));
	FDominoPresentationState Presentation;
	Presentation.FromWorker(View.GetView(), true);
	TestTrue(TEXT("Remote seat receives props"), Presentation.PublicSeatTableProps[1] == Equipped);
	TestTrue(TEXT("Old snapshots default to empty loadout"), Presentation.PublicSeatTableProps[0] == FDominoTablePropLoadout{});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoTransportProtocolValidationTest,
	"Dominonline.Transport.ProtocolValidation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoTransportProtocolValidationTest::RunTest(const FString&)
{
	TestTrue(TEXT("Lowercase 32-character match ids are accepted"), DominoTransportProtocol::IsValidMatchId(TEXT("0123456789abcdef0123456789abcdef")));
	TestFalse(TEXT("Uppercase match ids are rejected"), DominoTransportProtocol::IsValidMatchId(TEXT("0123456789ABCDEF0123456789ABCDEF")));
	TestEqual(TEXT("Seat 0 maps to team A"), DominoTransportProtocol::TeamForSeat(0), 0);
	TestEqual(TEXT("Seat 1 maps to team B"), DominoTransportProtocol::TeamForSeat(1), 1);
	TestEqual(TEXT("Seat 2 maps to team A"), DominoTransportProtocol::TeamForSeat(2), 0);
	TestEqual(TEXT("Seat 3 maps to team B"), DominoTransportProtocol::TeamForSeat(3), 1);
	TestEqual(TEXT("Invalid seat has no team"), DominoTransportProtocol::TeamForSeat(4), INDEX_NONE);
	TestTrue(TEXT("First sequential event version is accepted"), DominoTransportProtocol::IsNextEventVersion(4, 5));
	TestFalse(TEXT("Version gap is rejected"), DominoTransportProtocol::IsNextEventVersion(4, 6));
	TestFalse(TEXT("An event without a snapshot is rejected"), DominoTransportProtocol::IsNextEventVersion(INDEX_NONE, 1));
	TestTrue(TEXT("Canonical [0|6] tile id is accepted"), DominoTransportProtocol::IsValidDominoId(6));
	TestTrue(TEXT("Canonical [6|6] tile id is accepted"), DominoTransportProtocol::IsValidDominoId(48));
	TestFalse(TEXT("Non-canonical hole in tile id space is rejected"), DominoTransportProtocol::IsValidDominoId(7));
	TestFalse(TEXT("Tile id 42 is not part of the canonical double-six set"), DominoTransportProtocol::IsValidDominoId(42));

	TSharedRef<FJsonObject> Play = MakeShared<FJsonObject>();
	Play->SetStringField(TEXT("type"), TEXT("play_tile"));
	Play->SetNumberField(TEXT("tileId"), 10);
	Play->SetStringField(TEXT("side"), TEXT("left"));
	FString Envelope, Error;
	TestTrue(TEXT("A protocol-v1 play action serializes"), DominoTransportProtocol::BuildActionEnvelope(
		TEXT("0123456789abcdef0123456789abcdef"), 9, TEXT("unit_move_0001"), Play, Envelope, Error));
	TSharedPtr<FJsonObject> ParsedEnvelope = ParseObject(Envelope);
	TestTrue(TEXT("Action envelope parses"), ParsedEnvelope.IsValid());
	TestFalse(TEXT("Match id is kept in the endpoint, not invented as an envelope field"), ParsedEnvelope->HasField(TEXT("matchId")));
	TestEqual(TEXT("Snapshot request is the backend-v1 get_snapshot message"), DominoTransportProtocol::BuildGetSnapshotMessage(), FString(TEXT("{\"v\":1,\"type\":\"get_snapshot\"}")));

	TSharedRef<FJsonObject> InvalidPlay = MakeShared<FJsonObject>();
	InvalidPlay->SetStringField(TEXT("type"), TEXT("play_tile"));
	InvalidPlay->SetNumberField(TEXT("tileId"), 10);
	InvalidPlay->SetStringField(TEXT("side"), TEXT("center"));
	TestFalse(TEXT("Unknown board side is rejected before send"), DominoTransportProtocol::BuildActionEnvelope(
		TEXT("0123456789abcdef0123456789abcdef"), 9, TEXT("unit_move_0002"), InvalidPlay, Envelope, Error));
	InvalidPlay->SetStringField(TEXT("side"), TEXT("left"));
	InvalidPlay->SetNumberField(TEXT("seat"), 2);
	TestFalse(TEXT("Unknown action fields are rejected"), DominoTransportProtocol::BuildActionEnvelope(
		TEXT("0123456789abcdef0123456789abcdef"), 9, TEXT("unit_move_0003"), InvalidPlay, Envelope, Error));
	InvalidPlay->RemoveField(TEXT("seat"));
	InvalidPlay->SetNumberField(TEXT("tileId"), 7);
	TestFalse(TEXT("Non-canonical domino IDs are rejected before send"), DominoTransportProtocol::BuildActionEnvelope(
		TEXT("0123456789abcdef0123456789abcdef"), 9, TEXT("unit_move_0005"), InvalidPlay, Envelope, Error));

	TSharedRef<FJsonObject> Ack = MakeShared<FJsonObject>();
	Ack->SetNumberField(TEXT("v"), 1);
	Ack->SetStringField(TEXT("type"), TEXT("ack"));
	Ack->SetStringField(TEXT("matchId"), TEXT("0123456789abcdef0123456789abcdef"));
	Ack->SetNumberField(TEXT("stateVersion"), 10);
	Ack->SetStringField(TEXT("moveId"), TEXT("unit_move_0004"));
	Ack->SetNumberField(TEXT("serverTime"), 1700000000000.0);
	Ack->SetBoolField(TEXT("duplicate"), false);
	FString Type, ValidationError;
	TSharedPtr<FJsonObject> Inbound;
	TestTrue(TEXT("Protocol ack requires and accepts serverTime and duplicate"), DominoTransportProtocol::ValidateInboundMessage(
		WriteObject(Ack), TEXT("0123456789abcdef0123456789abcdef"), Inbound, Type, ValidationError));
	Ack->RemoveField(TEXT("serverTime"));
	TestFalse(TEXT("Ack without serverTime is rejected"), DominoTransportProtocol::ValidateInboundMessage(
		WriteObject(Ack), TEXT("0123456789abcdef0123456789abcdef"), Inbound, Type, ValidationError));
	TestFalse(TEXT("Malformed JSON is rejected"), DominoTransportProtocol::ValidateInboundMessage(
		TEXT("{not-json"), TEXT("0123456789abcdef0123456789abcdef"), Inbound, Type, ValidationError));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoRemoteMatchViewModelTest,
	"Dominonline.Transport.MatchViewAndActionLifecycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoRemoteMatchViewModelTest::RunTest(const FString&)
{
	const FString MatchId = TEXT("0123456789abcdef0123456789abcdef");
	FDominoMockMatch Mock;
	TestTrue(TEXT("Mock protocol fixture initializes"), Mock.Reset());
	const FString InitialSnapshotFrame = Mock.BuildSnapshot();
	FDominoMatchViewModel ViewModel;
	FString Error, Type;
	TSharedPtr<FJsonObject> Message;
	TestTrue(TEXT("Initial snapshot validates"), ValidateFrame(InitialSnapshotFrame, Type, Message));
	TestEqual(TEXT("Snapshot maps into a separate match-view model"), ViewModel.ApplySnapshot(Message, MatchId, Error), EDominoMatchViewApplyResult::Applied);
	const FDominoRemoteMatchView& Initial = ViewModel.GetView();
	TestTrue(TEXT("View model is ready without writing a replicated GameState"), Initial.bValid);
	TestEqual(TEXT("Snapshot version is retained"), Initial.StateVersion, static_cast<int64>(1));
	TestEqual(TEXT("Local private seat is mapped"), Initial.LocalSeat, 0);
	TestEqual(TEXT("Opposite seat maps to the same team"), Initial.Seats[2].Team, Initial.Seats[0].Team);
	TestEqual(TEXT("Partner is represented as an assigned seat"), Initial.Seats[2].bAssigned, true);
	TestEqual(TEXT("Only the local private hand is exposed to the view"), Initial.PrivateHand.Num(), 7);
	TSharedRef<FJsonObject> PassAction = MakeShared<FJsonObject>();
	PassAction->SetStringField(TEXT("type"), TEXT("pass_turn"));
	TestFalse(TEXT("PASS is blocked while a legal opening move exists"), ViewModel.CanStartAction(PassAction, Error));

	TestFalse(TEXT("Mandatory opening double blocks another tile locally"), ViewModel.SelectPlayTile(1, TEXT("right"), Error));
	TestTrue(TEXT("A locally legal mandatory double can be selected"), ViewModel.SelectPlayTile(0, TEXT("right"), Error));
	TestFalse(TEXT("A second selection is blocked while the first action is selected"), ViewModel.SelectPlayTile(9, TEXT("left"), Error));
	TestEqual(TEXT("Selection enters SELECTED lifecycle"), ViewModel.GetActionLifecycle(), EDominoRemoteActionLifecycle::Selected);
	FString Outbound;
	TestTrue(TEXT("Selected play builds the real protocol-v1 action envelope"), ViewModel.BuildSelectedActionEnvelope(Outbound, Error));
	ViewModel.MarkActionSubmitted();
	TestEqual(TEXT("Sent action enters PENDING_SERVER lifecycle"), ViewModel.GetActionLifecycle(), EDominoRemoteActionLifecycle::PendingServer);
	const FString PendingMoveId = ViewModel.GetPendingMoveId();

	FString EventFrame;
	TestTrue(TEXT("Mock produces the next legal-placement event"), Mock.AdvanceLegalMove(EventFrame));
	Message = ParseObject(EventFrame);
	Message->SetStringField(TEXT("moveId"), PendingMoveId);
	EventFrame = WriteObject(Message.ToSharedRef());
	TestTrue(TEXT("Event with the pending move id validates"), ValidateFrame(EventFrame, Type, Message));
	TestEqual(TEXT("Authoritative event advances and applies the public projection"), ViewModel.ApplyEvent(Message, Error), EDominoMatchViewApplyResult::Applied);
	TestEqual(TEXT("Applied board has one server-confirmed placement"), ViewModel.GetView().Board.Num(), 1);
	TestEqual(TEXT("Own hand removes a tile only after its matching event"), ViewModel.GetView().PrivateHand.Num(), 6);
	TestEqual(TEXT("Matching event enters ACCEPTED lifecycle"), ViewModel.GetActionLifecycle(), EDominoRemoteActionLifecycle::Accepted);
	TestEqual(TEXT("View uses the server event revision"), ViewModel.GetView().StateVersion, static_cast<int64>(2));
	TestTrue(TEXT("Server-confirmed move id is retired after the event"), ViewModel.GetPendingMoveId().IsEmpty());
	TestEqual(TEXT("Duplicate event is ignored idempotently"), ViewModel.ApplyEvent(Message, Error), EDominoMatchViewApplyResult::IgnoredStaleOrDuplicate);

	TSharedPtr<FJsonObject> StaleSnapshot = ParseObject(InitialSnapshotFrame);
	TestEqual(TEXT("Stale snapshot cannot roll back the match view"), ViewModel.ApplySnapshot(StaleSnapshot, MatchId, Error), EDominoMatchViewApplyResult::IgnoredStaleOrDuplicate);

	FString PassFrame;
	TestTrue(TEXT("Mock PASS event follows the placement event"), Mock.AdvancePass(PassFrame));
	Message = ParseObject(PassFrame);
	TestTrue(TEXT("PASS patch includes the backend's version field"), Message->GetObjectField(TEXT("patch"))->HasField(TEXT("version")));
	TestFalse(TEXT("A backend-style event without patch.version is rejected"), [&]()
	{
		TSharedPtr<FJsonObject> Bad = ParseObject(PassFrame);
		Bad->GetObjectField(TEXT("patch"))->RemoveField(TEXT("version"));
		FString OutType, OutError;
		TSharedPtr<FJsonObject> Out;
		return DominoTransportProtocol::ValidateInboundMessage(WriteObject(Bad.ToSharedRef()), MatchId, Out, OutType, OutError);
	}());
	ViewModel.BeginRecovery();
	TestEqual(TEXT("Recovery waits for an authoritative same-version snapshot"), ViewModel.GetActionLifecycle(), EDominoRemoteActionLifecycle::Recovering);
	TSharedPtr<FJsonObject> RecoverySnapshot = ParseObject(Mock.BuildSnapshot());
	TestEqual(TEXT("Same-version recovery snapshot restores a synchronized private hand"),
		ViewModel.ApplySnapshot(RecoverySnapshot, MatchId, Error), EDominoMatchViewApplyResult::Applied);
	TestTrue(TEXT("Recovered view is action-ready when private hand and public counts agree"), ViewModel.GetView().bPrivateHandSynchronized);
	TestEqual(TEXT("Recovery with no pending action returns to IDLE"), ViewModel.GetActionLifecycle(), EDominoRemoteActionLifecycle::Idle);

	FDominoMatchViewModel RetryModel;
	TSharedPtr<FJsonObject> RetrySnapshot = ParseObject(InitialSnapshotFrame);
	TestEqual(TEXT("Retry fixture snapshot applies"), RetryModel.ApplySnapshot(RetrySnapshot, MatchId, Error), EDominoMatchViewApplyResult::Applied);
	TestTrue(TEXT("Retry fixture begins a move"), RetryModel.SelectPlayTile(0, TEXT("right"), Error));
	const FString RetryMoveId = RetryModel.GetPendingMoveId();
	RetryModel.MarkActionSubmitted();
	RetryModel.BeginRecovery();
	TSharedPtr<FJsonObject> RetryRecoverySnapshot = ParseObject(InitialSnapshotFrame);
	TestEqual(TEXT("Recovery snapshot restores the same authoritative revision while preserving pending action"),
		RetryModel.ApplySnapshot(RetryRecoverySnapshot, MatchId, Error), EDominoMatchViewApplyResult::Applied);
	TestEqual(TEXT("Pending action remains RECOVERING until explicit retry"), RetryModel.GetActionLifecycle(), EDominoRemoteActionLifecycle::Recovering);
	FString RetryEnvelope;
	TestTrue(TEXT("Pending action can be explicitly retried after recovery"), RetryModel.BuildRecoveryRetryEnvelope(RetryEnvelope, Error));
	TSharedPtr<FJsonObject> ParsedRetry = ParseObject(RetryEnvelope);
	TestEqual(TEXT("Recovery retry preserves the original move id"), ParsedRetry->GetStringField(TEXT("moveId")), RetryMoveId);
	TestEqual(TEXT("Recovery retry preserves the original expected version"), static_cast<int32>(ParsedRetry->GetNumberField(TEXT("expectedVersion"))), 1);
	RetryModel.MarkActionSubmitted();
	RetryModel.HandleServerError(TEXT("illegal_placement"));
	TestEqual(TEXT("Server rejection is retained as REJECTED"), RetryModel.GetActionLifecycle(), EDominoRemoteActionLifecycle::Rejected);
	TestTrue(TEXT("Rejected action identity is cleared"), RetryModel.GetPendingMoveId().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoLocalMockProtocolFlowTest,
	"Dominonline.Transport.LocalMockProtocolFlow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDominoLocalMockProtocolFlowTest::RunTest(const FString&)
{
	FDominoMockMatch Mock;
	TestTrue(TEXT("Mock timeline initializes"), Mock.Reset());
	const FString MatchId = TEXT("0123456789abcdef0123456789abcdef");
	FString Type;
	TSharedPtr<FJsonObject> Parsed;
	const FString InitialSnapshot = Mock.BuildSnapshot();
	FDominoMatchViewModel ViewModel;
	FString ViewError;
	TestTrue(TEXT("Initial mock snapshot follows protocol v1"), ValidateFrame(InitialSnapshot, Type, Parsed));
	TestEqual(TEXT("Initial mock snapshot maps to the view model"), ViewModel.ApplySnapshot(Parsed, MatchId, ViewError), EDominoMatchViewApplyResult::Applied);
	TestEqual(TEXT("Initial frame is a snapshot"), Type, FString(TEXT("snapshot")));
	TSharedPtr<FJsonObject> Payload, Public;
	TestTrue(TEXT("Snapshot has a private payload"), ReadObject(Parsed, TEXT("payload"), Payload));
	TestTrue(TEXT("Snapshot exposes a public section"), ReadObject(Payload, TEXT("public"), Public));
	TestFalse(TEXT("Public state never exposes a hand"), Public->HasField(TEXT("hand")) || Public->HasField(TEXT("hands")));
	TestTrue(TEXT("The local snapshot contains only its private hand field"), Payload->HasField(TEXT("hand")));
	const TArray<TSharedPtr<FJsonValue>>* Players = nullptr;
	TestTrue(TEXT("Four seats are represented"), Public->TryGetArrayField(TEXT("players"), Players) && Players && Players->Num() == 4);
	TestEqual(TEXT("Team A seats are 0 and 2"), Mock.GetTeamForSeat(2), 0);
	TestEqual(TEXT("Team B seats are 1 and 3"), Mock.GetTeamForSeat(3), 1);

	FString Frame;
	TestFalse(TEXT("The fixture rejects out-of-order pass progression"), Mock.AdvancePass(Frame));
	TestTrue(TEXT("Legal move event is produced"), Mock.AdvanceLegalMove(Frame));
	TestTrue(TEXT("Legal move event validates"), ValidateFrame(Frame, Type, Parsed));
	TestEqual(TEXT("Move event advances one version"), static_cast<int32>(Parsed->GetNumberField(TEXT("stateVersion"))), 2);
	TSharedPtr<FJsonObject> Patch;
	ReadObject(Parsed, TEXT("patch"), Patch);
	TestTrue(TEXT("Legal placement uses protocol placement field"), Patch.IsValid() && Patch->HasField(TEXT("placement")));
	TestTrue(TEXT("Mock local seat selects the mandatory opening tile"), ViewModel.SelectPlayTile(0, TEXT("right"), ViewError));
	const FString LocalMoveId = ViewModel.GetPendingMoveId();
	ViewModel.MarkActionSubmitted();
	Parsed->SetStringField(TEXT("moveId"), LocalMoveId);
	TestEqual(TEXT("Accepted mock placement updates the transport-neutral board"), ViewModel.ApplyEvent(Parsed, ViewError), EDominoMatchViewApplyResult::Applied);
	TestEqual(TEXT("Placement is visible after server event"), ViewModel.GetView().Board.Num(), 1);
	TestEqual(TEXT("Own hand changes only after matching event"), ViewModel.GetView().PrivateHand.Num(), 6);

	TestTrue(TEXT("Pass turn event is produced"), Mock.AdvancePass(Frame));
	TestTrue(TEXT("Pass turn event validates"), ValidateFrame(Frame, Type, Parsed));
	ReadObject(Parsed, TEXT("patch"), Patch);
	TestTrue(TEXT("Pass is represented by turn progression, without an invented pass field"), Patch.IsValid() && Patch->HasField(TEXT("turn")) && !Patch->HasField(TEXT("pass")));
	TestEqual(TEXT("PASS event updates the authoritative turn in the view"), ViewModel.ApplyEvent(Parsed, ViewError), EDominoMatchViewApplyResult::Applied);

	TestTrue(TEXT("Round score update is produced"), Mock.CompleteRound(Frame));
	TestTrue(TEXT("Round result event validates"), ValidateFrame(Frame, Type, Parsed));
	ReadObject(Parsed, TEXT("patch"), Patch);
	TestTrue(TEXT("Round completion updates the set score"), Patch.IsValid() && Patch->HasField(TEXT("setScores")) && Patch->HasField(TEXT("lastRound")));
	TestEqual(TEXT("Round result applies to the view"), ViewModel.ApplyEvent(Parsed, ViewError), EDominoMatchViewApplyResult::Applied);
	TestEqual(TEXT("Round score is mapped from authoritative state"), ViewModel.GetView().SetScores[0], 1);
	TestEqual(TEXT("Round summary winner is mapped"), ViewModel.GetView().LastRoundWinner, 0);

	FString NextRoundEvent, PrivateSnapshot;
	TestTrue(TEXT("Next round produces public and private protocol frames"), Mock.StartNextRound(NextRoundEvent, PrivateSnapshot));
	TestTrue(TEXT("Next round event validates"), ValidateFrame(NextRoundEvent, Type, Parsed));
	TestEqual(TEXT("Public next-round event is applied before its private deal"), ViewModel.ApplyEvent(Parsed, ViewError), EDominoMatchViewApplyResult::Applied);
	TestFalse(TEXT("Interaction remains blocked until the new private hand arrives"), ViewModel.GetView().bPrivateHandSynchronized);
	TestTrue(TEXT("New-deal private snapshot validates"), ValidateFrame(PrivateSnapshot, Type, Parsed));
	TestEqual(TEXT("Same-version private deal snapshot restores the own hand"), ViewModel.ApplySnapshot(Parsed, MatchId, ViewError), EDominoMatchViewApplyResult::Applied);
	TestEqual(TEXT("New-deal frame type is private_snapshot"), Type, FString(TEXT("private_snapshot")));
	TestTrue(TEXT("New deal becomes synchronized after private snapshot"), ViewModel.GetView().bPrivateHandSynchronized);
	TestEqual(TEXT("Next round exposes exactly seven local tiles"), ViewModel.GetView().PrivateHand.Num(), 7);
	TestFalse(TEXT("New private hand is not exposed in its public state"),
		Parsed->GetObjectField(TEXT("payload"))->GetObjectField(TEXT("public"))->HasField(TEXT("hands")));
	return true;
}
#endif
