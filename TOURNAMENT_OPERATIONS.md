# Tournament team and operations foundation

Project: `C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Dominonline.uproject`, Unreal Engine 5.8.3. Linked Supabase project: `cgrwidizrbruqaturueb`. No Git commit or staging is part of this task.

## Behavior and authority

`operations_enabled` opts a tournament into the new layer. Existing tournaments retain their previous flow until explicitly configured. A forming 2v2 team has one captain; a registered team must have exactly two distinct eligible profiles. One player can belong to only one team in a tournament. Invitations expire, require the recipient's own session, and cannot add a third member. Only the captain registers the pair. Until registration closes, including after the team registers, the captain can transfer captaincy. Before registration, a noncaptain can leave, and a solo captain can dissolve the forming team. A captain with a teammate first transfers captaincy. Registered membership and payment receipts remain frozen; captaincy can change between the same two members until registration closes, and closing registration records the roster lock.

`per_player` is the default entry policy. Both profiles pay the existing configured entry amount. `per_team` charges that amount only to the captain. Tournament locking followed by profile locking in UUID order makes eligibility, capacity, both debits, registrations and receipts one transaction. Missing level, capacity or balance rolls the entire package back. Exact request replay returns its receipt without another debit; a changed payload with the same request ID is rejected. No economy amount, XP rule or direct client economy permission changes.

Each registered player checks in using their own Auth UUID. Team status is the aggregate 0/2, 1/2 or 2/2, never an assertion by the captain. Admin controls the check-in window. Match schedules contain the scheduled time, ready-window opening, ready deadline and grace deadline. Rescheduling increments the revision and clears prior readiness. A player marks only their own participation ready; time and check-in checks run on the backend.

The launch read model is advisory to Unreal. `can_launch_tournament_match` is restricted to trusted server callers. The existing assignment RPC now rechecks the operational guard under the tournament lock. Four qualifying, checked-in and ready players, the current schedule revision, actual start time, tournament state and unassigned match are required for 2v2; solo requires two. Existing exact assignment replay remains available.

No-show defaults to `manual_admin`. The schema and configuration RPC accept `auto_forfeit_after_grace` as a reserved policy. The protected evaluator returns missing-ready/check-in and ineligible-user UUIDs, supports the `no_show`, `check_in_missed`, `forfeit` and `opponent_no_show` resolution reasons, records an actual due no-show audit and returns `requires_trusted_resolution=true`, `automatic_result_written=false`. All qualified players ready after grace produce `server_allocation_delayed`, not a player no-show audit. This foundation does not execute automatic forfeits or elimination. Production resolution must decide the absent side and use the existing trusted result pipeline (existing result_reason=forfeit, operational_reason such as opponent_no_show/check_in_missed in result metadata); a client cannot invent an opponent's no-show.

## Database and endpoints

Applied migrations: `supabase/migrations/20261009124859_tournament_operations.sql`, `supabase/migrations/20261009133844_tournament_no_show_evidence.sql`, and `supabase/migrations/20261009134532_tournament_captain_transfer_before_close.sql`. The latter two add absence evidence and captain transfer until close; the applied first migration was not rewritten.

Public tables added: `tournament_team_members`, `tournament_team_invitations`, `tournament_check_ins`, `tournament_match_readiness`, `player_notifications`. Existing tournaments, teams and matches gain operational fields. Private tables hold operation receipts and audit records. Every new table has RLS. Authenticated clients have scoped reads and no direct table writes; notifications are strictly own-only, including for Admin. Privileged functions live in the private schema with empty search paths and explicit execute grants. Public RPC wrappers are security invokers. Authorization uses verified database roles, not user metadata.

Own-session RPCs:

- `create_tournament_team`, `invite_tournament_teammate`, `respond_to_team_invitation`, `manage_tournament_team`, `register_team_for_tournament`
- `check_in_to_tournament`, `mark_tournament_match_ready`
- `get_tournament_operations`, `search_tournament_teammates`
- `get_player_notifications`, `mark_player_notification_read`
- `tournament_operations_admin`: verified Admin only, configure/open/close check-in/schedule
- `evaluate_tournament_no_show`: verified Admin or trusted server only

Trusted-server RPCs: `can_launch_tournament_match`, `process_tournament_operations`. No client endpoint is provided for server assignment or results.

