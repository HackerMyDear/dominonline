# Nəticə: Opus 5.5 — Supabase iqtisadiyyatı (O1, O2, O3)

Tarix: 22.11.2026. Heç nə commit, push və ya `db push` edilməyib.

## Yeni fayllar (köhnə miqrasiyalara toxunulmayıb)
- `supabase/migrations/20261122120000_online_match_coins.sql` — O1 (ilkin: online 10)
- `supabase/migrations/20261122120010_match_coin_amounts.sql` — revizya 3: vs_computer 10, online 5
- `supabase/migrations/20261122120050_offline_match_completion.sql` — O1b (revizya 2)
- `supabase/migrations/20261122120100_verified_achievement_task_claims.sql` — O2
- `supabase/migrations/20261122120200_table_cosmetic_verification.sql` — O3
- `supabase/tests/economy_audit_2026_11_22.sql` — pgTAP (rollback-only), 54 yoxlama
- `supabase/tests/offline_matches.sql` — pgTAP, 22 yoxlama (revizya 2–3)
- `supabase/tests/run-local-economy-audit.cjs` — bütün miqrasiyaları PGlite-da işə salıb suite-i çalışdırır

## O1. Matç mükafatı (revizya 2, 22.11.2026: hamı coin qazanır)
Qərarı main sessiya istifadəçi adından verib. Supervisor-un yoxlama siyahısına görə ("köhnə fayl redaktə olunmamalıdır") `20261122120000` ilkin halına (online 10) qaytarılıb. Yeni məbləğlər ayrıca `20261122120010_match_coin_amounts.sql` miqrasiyasındadır.
- `vs_computer_complete`: `normal_amount=10`, `rewarded_total_amount=10`, enabled, `rewarded_enabled=false`.
- `online_match_complete`: `normal_amount=5`, `rewarded_total_amount=5`, enabled, `rewarded_enabled=false`.
- Online-da qalib də, məğlub da 5 coin alır. XP: məğlub 10, qalib 15. Kompüterə qarşı matç 5 XP verir.
- Reklam coin-ləri ayrıca axından gəlir (`begin_ad_reward` / `confirm_ad_reward`), ona görə matç-reward-ın `rewarded` seçimi bağlıdır.

## O1b. Offline matç sübutu (yeni: `20261122120050_offline_match_completion.sql`)
**Risk yoxlaması:** əvvəllər server vs_computer matçının tamamlandığını heç cür sübut etmirdi, `register_match_reward`-ı vs_computer üçün çağıran yox idi. 10 coin ilə client-in sözünə güvənmək limitsiz farming deməkdir. Ona görə main sessiyanın dizaynı tətbiq olunub.

RPC-lər (authenticated):
- `public.begin_offline_match() returns jsonb`
  - Cavab: `{match_id, started_at}`.
  - Oyunçunun eyni anda 1 açıq matçı ola bilər, yeni çağırış köhnəsini ləğv edir.
- `public.finish_offline_match(p_match uuid, p_won boolean) returns jsonb`
  - Uğur: `{finished:true, duplicate, match_id, won, rewarded, reward_event_id, paid_today, daily_paid_limit:15}`.
  - Yalnız sahibi çağıra bilər. Başlanğıcdan ən az 3 dəqiqə, ən çox 2 saat keçməlidir.
  - İdempotentdir: təkrar çağırış eyni cavabı qaytarır, nəticə dəyişmir.
  - Bakı günü ərzində ilk 15 matç `register_match_reward(..., 'vs_computer', 'vs_computer_complete')` çağırır. Client sonra mövcud axınla claim edir (`get_my_match_reward(match_id)` → `claim_my_match_reward(reward_event_id,'normal')`) və 10 coin + 5 XP alır.
  - 16-cı matçdan başlayaraq: matç qeydə alınır və achievement/daily sayına düşür, amma reward event yaranmır. Coin və XP verilmir.
  - Gündəlik coin tavanı: 15 × 10 = 150 coin.
- Xəta kodları:
  - `offline_auth_required`
  - `offline_match_invalid`
  - `offline_match_not_found` (başqasının matçı da bu kodu alır)
  - `offline_match_cancelled`
  - `offline_match_expired`
  - `offline_match_too_short` (`seconds_left` sahəsi ilə)
- Qalıq risk: `p_won` client-in sözüdür. O yalnız win tələbli achievement/task-lara təsir edir, birbaşa coin vermir. 3 dəqiqə və gündə 15 matç qaydası matç sayının saxta artırılmasını yavaşladır.

