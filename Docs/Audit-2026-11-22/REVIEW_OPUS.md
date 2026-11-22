# Review: Opus 5.5 — Supabase iqtisadiyyatı (1-ci dalğa: O1, O2, O3)

Yoxlayan: Supervisor sessiyası, 22.11.2026.

## Qərar: QƏBUL

## Sərhədlər
- Yalnız yeni fayllar əlavə olunub: `supabase/migrations/20261122120000/120100/120200_*.sql`, `supabase/tests/economy_audit_2026_11_22.sql`, `supabase/tests/run-local-economy-audit.cjs`.
- Köhnə miqrasiyalara toxunulmayıb (`git status`: yalnız `??` sətirləri).
- Commit, push və `db push` edilməyib.

## Testlər (özüm işə saldım)
`node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps` → **49 passed, 0 failed**.

## Kod yoxlaması
- **O1** `20261122120000_online_match_coins.sql:10-12` — `online_match_complete` coin qaydası: 10 coin, `enabled=true`. `match_reward_events` check constraint-i (`20261008122058...sql:51`) online üçün həmişə bu coin qaydasını tələb edir. Map düzgündür. Testlər qalib/məğlub üçün 10 coin, idempotentlik və tək ledger sətrini yoxlayır.
- **O2** `20261122120100_verified_achievement_task_claims.sql`
  - `claim_daily_task` (73-109) və `claim_achievement` (111-145) köhnə gövdə ilə eynidir (`20261104160000...sql:155-213`), yalnız online-qeyd yoxlaması əlavə olunub. Rədd zamanı claim sətri yazılmır. Concurrency `on conflict do nothing` ilə qorunur.
  - Sübut mənbəyi `match_reward_events` cədvəlidir. Ona yalnız `register_match_reward` yazır, o da yalnız `service_role` üçündür (`20261008122058...sql:116-117`). Client online matç saxtalaşdıra bilməz.
  - `online_play_record` bütün rollardan revoke olunub və yalnız security definer funksiyalardan çağırılır. Bu düzgündür.
  - `gift_cosmetic` (149-200) yalnız `20261008200803`-də təyin olunub. Yeni gövdə ona yeni-göndərən qadağası əlavə edir. Tamamlanmış hədiyyənin təkrar sorğusu qadağadan əvvəl qaytarılır.
  - Gün sərhədi: `baku_day_start` (68-71) `Asia/Baku` vaxtı ilə düzgün hesablanır.
- **O3** `20261122120200_table_cosmetic_verification.sql` — hər iki RPC və public wrapper-lər yalnız `service_role`-a açıqdır. Funksiyalar read-only-dir, `p_keys` 16 ilə məhdudlaşır, NULL giriş fail-closed işləyir.

## Qeydlər (bloklamır)
1. **Qalıq risk:** online matç sübutu 4 real hesab tələb edir (backend-də bot ilə yer doldurma yoxdur). Alt-hesab fermasını tam bağlamır, amma xərcini xeyli artırır. 1.4 bağlı sayılır.
2. **Məhsul qərarı, istifadəçi üçün:** yalnız offline oynayan oyunçu online oynamayana qədər achievement və daily task coin-i ala bilmir. Bu RESULT-da açıq yazılıb.
3. **Client hələ hazır deyil:** `achievement_not_earned`, `daily_task_not_earned` və `gift_sender_too_new` kodlarını tanımır. Bu Gemini/client tapşırığıdır və FINAL_REPORT-a açıq bənd kimi düşür. `db push`-dan əvvəl client bu kodları ən azı neytral göstərməlidir.
4. `db push` istifadəçinin işidir. Codex-in A4 Worker dəyişiklikləri canlıda yalnız `db push`-dan sonra işləyəcək.

---

# Review: Opus — Wave 2 (O5, O6, O7)

Yoxlayan: Supervisor, 22.11.2026.

## Qərar: QƏBUL (1 kiçik düzəliş offline-coin işi ilə birlikdə edilsin)

## Sərhədlər
Yeni fayllar:
- `supabase/migrations/20261122130000_*`, `supabase/migrations/20261122130100_*`;
- `supabase/tests/tournament_tick.sql`, `supabase/tests/admin_moderation.sql`;
- `Web/admin/admin.js`, `Web/admin/admin.css`;
- `Docs/Audit-2026-11-22/TELEMETRY_PLAN.md`, `Docs/Audit-2026-11-22/TASK_CODEX_O5_TOURNAMENT_HOST.md`.

Dəyişdirilən: yalnız `Web/admin/index.html`. Hamısı Opus-un icazəli sahəsindədir. Commit, `db push` və deploy edilməyib.

## Testlər (özüm işə saldım)
`run-local-economy-audit.cjs` → **104 passed, 0 failed**.

