# "Dostla botlara qarşı" without codes — 2026-11-29

## Flow
1. Signed-in player opens **Dostla botlara qarşı** → friends list (online first, max 6) with an **Oyna** button per friend.
2. **Oyna** → the room is created and the invite is sent automatically as soon as the room is ready (queued for at most 60 s; cancelled on Back or failure).
3. The friend gets a push ("Botlara qarşı birgə oyun") and, in the game, a banner "X səni botlara qarşı birgə oyuna çağırır" → **Qoşul** (one tap, main menu).
4. In the lobby, the host's **Dostu dəvət et** opens the friends sheet (Invite buttons work for the FvB room).
5. Guests (no friends system) keep the code path; signed-in players see the code under a collapsed "Kodla qoşul" toggle.

## Who did what
- Claude: SQL contract + security, client invite logic, review of Codex's work, all fixes after the Gemini review, builds/tests.
- Codex (gpt-6.1-sol): UI — menu panel, lobby button, banner caption, UI tests (RESULT_CODEX.md).
- Gemini 4 Neon High: review (REVIEW_GEMINI.md). All 8 findings fixed:
  push `match:` target (PushSender + deep link), transport stuck after a failed invite join, old clients
  (opt-in `list_my_invites(include_match_invites)`), queued invite scoped/cancelled, accept prechecks + visible banner
  status, idempotent re-invite, quiet-hours-safe test, `match_id` hidden until accept (column grants).

## Files
- SQL: `supabase/migrations/20261129120000_fvb_friend_invites.sql`, tests `supabase/tests/fvb_invites.sql` (in run-local-social).
- Worker: `src/push/PushSender.ts` (accept `match:` targets).
- Client: DominonlineSocialFriends.cpp, DominonlineSocialSubsystem.h, DominonlineSocialTypes.*, DominonlineAccountServices.*,
  DominonlineSocialWidget.cpp, DominoPushSubsystem.cpp, DominoMainMenuWidget.*, DominoSeatLobbyWidget.cpp, DominoPrototypeHUDWidget.h,
  tests DominoSocialFriendsTest.cpp, DominoSocialWidgetTest.cpp, DominoFvbInviteUiTest.cpp.

## Verification
- SQL: social 150/150 (FvB 32), economy-audit 360/360, friend-rooms OK, daily-rewards 8/8.
- Worker: tsc OK, full suite 247/247 (including the PushSender change).
- UE: editor build OK; automation 29/30 (only the known `FriendRooms.Visual.Menu`, which also fails on the old code-room panel when rendered).
- NOT done: a two-phone end-to-end test (invite → push → join → match).

## Needs the owner
- `supabase db push` (new migration), Worker deploy (PushSender + yesterday's wouldLock), new Play build.
- Two-phone test after the build.