## O2. Coin farming (revizya 2)
- Sayım: serverdə qeydə alınmış istənilən tamamlanmış matç. Bura online/turnir `match_reward_events` və `finished` offline matçlar daxildir (ödənilmiş və ya tavandan sonrakı). Ödənilmiş offline matçın vs_computer event-i ikinci dəfə sayılmır.
- `achievement_definitions`: `min_matches`, `min_wins`, `online_only`. Dəyərlər (matç/qələbə):

  | Achievement | Matç | Qələbə | Qeyd |
  |---|---|---|---|
  | first_win, blitz_win, dry_win | 1 | 1 | |
  | domino_close, fish | 1 | 0 | |
  | big_hand | 2 | 0 | |
  | legend | 3 | 1 | |
  | streak_3 | 3 | 3 | |
  | closer_50 | 10 | 0 | |
  | streak_10 | 10 | 10 | |
  | regular_25 | 25 | 0 | dəqiq yoxlama |
  | online_10 | 10 | 0 | dəqiq yoxlama, yalnız online |

- `daily_task_definitions`: `min_matches_today`, `min_wins_today`, `online_only`.
  - `play_matches`: matç sayı = target.
  - `win_match`: qələbə sayı = target.
  - `play_online`: target, yalnız online.
  - Qalan tapşırıqlar: həmin Bakı günü ən az 1 matç.
- Xəta kodları əvvəlki kimidir: `achievement_not_earned` / `daily_task_not_earned`. Cavab sahələri dəyişib:
  - achievement: `matches`, `matches_needed`, `wins`, `wins_needed`, `online_only`
  - daily: `matches_today`, `matches_needed`, `wins_today`, `wins_needed`, `online_only`
  - Rədd zamanı claim sətri yazılmır, coin verilmir.
- `gift_cosmetic` qaydası: yalnız 5 tamamlanmış **online** matç (revizya 4-də hesab yaşı alternativi çıxarılıb), əks halda `gift_sender_too_new`. Offline matçlar sayılmır, bu test olunub.
- `supabase/tests/rewards.sql` main sessiyanın icazəsi ilə (yeganə istisna) yeniləndi: vs_computer 10/10, online 5/5 yoxlaması, normal claim 10 coin, balanslar 10/20. Lokal PGlite-da işə salındı: 62 reward checks passed.

## O3. Worker üçün RPC-lər (yalnız `service_role`)
- `public.verify_table_props(p_user uuid, p_keys text[]) returns text[]` → `dominonline_private.verify_table_props(uuid, text[])`
- `public.verify_table_gift(p_sender uuid, p_event uuid, p_item_key text) returns boolean` → `dominonline_private.verify_table_gift(uuid, uuid, text)`
- Public wrapper lazımdır, çünki PostgREST yalnız `public` sxemini açır. `codex-driver` sessiyasına "Mərhələ B (A4) başla" mesajı göndərilib, dəqiq imzalar və body nümunələri ilə.

## Testlər (lokal PGlite, hosted DB-yə toxunulmayıb)
```
node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
144 passed, 0 failed   (revizya 4, bütün suite-lər; ilk versiya: 49)
```
Regresiya yoxlaması (hamısı keçdi):
```
social                118 passed, 0 failed
rewarded-ads          All 18 rewarded-ads checks passed.
online-rating         6 checks passed
daily-rewards         8 checks passed
friend-rooms          10 friend-room contract groups PASS
profile-foundation    Local checks passed: 54
google-oauth-profile  PASS
```

## İstifadəçinin addımları
1. Miqrasiyaları nəzərdən keçir (revizya 2: offline matçlar da coin verir, gündə 15 matç tavanı).
2. `supabase db push` — bütün yeni miqrasiyalar (bax: "Wave 2 — istifadəçinin addımları").
3. İstəyə bağlı: hosted DB-də `supabase/tests/economy_audit_2026_11_22.sql` faylını işə sal. Rollback-only-dir, pgTAP lazımdır.
4. Codex-in Worker dəyişiklikləri (A4) yalnız `db push`-dan sonra canlıda işləyəcək.
5. Commit/push — icazə ilə.

## Açıq qalan
- O4: `RESULT_CODEX_BACKEND.md` və `RESULT_GEMINI_CLIENT.md` hələ yoxlanmayıb, fayllar gələndə yoxlanacaq.
- Client hələ tanımır: `achievement_not_earned`, `daily_task_not_earned`, `gift_sender_too_new` (G9) və `begin_offline_match` / `finish_offline_match` axını ilə `offline_match_*` kodları (G10).