## Kod yoxlaması
- **O5** `20261122130000_tournament_scheduler_tick.sql`
  - `:33-35`: tick yalnız `tournament_server()` ilə işləyir (`current_setting('role')='service_role'`, `20261009163208...sql:244`). Cron `set role service_role` ilə bu şərti ödəyir.
  - `:37-93`: hər addım ayrı `begin … exception` blokundadır (savepoint), ona görə bir matçın xətası digərlərini dayandırmır. Nəticə uydurulmur.
  - `:61-62`: ikiqat sessiya yaranmasının qarşısı alınıb (aktiv sessiya varsa, yenisi açılmır).
  - `:79-83`: no-show yoxlaması hər schedule revision üçün bir dəfə işləyir.
  - `:127-132`: icazələr yalnız `service_role`-a verilib.
- **O6** `20261122130100_admin_moderation_rewards.sql`
  - Bütün gövdələr `require_admin()` → `tournament_admin()` çağırır (`auth.uid()` + `user_roles.role='admin'`, `20261009032618...sql:91-92`). Wrapper `authenticated`-a açıqdır, amma gövdə hər çağırışda admin rolunu yenidən yoxlayır. Düzgündür.
  - Ban (`:71-104`): özünü və başqa admini bloklamaq olmaz, səbəb məcburidir, `auth.sessions` silinir və jurnala yazılır. LIKE wildcard-ları escape olunub (`:52`).
  - Qayda limitləri (`:138-141`): coin 0–1000, reklamla `normal..5000`, aktiv qaydada coin 0 ola bilməz.
  - `Web/admin/admin.js`: istifadəçidən gələn bütün sətirlər `esc()` ilə escape olunur. Escape olunmayanlar yalnız rəqəmlər və UUID-lərdir. SRI `index.html:184-185` faylındadır, inline script yoxdur.
- **O7** yalnız plandır (`TELEMETRY_PLAN.md`), kod yoxdur. Tapşırığa uyğundur.

## Düzəliş (kiçik, növbəti Opus işi ilə birlikdə)
1. `Web/admin/admin.js` (ban handler, `p_days: days.trim() ? parseInt(days, 10) : null`):
   - Problem: "abc" kimi rəqəm olmayan giriş `NaN` verir. `JSON.stringify(NaN)` = `null`, server bunu "həmişəlik" kimi qəbul edir. Səhv yazılmış gün sayı həmişəlik ban olur.
   - Düzəliş: `Number.isInteger` ilə yoxla, rəqəm deyilsə xəta göstər və heç nə göndərmə.

## Qeydlər (bloklamır)
- **1.7 hələ tam bağlı deyil:** sessiya açılır, amma onu host edən yoxdur. Worker tərəfi Codex tapşırığıdır (`TASK_CODEX_O5_TOURNAMENT_HOST.md`), client tərəfi Gemini G7-dir. 1x1 turnir host-u üçün main sessiyanın qərarı lazımdır.
- Cron `set role service_role`-un Supabase-də işləməsi `db push`-dan sonra yoxlanmalıdır: `select status, return_message from cron.job_run_details order by start_time desc limit 5;`. Bu istifadəçi addımları siyahısına düşür.
- `grace_deadline_at` NULL olan ready matç heç vaxt avtomatik açılmır (`:60`). Turnir yaradılarkən grace həmişə qoyulursa, problem deyil.
- Offline coin qərarının (vs_computer 10 coin, online 5 coin, limitlər) hələ RESULT-u yoxdur. Gələndə `REVIEW_SUPERVISOR_NOTES.md`-dəki yoxlama siyahısı ilə yoxlanacaq.

---

# Review: Opus — Revizya 2 (offline oyunçu da coin qazanır)

Yoxlayan: Supervisor, 22.11.2026.

## Qərar: QƏBUL

## Kiçik qərar (supervisor)
Opus push olunmamış `20261122120000/120100/130100` fayllarını redaktə edib. Bu fayllar hosted DB-də heç vaxt tətbiq olunmayıb, ona görə "köhnə miqrasiyaya toxunma" qaydası pozulmayıb. Qəbul edirəm.

## Testlər (özüm işə saldım)
`run-local-economy-audit.cjs` → **128 passed, 0 failed**.

## Yoxlama siyahısı (`REVIEW_SUPERVISOR_NOTES.md`)
- [x] Server begin/finish: `20261122120050_offline_match_completion.sql:33-46,48-91`.
  - match_id serverdə yaranır.
  - Hər oyunçunun yalnız bir açıq matçı ola bilər (`:28` unikal indeks, yeni begin köhnəni ləğv edir).
  - Ona görə paralel ferma mümkün deyil.
- [x] Müddət limitləri `:70-77`: 3 dəqiqədən qısa və 2 saatdan uzun matç rədd olunur.
- [x] Gündəlik limit `:78-83`: Bakı günündə 15 ödənilən matç, 10 coin ilə gündə ən çox 150 coin.
- [x] Limitdən sonra matç `finished` statusu alır və sayılır, amma coin vermir (`:84-87`, test `offline_matches.sql:68-83`).
- [x] Online 5 coin, vs_computer 10 coin: `20261122120000:13-18`.
- [x] Gift gate yalnız online matçları sayır (`online_play_record`, `120100:47-54,185`).
- [x] Achievement və daily ikiqat sayılmır: ödənilən offline matçın vs_computer event-i sayılmır (`completed_play_record` `120100:58-73`).
- [x] İdempotentlik: təkrar finish eyni cavabı qaytarır (test `offline_matches.sql:50`).

