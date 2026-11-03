#include "DominoTransportSubsystem.h"

#include "Dom/JsonObject.h"
#include "DominoPlayerController.h"
#include "DominoPlayerState.h"
#include "DominoTransportProtocol.h"
#include "DominonlineAccountSubsystem.h"
#include "DominonlineInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "IWebSocket.h"

void UDominoTransportSubsystem::CacheTablePropsFromInventory()
{
	const auto* Inventory = GetGameInstance()->GetSubsystem<UDominonlineInventorySubsystem>();
	if (!Inventory) return;
	const FDominonlineInventorySnapshot Snapshot = Inventory->GetSnapshot();
	TablePropsInventoryOwner = Snapshot.UserId;
	LocalTableProps = DominoTableProps::FromInventory(Snapshot);
}

void UDominoTransportSubsystem::TickTableProps()
{
	// An inventory response can arrive after seat assignment or reconnect.
	// Keep the server's existing cosmetics until this account's snapshot arrives.
	if (!Account || !Account->IsReady() || TablePropsInventoryOwner.IsEmpty() ||
		TablePropsInventoryOwner != Account->GetProfile().UserId) return;

	if (Mode == EDominoTransportMode::Udp)
	{
		const auto* Controller = Cast<ADominoPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
		if (Controller && Controller->GetNetMode() != NM_Standalone)
			if (auto* Player = Controller->GetPlayerState<ADominoPlayerState>())
				Player->SubmitLocalTableProps(LocalTableProps);
		return;
	}

	const FDominoRemoteMatchView& View = MatchViewModel.GetView();
	if (!bWorkerSupportsTableProps || !CanSubmitOnlineAction() ||
		View.Status == TEXT("completed") || View.Status == TEXT("abandoned") ||
		!View.Seats.IsValidIndex(View.LocalSeat) || !View.Seats[View.LocalSeat].bAssigned ||
		(LastCloudTablePropsSeat == View.LocalSeat && LastCloudTableProps == LocalTableProps) ||
		View.Seats[View.LocalSeat].TableProps == LocalTableProps) return;

	const auto Action = MakeShared<FJsonObject>();
	Action->SetStringField(TEXT("type"), TEXT("set_table_props"));
	DominoTransportProtocol::WriteTableProps(Action, LocalTableProps);
	FString Envelope, Error;
	if (DominoTransportProtocol::BuildActionEnvelope(MatchId, View.StateVersion,
		FGuid::NewGuid().ToString(EGuidFormats::Digits), Action, Envelope, Error))
	{
		WebSocket->Send(Envelope);
		LastCloudTablePropsSeat = View.LocalSeat;
		LastCloudTableProps = LocalTableProps;
	}
}
