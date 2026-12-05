# Common rules for every agent (2026-11-29 gap fixes)

Project: Dominonline, Azerbaijani domino game in Google Play closed testing.
- Client: Unreal Engine 5.8 C++ in Source/Dominonline. Backend: Cloudflare Worker in Backend/CloudflareMultiplayerPoC/src. Database: Supabase migrations in supabase/migrations (newest last).
- Background: Docs/Audit-2026-11-29-Gaps/RESULT_GEMINI.md (findings) and SUMMARY.md (what is already fixed).

Rules:
1. Edit ONLY the files your task lists as yours. Other agents are editing other files at the same time. If you truly need a change elsewhere, write it under "Needs from others" in your result file instead of editing.
2. Do NOT run Unreal builds, UnrealBuildTool, packaging, deploys, `supabase db push`, git commit or git push. Claude builds and tests everything afterwards.
3. Request kinds and endpoints are already added in DominonlineAccountServices.h/.cpp (BlockPlayer, UnblockPlayer, ReportPlayer, BlockedList in the social range; PendingMatchRewards in the daily range; ProfileRename, PasswordRecover at the end). Do not edit those two files.
4. Player-visible text: write the English text in code through DominoText::Text / DominoText::String, and add the pair to YOUR catalog file (`{TEXT("English"),TEXT("Azərbaycanca")},`). Azerbaijani letters must be real UTF-8 (ə ı ö ü ğ ş ç), never `?`.
5. SQL: new migration file with your assigned timestamp; `security definer set search_path = ''`; revoke from public/anon, grant to authenticated only what clients call; guests (anonymous) and banned players are rejected through dominonline_private.social_caller() where relevant. Add a pgTAP test file in supabase/tests in the style of supabase/tests/player_number.sql and add it to the named runner.
6. Keep changes small and in the existing style. Add unit tests (IMPLEMENT_SIMPLE_AUTOMATION_TEST, ProductFilter) for parsing/logic you add.
7. When done, write your result file: what changed (file list), how to test, open questions, "Needs from others".