## Durable notifications and jobs

Notification records contain owner, type, title/body, reference kind/UUID, tournament UUID, read state, timestamps, metadata and a unique owner/deduplication key. The 15 requested types are supported, plus `upcoming_match_reminder`. Invite, registration, readiness, result, advancement, elimination, completion and reward events are emitted by backend transactions/triggers. The UI provides an unread badge, vertically scrolling list, pagination, mark read and navigation to the referenced tournament's operations view.

`process_tournament_operations(after_tournament_id)` is a trusted, bounded, cursor-based job function. It handles invitation expiry and durable check-in/open/30-minute/upcoming/ready-window/starting reminders without requiring Unreal to be open. A scheduler should page until `next_cursor` is null, restart from null on the next run, and call it roughly once a minute. **Scheduler deployment is pending; `pg_cron` is not installed in the linked project.** No Cron schedule, Edge Function, push provider or FCM integration is deployed. Provider-neutral events can later feed a delivery queue with a provider-specific idempotency key and delivery state; that future worker must not alter tournament authority.

Unreal writes a small owner-bound mutation intent before a request. It contains operation kind/body/request UUID, no tokens or passwords. An uncertain response or malformed success retains the exact request for retry. Logout clears caches and ignores late replies. Payment success refreshes the own profile from the backend.

## Production dedicated-server contract

This task does not deploy a dedicated server. The next integration is:

1. Trusted allocator observes a candidate `ready_to_launch` match and calls `can_launch_tournament_match`; it treats client read models as informational.
2. Allocator reserves a healthy dedicated instance and generates a game-session UUID, match-instance UUID and result-reference UUID.
3. Allocator calls the existing `assign_tournament_match` using those exact IDs. The backend rechecks eligibility and atomically binds the assignment. Retry must reuse the same IDs; a conflicting assignment must not launch another instance.
4. Trusted routing resolves the exact four registered users into Team A/Team B and binds each to a verified active Auth session. It issues short-lived, audience-bound connection/join tokens containing the user, session, tournament/match, instance, team/seat and expiry. Server verification must reject a fifth user, duplicate seat, wrong match/session and expired or replayed admission.
5. The client receives only its connection address and scoped join token. Server credentials remain with the allocator/server; no service-role key is stored in Unreal source or player configuration.
6. Dedicated Unreal verifies admission and starts the existing authoritative game with the frozen four assignments. Operational readiness does not change Domino rules, bots, scoring or authority.
7. Existing authoritative completion feeds `DominonlineTournamentServerBridge`, which submits the assigned session/instance/result reference to the existing result RPC. Exact retries remain idempotent; conflicts remain audited. Existing bracket advancement and rewards run unchanged.
8. Allocator handles capacity, allocation failure and orphaned instances without inventing wins. Forfeit/disconnect/no-show decisions require the configured rule and trusted evidence, then use that same result pipeline.

## Validation

Backend: 57 new operational assertions, 70 existing tournament foundation assertions and 56 existing match/bracket assertions passed on the linked database after the migration. Rollback fixtures cover authorization, direct-write denial, exact team size, captain ownership, invitation ownership/replay, atomic fee rollback, both fee policies, roster lock, check-in/ready windows, assignment guard, own notifications, reminders, no-show audit and solo/result regression.

Win64 Editor Development build succeeded. 37 selected Unreal tests passed with zero test warnings/errors, covering the seven new operational groups plus existing tournament, account, inventory, gift, reward and Domino regressions. The build retains pre-existing engine-header deprecation/toolchain warnings.

The committed live fixture passed 30 runner checks plus one native Unreal integration test with zero test warnings/errors. Five confirmed disposable Auth accounts (Admin+A/B/C/D) and two disposable 2v2 tournaments exercised real password Auth, team creation/invitations/acceptance, package entry/replay, exact balances900, roster lock, check-in/ready replay, four-player trusted launch eligibility, own notifications and no duplicate reminders. In the second UI fixture the actual Player balance refreshed to800, captaincy transferred A→B→A after registration without another debit, mark-read worked, and a real Admin UI reschedule incremented revision and cleared readiness. No game session was assigned and no gameplay result was fabricated. All fixtures were removed; real Admin/profile/inventory and the real protected-session file matched before/after.

