# Codex — Change display name + Forgot password

Read Docs/Gaps-Fix-2026-11-29/COMMON_RULES.md first.

## Problems
1. Players cannot change their display name (only set at signup). Postgres already allows `update (display_name)` on own profile row, but there is no UI.
2. No "Forgot password" on the email login screen.

## Goal
- SQL `supabase/migrations/20261129180000_display_name_rpc.sql`: RPC `public.set_my_display_name(new_name text)` (wrapper to a dominonline_private function): trim; 1–64 chars; no control characters; not for anonymous guests; at most 3 changes per 24 h per player (small private log table); returns `{"display_name": ...}` or `{"error": "name_invalid" | "name_rate_limited" | "auth_required"}`. Test `supabase/tests/display_name.sql` added to `supabase/tests/run-local-social.cjs` — careful: Gemini B also edits run-local-social.cjs; instead put your suite into `supabase/tests/run-local-economy-audit.cjs`? No — Gemini C edits that one. So create your own runner `supabase/tests/run-local-account.cjs` by copying run-local-social.cjs and listing only display_name.sql. Run it with `node supabase/tests/run-local-account.cjs Saved/GoogleSignin/pglite-deps`.
- Client (DominonlineAccountSubsystem + DominonlineAccountWidget):
  - `RenameDisplayName(const FString&)` → ProfileRename request (POST JSON `{"new_name": ...}` with the user's bearer like other RPCs); on success refresh the profile; clear error messages in Azerbaijani.
  - Account sheet: "Adı dəyiş" form (text field + Save), visible only for signed-in non-guest players.
  - Login screen: "Şifrəni unutdum" link → asks for the email → PasswordRecover request (`POST /auth/v1/recover` with `{"email": ...}`, apikey header, no bearer) → message "Şifrəni yeniləmək üçün e-poçtunu yoxla." Always show the same message whether or not the email exists.
  - Unit tests for the request bodies and validation.

## Your files
supabase/migrations/20261129180000_display_name_rpc.sql, supabase/tests/display_name.sql, supabase/tests/run-local-account.cjs (new), Source/Dominonline/DominonlineAccountSubsystem.h/.cpp, DominonlineAccountWidget.h/.cpp, DominonlineAccountTypes.h/.cpp (only add; do not change ParseProfile's player_number part), DominoTextCatalogAccount.inl, DominonlineAccountTest.cpp (append tests only).

## Result
Write Docs/Gaps-Fix-2026-11-29/RESULT_CODEX.md. Do not run Unreal builds (they stall in your sandbox).