## Wave 2 — O5 (audit 1.7, backend): turnir matçlarının avtomatik başlaması
İddia kodda yoxlandı və **doğrudur**: `process_tournament_operations` özü `"scheduler_deployed": false` qaytarır. Heç bir cron yoxdur, `allocate_match_server` funksiyasını heç kim çağırmır.
- Yeni miqrasiya: `supabase/migrations/20261122130000_tournament_scheduler_tick.sql`
  - `dominonline_private.tournament_tick()` / `public.tournament_tick()` (yalnız service_role). Bir keçiddə bunları edir: köhnəlmiş sessiyaları bağlayır, bildirişlər göndərir (bütün turnirlər, cursor ilə), oyunçuları hazır olan matç üçün sessiya açır (`requested` + seat roster) və grace deadline keçəndə no-show yoxlaması edir. Hər addım ayrı sub-transaction-dadır, bir matçın xətası digərlərini dayandırmır. Nəticə uydurulmur.
  - `public.list_pending_tournament_sessions(p_limit)` (yalnız service_role): hələ heç bir game host-un götürmədiyi sessiyalar, seat-ları ilə.
  - pg_cron varsa (Supabase-də var), `dominonline-tournament-tick` job-u hər dəqiqə service role ilə işləyir. pg_cron yoxdursa, Worker cron `tournament_tick` RPC-ni çağırmalıdır.
- **Worker tərəfi lazımdır:** sessiyanı götürüb oyunu host edən yoxdur, çünki dizayn dedicated UE serveri gözləyir. Tapşırıq: `Docs/Audit-2026-11-22/TASK_CODEX_O5_TOURNAMENT_HOST.md`.
  - Qərar (main sessiya): hələlik yalnız 2x2, 1x1 roadmap-dadır. Bax: "Revizya 3 — 1x1 turnir bağlanması".
- G7 (Gemini) tələbi hələ gəlməyib. Client `get_match_routing` + `request_match_join` ilə qoşulacaq. Routing sahəsini Codex müəyyən edəcək.
- Test: `supabase/tests/tournament_tick.sql`, 19 yoxlama. Yoxlananlar: icazələr, hazır matç üçün 1 sessiya, ikinci tick yeni sessiya açmır, iki seat, no-show yalnız bir dəfə yazılır, bildirişlər, nəticə uydurulmur, pending siyahısı.

## Wave 2 — O6 (audit 2.6.2): admin paneli
İddia **doğrudur**: panel yalnız xəbər, FAQ, linklər və rəyləri idarə edirdi.
- Yeni miqrasiya: `supabase/migrations/20261122130100_admin_moderation_rewards.sql`. Hər funksiya çağıranın öz `user_roles` admin sətrini yoxlayır.
  - `admin_find_players(p_query)`: ID və ya ad prefiksi ilə axtarış, ən çox 25 nəticə. Wildcard simvolları hərfi axtarılır.
  - `admin_set_player_ban(p_user, p_banned, p_reason, p_days)`:
    - Supabase Auth `banned_until` sahəsini qoyur və bütün sessiyaları silir (oyunçu çıxış edir).
    - `p_days` boşdursa, blok həmişəlikdir (100 il).
    - Özünü və başqa admini bloklamaq olmaz. Səbəb məcburidir.
    - Qeyd: artıq verilmiş access token öz müddəti bitənə qədər (≤ 1 saat) işləyir.
  - `admin_list_bans()`, `admin_get_reward_rules()`.
  - `admin_set_coin_reward_rule(...)`: coin 0–1000, reklamla 0–5000. `admin_set_xp_reward_rule(...)`: XP 0–1000.
  - `admin_get_audit_log(p_limit)`: hər blok, blokdan çıxarma və qayda dəyişikliyi yazılır, əvvəlki və sonrakı dəyərlə.
  - Turnir idarəsi üçün mövcud RPC-lər istifadə olunur: `get_tournaments(admin_view)`, `admin_tournament_action`, `tournament_operations_admin`.
