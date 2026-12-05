#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

/** "Ədalətli stol" (fair play): client parsing and texts. No widget, subsystem or network code lives here.
 *
 *  Server contracts:
 *   - WebSocket `seat_presence` (only after sending header `X-Domino-Fair-Play: 1`):
 *       {"v":1,"type":"seat_presence","matchId":"<32 hex>","seats":[{"seat":0,"away":false,"awaySeconds":0,"notResponding":false}]}
 *   - RPC public.get_fair_play_badges(p_users uuid[]) -> [{"user_id","tier":"good|normal|low|new","clean_pct":int|null}]
 *   - RPC public.get_my_fair_play() -> {"tier","tracked","left","afk","clean_pct","withheld_30d","last_withheld"}
 *   - GET /matches/<id>/result with the header may add "fairPlayNotice": "afk" | "left" | "win_trading" (own reward only). */
struct FDominoSeatPresence
{
	int32 Seat = INDEX_NONE;
	bool bAway = false;
	int32 AwaySeconds = 0;
	bool bNotResponding = false;
};

struct FDominoFairPlayBadge
{
	FString UserId;
	FString Tier;          // good | normal | low | new
	int32 CleanPercent = -1; // -1 when unknown ("new")
};

namespace DominoFairPlay
{
	/** Header the transport adds to the WebSocket upgrade to receive `seat_presence`. */
	DOMINONLINE_API const TCHAR* HeaderName();

	/** Strict validator for the `seat_presence` frame (same fail-closed style as the transport). */
	DOMINONLINE_API bool ValidatePresenceMessage(const TSharedPtr<FJsonObject>& Message, const FString& ExpectedMatchId,
		TArray<FDominoSeatPresence>& OutSeats, FString& OutError);

	/** Short table status for one seat, or empty when the seat is fine. %s is the player's name. */
	DOMINONLINE_API FString SeatStatusText(const FDominoSeatPresence& Seat, const FString& PlayerName);
	/** One line for the remaining players, e.g. "Əli left the table. The server plays for them; the game goes on." */
	DOMINONLINE_API FString TableStatusText(const TArray<FDominoSeatPresence>& Seats, const TMap<int32, FString>& NamesBySeat);

	DOMINONLINE_API bool ParseBadges(const FString& Json, TArray<FDominoFairPlayBadge>& OutBadges);
	/** "Reliable player" for good, "Often leaves games" for low, empty otherwise. */
	DOMINONLINE_API FString BadgeText(const FString& Tier);
	/** Profile line, e.g. "Finishes 96% of games" or "Not enough online games yet". */
	DOMINONLINE_API FString ReliabilityLine(const FDominoFairPlayBadge& Badge);

	/** Match-end line explaining a withheld reward ("afk", "left", "win_trading"), or empty. */
	DOMINONLINE_API FString WithheldRewardText(const FString& Reason);
}
