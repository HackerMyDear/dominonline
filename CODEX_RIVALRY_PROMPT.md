# Codex task: "Hesab kitabı" (friend rivalry ledger)

Goal: in the friends sheet, every friend row shows the head-to-head score between me and that friend from finished online matches, e.g. `Sən 5 – 3` (I beat them 5 times as opponents, they beat me 3 times) and `Birlikdə 4/6` (we were partners in 6 matches and won 4).

## Files you own (edit ONLY these; Claude is editing other files at the same time)
- NEW `supabase/migrations/20261201100000_friend_rivalry.sql`
- NEW `supabase/tests/run-local-friend-rivalry.cjs` (model it on `supabase/tests/run-local-online-rating.cjs`)
- `Source/Dominonline/DominonlineSocialSubsystem.h/.cpp`, `Source/Dominonline/DominonlineSocialFriends.cpp`
- `Source/Dominonline/DominonlineSocialWidget.h/.cpp`, `Source/Dominonline/DominonlineSocialTypes.h/.cpp`
- `Source/Dominonline/DominoTextCatalogSocial.inl` (all new UI strings go here, Azerbaijani)
- `Source/Dominonline/DominoSocialFriendsTest.cpp` / `DominoSocialWidgetTest.cpp` (add tests)

Do NOT touch: anything in `Backend/`, `DominoTransport*`, `DominoMatchEndWidget*`, `DominoTextCatalog.inl`, `DominonlineSocialTransport.cpp`, `DominoRematch*`.

## Backend (SQL)
1. Today `dominonline_private.online_match_results.rating_changes` has only user_id/before/after, so teams are lost. Add table `dominonline_private.online_match_participants(match_id uuid references online_match_results(match_id) on delete cascade, user_id uuid not null, team smallint not null check (team in (0,1)), won boolean not null, primary key(match_id,user_id))`, index on user_id. RLS on, revoke all from public/anon/authenticated/service_role (same style as the rating migration).
2. Re-create `public.record_online_match_result(jsonb)` from its LATEST definition (`supabase/migrations/20261123120000_online_result_m2.sql`; check that no later migration redefines it) with exactly one change: after the insert into `online_match_results`, insert the 4 participants (team = seat % 2, won = team = winner). Keep every other line, grant and check identical. Do not break duplicate handling.
3. New RPC `public.get_friend_rivalries()` returns jsonb array, security definer, `search_path = ''`, caller = `auth.uid()` (null → error 'unauthenticated'). For every accepted friend of the caller (see `public.friendships`, follow how existing friend RPCs decide "accepted") return `{friend_id, my_wins, their_wins, together_games, together_wins}` computed from participants. Only friends with at least one shared match need to appear. Grant execute to authenticated only.
4. Test (PGlite, red first): record matches with the friend as opponent and as partner, check counts; non-friend is not listed; anon cannot call; duplicate result does not double-count. Run: `node supabase/tests/run-local-friend-rivalry.cjs Saved/GoogleSignin/pglite-deps`; also re-run `run-local-online-rating.cjs` and keep it green.

## Client (C++)
- In the social subsystem, after a successful friends refresh, call `get_friend_rivalries` the same way other social RPCs are called (reuse the existing HTTP/RPC helper; no new auth paths). Store results per friend id. Failure = silently show nothing.
- In the friends sheet row, under the name, a small line: `Sən {mine} – {theirs}` and, if together_games > 0, `· Birlikdə {won}/{games}`. Hidden when there is no data. Must fit the existing no-scroll layout (see `DominoNoScrollPagesTest.cpp`).
- Add a parse unit test for the RPC JSON (bad/missing fields rejected).

## Rules
- Azerbaijani letters must stay real UTF-8 (ə, ı, ş, ç, ğ, ö, ü). After you finish, grep your added lines for `?` inside TEXT("...") and fix any broken letters.
- Do not build Unreal (UBT stalls in your sandbox); Claude builds. Do not commit, do not push, do not run `supabase db push`.
- Write a short report to `CODEX_RIVALRY_RESULT.md`: files changed, how to test, open questions.
