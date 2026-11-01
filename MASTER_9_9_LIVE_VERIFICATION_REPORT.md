# MASTER 9.9 - Live Staging Verification

UTC: 2026-10-21T17:26:06.0055532Z
Endpoint: https://dominonline-multiplayer-staging.poslandika.workers.dev
Supabase project: hlqwjmijgnodkrzsabpm
Mode: combined
Overall: FAIL
Safe failure code: round_privacy_failed

## Original 13-check remote acceptance
- https_tls_health: PASS
- missing_bearer_rejected: PASS
- invalid_jwt_rejected: PASS
- four_live_staging_logins: PASS
- authorized_jwt_room_creation: PASS
- four_account_room_and_private_snapshots: PASS
- ticket_single_use: PASS
- authorized_wss_tickets_four_users: PASS
- websocket_ping_pong: PASS
- ticket_reconnect_supersedes_old_socket: PASS
- websocket_close_cleanup: PASS
- room_leave_cleanup: PASS
- temporary_auth_sessions_logged_out: PASS
Cleanup: PASS

## Live round-end privacy
- four_real_staging_logins: PASS
- four_player_lobby: PASS
- own_hand_isolation: NOT TESTED
- round_end_http_privacy: NOT TESTED
- round_end_four_ws_privacy: NOT TESTED
- terminal_match_cleanup: NOT TESTED
- websocket_cleanup: PASS
- temporary_sessions_logout: PASS
- roundsVerified: 0
- httpSnapshotsVerified: 0
- websocketBroadcastsVerified: 0
- actionsAccepted: 0
- loginCount: 4
Cleanup: UNRESOLVED
Staging test room (for cleanup review): 3b0d32dfca90416dba616d5ede5cbefd
Safe failure: websocket_connect / test_assertion / public_projection_leak

Public round summaries are checked for exact {seat,points,pips} player entries. Every public event/snapshot is screened for private hands, identities and credentials. Private hands are used only in memory.
A minimum-target match is played to completion to release its active staging reservation; there is no in-game leave endpoint for a started match. UNRESOLVED cleanup means the operator must inspect staging before another run. No automatic room purge, deployment or admission-secret change occurs.
This is an automated four-account protocol test from one network. Independent-network Unreal gameplay: NOT TESTED. Android hardware gameplay: NOT TESTED. Current Cloudflare dashboard usage: NOT TESTED.
The operator must review Free usage before/after the run (70% warning, 85% stop). No automatic alert is claimed.