- UI (`Web/admin/`):
  - `index.html`-ə yeni tab-lar əlavə olundu:
    - **Oyunçular:** axtarış, blok və blokdan çıxarma, bloklananların siyahısı.
    - **Turnirlər:** siyahı, status düymələri, "Avtomatik idarə" (`configure`), qaralama yaratma formu.
    - **Mükafatlar:** coin və XP qaydalarının redaktəsi.
    - **Jurnal.**
  - Inline script `admin.js`-ə, inline style-lar `admin.css`-ə köçürüldü. Səbəb: Codex-in C8 CSP-si `unsafe-inline` olmadan işləsin.
  - **SRI:** jsDelivr-in `supabase.min.js` faylı paketdə yoxdur, CDN onu özü minify edir, ona görə baytları dəyişə bilər. Paketin öz faylı `@supabase/supabase-js@2.45.4/dist/umd/supabase.js` istifadə olunur, `integrity="sha256-hZaWX+kY5lZgChtWjToWj1wNPSKmAIhrtvRKZVXbAec="` + `crossorigin="anonymous"`. Hash brauzerdə yoxlandı: uyğundur, skript yüklənir, səhifə giriş yoxlamasını icra edir. Konsolda xəta yoxdur.
  - Layout yoxlandı: masaüstü və 375 px enində üfüqi scroll yoxdur. Admin sessiyası ilə canlı yoxlanmayıb, çünki miqrasiya hələ push olunmayıb.
- Codex C8 üçün qeyd: digər səhifələr də `supabase.min.js` istifadə edirsə, SRI üçün eyni səbəbdən `dist/umd/supabase.js` faylına keçmək lazımdır. Admin CSP-si `script-src 'self' https://cdn.jsdelivr.net` ilə işləyir.
- Test: `supabase/tests/admin_moderation.sql`, 36 yoxlama. Yoxlananlar: oyunçu hüququnun rəddi, axtarış, blok qaydaları, Auth `banned_until`, sessiyaların silinməsi, blokdan çıxarma, qayda limitləri, jurnalın sırası və əvvəlki dəyəri.

## Wave 2 — O7 (audit 2.5): telemetriya
- Plan: `Docs/Audit-2026-11-22/TELEMETRY_PLAN.md`. Sentry və Crashlytics müqayisəsi var. Tövsiyə: crash/xəta üçün **Sentry** (rəsmi UE plugin, Worker və sayt da eyni paneldə). Analytics ayrıca qərardır.
- Kod yazılmayıb, istifadəçi hesab açıb DSN verməlidir. Auth token chat-a yazılmamalı, env dəyişənində saxlanmalıdır.

## Wave 2 — testlər
```
node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
144 passed, 0 failed      (revizya 4: 56 O1–O3 + 22 offline + 30 O5/1x1 + 36 O6)
node supabase/tests/admin_ban_days.test.cjs → 18 checks passed
social 118 passed · rewarded-ads 18 · online-rating 6 · daily-rewards 8 · friend-rooms 10 qrup · profile-foundation 54 · google-oauth-profile PASS
node --check Web/admin/admin.js → OK
```

## Wave 2 — istifadəçinin addımları
1. `supabase db push`: 20261122120000, 120010, 120050, 120100, 120200, 130000, 130100, 130200, 130300. Push-dan sonra yoxla: `select * from cron.job where jobname='dominonline-tournament-tick';`
2. Admin paneli Firebase Hosting-ə deploy (icazə ilə). Deploy-dan sonra admin hesabı ilə yeni tab-ları yoxla.
3. Sentry hesabı və DSN (TELEMETRY_PLAN.md).
4. 1x1 turnirlər roadmap-dadır (main sessiyanın qərarı), indi edəcək bir şey yoxdur.

## Revizya 2 — audit log sırası
`admin_audit_log` cədvəlinə `seq` (identity) sütunu əlavə olunub. Eyni anda yazılan qeydlər artıq ardıcıllığını itirmir (testdə flaky idi).

## Revizya 3 — Supervisor yoxlama siyahısı (offline coin)
| Bənd | Harada | Test |
|---|---|---|
| Server begin → finish; ≥3 dəq və ≤2 saat, əks halda coin yoxdur | `20261122120050` | `offline_matches.sql`: too_short (+seconds_left), expired, cancelled, not_found |
| Gündə ≤15 mükafat, ≤150 coin (Bakı günü) | `finish_offline_match` | 15 ödənilmiş matç, 16-cı `rewarded=false`, `15 × 10 = 150` |
| Limitdən sonra finish uğurludur, sayılır, coin yoxdur | `finish_offline_match`, `completed_play_record` | 16-cı matç event yaratmır, `first_win` claim olunur |
| Online 5 coin yeni miqrasiya ilə, köhnə fayl toxunulmaz | `20261122120010` (`120000` ilkin halındadır) | `economy_audit`: online 5, vs_computer 10; `rewards.sql`: 10/10, 5/5 |
| Gift gate yalnız online (≥5); revizya 4: hesab yaşı artıq sayılmır | `gift_cosmetic` (`130300`) | 6 offline matçı olan hesab, 400 günlük hesab və 4 online matç → `gift_sender_too_new`; 5-ci online matç gate-i açır |
| Achievement bir dəfə, daily gündə bir dəfə | dəyişməyib | `already_claimed` testləri |
| İdempotent finish, köhnə suite-lər | | təkrar finish eyni event; social, rewarded-ads, online-rating, daily-rewards, friend-rooms, rewards keçir |

