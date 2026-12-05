# Admin / GM powers — contract (2026-12-03)

Owner's request: "Admin üçün hər səlahiyyəti ver. Web üzərindən hər şey edə bilsin və bu etdiklərini oyunda
yansısın, eyni ilə oyunda hər şeyi edə bilsin — auditor və GM funksiyaları hər biri olsun."

Three parts, split by files:

| Part | Owner | Files |
|---|---|---|
| Server (SQL RPCs, tests) | main session | `supabase/migrations/20261203100000_admin_gm_powers.sql`, `supabase/tests/admin_gm_powers.sql`, `supabase/tests/run-local-economy-audit.cjs` |
| Web admin | web session | `Web/admin/*` only |
| In-game admin + announcements | game session | `Source/Dominonline/*` (account widget, account services, menu banner, new admin widget files) |

## Hard rules (all parts)

- Every admin RPC calls `dominonline_private.require_admin()` (raises `admin_required`, errcode 42501).
  The client hiding a button is never the security; the server is.
- Every write is written to `dominonline_private.admin_audit_log` (new actions listed below).
- Every write that touches a player (coins, XP, items, rename, message) also drops a personal
  announcement into the player's in-game inbox so the change is visible in the game.
- Coins/XP move only through `apply_coins` / `apply_xp` (ledger rows), never by direct `update profiles`.
- Admins cannot ban, demote or take coins from themselves by accident (self-checks below).
- Text the client shows comes from the server as data; render it as plain text (no rich text / HTML injection).
- Errors come back as `{"error":"admin_..."}` jsonb (like the existing moderation RPCs) or as a raised `admin_required`.

## RPC contract (all `public.*`, `security invoker` wrappers over `dominonline_private.*`, granted to `authenticated`)

Existing and unchanged (already used by the web admin):
`get_my_role()`, `admin_find_players(p_query)`, `admin_set_player_ban(p_user,p_banned,p_reason,p_days)`,
`admin_list_bans()`, `admin_get_reward_rules()`, `admin_set_coin_reward_rule(...)`, `admin_set_xp_reward_rule(...)`,
`admin_get_audit_log(p_limit)`, `admin_list_fair_play_flags(p_status,p_limit)`, `admin_review_fair_play_flag(p_flag,p_status,p_note)`,
`admin_set_fair_play_enforce(p_enforce)`, `admin_remove_club(p_club_id)`, `admin_tournament_action(...)`,
`admin_unlock_all_cosmetics()` (migration 20261202600000).

New in `20261203100000_admin_gm_powers.sql`:

### Auditor (read only)
| RPC | Returns |
|---|---|
| `admin_dashboard()` | `{players_total, players_new_24h, online_now (presence < 2 min), online_15m, matches_24h, coins_total, open_reports_7d, open_fair_play_flags, active_bans, active_announcements, server_time}` |
| `admin_get_player(p_user uuid)` | `{profile:{id,username,display_name,level,xp,coins,created_at,last_seen_at,is_admin,banned_until,ban_reason}, rating, inventory:[{item_key,display_name,category,quantity,source,acquired_at,expires_at}], coin_tx:[last 30 {amount,source,reference_id,balance_after,created_at}], xp_tx:[last 30 ...], matches:[last 20 {mode,result/won,created_at,coins,xp}], reports_against:[last 20 {reason,details,created_at,reporter}], reports_made_count, fair_play_flags:[...], club}` or `{"error":"admin_player_not_found"}` |
| `admin_list_reports(p_limit int default 50)` | latest reports `[ {id,reporter,reporter_name,target,target_name,reason,details,created_at,target_report_count} ]` |
| `admin_list_recent_matches(p_limit int default 50)` | latest finished online matches `[ {match_id,mode,finished_at,players:[{user_id,name,won}]} ]` |
| `admin_list_cosmetics()` | every cosmetic item `[ {item_key,display_name,category,rarity,coin_price,is_active,is_purchasable_with_coins,required_level,sort_order,owners} ]` |
| `admin_get_game_config()` | `{weekly_cup:{enabled,...}, fair_play:{enforce,...}, seasons:[{season_key,title,starts_at,ends_at,claim_until,is_enabled,bonus_weekday,bonus_multiplier}], announcements:[active+scheduled]}` |

