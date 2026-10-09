# Tournament / Championship foundation

Verified 2026-10-09 (Asia/Baku), UE 5.8.3, Supabase `cgrwidizrbruqaturueb`, CLI pinned to `2.120.0`. Starting and ending Git HEAD: `dcdf311`. No commit or staging.

## Requested report

1. **Migration:** `20261009032618_tournament_foundation.sql` created by CLI, rehearsed inside rollback, dry-run reviewed, pushed with `--linked --skip-vault`. Previous migrations unchanged.
2. **Tournaments:** Backend configuration, unique key, six lifecycle states, supported single elimination/league, 1v1/2v2, UTC windows, minimum/optional maximum level, capacity 2–1024, bigint fee, visibility, withdrawal/refund rules, bounded metadata, creator and finalization timestamps. Drafts require verified Admin access.
3. **Participants:** Unique tournament/user, registration states, optional team/seed/rank, score/wins/losses, timestamps and bounded metadata. Clients cannot insert/update/delete. Own raw rows readable; visible standings expose only username/display name and tournament statistics.
4. **Teams:** Same-tournament composite membership FK. Protected Admin action assigns two registered participants; start/bracket validate two members per team and 2v2 start requires at least four players. No invitation system.
5. **Reward definitions:** Placement ranges, Coin/XP, cosmetic UUID, title/badge catalog keys. Multiple overlapping packages accumulate intentionally. Up to 32 rows per tournament; definitions freeze when play starts.
6. **Reward grants:** Unique user/definition and stable event reference, snapshots of granted amounts and cosmetic receipts. Own/Admin reads only; trusted writes. Whole reward package commits atomically with existing economy/inventory ledgers.
7. **Matches:** Round/match slots, same-tournament participant/team FKs, winner membership constraints, states/times/metadata. No normal client result writes.
8. **Registration RPC:** `register_for_tournament(tournament_id, request_id)` derives `auth.uid()`; checks visibility, status, window, levels, cap and balance. There is no target-user or fee argument.
9. **Entry fee:** Exact backend row fee; paid entry uses existing `apply_coins` with source `purchase` and `tournament-entry:<request_id>`. Free entry creates no ledger debit.
10. **Idempotency:** Persistent private receipt, tournament/profile locks, unique participant. Same request returns historical receipt before current eligibility checks. Changed tournament with the same request is rejected. Two concurrent real HTTP joins yielded one participant/debit. Unreal saves only owner/tournament/request UUIDs before spending and reuses the request after connection loss/restart; historical balances never replace a freshly fetched profile.
11. **Withdrawal:** Own registered/checked-in entry before close, if enabled. Default `none` and `admin_only` give no automatic refund. Explicit `full_before_close` refunds the original fee once via a correction ledger. Withdrawn players cannot rejoin in this foundation. Cancellation does not automatically refund; a separate Admin refund workflow remains future work.
12. **Lifecycle:** Draft → open → closed → in progress → completed; cancellation from nonterminal states. Scheduled start and final placements checked. Completed/cancelled tournaments cannot reopen.
13. **Admin controls:** Functional create/edit-draft/open/close/start/complete/cancel, participants, rewards, team assignment, bracket scaffold and protected placement/finalization. Every mutation checks current `public.user_roles`; user metadata and client hiding are never authorization.
14. **Player flow:** Visible list, four sections, detailed rules/rewards, paid/free join confirmation, exact fee/balance quote, registered status, withdrawal, bracket and standings views. Lists page by 50; participant/standing pages by 100.
15. **Capacity:** Serialized registration under tournament row lock; unique tournament/user enforced. Active count excludes withdrawn/disqualified entries. Cap test passed.
16. **Levels:** Backend minimum and optional maximum checks, mirrored only for UI eligibility. Existing XP curve (levels 1–5) unchanged; configuring level 10/20 requirements does not add those levels to the curve.
17. **Reward configuration:** Native Admin placement-range form for Coin, XP and catalog cosmetics/title/badge. Edit/remove before start. Numeric/date errors keep form values available for correction.
18. **Coin rewards:** Existing trusted `apply_coins`, source `match_reward`, stable tournament/definition/user reference. Fixture A: 200 → 190 entry → 290 after first-place 100. B: 200 → 190 → 240 after second-place 50.
19. **XP rewards:** Existing trusted `apply_xp`, source `tournament`; fixture A received exactly 25 XP, B zero. Global match reward rules unchanged.
20. **Cosmetic rewards:** Existing `grant_cosmetic`, source `tournament_reward`; no new ownership system. Exclusive fixture badge created one inventory ownership/acquisition.
21. **Exclusive readiness:** Existing catalog exclusive flags respected by shop/gifting; trusted tournament grant can deliver the item. Disposable lightweight badge removed after validation; no production item or heavy asset added.
22. **Bracket:** Admin generation creates power-of-two round scaffold, ready first-round pairs, pending future slots/byes; repeat creates no duplicate. No authoritative match execution, bye advancement or winner advancement yet.
23. **League:** Score/wins/losses/rank standings and participant metadata ready for future draws/point difference/tie-break score. No seasonal ranking or complex tie-break algorithm.
24. **Forgery prevention:** No unrestricted match-result mutation. Player direct match/participant/reward writes and all Admin actions denied. Final ranks currently come only from protected Admin placement actions, auditable in the private Admin audit.
25. **Subsystem:** `UDominonlineTournamentSubsystem` owns reads/mutations/cache, delegates, request generation guards, durable join intent and sanitized errors. Types and snapshot getters expose read-only Blueprint data. Whitelisted Account transport retains private session tokens. HTTP is absent from widgets.
26. **Player UI:** Account profile **TURNİRLƏR** entry, touch-sized actions, scrollable lists/details, readable UTC dates, confirmation, own registration/reward, bracket/standings.
27. **Admin UI:** Existing verified Admin panel **TURNİRLƏRİ İDARƏ ET** entry; form-backed configuration and all requested lifecycle operations. Display labels localized while backend option keys remain server data.
28. **Backend tests:** **70 passed**, remote rollback suite. Includes all requested 23 security areas, each Admin action denial, forged metadata denial, cross-user argument denial, hidden draft details, no client Coin/XP/level writes, receipt conflicts, post-completion replay, refund replay, team membership, bracket idempotency and forced delivery failure rollback.
29. **Live tests:** HTTP fixture run **21 checks passed**, including concurrent duplicate joins. Final real-render Unreal Admin/A/B run passed, followed by independent remote exact ledger checks. Three disposable Auth users, tournament and badge cleaned; zero fixture remnants. Real Admin Auth/role/profile/inventory and real DPAPI session hashes unchanged in both runs.
30. **Win64:** Final Editor Development build succeeded. Existing engine FontFace deprecation and nonpreferred MSVC version notices remain; no toolchain change.
31. **Unreal tests:** **22/22 succeeded, zero test warnings/errors**: 4 new tournament groups cover the requested 16 topics; 18 existing Account/Inventory/Gift/Reward tests remain passing. Live tournament test: **1/1, zero test warnings/errors**. Existing engine startup plugin diagnostics occur outside the test result events.
32. **Manual visuals:** Final **15 actual 1280×720 renders individually inspected** after changes. Seven requested Player states and six requested Admin views, plus lower reward controls and completed header. Fixed tab/footer contrast, raw format/refund labels and unset-rank display. Scroll-boundary clipping is intentional; all form fields/actions are reachable by scrolling. This is visual validation; physical mouse/keyboard input was not independently exercised.
33. **Android:** Large native controls and state gating implemented; no hover-only interaction. `adb devices` returned no connected device. Physical touch, keyboard, DPI/rotation and on-device behavior remain pending; no Android build/device PASS claimed.
34. **Whitespace:** Task-scoped tracked diff and all newly added text files pass. Whole-tree `git diff --check` retains the pre-existing `Config/DefaultEditor.ini:6` blank line at EOF, preserved.
35. **Git:** **27 modified, 184 untracked entries, zero staged** (`--untracked-files=normal`). Baseline was 20 modified/172 untracked. All unrelated work preserved; HEAD `dcdf311` unchanged.
36. **Files:** Exactly **19 task files** listed below: 7 existing source files extended and 12 new files. Ignored reports/screens/session fixtures under `Saved/TournamentValidation` are validation artifacts, excluded from staging.
37. **Preservation:** Hash comparison across **1,417 baseline files** found only the seven expected source changes and zero unexpected changes. Gameplay/scoring/bots/turn/multiplayer, Pack Rev 1, tea glow, café/characters/assets, Android configuration/toolchain, previous migrations, Auth/roles and economy values remain intact. Gift helper qualification is compilation-only; normalized gifting source logic matches HEAD.
38. **Commit:** None created; nothing staged.
39. **Next:** **TOURNAMENT MATCH INTEGRATION + BRACKET ADVANCEMENT** — authoritative match allocation/results, bye/winner advancement, cancellation/refund operations, and integration with existing domino server flow under a separate authorized task.

