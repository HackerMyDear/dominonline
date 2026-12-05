# Rivalry implementation result

Status: backend and client parsing/presentation implemented; live client RPC wiring is blocked by the permitted-file boundary. This is not yet a working end-to-end feature.

Files changed by this task (existing edits preserved):
- `supabase/migrations/20261201100000_friend_rivalry.sql` (new): private participant ledger, RLS/revokes/index, M2 recorder with only the participant insert added, authenticated-only `get_friend_rivalries()`.
- `supabase/tests/run-local-friend-rivalry.cjs` (new): PGlite integration coverage.
- `Source/Dominonline/DominonlineSocialTypes.h/.cpp`: rivalry counts and atomic, strict JSON-array parser; rejects missing, malformed, negative, fractional, overflowing and inconsistent counts, invalid UUIDs and duplicates.
- `Source/Dominonline/DominonlineSocialSubsystem.h`: per-friend rivalry snapshot.
- `Source/Dominonline/DominonlineSocialFriends.cpp`: clear rivalry snapshot on account change and successful friends refresh.
- `Source/Dominonline/DominonlineSocialWidget.cpp`: compact single-line ledger for accepted friends with data; partner suffix only with shared partner games; existing 2/4-row pagination retained.
- `Source/Dominonline/DominoTextCatalogSocial.inl`: real UTF-8 Azerbaijani translations for `Sən` and `Birlikdə`.
- `Source/Dominonline/DominoSocialFriendsTest.cpp`, `Source/Dominonline/DominoSocialWidgetTest.cpp`: parser and presentation automation tests.

Verification:
- RED first: new PGlite test failed with `friend rivalry RPC must exist` before the migration was added.
- PASS: `node supabase/tests/run-local-friend-rivalry.cjs Saved/GoogleSignin/pglite-deps` (7 groups: mixed opponent/partner histories, friendship filtering, duplicate behavior, caller-relative counts, permissions, cascade, bots and invalid results).
- PASS: `node supabase/tests/run-local-online-rating.cjs Saved/GoogleSignin/pglite-deps` (6 checks).
- PASS: text comparison confirms the M2 recorder body is identical after removing the added participant insert. No later migration redefines the recorder before this migration.
- PASS: touched C++ files decode as UTF-8; new catalogue entries contain no question marks or replacement characters.
- Unreal was not built or run, as instructed. C++ tests were added but not executed; no C++ red/green or rendered no-scroll layout claim is made.
- No commit, push, database push, or edits to prohibited files.

Open blocker / required handoff:
`UDominonlineAccountSubsystem::SendSocialRequest` accepts a fixed request enum and `DominonlineAccountServices::Endpoint` maps each enum value to a fixed path. There is no generic RPC-name parameter and no existing `get_friend_rivalries` request. The enum lives in `Source/Dominonline/DominonlineAccountServices.h`; its endpoint map lives in `Source/Dominonline/DominonlineAccountServices.cpp`. Both files are outside the explicit edit list. A permission question was submitted; no scope expansion has been received at report time. Therefore no new authentication path or HTTP workaround was introduced, and no live rivalry request is sent. Production rivalry data stays absent until this wiring is completed.

To finish: add `FriendRivalries` inside the existing social enum range and map it to `/rest/v1/rpc/get_friend_rivalries` in those two account service files. Then fetch through `Account->SendSocialRequest` after successful friends refresh; parse directly as a JSON array (the existing object-only `Success` helper cannot handle this RPC), retain generation/owner guards and cancellation, publish the snapshot and broadcast changes, and keep failures silent with an empty snapshot. Add request-flow tests once the route is available.

For Claude's Unreal verification: run `Dominonline.Social.FriendRivalryProtocol`, `Dominonline.Social.Widget.FriendRivalry`, the existing social tests, and the no-scroll automation in `DominoNoScrollPagesTest.cpp`; check both orientations with populated rivalry rows.

Other notes: historical results cannot be safely backfilled because team membership was not stored. The ledger starts with newly recorded results; duplicate historical results remain duplicates without creating inferred participants. Bot seats are skipped using M2's already-validated human arrays.
