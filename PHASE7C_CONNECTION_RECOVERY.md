# Phase 7C — Connection Recovery and Error UI

## IMPLEMENTED

The new transport subsystem exposes `Disconnected`, `Connecting`, `Connected`, `Reconnecting`, `ConnectionFailed`, `AuthenticationExpired`, `MatchRecoveryPending` and `MatchRecovered`.

- HTTP 401 and structured token/ticket errors map to authentication expiry; WebSocket close 4001 maps to the same state.
- A previously connected socket closing moves to match recovery pending. A caller must explicitly reconnect with a current/refreshed token; the subsystem has no retry timer or unbounded loop.
- Duplicate connection attempts while connecting, connected or reconnecting are rejected.
- On reconnect, a fresh ticket is requested. The backend's initial snapshot is the recovery point.
- A version gap or `stale_version` requests one WebSocket `get_snapshot`; out-of-sequence events are not broadcast to the native game listener.
- User-facing status strings are localized and rendered only in non-UDP modes.
- Existing Unreal UDP disconnect behavior remains in GameMode: disconnected seats are marked and existing bot substitution/reconnect restoration stays authoritative there.

## COMPILED

- UE 5.8.3 Windows Editor build and relink succeeded.

## TESTED

- Protocol version progression and mock snapshot/event/round fixtures passed automation.
- Existing `Dominonline.DominoConnection` and `Dominonline.DominoReplication` tests passed.

## BLOCKED

- The current account subsystem's access token is deliberately private and live Supabase/Cloudflare authorization is unavailable. A trusted native caller must provide the valid token and explicitly initiate/re-initiate the transport. No account token getter or automatic refresh bridge was added.

## NOT VERIFIED

- No real network loss, expired JWT, close 4001, ticket expiry or live recovery was exercised.
- Cloudflare protocol frames are not yet applied to the existing UDP/replicated GameState path. The status/recovery transport seam is implemented, but end-to-end cloud gameplay is not claimed.