## Exact task file inventory

| File | Change |
|---|---|
| [20261009032618_tournament_foundation.sql](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/supabase/migrations/20261009032618_tournament_foundation.sql>) | New schema/RLS/private implementations and invoker RPCs |
| [tournament.sql](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/supabase/tests/tournament.sql>) | New 70-check rollback security suite |
| [test_tournament_live.ps1](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/supabase/tests/test_tournament_live.ps1>) | New guarded HTTP/Unreal fixture runner and cleanup |
| [DominonlineTournamentTypes.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentTypes.h>) | New types and protocol declarations |
| [DominonlineTournamentTypes.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentTypes.cpp>) | New strict parsing, eligibility/date/math, safe errors and UUID-only intent storage |
| [DominonlineTournamentSubsystem.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentSubsystem.h>) | New subsystem interface |
| [DominonlineTournamentSubsystem.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentSubsystem.cpp>) | New guarded RPC/cache/session/presentation flow |
| [DominonlineTournamentWidget.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentWidget.h>) | New native widget/action/choice classes |
| [DominonlineTournamentWidget.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentWidget.cpp>) | New Player/Admin screens, configuration and confirmation forms |
| [DominonlineTournamentTest.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentTest.cpp>) | New four unit groups |
| [DominonlineTournamentLiveTest.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentLiveTest.cpp>) | New real-render Admin/A/B fixture flow and screenshots |
| [DominonlineAccountServices.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountServices.h>) | Append six tournament request kinds |
| [DominonlineAccountServices.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountServices.cpp>) | Append six RPC endpoint mappings |
| [DominonlineAccountSubsystem.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountSubsystem.h>) | Declare narrow tournament transport bridge |
| [DominonlineAccountSubsystem.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountSubsystem.cpp>) | Whitelist, freshness, Admin and generation checks on bridge |
| [DominonlineAccountWidget.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountWidget.h>) | Declare two tournament navigation callbacks |
| [DominonlineAccountWidget.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountWidget.cpp>) | Player entry and functional Admin tournament entry |
| [DominonlineGiftTypes.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineGiftTypes.cpp>) | Qualify existing helper symbols to prevent changed unity grouping collisions; behavior unchanged |
| [TOURNAMENT_FOUNDATION.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/TOURNAMENT_FOUNDATION.md>) | This permanent report and usage/validation inventory |

