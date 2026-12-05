# Gemini A — Return to an active online match + foreground liveness

Read COMMON_RULES.md first.

## Problems (verified)
1. C5: If Android kills the app (phone call, low memory) or it crashes during a Quick Play or friends-vs-bots (FvB) match, the player can never get back in: /lobby-preview hides bot/mode matches, Quick Play tickets expire after 20 s, FvB invites are consumed. Teammates then suffer repeated timeouts.
2. I1: When the phone is unlocked / app returns to the foreground while the transport is Connected, nothing probes the WebSocket. A silently dropped connection leaves the board frozen until the 60 s keepalive or a 15 s stuck-action timeout.

## Goal
- Worker: an authenticated endpoint (e.g. `GET /my-active-match`, Bearer = Supabase access token, verified the same way existing match/quick-play routes verify players) that returns the caller's active, not-finished match id where they hold a human seat (Quick Play, FvB, online rooms), or 204/none. Use whatever registry the Worker already has (PilotGuard / room registry / Durable Object) — investigate first; add a light index if needed (e.g. KV or a registry DO keyed by user id, cleared on match end/leave).
- Joining that match again must put the player back in THEIR seat (check how MatchDurableObject handles a reconnecting user id; fix if it rejects a returning human after the first socket closed). Leaving on purpose (Main menu / leave) must clear the record so no banner appears.
- Client: new UGameInstanceSubsystem `UDominoActiveMatchSubsystem` (new files DominoActiveMatchSubsystem.h/.cpp). When the account becomes Ready and the player is on the main menu (and when the app returns to the foreground on the main menu), ask the endpoint. If a match is active, show its own small banner widget (new files, added to the viewport like UDominonlineSocialInviteWidget in DominonlineSocialWidget.cpp; do not edit that file) with text "Davam edən matçın var" and buttons "Qayıt" (rejoin via the existing transport path used for online rooms, e.g. UDominoTransportSubsystem::BeginOnlineRoom) and "İmtina" (calls a Worker leave/forfeit route or just hides).
- Foreground probe: in DominoTransportSubsystem, when the app enters the foreground while Connected to a Cloudflare match, send a ping and request a fresh snapshot (use the existing snapshot/resync message if there is one), and if no server message arrives within ~5 s, start the existing reconnect path.

## Your files
- Backend/CloudflareMultiplayerPoC/src/** EXCEPT src/push/PushSender.ts; Backend/CloudflareMultiplayerPoC/test/** EXCEPT test files about push; wrangler config only if a new binding is unavoidable (say so in the result).
- Source/Dominonline/DominoTransportSubsystem.h/.cpp, DominoOnlineTransport.cpp, new DominoActiveMatch*.h/.cpp, DominoTextCatalogRejoin.inl, new test file DominoActiveMatchTest.cpp.
- Worker tests must pass: `node --import tsx --test --test-concurrency=1 test/*.test.ts` (Claude runs it; add/adjust tests so it passes).

## Result
Write Docs/Gaps-Fix-2026-11-29/RESULT_GEMINI_A.md.

## Tooling (important)
You have NO shell: any terminal command is denied and ends your run. Do not spawn subagents. Read files with the file viewer, edit with the edit tool. Claude builds and runs all tests afterwards.