Eighteen native 1280×720 screenshots were manually inspected, separately from automation: creation, search, invite result, pending/incoming/accepted invite, registration and registered captain transfer, check-in and its lower action, scheduled match, ready, notifications, Admin teams (top/lower), Admin schedule (top/lower), and Admin rescheduled controls. Inputs, Azerbaijani glyphs, contrast, scroll access, fee disclosure and state/count labels were readable. An initial Admin view selection bug was corrected, rebuilt, rerun live and its final screenshots re-inspected. This establishes desktop rendered-state validation; full physical touch/keyboard validation is not claimed. Physical Android testing remains pending.

## Source inventory

Modified existing files (6):

- [Source/Dominonline/DominonlineAccountServices.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountServices.h>)
- [Source/Dominonline/DominonlineAccountServices.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountServices.cpp>)
- [Source/Dominonline/DominonlineAccountSubsystem.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineAccountSubsystem.cpp>)
- [Source/Dominonline/DominonlineTournamentSubsystem.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentSubsystem.cpp>)
- [Source/Dominonline/DominonlineTournamentWidget.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentWidget.h>)
- [Source/Dominonline/DominonlineTournamentWidget.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentWidget.cpp>)

New files (13):

- [Source/Dominonline/DominonlineTournamentOperationsTypes.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentOperationsTypes.h>)
- [Source/Dominonline/DominonlineTournamentOperationsTypes.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentOperationsTypes.cpp>)
- [Source/Dominonline/DominonlineTournamentOperationsSubsystem.h](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentOperationsSubsystem.h>)
- [Source/Dominonline/DominonlineTournamentOperationsSubsystem.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentOperationsSubsystem.cpp>)
- [Source/Dominonline/DominonlineTournamentOperationsWidget.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentOperationsWidget.cpp>)
- [Source/Dominonline/DominonlineTournamentOperationsTest.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentOperationsTest.cpp>)
- [Source/Dominonline/DominonlineTournamentOperationsLiveTest.cpp](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Source/Dominonline/DominonlineTournamentOperationsLiveTest.cpp>)
- [supabase/migrations/20261009124859_tournament_operations.sql](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/supabase/migrations/20261009124859_tournament_operations.sql>)
- [supabase/migrations/20261009133844_tournament_no_show_evidence.sql](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/supabase/migrations/20261009133844_tournament_no_show_evidence.sql>)
- [supabase/migrations/20261009134532_tournament_captain_transfer_before_close.sql](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/supabase/migrations/20261009134532_tournament_captain_transfer_before_close.sql>)
- [supabase/tests/tournament_operations.sql](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/supabase/tests/tournament_operations.sql>)
- [supabase/tests/test_tournament_operations_live.ps1](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/supabase/tests/test_tournament_operations_live.ps1>)
- [TOURNAMENT_OPERATIONS.md](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/TOURNAMENT_OPERATIONS.md>)

Ignored evidence lives under `Saved/TournamentOperationsValidation/`: baseline hashes/status, migration rehearsal/push, database tests/advisors, build, unit reports, guarded live checks and native screenshots. Temporary SQL files are removed after each CLI query. Test secrets stay in process memory/environment and are cleared; disposable accounts, tournaments and the isolated protected session slot are removed afterward. Real Admin/profile/inventory and the real protected-session file are compared before and after.

The existing result and advancement functions are not rewritten. Admission selection excludes unregistered forming teams, and assignment gains the operational launch guard. New notification triggers observe lifecycle/result/reward events. Those extensions are tested with the existing 70/56 assertion suites.

## Final report

