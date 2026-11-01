# Cloudflare online presentation — MASTER 8.0

> MASTER 10.5 update (23 October 2026): the original setup below describes
> MASTER 8. Android Development now compiles the exact staging Worker
> `https://dominonline-multiplayer-staging.poslandika.workers.dev` and its matching
> staging Supabase provider. `Config/Android/AndroidGame.ini` also declares this
> origin. The old “no endpoint installed” statement is historical, not the
> current Android configuration. See `MASTER_10_5_STITCH_NETWORK_REPORT.md`.


This is a separate standalone Unreal application transport. It does not open a listen server, travel to a player IP, relay UDP, replace LAN admission, or write Worker snapshots into `ADominoGameState`, `ADominoPlayerState` or `ADominoGameMode`.

`UDominoTransportSubsystem` owns the authenticated HTTP/WebSocket lifecycle and the existing `FDominoMatchViewModel`. `FDominoPresentationState` and `FDominoPresentationPlayer` are ordinary values, without UObject/replication/rule methods. The controller, board visualizer, cafe HUD, seat lobby, character reactions and brand transition read these values. The UDP variant copies the existing replicated state. The online variant copies the validated Worker projection and only the current account's private hand. The existing placement/gesture/preview geometry still proposes actions; it cannot commit a tile locally.

The Worker Durable Object remains the authority for membership, seats, deal, board, legal actions, timers, scoring, hand completion and match completion. Native HUD actions carry the exact observed revision and a fresh move ID. The existing server receipt transaction supplies duplicate handling. Reconnection retains the original match/account, creates a fresh one-use ticket/session and requires a new authenticated snapshot before input can resume. An unresolved pending action can retry its original canonical envelope after recovery; a new arbitrary move is never inferred from a lost acknowledgement.

Configure an approved endpoint through Unreal configuration:

```ini
[Dominonline.Online]
BaseUrl=https://your-approved-worker-host
```

No endpoint or credentials are installed by this task. AccountSubsystem passes its private current credential directly to the transport. UI code receives no token. Normal endpoints require HTTPS/WSS and retain certificate verification. Only an Editor Windows development automation process explicitly launched with `-DominoMaster8Worker` may use `http://127.0.0.1:18786` / local WS. The separate local receipt profile fixture uses loopback port 18787 and exists only in the development fixture source.

Protocol v1 has an additional authenticated `POST /matches/:id/join` route. Its body is a strictly validated `join_match` envelope; only membership joining binds to the current revision inside the serialized transaction. Gameplay still requires an exact expected revision. This avoids giving nonmembers a private snapshot just to discover a join revision. The existing `/action` contract is preserved.

An existing authenticated member can use the same join route to resume the room. It records a bounded canonical receipt without changing the authoritative revision, seat, ready state, hand or timers. The ordinary ticket and private snapshot path still verifies membership. This applies to active and completed retained matches, while the original `/action` join contract remains unchanged. Gateway and real-runtime soak tests cover resume/replay/conflict; a complete application-restart login flow remains separate from automatic socket recovery.

Seat/ready/owner membership changes now emit a private snapshot for each connected member, because public seat numbers alone cannot identify an unseated account's new seat. Public events still contain no account IDs or live exact opponent hands. Optional `lastRound.initial13` and `lastRound.players` fields describe only a settled hand; they are validated explicitly by the updated native protocol parser. Resolved hands may remain visible after the next deal and must never be interpreted as the new live hands. Existing strict clients that do not support these new resolved-result fields need an updated build; no compatibility or rollout to deployed clients is claimed.

Optional public player `displayName` comes from the verified account identity, is bounded to 32 characters and stripped of controls. It supplies display text only. User metadata never supplies a seat, membership, role or gameplay permission. A public new-deal event fences the old private hand even when both have seven tiles. A board reset within the same round also fences the hand, because the first-response deadlock rule can redeal without advancing the round number.

GAME-003 initial-13 state is match lifetime state in the Worker. Three consecutive sub-13 scoring hands expire the phantom sequence; the opponent interrupts it; an individual award of at least 13 commits that team's surviving phantom total; tied hands preserve it; physical set resets do not reactivate the phase. While active, each fresh deal starts with the actual holder of [1|1]. C++ rule sources remain unchanged and provide native differential evidence.

Room creation still permits targets 3, 5 or 6. Authoritative snapshots/events also accept intermediate extended targets such as 4 and 7, since the existing unanimous extension rule increases the current target by one. Presentation clamps only the proposed-target integer conversion, without changing scoring or vote rules. A server `4002` superseded-session close is terminal and clears the old private projection, avoiding two clients automatically evicting one another.

The local trusted-result exercise reads the real Durable Object finalization outbox through a privileged local namespace, attests it with an ephemeral server key, verifies it before transactional receipt persistence and exposes only JWT-authenticated own local profile reads. This is an isolated acceptance fixture. It does not implement production service credentials, provider revocation, production reward policy, provider SQL/RLS or a production finalizer deployment. Real provider rewards and public internet operation remain BLOCKED pending separately authorized integration/deployment.

The MASTER8 acceptance orchestrator starts four separate native Unreal processes. Each uses the premium online menu controls and its own HUD/controller action path. Node supplies only isolated auth/runtime/process orchestration and read-only evidence checks; it submits no gameplay actions. The rendered mode uses one D3D11 standalone PIE process plus three external NullRHI game processes. Screenshots target the actual Slate game window explicitly, avoiding editor viewport captures. These tests are Windows local evidence, not four rendered devices or public cross-network acceptance.
