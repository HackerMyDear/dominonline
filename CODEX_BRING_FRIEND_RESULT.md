# Bring-a-friend reward result

Implemented the migration, local PGlite runner, client RPC flow, friend-row reward UI, Azerbaijani catalog entries, and Unreal automation test coverage. Edits were limited to the prompt's listed files plus this requested report. Existing unrelated changes were preserved.

## Backend

- `get_bring_friend_rewards()` returns caller-relative accepted-friend progress, the three-match target, and claimable/claimed flags.
- `claim_bring_friend_reward(p_friend_id)` awards 100 coins independently to each side, with an atomic relation/claim/coin transaction and idempotent retries.
- Shared games come exclusively from `online_match_participants`, joined to result completion timestamps. Teams do not affect eligibility.
- The older profile is the inviter; the newer profile must have been created during the inclusive 14 days before the first shared game. Equal creation timestamps do not establish an inviter. New accepted friends without shared games can show 0/3 during their initial eligibility window.
- The first successful qualifying claim establishes the unique new-player relation. Either side can establish it. That reserves one of the inviter's five lifetime slots, allowing both sides to collect later without exceeding the cap.
- Both RPCs use the existing `social_caller()` identity policy. Anonymous and banned participants are excluded. Private tables and the candidate helper have no client/service-role access.
- Deterministically ordered profile locks serialize competing claims sharing a new player or inviter. Lifetime UUID records survive account deletion without preventing deletion or reopening reward slots.
- Coins go only through `apply_coins`, using its existing allowed `achievement` source and unique `bring_friend:<new-user>:<inviter>:<side>` references. No economy-source expansion was necessary.

## Client

- Added both request enum values after `FriendRivalries` and before `TableGiftSend`, with their RPC paths.
- Friends refresh now loads rivalries and then rewards. Reward loading still proceeds when the rivalry request fails; either optional failure remains silent.
- Added strict, atomic parsing for reward snapshots and successful/idempotent claim receipts.
- Accepted friend rows show localized progress or a small gold claim button. Claimed rewards show neither. Claim success refreshes friends and silently refreshes the account profile.
- Added the requested Azerbaijani header hint, button text, and progress text, with English source keys. Reward state clears on account changes.
- Kept two landscape/four portrait rows per page. The claim button shares the existing horizontal row rather than adding a separate button-height row.

## Verification

The new PGlite runner was written and run before the migration: it failed with `bring-friend RPC must exist`. Additional deletion and ban-policy regressions were observed failing before their fixes and passing afterward.

Final commands, all exit 0:

- `node supabase/tests/run-local-bring-friend.cjs Saved/GoogleSignin/pglite-deps`
- `node supabase/tests/run-local-friend-rivalry.cjs Saved/GoogleSignin/pglite-deps`
- `node supabase/tests/run-local-online-rating.cjs Saved/GoogleSignin/pglite-deps` — 6 checks passed.
- `node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps` — 418 passed, 0 failed.
- `node --check supabase/tests/run-local-bring-friend.cjs`
- Scoped `git diff --check` — no whitespace errors; Git emitted only line-ending conversion warnings.

The new runner loads every migration against isolated PGlite and covers both-side claims, two-match rejection, repeat claims/no duplicate coins, second inviter rejection, five reserved slots and the sixth rejection from either side, non-friends, pending friends, anonymous users/JWTs, bans, the exact 14-day boundary, profiles created after the first shared match, delayed claims, zero progress, atomic rollback on coin overflow, account deletion, and RPC/table/helper privileges.

Added Unreal tests: `Dominonline.Social.BringFriendProtocol`, `Dominonline.Social.Widget.BringFriend`, and editor-only `Dominonline.Social.Widget.BringFriendFits`. The layout test renders full pages with rivalry data in both claimable and progress states at 1280×720 and 720×1280 and asserts actual scroll extent below one pixel. These C++ tests and rendered layout checks were **not run**; no Unreal build was performed, as instructed. Runtime layout and compilation therefore remain unverified. Database concurrency protection was statically reviewed; the local runner does not simulate concurrent PostgreSQL connections.

Edited C++ and catalog files decode as UTF-8. Added reward `TEXT("...")` strings contain no question-mark substitutions or replacement characters. Existing question marks in unrelated catalog text and URL query strings were preserved.

A separate read-only review identified the ban guard and button-height concerns; both were addressed. No further important static correctness or concurrency findings remained. No commit, push, or database push was performed.

## Follow-up: reported Unreal automation failures (2026-12-01)

- Addressed the reported reward-page overflow by using three portrait rows or one landscape row while any accepted friend has an unclaimed reward. This preserves the separate readable progress hint, rivalry text, claim action, and existing touch-target sizes. Ordinary friends pages retain four portrait/two landscape rows; requests and blocked-player pages retain their previous capacities. A shared `ItemsPerPage()` helper controls both rendering and Next navigation, with one capacity across the entire friends list so sparse reward data cannot cause skipped friends between pages.
- Made `ParseBringFriendClaim` require JSON boolean types for both `claimed` and `already_claimed`. Unreal's `TryGetBoolField` converts strings and numbers, which allowed the existing invalid `"claimed":"true"` fixture to pass. Successful and idempotent receipts still parse; invalid receipts leave the output flag unchanged.
- Expanded `BringFriendProtocol` with string/numeric/null boolean, conflicting receipt, string coin/balance, fractional balance, and output-preservation cases. Invalid-receipt failures now identify the actual JSON input.
- Expanded `BringFriendFits` to render every page, including the partial last portrait page, in both orientations and both reward states. It retains the actual scroll-extent assertion below one pixel and checks row counts, claim actions, friend order, Next availability, and restoration of ordinary capacity after all rewards are claimed.

Validation for this follow-up: scoped `git diff --check` and strict UTF-8 decoding of the five edited C++ files passed. Source inspection confirmed Unreal's boolean coercion and consistent use of the capacity helper in rendering/navigation. The two failures supplied in the follow-up are the pre-fix regression evidence. No Unreal build or automation run was performed, as instructed; compilation and rendered scroll extents still need Claude's rerun. Backend files and all files outside the original ownership list were untouched, apart from this requested report append. No commit, push, or database push was performed.