Rate-limit: `begin_offline_match` yeni çağırışda açıq matçı ləğv edir. Ona görə paralel matç yığmaq olmur, hər ödənişə ən az 3 dəqiqə real vaxt lazımdır. Ayrıca sorğu limiti əlavə etməmişəm: gündəlik 15 tavanı coin-i artıq məhdudlaşdırır.

## Revizya 3 — admin.js ban müddəti
- Əvvəl `parseInt("abc")` NaN verirdi, JSON-da `null` kimi gedirdi və server bunu həmişəlik ban sayırdı.
- İndi `parseBanDays`: boş cavab → `null` (həmişəlik, açıq seçim). `1`–`3650` arası tam ədəd → həmin rəqəm. Qalan hər şey (`abc`, `7.5`, `0`, `1e3`) → rədd edilir, RPC çağırılmır.
- Test: `supabase/tests/admin_ban_days.test.cjs` (18 yoxlama). Test faylı `Web/` altında deyil, çünki Firebase Hosting `Web/`-i tam deploy edir.

## Revizya 3 — 1x1 turnir bağlanması (main sessiyanın qərarı: hələlik yalnız 2x2)
- Yeni `20261122130200_tournaments_team_2v2_only.sql`. NOT VALID check yerinə trigger seçildi. Səbəb: NOT VALID constraint köhnə 1x1 sətrin sonrakı hər update-ini, o cümlədən ləğvini də rədd edərdi.
  - Yeni 1x1 turnir və 2x2 → 1x1 dəyişməsi → `tournament_solo_roadmap`. Bu, `admin_tournament_action('create')` RPC-si ilə də yoxlanılıb.
  - Köhnə 1x1 sətirlər qalır: redaktə və ləğv etmək olur, amma `in_progress`-ə keçirmək olmur.
  - `match_sessions`: 4 nəfərdən fərqli turnir sessiyası açılmır (`allocate_match_server` da daxil, istənilən yoldan).
  - `tournament_tick` (öz push olunmamış `130000` faylım) yalnız `team_2v2` turnirlərinə sessiya açır. Ona görə köhnə 1x1 hər dəqiqə failure yazmır.
- Admin UI: komanda seçimində yalnız 2x2 qalıb.
- `TASK_CODEX_O5_TOURNAMENT_HOST.md` yalnız 2x2 üçün yeniləndi, növbə C5–C9-dan sonradır.
- Test fixture-ləri 2x2-yə keçirildi (4 seat). 1x1 bəndləri `tournament_tick.sql`-dədir (cəmi 30 yoxlama).

## Revizya 4 — gift gate yalnız online matç (main sessiyanın qərarı)
- Yeni miqrasiya `20261122130300_gift_gate_online_only.sql`. `gift_cosmetic` gövdəsi `120100`-dəki ilə eynidir, yalnız gate fərqlidir: göndərənin ən az 5 tamamlanmış online matçı olmalıdır. "Hesab yaşı ≥ 3 gün" alternativi çıxarılıb. Səbəb (main): script ilə idarə olunan alt-hesab offline coin yığıb 3 gün gözləyə bilər, online matç isə 4 real oyunçu tələb edir.
- Xəta kodu dəyişməyib: `gift_sender_too_new`.
- Testlər (`economy_audit_2026_11_22.sql`, 56 yoxlama):
  - 400 günlük hesab, online matçı yoxdur → rədd;
  - 4 online matç → rədd;
  - 5-ci online matç → gate keçilir;
  - canlı `gift_cosmetic` mətnində yaş qaydası yoxdur.