### GM (writes, all audited, all notify the target player)
| RPC | Effect | Audit action |
|---|---|---|
| `admin_adjust_coins(p_user uuid, p_delta bigint, p_reason text)` | `apply_coins` with `admin_grant` (delta>0) or `correction` (delta<0); `|delta|` 1..1,000,000; reason 3..200 chars; balance may not go below 0 | `coins` |
| `admin_adjust_xp(p_user uuid, p_delta bigint, p_reason text)` | `apply_xp` source `admin_grant`; `|delta|` 1..1,000,000 | `xp` |
| `admin_grant_item(p_user uuid, p_item_key text, p_reason text)` | `grant_cosmetic(..., 'admin_grant', 'admin:'||gen_random_uuid())` | `grant_item` |
| `admin_revoke_item(p_user uuid, p_item_key text, p_reason text)` | deletes the inventory row (unequips it first); `name_standard` protected | `revoke_item` |
| `admin_unlock_all_cosmetics_for(p_user uuid)` | same as `admin_unlock_all_cosmetics()` but for any player | `unlock_cosmetics` |
| `admin_rename_player(p_user uuid, p_display_name text, p_reason text)` | sets `profiles.display_name` (1..64 chars, trimmed) | `rename` |
| `admin_set_admin(p_user uuid, p_is_admin boolean)` | adds/removes the `admin` role; cannot demote yourself | `role` |
| `admin_send_message(p_user uuid, p_title text, p_body text)` | personal in-game announcement for one player | `message` |
| `admin_upsert_announcement(p_id uuid, p_title text, p_body text, p_style text, p_starts_at timestamptz, p_ends_at timestamptz)` | global in-game banner; `p_id` null = new; style in `info,event,warning,maintenance`; title 1..80, body 0..500; ends_at > starts_at, max 60 days | `announcement` |
| `admin_end_announcement(p_id uuid)` | ends it now | `announcement` |
| `admin_update_cosmetic(p_item_key text, p_patch jsonb)` | allowed keys only: `coin_price` (0..10,000,000), `is_active`, `is_purchasable_with_coins`, `required_level` (1..200), `sort_order`, `display_name` (1..100) | `cosmetic` |
| `admin_set_weekly_cup(p_enabled boolean)` | flips `weekly_cup_config.enabled` | `config` |
| `admin_update_season(p_season_key text, p_patch jsonb)` | allowed keys: `title`, `subtitle`, `starts_at`, `ends_at`, `claim_until`, `is_enabled`, `bonus_weekday`, `bonus_multiplier` | `season` |
| `admin_resolve_report(p_report uuid, p_note text)` | deletes the report row after review (kept in audit log with its content) | `report` |

### Player side (what makes admin actions visible in the game)
| RPC | Who | Returns |
|---|---|---|
| `get_announcements()` | anon + authenticated | active global announcements (now between starts_at/ends_at), newest first, max 5: `[ {id,title,body,style,starts_at,ends_at} ]` |
| `get_my_messages(p_limit int default 20)` | authenticated | own personal messages (admin messages + automatic "Admin sənə 500 coin verdi" notes) `[ {id,title,body,kind,created_at,is_read} ]` |
| `mark_my_messages_read()` | authenticated | `{marked: n}` |

Automatic personal message texts (Azerbaijani, written by the server):
- coins +N: title `Hədiyyə`, body `Admin sənə N coin verdi.` (+ reason); coins −N: `Balansın düzəldildi: −N coin.`
- XP: `Admin sənə N XP verdi.`; item: `Yeni əşya: <display_name>`; unlock all: `Bütün əşyalar açıldı.`; rename: `Adın dəyişdirildi: <name>`.

## Not in this round (follow-up)
Live room control on the Cloudflare Worker (list live rooms, kick, close a room, admin spectate any room,
server-wide maintenance switch that stops new matches). Needs Worker changes and a deploy.
