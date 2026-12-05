# Admin/GM web panel — result (2026-12-03)

Files changed: `Web/admin/index.html`, `Web/admin/admin.js`, `Web/admin/admin.css` (cache tags bumped to `?v=3`).
Nothing deployed, committed or pushed.

## What was built
The tabs are in two groups: **Oyun** (game) and **Sayt** (site). On a phone the tab bar is one row you can swipe sideways.

- **İcmal** (Overview): `admin_dashboard` shown as tiles. Click a tile to open its tab. Reports and fair-play counts turn red when above 0.
- **Oyunçular** (Players): search by name, username or a pasted UUID. The player card (`admin_get_player`) shows the profile, rating, last seen, club, inventory, the last 30 coin and XP moves, matches, reports against the player and fair-play flags.
  GM actions: coins ±, XP ±, give an item (dropdown from `admin_list_cosmetics`; items the player already owns are disabled), take an item away (per inventory row; `name_standard` has no button), unlock all items, rename, personal message, ban/unban, make admin / remove admin (the button is off for your own account), and delete the player's club (`admin_remove_club`).
  The ban list stays at the bottom of the tab. `/admin/#player=<uuid>` opens a card directly.
- **Şikayətlər** (Reports): `admin_list_reports` with links to both players and "Həll et" (`admin_resolve_report`, with an optional note), plus fair-play flags (`admin_list_fair_play_flags`, filtered by status, with confirm or dismiss).
- **Matçlar** (Matches): `admin_list_recent_matches`. Player names open their card.
- **Mağaza** (Shop): `admin_list_cosmetics` with search and a category filter. Each row can be edited in place and sends only the changed fields to `admin_update_cosmetic`. There is also "Hamısını mənə aç" (unlock everything for me, `admin_unlock_all_cosmetics`).
- **Oyun elanları** (In-game announcements): create or edit with `admin_upsert_announcement` and end with `admin_end_announcement`. The list shows live, scheduled and ended-in-the-last-7-days items.
- **Oyun ayarları** (Game settings): weekly cup on/off, fair-play enforce on/off, and in-place season editing (`admin_update_season`, diff patch).
- Tournaments, reward rules and the audit log behave as before. The log has Azerbaijani names for the new actions, and a player target opens that player's card. News, FAQ, site links and feedback also behave as before.

## Hard rules, as implemented
- A `confirm()` dialog comes before every destructive action: taking coins or XP, taking an item (a prompt for the reason, then a confirm), ban, unban, removing admin, ending an announcement, deleting a club, turning off an item, a season, the cup or fair play, resolving a report, and site deletes. Making someone admin, unlocking all items and grants of 100k+ coins also ask.
- The whole page builds the DOM with an `h()` helper that only sets `textContent` and attributes. No `innerHTML` is used anywhere in admin.js, including the old news/FAQ/feedback lists. A mock test with `<img onerror>` in names, reports and announcements showed it as plain text and the script did not run.
- `{error:...}` and raised errors are shown in Azerbaijani. All 19 error codes the migration returns are mapped. An unknown code is shown as "Alınmadı: <code>". A missing RPC shows "Bu funksiya serverdə hələ yoxdur (miqrasiya tətbiq olunmayıb)" (this function is not on the server yet).
- The page checks values before sending: delta 1..1,000,000 with a sign, reason 3..200 characters, name 1..64, message 1..80 / ≤500, announcement end after start and ≤60 days, price 0..10M, level 1..200, season bonus day 1..7 (ISO) and multiplier 1..5.
- No new external libraries.

## Verified
- `node --check Web/admin/admin.js` passes.
- Local preview with a mocked `client.rpc` at desktop size and at 375 px: every tab renders, the GM calls send the exact argument names from the contract, confirm dialogs fire and the console has no errors. The mock was kept out of the repo.
- Checked against the real `supabase/migrations/20261203100000_admin_gm_powers.sql`: argument names, the return shapes (`coins` / `xp` / `level` / `granted`, rating object, `live` announcements, matches without `mode`) and error codes.

## To check after the migration is live (owner, signed in as admin)
1. The overview tiles show real numbers.
2. Open your own card: the remove-admin button is greyed out. Give a test account +100 coins: a success message appears, the coin history gets a row, and the player sees "Hədiyyə" in the game.
3. Take −50 from the same account: a confirm appears. Try taking more than the balance: you should get the "balans 0-dan aşağı düşə bilməz" message (the balance cannot go below 0), with the current balance.
4. Give an item, then take it away. Rename, then rename back. Send a personal message.
5. Create a 1-day in-game announcement, check it appears in the game menu, then end it.
6. Change one shop price, then change it back. Turn the cup off and on (each with a confirm).
7. The Jurnal (audit log) shows every step above.