- Nəticə: `run-local-economy-audit` 144 passed, 0 failed. social, rewarded-ads, online-rating, daily-rewards, friend-rooms və rewards.sql (62) keçir.
- Supervisor-un istəyi ilə `120100` də düzəldildi: 183-185-ci sətirlərdə şərt artıq yalnız `online_play_record(who).matches < 5`-dir. `130300` eyni qaydanı təkrarlayır və zərərsizdir. Hər iki fayl push olunmayıb. Yenidən işə salındı: 144 passed, 0 failed.

## Wave 4 — O8/O9/O10
Köhnə (artıq push olunmuş) miqrasiyalara toxunulmayıb. Yalnız yeni fayllar yazılıb, contract B-dəki RPC adları və imzaları saxlanılıb.

### O8 — Push backend (`20261122140000_push_notifications.sql`)
- **Cədvəllər:**
  - `public.push_devices`: token PK, `user_id`, `platform` (android/ios), `locale`. RLS: oyunçu yalnız öz cihazlarını görür.
  - `public.push_prefs`: `friends`, `tournaments`, `daily`; default true.
  - `dominonline_private.push_notices`: məntiqi bildiriş, dedupe və limit uçotu.
  - `dominonline_private.push_outbox`: hər cihaz üçün bir sətir.
- **Client RPC-ləri (authenticated):**
  - `register_push_device(p_token text, p_platform text, p_locale text)` → `{registered}`
  - `unregister_push_device(p_token text)` → `{unregistered}`
  - `set_push_prefs(p_friends bool, p_tournaments bool, p_daily bool)` → `{friends, tournaments, daily}`
  - Əlavə: `get_push_prefs()`. Parametrlər ekranı cari dəyərləri göstərə bilsin deyə.
  - Xəta kodları: `push_auth_required`, `push_token_invalid`, `push_platform_invalid`, `push_locale_invalid`, `push_prefs_invalid`.
- **Worker RPC-ləri (yalnız service_role):**
  - `claim_push_batch(p_limit int)` → `[{id, token, platform, kind, title, body, data}]`.
  - `complete_push_batch(p_results jsonb)`: giriş `[{id, result: "sent"|"invalid_token"|"retry"}]`, cavab `{sent, invalid_token, retry, failed, ignored}`.
  - Hər ikisi həm `dominonline_private`-də, həm də `public` wrapper kimi var.
- **Producer-lər:**
  - `friend_invite`: `public.room_invites` cədvəlinə AFTER INSERT trigger (`send_room_invite`). Mətn: "<ad> səni masaya dəvət edir.". `target` = `room:<room code>`, data-da əlavə `invite_id` var. Push xətası dəvəti heç vaxt bloklamır.
  - `tournament_start`: pg_cron hər dəqiqə `run_tournament_start_pushes()`. Şərt: qeydiyyatdan keçdiyin turnir 10 dəqiqə ərzində başlayır. Mətn: `"<ad>" turniri N dəqiqəyə başlayır.`, `target` = `tournament:<id>`.
  - `daily_reminder`: pg_cron `0 15 * * *` (19:00 Bakı) ilə `run_daily_push_reminders()`. Mətn: "Bugünkü bonusun səni gözləyir. Gün bitməmiş götür!", `target` = `daily`.
- **Qaydalar** (enqueue zamanı yoxlanır):
  - prefs bağlıdırsa göndərilmir;
  - cihazı yoxdursa göndərilmir;
  - sakit saatlar 23:00–09:00 Bakı;
  - gündə maksimum 2 (`friend_invite` sayılmır);
  - `friend_invite` saatda 5;
  - dedupe: dəvət id-si, turnir id-si, Bakı günü.
  - Claim zamanı: lease 5 dəqiqədir, cavabsız lease yenidən claim olunur, maksimum 5 cəhd. `invalid_token` cihazı silir və həmin tokenin qalan sətirlərini dayandırır. Vaxtı keçmiş sətirlər `expired` olur. Sakit saatlarda claim boş qaytarır.

