# Admin / GM — game side result (2026-12-03)

Contract: `Docs/ADMIN_GM_PLAN.md`. Only `Source/Dominonline/*` was changed. Nothing was committed, packaged or deployed.

## What the game does now

**Admin (only when `CanOpenAdminPanel()`):** Account → ADMİN has 6 big buttons instead of the "Tezliklə" rows:
PANEL · RƏQƏMLƏR, OYUNÇULAR · GM, ELANLAR, ŞİKAYƏTLƏR, AYARLAR · KUBOK, TURNİRLƏRİ İDARƏ ET.
They open one full-screen glass panel (`DominoAdminPanelWidget`) with 5 tabs, no scrolling (paged lists):

- **Panel:** the 10 `admin_dashboard` numbers, last admin actions (`admin_get_audit_log`), MƏNİM KARTIM, BÜTÜN ƏŞYALARI MƏNƏ AÇ, TURNİRLƏRİ İDARƏ ET.
- **Oyunçular:** search (`admin_find_players`) → player card (`admin_get_player`) with 5 sub-tabs:
  Məlumat (profile, coin/XP, rating, club, ban, reports, fair play, last coins/matches/reports),
  Coin / XP (amount + quick 100/500/1000/5000 + reason → + COİN VER / − COİN AL / + XP VER),
  Əşyalar (owned items: tap = revoke; catalog `admin_list_cosmetics`: tap = grant; HAMISINI AÇ),
  Ad / Mesaj (rename, personal message), Blok (ban with days or permanent / unban).
- **Elanlar:** new global announcement (title, text, style info/event/warning/maintenance, 1 h / 1 / 3 / 7 days, starts now) and the active/scheduled list (tap = end).
- **Hesabatlar:** reports list → detail → OYUNÇUNU AÇ / HESABATI BAĞLA.
- **Ayarlar:** weekly cup on/off, fair-play mode (read only), seasons, tournaments.

Every write opens a TƏSDİQLƏ / LƏĞV ET step first. One write at a time. Server errors (`{"error":"admin_…"}` or the raised `admin_required`) are shown in Azerbaijani in the panel header; unknown codes get a generic message, never the raw code. Local checks mirror the server rules (amount 1..1 000 000, reason 3..200, name 1..64, title 1..80, body ≤500) but the server stays the only real gate: `SendAdminRequest` only refuses to *send* for a non-admin.
After an action on yourself (or "unlock all for me") the game refreshes your profile (coins/level), inventory and inbox at once; after an action on the open player the card reloads.

**Every player:**
- Main menu (cafe layout) shows a glass news card: active `get_announcements` (also for guests, no token), several rotate every 8 s, tap = full text. Landscape: under the profile card. Portrait: a 124 px strip above the menu tiles, only while there is something to show. With nothing to show the card is collapsed and the layout is exactly as before.
- Signed-in players get a "Mesajlar" row with an "N yeni" badge (`get_my_messages`). The inbox (`DominoInboxWidget`) has Mesajlar / Elanlar tabs; leaving the messages tab or closing marks them read (`mark_my_messages_read`).
- Polling: announcements every 5 min, messages every 90 s, only while the menu is on screen. When a new unread note arrives (e.g. admin gave coins from the web) the profile and inventory refresh at once.
- All server text is rendered as plain culture-invariant text; control and bidi-override characters are stripped and lengths bounded.

## Files
New: `DominoAdminProtocol.*`, `DominoAdminSubsystem.*`, `DominoAdminPanelWidget.*`, `DominoNewsSubsystem.*`, `DominoNewsCardWidget.*`, `DominoInboxWidget.*`, `DominoTextCatalogAdmin.inl` (174 AZ/EN entries), `DominoAdminGmTest.cpp`.
Changed: `DominonlineAccountServices.*` (24 request kinds + endpoints), `DominonlineAccountSubsystem.*` (`SendAdminRequest`, `SendNewsRequest`, `UsesTestServices`), `DominonlineAccountWidget.*` (admin section buttons), `DominoMainMenuWidget.*` + `DominoCafeMenu.cpp` (news card + polling), `DominoText.cpp` (catalog include).

## Argument names the client sends (must match the SQL)
`admin_find_players(p_query)`, `admin_get_player(p_user)`, `admin_list_reports(p_limit)`, `admin_get_audit_log(p_limit)`,
`admin_adjust_coins/xp(p_user, p_delta, p_reason)`, `admin_grant_item/revoke_item(p_user, p_item_key, p_reason)`,
`admin_unlock_all_cosmetics()`, `admin_unlock_all_cosmetics_for(p_user)`, `admin_rename_player(p_user, p_display_name, p_reason)`,
`admin_send_message(p_user, p_title, p_body)`, `admin_set_player_ban(p_user, p_banned, p_reason, p_days|null)`,
`admin_upsert_announcement(p_id null, p_title, p_body, p_style, p_starts_at, p_ends_at)` (ISO UTC), `admin_end_announcement(p_id)`,
`admin_set_weekly_cup(p_enabled)`, `admin_resolve_report(p_report, p_note)`, `get_my_messages(p_limit=20)`, `get_announcements()` (anon), `mark_my_messages_read()`.
Parsers follow the return shapes in the plan; `rating` may be a number or `{rating}`, `club` a string or `{name}`, match rows use `won` or `result`.

## Verification
- Build `DominonlineEditor Win64 Development` (`-NoUBA -NoXGE -MaxParallelActions=2`): succeeded, no warnings in the new files. (XGE ran out of memory on the first try; `-NoXGE` fixed it.)
- `Dominonline.AdminGm.*` (4 new tests: protocol/endpoints/errors, server-is-the-gate, full panel flows + no-scroll fit at 1280×720 and 720×1280 for every tab, announcements + inbox): 4/4 pass.
- `validate_master108_theme.ps1 -Suite Regression`: **65/65 PASS**.
- UI / Account / Clubs / Tournament / Glass / PremiumMenu groups: 50 pass; the 9 failures are the `*.Live.*` tests that refuse to run without explicit live credentials (by design, not related).
- Catalog-sensitive groups (ActiveMatch, Branding, Daily, FairPlay, HandReplay, MatchOptions, Onboarding, Stats, Season, ComputerLevels, Push): 21/21 pass.

## Not done / needs others
- Not tested against the real backend: the RPCs were not deployed yet. If an RPC is missing the panel shows "Bu funksiya serverdə hələ yoxdur." and the news card simply stays hidden.
- `get_announcements` must be granted to `anon` for guests to see the banner.
- No phone check yet; no package.
- Not in the game this round: cosmetic price edits (`admin_update_cosmetic`), season edits (`admin_update_season`), admin role grant (`admin_set_admin`), fair-play enforce switch, recent matches list, reward rules — these are on the web admin only.
