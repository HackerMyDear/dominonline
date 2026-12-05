# Codex task — "Dostla botlara qarşı" without codes (UI part)

Goal (the owner's words): friends must be able to play "Dostla botlara qarşı" easily, without sending each other codes.

New flow:
1. Player opens **Dostla botlara qarşı** → sees their friends list (online friends first) with an **"Oyna"** button per friend.
2. Tapping **Oyna** creates the friends-vs-bots room (the existing `StartFriendsVsBots(true)`) and calls `Social->QueueMatchInvite(FriendId)`. The friend gets an in-app banner (and a push) and joins with one tap on **"Qoşul"**.
3. In the friends-vs-bots lobby, the host's **"Dostu dəvət et"** button opens the friends sheet (`Social->ShowFriends()`), whose per-friend **Invite** buttons already call `InviteFriend` (Claude makes `CanInvite()` true for a waiting FvB host).
4. Codes remain only as a fallback for guests (guests cannot have friends): a small **"Kodla qoşul"** section, collapsed by default for signed-in players.

Claude owns the backend + logic (SQL, `DominonlineSocialFriends.cpp`, `DominonlineSocialTypes.*`, `DominonlineSocialSubsystem.h`, `DominonlineAccount*`). **Do not edit those files.** Use this API (already declared in `DominonlineSocialSubsystem.h` / `DominonlineSocialTypes.h`):

- `UDominonlineSocialSubsystem::IsAvailable()` — signed-in non-guest with a session.
- `GetFriends()` → `FDominonlineSocialFriend { Id, FriendId, DisplayName, Status ("accepted"/"pending"), Direction, Level, bOnline }`. Only `Status == "accepted"` rows can play.
- `RefreshFriends()`, `ShowFriends()`, `OnChanged` (dynamic multicast delegate).
- `QueueMatchInvite(FriendUserId)`, `HasQueuedMatchInvite()`, `CanInviteToMatch()`, `CanInvite()`, `InviteFriend(FriendUserId)`.
- `FDominonlineSocialInvite` now has `bFriendsVsBots` and `MatchId`.

## Your files (only these)
- `Source/Dominonline/DominoMainMenuWidget.cpp` / `.h` and `Source/Dominonline/DominoCafeMenu.cpp` — the FvB panel (`BuildFriendsVsBotsControls`, `StartFriendsVsBots`, `HandleFriendsVsBotsClicked`, panel visibility at about line 808).
  - Signed-in player: show a compact friends list (max ~6 rows, accepted friends, online first, a green dot or the word "onlayn"), each with an **"Oyna"** button → `StartFriendsVsBots(true)` and then `Social->QueueMatchInvite(FriendId)`. Disable the buttons while `bFriendsVsBotsConnecting`. Show an empty state "Hələ dostun yoxdur — Dostlar bölməsindən dost əlavə et." with a button that opens `Social->ShowFriends()`. Keep a secondary **"Otaq aç"** button (creates the room without inviting anyone; invite later from the lobby). Call `RefreshFriends()` when the panel opens. Rebuild rows on `Social->OnChanged`.
  - Guest: show the existing code field + "Dəvətlə qoşul" + "Otaq aç" (current behaviour), plus the hint "Dostlarla kodsuz oynamaq üçün hesaba daxil ol."
  - Signed-in player: the code field + "Dəvətlə qoşul" go under a collapsed toggle "Kodla qoşul".
- `Source/Dominonline/DominoSeatLobbyWidget.cpp` (+ `DominoPrototypeHUDWidget.h` only for a new handler declaration).
  - In the friends-vs-bots lobby, for the host when `Social->IsAvailable()`, the invite button reads **"Dostu dəvət et"** and opens `Social->ShowFriends()` instead of copying the code. A guest host keeps the current copy-code behaviour.
  - Lobby hint for FvB: "Dostun dəvəti qəbul edən kimi burada görünəcək." (replaces "Dostun dəvət kodu ilə qoşula bilər.").
- `Source/Dominonline/DominonlineSocialWidget.cpp` — the invite banner caption: when `Invite->bFriendsVsBots`, show "%s səni botlara qarşı birgə oyuna çağırır" (otherwise keep the current text). The friends-sheet tooltip "Host a friend room to invite friends" becomes "Dəvət üçün əvvəlcə otaq aç".
- Tests: add or update automation tests in `Source/Dominonline/DominoSocialWidgetTest.cpp` and a new `Source/Dominonline/DominoFvbInviteUiTest.cpp` (widget builds; the FvB panel shows the friend rows for a signed-in mock and the code field for a guest).

## Rules
- Do NOT break existing tests (pozma). Keep all existing widget names used by tests (`SocialInviteBanner`, `SocialInviteJoin`, `FriendsVsBots`, ...).
- Azerbaijani strings must keep their letters (ə, ı, ğ, ş, ç, ö, ü). After editing, grep your added lines for `?` inside `TEXT("...")` and fix any lost letters.
- Use the existing UI kit (`DominoUi::...`, `DominoPresentationStyle`), the same style as the neighbouring code. No new dependencies.
- No commit. Do not run UnrealBuildTool (it stalls in the sandbox); Claude builds and runs the tests.
- Write a short report to `Docs/FvB-Invite-2026-11-29/RESULT_CODEX.md`: changed files, what each change does, open questions.