**Müqavilədəki boşluqlar — seçdiyim təhlükəsiz variantlar:**
1. Turnir tick funksiyası artıq push olunub, ona görə dəyişdirilmədi. `tournament_start` ayrıca hər dəqiqəlik cron job-dur (`dominonline-push-tournament-start`). Nəticə eynidir.
2. Sakit saatlarda bildiriş **saxlanmır, atılır** (suppressed). Səbəb: dəvət 10 dəqiqəyə, turnir xatırlatması start vaxtına, gündəlik xatırlatma 23:00-a köhnəlir.
3. "Aktiv oyunçu" = son 7 gündə gündəlik bonus götürüb, amma bu gün götürməyib. Bu, "bonus yanmaq üzrədir" mənasına tam uyğundur.
4. Claim hər cihaz üçün ayrı sətir qaytarır. `id` = outbox sətri, ona görə `complete` üçün token lazım deyil.
5. Cihaz limiti: oyunçu başına 10 (ən köhnələr silinir). Eyni token başqa hesabla qeydiyyatdan keçəndə o hesaba keçir.
6. `claim_push_batch_at(p_limit, p_now)` yalnız testlər üçündür, heç kimə açıq deyil.

### O9 — Bot matç nəticəsi (`20261122140100_bot_match_results.sql`)
- `record_online_match_result(p_result jsonb)`: imza eynidir. `bot_seats` yoxdursa, köhnə Worker axını tam eyni qalır.
- `bot_seats` (alias `botSeats`): 0..3 arası təkrarsız tam ədədlər, maksimum 3. Bot oturacağındakı player sətri, userId nə olursa olsun, nəzərə alınmır. Hər insan oturacağı üçün real profil lazımdır.
- **Nəticə qaydaları:**
  - insan < 2: nəticə qeyd olunur, reytinq yoxdur, reward event yoxdur;
  - insan ≥ 2: yalnız insanlar üçün reward event (coin/XP);
  - reytinq yalnız hər iki komandada ən azı bir insan olanda dəyişir. Komanda reytinqi insanların ortalamasıdır.
  - Seçim: 2 insan 2 bota qarşı oynayanda reytinq dəyişmir, çünki botları udmaq reytinq farm etməməlidir.
- `online_match_results` cədvəlinə `bot_seats`, `rated`, `rewarded` sütunları əlavə olunub. Cavabda da `bot_seats`, `rated`, `rewarded` qaytarılır.
- **Təhlükəsizlik seçimi:** `online_play_record` (gift gate) artıq bot olan matçları saymır. Əks halda 2 alt-hesab və botlarla 5 matç gate-i açardı. Achievement və daily sayımı (`completed_play_record`) bu matçları sayır.

### O10 — Quick Play profili (`20261122140200_quickplay_profile.sql`)
- `dominonline_private.get_quickplay_profile(p_user uuid)` və `public.get_quickplay_profile(p_user uuid)` (yalnız service_role) → `{rating, matches, banned}`.
  - Reytinqi olmayan oyunçu: 1000 / 0.
  - `banned`: aktiv admin bloku (`player_bans`) və ya Auth `banned_until`.
  - Naməlum oyunçu: `{"error":"quickplay_unknown_player"}`.

### Testlər
```
node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
242 passed, 0 failed
  (əvvəlki 144 + push_notifications.sql 58 + quickplay_bots.sql 40)
social 118 · rewarded-ads 18 · online-rating 6 · daily-rewards 8 · friend-rooms 10 qrup · admin_ban_days 18 · rewards.sql 62 — hamısı keçir
```
- Push testləri bunları yoxlayır: icazələr, RLS, limit (gün/saat), sakit saat (23:30, 08:59, 09:00), prefs bağlı, cihaz yoxdur, vaxtı keçib, dedupe, idempotent claim, lease bitməsi, `sent`/`invalid_token`/`retry`/replay, üç producer, unregister.
- Bot testləri bunları yoxlayır: köhnə payload, 1+3, sintetik bot id-ləri, 2 insan bir komandada, 3+1 (reytinq ortalaması), etibarsız payload-lar, gift gate.

### Push sırası
`supabase db push`: 20261122140000 → 140100 → 140200. Əvvəlki 9 miqrasiya artıq push olunub.

### İstifadəçi addımları
1. `supabase db push`, sonra cron job-ları yoxla: `select jobname, schedule from cron.job where jobname like 'dominonline-push-%';`
2. FCM: `wrangler secret put FCM_SERVICE_ACCOUNT` (Codex C11). `PUSH_SENDING=off` olduğu müddətdə outbox dolur, amma heç nə göndərilmir. Sətirlər vaxtı keçəndə `expired` olur, problem yaratmır.
3. Quick Play: `QUICKPLAY=on`-dan əvvəl Worker `get_quickplay_profile` və `bot_seats` göndərməlidir (Codex C10).

