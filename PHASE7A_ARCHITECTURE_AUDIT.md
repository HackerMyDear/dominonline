# Phase 7A — Unreal Architecture Audit

Audit date: 2026-10-16 (Asia/Baku)  
Engine used: Unreal Engine 5.8.3, Windows x64 Editor target.

## Dependency and responsibility map

| Area | Existing responsibility | Compile-time / runtime relationship |
|---|---|---|
| `Dominonline.uproject` | Loads the `Dominonline` and `DominonlineTransport` runtime modules. | AESGCMHandlerComponent remains enabled for Unreal packet encryption. |
| `Dominonline` module | Gameplay, actors, GameMode/GameState, controllers, widgets, Supabase/account and dedicated-server features. | Core, Engine, EnhancedInput, UMG, Slate, HTTP, JSON, PacketHandler, sockets, SSL, and other existing modules. Phase 7 adds the Unreal `WebSockets` dependency. |
| `DominonlineTransport` module | Unreal PacketHandler encryption implementation using AES-GCM. | It is not the application WebSocket client and remains untouched. Its dependencies include PacketHandler, AESGCMHandlerComponent, and PlatformCrypto. |
| `ADominoGameMode` | Server-authoritative match flow, domain-rule coordination, turn timers, bot substitution, lobby, hand/set/match results. | Uses the existing pure-domain rule structs and publishes projections to `ADominoGameState`. |
| `ADominoGameState` | Public replicated phase, board, scores, seats, timer and match status. | Replicated to connected Unreal clients. |
| `ADominoPlayerState` | Seat/team/connection data and private hand. | `PrivateHand` uses `COND_OwnerOnly`; other players' hands are not public GameState. |
| `ADominoPlayerController` | Client-owned input requests and camera/presentation controls. | Reliable server RPCs route gameplay actions to the authoritative GameMode. Controller Tick supports camera/touch presentation. |
| HUD and placement widgets | Turn/score/timer/pass/lobby/result display, tile selection, mouse/touch target selection and feedback. | `DominoPlacementWidget` routes the selected side to the existing controller request methods. |
| Account subsystem | Supabase session/authentication and account services. | Access/refresh tokens are private session fields; there is no public token getter. |
| `UDominonlineMatchServerRuntime` | Dedicated-server admission, heartbeat and result RPCs through the existing Supabase backend. | This is distinct from the new client WebSocket transport. |
| Phase 6A backend | Cloudflare match protocol v1, Durable Object authority, ticketed WebSocket and private snapshots. | Protocol details are in `Backend/CloudflareMultiplayerPoC/API_PROTOCOL.md`; local TypeScript and native differential tests run in this phase. |
| `UDominoTransportSubsystem` | Optional v1 HTTP-ticket/WebSocket adapter, local protocol mock and connection presentation state. | It is separate from Unreal replication and defaults to the existing UDP mode. It does not translate Cloudflare state into `ADominoGameState`. |

## Existing implementations verified

- Existing player-hosted Unreal networking uses UDP travel and PacketHandler AES-GCM. `Config/DefaultEngine.ini` retains `EncryptionComponent=DominonlineTransport`, `net.AllowEncryption=2`, and required encryption for `GameNetDriver`.
- GameMode composes existing domino domain rules and timers; GameState carries the public projection; owner-only PlayerState carries the local hand.
- The UI already handles current turn, team scores and wins, turn/pass timer, legal side guidance, pass guidance, lobby readiness, hand review and action feedback.
- Mouse/touch side selection and preview transform checks already exist in `DominoPlacementWidget` and `ADominoBoardVisualizer`.
- Camera transitions already use world time, smoothstep and quaternion interpolation in `ADominoViewRig::CalcCamera`.
- `ADominoTileActor` does not tick. `ADominoBoardVisualizer` ticks to service deferred reveal deadlines; `ADominoPlayerController` ticks camera/input presentation.
- Account/session auth, room flows, dedicated-server RPCs, UDP setup, assets and Android settings were not replaced or edited by this phase.

## Safe extension points and coupling

- The optional WebSocket mode lives in a GameInstance subsystem rather than changing the UDP driver, GameMode authority, player RPCs or packet encryption module.
- Protocol JSON is validated before it reaches the native message delegate. Snapshot public state rejects `hand` and `hands`; only the private `payload.hand` is accepted.
- The mock is a deterministic v1 message fixture, not a parallel scoring or placement engine.
- The WebSocket frame delegate is native-only because snapshots include the local private hand. Only state and localized status are exposed through the Blueprint delegate.
- The account token remains private in `UDominonlineAccountSubsystem`. A trusted native caller must explicitly supply a current token to the new transport entry point; there is no token getter or automatic session export.
- Cloudflare events currently do not update the existing replicated Unreal GameState. A presentation/domain adapter is a separate integration step and must avoid creating a second authority.

## Windows and Android settings

- Editor, game and server targets use UE 5.8 include/build settings. This execution built only `DominonlineEditor Win64 Development`.
- Android settings stage Azerbaijani and English, use the existing portrait startup preference, and load the project's existing Android account/branding plugin descriptors through Build.cs.
- The project packages the existing CafeGameplay_V2 and GAME maps. None of these settings or package assets were changed by Phase 7.

## Status

- **IMPLEMENTED:** Architecture map and dependency audit; isolated transport/mock module added without replacing UDP or gameplay authority.
- **COMPILED:** UE 5.8.3 Windows x64 Editor target completed successfully.
- **TESTED:** Existing placement, HUD, connection, replication and view-mode automation tests; new transport/mock protocol tests; backend checks and suite (details in `PHASE7D_TEST_RESULTS.md`).
- **BLOCKED:** Live Supabase-to-Cloudflare identity and end-to-end match integration are unavailable in this assignment context; production Cloudflare was not contacted.
- **NOT VERIFIED:** Android build compatibility and rendered Editor visual review.
