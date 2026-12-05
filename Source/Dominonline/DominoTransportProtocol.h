#pragma once

#include "CoreMinimal.h"

class FJsonObject;
struct FDominoTablePropLoadout;

/** Small, backend-v1-only helpers. This is a wire adapter, not a game rules layer. */
namespace DominoTransportProtocol
{
	DOMINONLINE_API bool IsValidMatchId(const FString& MatchId);
	DOMINONLINE_API bool IsValidMoveId(const FString& MoveId);
	/** True only for one of the 28 canonical double-six tile identifiers. */
	DOMINONLINE_API bool IsValidDominoId(int64 TileId);
	DOMINONLINE_API int32 TeamForSeat(int32 Seat);
	DOMINONLINE_API bool IsNextEventVersion(int64 CurrentVersion, int64 IncomingVersion);
	void WriteTableProps(const TSharedRef<FJsonObject>& Parent, const FDominoTablePropLoadout& Loadout);
	bool ReadTableProps(const TSharedPtr<FJsonObject>& Parent, FDominoTablePropLoadout& OutLoadout);

	/** Build a strict v1 action envelope from the action object supported by the backend. */
	DOMINONLINE_API bool BuildActionEnvelope(
		const FString& MatchId,
		int64 ExpectedVersion,
		const FString& MoveId,
		const TSharedRef<FJsonObject>& Action,
		FString& OutJson,
		FString& OutError);

	DOMINONLINE_API FString BuildGetSnapshotMessage();
	/** Ephemeral social channel; never wrapped as a gameplay action. */
	DOMINONLINE_API FString BuildSocialReactionMessage(uint8 ReactionId);
	DOMINONLINE_API FString BuildSocialGiftMessage(int32 ToSeat, const FString& ItemKey, const FString& ReceiptId);
	/** Offers the players of a finished table a fresh room (32 lowercase hex id). */
	DOMINONLINE_API FString BuildSocialRematchMessage(const FString& RoomId);
	DOMINONLINE_API bool ValidateInboundMessage(
		const FString& JsonOrPong,
		const FString& ExpectedMatchId,
		TSharedPtr<FJsonObject>& OutMessage,
		FString& OutType,
		FString& OutError);
	DOMINONLINE_API FString ReadStructuredErrorCode(const FString& Json);
}