### Codex üçün qeyd (C10/C11)
- `complete_push_batch` girişi: `[{id, result}]`. Token göndərmək lazım deyil.
- Nəticə payload-unda bot oturacaqlarının player sətirlərini göndərmək məcburi deyil. Göndərilsə, userId yoxlanmır.
- Profil: `POST /rest/v1/rpc/get_quickplay_profile {"p_user": "<uuid>"}`.

## Wave 5 — O11

Miqrasiya: `supabase/migrations/20261122150000_friends_vs_bots_daily_limit.sql` (push edilməyib).
Test: `supabase/tests/friends_vs_bots.sql` (runner-ə əlavə olunub). Lokal suite: **293 passed, 0 failed**.

### Nə dəyişdi
- `friends_vs_bots` nəticəsinin coin-i offline ilə **ortaq gündəlik sayğaca** bağlıdır: oyunçu başına 15 ödənişli matç / Bakı günü (offline + friends_vs_bots birlikdə).
- Hər insan ayrıca yoxlanır. Limitə çatmayan dost reward event alır (online qaydası: 5 coin + online XP, qalib `online_match_win`). Limitdən keçən dost heç nə almır (coin də, XP də yox), amma matç yazılır və nailiyyət/gündəlik tapşırıqlara sayılır — ödənişsiz offline matç kimi.
- `finish_offline_match` indi friends_vs_bots ödənişli matçlarını da limitə sayır (`paid_today` ikisini birlikdə göstərir).
- O9 qaydası qalır: reytinq dəyişmir. Hədiyyə qapısına (5 online matç) bot matçları heç vaxt sayılmır.
- `mode` göndərməyən köhnə axın və Quick Play (`bot_seats` var, `mode` yoxdur) dəyişməyib, limitə düşmür.
- Yeni obyektlər: `online_match_results.mode` sütunu, `dominonline_private.fvb_match_players` (sayğac sətirləri, private), `dominonline_private.daily_paid_matches(user, day_start)`. `completed_play_record` ödənişsiz friends_vs_bots matçlarını da sayır.

### Codex üçün dəqiq payload (C12)
`POST /rest/v1/rpc/record_online_match_result` (service_role), `{"p_result": {...}}`:
```json
{
  "matchId": "<32 hex>",
  "finalizationId": "<matchId>:final:v1",
  "winner": 0,
  "completedAt": 1795000000000,
  "mode": "friends_vs_bots",
  "bot_seats": [1, 3],
  "players": [
    {"seat": 0, "team": 0, "userId": "<host uuid>"},
    {"seat": 2, "team": 0, "userId": "<friend uuid>"}
  ]
}
```
- `mode`: dəqiq `"friends_vs_bots"` sətri. Başqa sətir və ya sətir olmayan dəyər → `result_invalid`. `null`/yoxdur/`"online"` → köhnə axın.
- `bot_seats` (və ya `botSeats`): friends_vs_bots üçün məcburidir. Bütün insanlar bir komandada olmalıdır (seat % 2 eyni), əks halda `result_invalid`. Adi halda `[1,3]` və ya `[0,2]`.
- Bot oturacaqlarının player sətirləri göndərilə bilər, nəzərə alınmır.
- Cavab (friends_vs_bots): `{recorded, match_id, mode, rating_changes: [], bot_seats, rated: false, rewarded, paid_users: [uuid], unpaid_users: [uuid], daily_paid_limit: 15}`. `rewarded` = ən azı bir dost ödənildi. Təkrar göndəriş → `{duplicate: true}`.
- 1 insan + 3 bot friends_vs_bots: yazılır, ödəniş və sayğac yoxdur (O9 kimi).
- Client (G16) `unpaid_users`-də olan oyunçuya "Bugünkü mükafat limiti doldu" göstərə bilər.

### Boşluq qərarları
- Coin məbləği online qaydasıdır (5), vs_computer (10) deyil: matç server Worker-dən gəlir, online kimi qeyd olunur.
- Limit yalnız `mode: "friends_vs_bots"` üçündür. Quick Play-də 2 insan + 2 bot limitsizdir, çünki partnyor təsadüfidir. Farm görünsə, eyni sayğacı oraya da bağlamaq bir sətirlik dəyişiklikdir.
- Sayğac vaxtı serverin qeyd anıdır (`clock_timestamp()`), `completedAt` deyil — client saatına güvənilmir.

### İstifadəçi addımı
- `supabase db push` (20261122150000). Worker C12 bu miqrasiyadan sonra deploy olunmalıdır, yoxsa `mode` sahəsi köhnə funksiyada nəzərə alınmaz və matçlar limitsiz ödənər.
