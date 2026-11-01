# QA-001 Local Multiplayer

## LocalMock workflow

In Standalone PIE with no authenticated account, the dashboard can start the existing in-process LocalMock fixture only when the current transport is UDP and disconnected. Once LocalMock is active, its controls can request a legal move, PASS when valid, complete the current mock round, simulate connection loss, recover, and clear LocalMock state. Every mutation rechecks the safe PIE context and active LocalMock mode.

Local protocol automation covers the mock match and separate remote-match view-model action lifecycle. It is in-process protocol integration, not multiplayer clients.

## Test boundary

| Mode | Available |
|---|---|
| In-process deterministic protocol simulation | YES |
| Four local player actors/clients | NO — NOT IMPLEMENTED |
| Actual four-client UDP room | NO — NOT VERIFIED / NOT IMPLEMENTED |
| Actual WebSocket or Cloudflare session | NO — explicitly not started |
| Real Supabase test accounts | NO — not used |

The dashboard cannot replace an active UDP or WebSocket transport. If an authenticated session exists, LocalMock startup and offline match start are locked.

Related local protocol suite: `Dominonline.Transport.LocalMockProtocolFlow` — PASS. See [QA001_NETWORK_FAULTS.md](QA001_NETWORK_FAULTS.md).
