# QA-001 Network Faults

## Available

Disconnect simulation and recovery operate only on an active in-process LocalMock transport. The dashboard checks Standalone PIE safety and confirms `EDominoTransportMode::LocalMock` before each operation. The clear action calls the transport clear/disconnect path only after the same LocalMock check; it does not allow disconnecting UDP or WebSocket sessions.

## Not implemented

No dashboard fault-injection settings exist for artificial latency, packet loss, duplicate/reordered messages, delayed snapshots, invalid protocol payloads, expired mock auth, stale sequence numbers, or duplicate action IDs. There is no global fault-disable control because these injectors are not present.

Existing protocol tests cover malformed/rejected/stale/duplicate event handling in deterministic fixtures, but that does not mean runtime packet-level fault injection exists. No Cloudflare endpoint or live transport was used for QA-001.