## Operation and limits

`get_tournaments(list_offset, admin_view)` supplies backend options and visible/Admin pages. `get_tournament_details(tournament_id,page_offset)` supplies own registration/reward, visible standings and full match scaffold. `register_for_tournament` accepts only the tournament/request UUID pair; `withdraw_from_tournament` derives the same own identity. `admin_tournament_action(tournament_id,action,payload)` is a verified Admin endpoint; supported actions are create/edit/reward/remove_reward/team/bracket/placement/open/close/start/complete/cancel. `finalize_tournament_rewards(tournament_id)` requires a current verified Admin and completed tournament.

`title_reward` and `badge_key` are existing catalog keys whose categories must be title/badge. Cosmetic/badge/title grants use the existing inventory primitive; setting them does not automatically equip items. Multiple rows can deliver participation plus placement rewards. Direct client economy and inventory writes remain denied. Free/paid/default-refund rules are tournament data. Reserved bot/late registration flags are currently constrained false; double elimination/Swiss, real money, live matchmaking, spectator flow and complex rankings are not implemented.

Create forms use UTC ISO 8601 (for example `2026-10-09T12:00:00Z`); Player dates explicitly say UTC. Participant limits count individuals, including 2v2 mode. Admin team selectors currently work on the displayed participant page; the protected team RPC can assign any two valid unassigned participants in the tournament. Future cross-page team UX can be expanded independently.

## Advisors and evidence

No new tournament security/performance warnings; no advisor errors. Three pre-existing WARNs remain unchanged: `public.rls_auto_enable()` executable by anon, the same function executable by authenticated, and Auth leaked-password protection disabled. These settings were not changed under the preservation requirements.

Ignored evidence folder: [Saved/TournamentValidation](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/TournamentValidation>). Contains migration rehearsal/dry-run/push, `Security.json`, `Advisors.json`, HTTP and Unreal live `Completion.json`/`RemoteResult.json`, final `UnitReport/index.json`, live `UnrealLive/Report/index.json`, build log, visual review/screens, baseline hashes, preservation comparison and final Git status. No production server secret/database password/password/refresh token is written in task source or evidence. Live fixture passwords are random, held only in process memory/environment, and cleared by the runner; actual protected sessions are checked by hash without reading tokens.

Reproduce remote security with pinned CLI `db query --linked --file supabase/tests/tournament.sql -o json`. Run the guarded disposable live runner with `-AllowFixtureSeed`, and add `-Unreal` for the rendered game flow after a Win64 build. Neither path commits/stages files. CLI database operations are run sequentially because temporary login-role credentials can collide with simultaneous CLI connections.