## Qeydlər (bloklamır)
1. **Qalıq risk (main sessiyaya bildirildi):** script ilə idarə olunan alt-hesab real oyun oynamadan pul qazana bilər.
   - Hər matç begin/finish arasında 3 dəqiqə gözləməklə keçir. Təxminən 75 dəqiqədə achievement-lər (~1825 coin) toplanır, üstəlik gündə 150 coin və daily tapşırıqlar.
   - 3 gündən sonra hesab hədiyyə göndərə bilər.
   - Audit-dən əvvəl bu ani idi, indi daha yavaş və məhduddur. Daha güclü bağlama main-in qərarıdır: gift gate-dən "və ya hesab yaşı ≥ 3 gün" alternativini çıxarmaq, yaxud alıcıya gündəlik hədiyyə limiti qoymaq.
2. `streak_3` / `streak_10` ardıcıllığı yoxlamır, yalnız qələbə sayını yoxlayır. Bu qəbul edilə bilər.
3. Köhnə `supabase/tests/rewards.sql:28,64` vs_computer üçün 1/10 gözləyir və yeni miqrasiyadan sonra hosted testdə fail olacaq. Opus onu redaktə etməyib. Main qərar versin: test yenilənsin, yoxsa FINAL_REPORT-da qeyd olunsun.
4. Client `begin_offline_match` / `finish_offline_match` çağırışlarını hələ etmir. Gemini/client tapşırığıdır, FINAL_REPORT-a düşür. Client inteqrasiya olunana qədər `db push` offline mükafatı verməyəcək.
5. Admin.js NaN düzəlişi və 2x2-only tapşırığının nəticəsi hələ gəlməyib.

---

# Review: Opus — Revizya 3

Yoxlayan: Supervisor, 22.11.2026.

## Qərar: DÜZƏLİŞ LAZIMDIR (yalnız 1 bənd)

## Testlər (özüm işə saldım)
- `run-local-economy-audit.cjs` → **142 passed, 0 failed**;
- `admin_ban_days.test.cjs` → **18 checks passed**.

## Qəbul olunanlar
- **admin.js ban müddəti** `Web/admin/admin.js:177-183,214-216`: rəqəm olmayan və ya diapazondan kənar dəyər RPC çağırılmadan rədd olunur.
- **Online 5 coin** ayrıca `20261122120010_match_coin_amounts.sql` faylında gəlir. Bu təmiz həlldir.
- **`rewards.sql`** vs_computer 10/10 və online 5/5 gözləyir, main icazə verib.
- **1x1 bağlanması** `20261122130200_tournaments_team_2v2_only.sql`:
  - Trigger seçimi düzgündür: köhnə 1x1 sətirlər ləğv oluna bilir (`:15-21`).
  - 4 nəfərdən fərqli turnir sessiyası açıla bilmir (`:29-39`).
  - Silinən heç nə yoxdur.

## Düzəliş lazımdır
1. **Gift gate** `supabase/migrations/20261122120100_verified_achievement_task_claims.sql:184-185` hələ `sender.created_at>now()-interval '3 days' and online<5` şərtini istifadə edir. 3 gündən köhnə hesab online oynamadan hədiyyə göndərə bilir.
   - Main sessiyanın qərarı (22.11): yalnız ≥ 5 online matç, hesab yaşı alternativi çıxarılsın.
   - Test də köhnə qaydanı təsdiqləyir: `supabase/tests/economy_audit_2026_11_22.sql:139` ("account older than 3 days passes").
   - RESULT-da da köhnə qayda yazılıb: `RESULT_OPUS_ECONOMY.md:70,170`.
   - Lazım olan: şərti `(online_play_record(who)).matches < 5` et. Testi "3 gündən köhnə, online matçı olmayan hesab → `gift_sender_too_new`" kimi dəyiş, RESULT-u yenilə.

---

# Review: Opus — Revizya 4 (gift gate yalnız online)

## Qərar: QƏBUL — Opus economy işi tam qəbul olundu (O1–O3, O1b, O5–O7, 2x2-only, NaN, rewards.sql)

- `20261122130300_gift_gate_online_only.sql`: `gift_cosmetic` gövdəsi `120100` ilə eynidir. `diff` ilə yoxladım: yalnız gate sətirləri dəyişib (`:35-36`). Hesab yaşı yoxlaması yoxdur.
- `create or replace` mövcud grant-ları saxlayır, ona görə icazələr dəyişmir.
- Test: `run-local-economy-audit.cjs` → **144 passed, 0 failed** (özüm işə saldım).
- `db push` sırası (istifadəçi addımı): 120000, 120010, 120050, 120100, 120200, 130000, 130100, 130200, 130300.