1. Migrations applied:20261009124859_tournament_operations,20261009133844_tournament_no_show_evidence,20261009134532_tournament_captain_transfer_before_close. Remote history, authenticated CLI and exact cgrwidizrbruqaturueb project link verified. Applied migrations were not rewritten.
2. Invite schema: team/tournament/captain/recipient UUIDs, pending/accepted/declined/expired/cancelled states, expiry, deduplication and scoped RLS.
3. Team creation: own captain, forming roster, exactly two distinct eligible members required for registration.
4. Captain behavior: captain-only invitation/registration; audited transfer to the same teammate until registration closes, including after registration. Live A→B→A passed.
5. Invitations: username search, recipient-only accept/decline, exact replay, self/duplicate/full-team/expiry guards.
6. Registration: atomic two-player admission with eligibility and capacity validation.
7. Fees: per_player default and per_team captain-only; insufficient funds roll back the package; replay never debits twice. Existing economy amounts preserved.
8. Roster lock: registered membership stays frozen; close locks captaincy too and cancels pending invitations. No casual member replacement.
9. Check-in: own player UUID, configured window and team aggregate0/2,1/2,2/2.
10. Check-in result: all four live players checked in; exact replay passed. Protected no-show evaluation provides absence evidence and writes no automatic game result.
11. Scheduling: verified Admin controls UTC match/ready/deadline/grace times; changing schedule resets readiness and increments revision.
12. Ready: own current-match player only; current revision, participation, time and check-in validated on backend.
13. Launch: trusted server-only eligibility and existing assignment guard; live four-player readiness passed. All-ready allocation delay is not a player no-show.
14. Notifications: durable owner-only RLS records; no direct client writes.
15. Types: all15 requested plus upcoming_match_reminder, localized in Unreal.
16. In-app: badge/count, scrolling list, pagination, mark-read and referenced tournament operations navigation.
17. Push: provider-neutral events; no FCM/push integration deployed.
18. Reminders: trusted cursor-based job and dedupe tested; scheduler pending, pg_cron not installed.
19. Admin team UI: both teams, captains/members, registration, check-in, readiness and bracket state rendered and inspected.
20. Admin scheduling UI: four UTC inputs, open/close check-in, schedule change and actual readiness reset validated.
21. Player team UI: creation/search/invitation/accept/decline/pending/accepted/registration, leave before registration and transfer before close.
22. Check-in UI: opening countdown, open/confirmed states, team count and scroll-accessible action inspected.
23. Ready/next match UI: round/opponent/time/deadline,3/4 then4/4, own readiness and gated action inspected.
24. Backend tests:57 new operations+70 existing tournament+56 existing match/bracket assertions passed after final migration.
25. Live:30 guarded runner checks plus1 rendered Unreal integration passed, zero test warnings/errors. All five accounts and two tournaments cleaned. Real Admin and protected session unchanged. No match assignment or fabricated result.
26. Win64: Editor Development build succeeded; existing toolchain/engine-header warnings remain.
27. Unreal:37 tests passed with0 failures and0 test warnings after final client changes.
28. Manual visual:18 final native1280×720 screenshots inspected separately from automation. Desktop rendered-state validation passed; exhaustive mouse/keyboard/touch testing is not claimed.
29. Android: adb devices listed no connected devices; physical validation pending. Android toolchain/settings unchanged.
30. Whitespace:19 task files clean. Full-tree git diff --check flags only the pre-existing Config/DefaultEditor.ini:6 blank line at EOF.
31. Git:26 modified,185 untracked status entries (1062 expanded untracked files),0 staged. HEAD remains3dd1dda07f30fbb319ed559af924b919486bea5d.
32. Files:6 existing files modified and13 new files, with exact absolute links in Source inventory. Baseline1441 files: no unrelated modifications or missing files.
33. Bracket/results: advancement and result/reward math preserved. Admission excludes unregistered forming teams; assignment gets the launch guard; notification triggers observe events. Regression suites pass.
34. Gameplay: Domino rules/scoring/bots/networking authority/art/assets/inventory/gifting/economy amounts untouched by this task.
35. Commit: none created; nothing staged.
36. Next: **PRODUCTION DEDICATED SERVER + TOURNAMENT MATCH ROUTING**. The allocator, four verified user/session assignments, short-lived join token and existing result bridge contract is documented above.

Security/performance advisors completed at WARN level with no ERROR issues. Three pre-existing warnings remain: public.rls_auto_enable SECURITY DEFINER execute for anon; the same for authenticated; Supabase Auth leaked-password protection disabled. New operational public wrappers are security invokers. No new warning was introduced; these existing project-wide issues were not changed in this task.

No-show remains a foundation: manual_admin is default; auto_forfeit_after_grace is configurable/reserved and does not automatically write a forfeit or eliminate players. Production trusted resolution, scheduler deployment, push delivery and dedicated-server routing remain pending as described above.
