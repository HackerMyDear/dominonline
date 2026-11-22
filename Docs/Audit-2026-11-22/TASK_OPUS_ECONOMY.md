# Tapşırıq: Opus 5.5 — Supabase iqtisadiyyatı + audit

Mənbə: `Docs/22.11.2026 NEON Auidit.MD` (1.2, 1.4, 2.3 RPC hissəsi).

## Sərhədlər
- Yalnız `supabase/migrations/` (yeni fayllar) və `supabase/tests/`. Köhnə miqrasiyaları redaktə etmə.
- `supabase db push` istifadəçinin icazəsi ilə.

## O1. Online mükafat (audit 1.2) — KRİTİK
Fakt: `claim_own_match_reward` (`20261008122058...sql:136`) XP **və** coin qaydasını birlikdə yoxlayır. `coin_reward_rules.online_match_complete` = `enabled=false, 0/0` → online matçdan nə coin, nə XP alınır.
- Yeni miqrasiya: `online_match_complete` → `normal_amount = <istifadəçi qərarı, təklif 10>`, `enabled = true`; `rewarded_total_amount` / `rewarded_enabled` mövcud rewarded-ads axınına uyğun.
- `online_match_win` coin mənbəyi necə map olunur — yoxla (`register_match_reward`).
- Test: online nəticə → claim uğurlu, balans artır, təkrar claim idempotent.

## O2. Coin farming (audit 1.4) — KRİTİK
`claim_achievement` / `claim_daily_task` (`20261104160000...sql:155-213`) şərti yoxlamır.
- Achievement-lər üçün server tərəfli şərt: `player_ratings.matches/wins`, offline tamamlanma qeydləri əsasında `achievement_definitions`-a şərt sahəsi (məs. `min_online_matches`) və yoxlama.
- Daily task-lar üçün: həmin günün server qeydlərinə (match_reward_events) əsaslanan yoxlama.
- Əlavə müdafiə: `gift_cosmetic` göndərmək üçün minimum (məs. 5 tamamlanmış online matç və ya hesab yaşı ≥ 3 gün).

## O3. Codex üçün RPC-lər (audit 2.3)
- `dominonline_private.verify_table_props(p_user uuid, p_keys text[]) returns text[]` (`player_inventory`).
- `dominonline_private.verify_table_gift(p_sender uuid, p_event uuid, p_item_key text) returns boolean` (`20261105130000_social_table_gifts.sql`).
- Yalnız `service_role`-a icazə. Hazır olanda Codex-ə "Mərhələ B başla" de.

## O4. Audit
- `RESULT_CODEX_BACKEND.md` və `RESULT_GEMINI_CLIENT.md` gələndə diff-i yoxla, testləri özün işə sal, problemləri qaytar.
