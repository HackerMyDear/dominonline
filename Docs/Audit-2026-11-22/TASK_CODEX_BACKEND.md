# Tapşırıq: Codex 6.2 — Backend (Cloudflare Worker / Durable Objects)

Mənbə: `Docs/22.11.2026 NEON Auidit.MD` (1.1, 1.3, 1.5, 2.3). Opus bu iddiaları kodla yoxlayıb; aşağıdakı faktlar düzgündür.

## Sərhədlər
- **Yalnız** bu qovluqda işlə: `Backend/CloudflareMultiplayerPoC/` (`src/`, `test/`, `wrangler.jsonc`).
- `supabase/`, `Source/`, `Config/`, `Content/` qovluqlarına **toxunma** (onları Opus və Gemini edir).
- Commit, push, `wrangler deploy` **etmə**. Bitəndə nəticəni `Docs/Audit-2026-11-22/RESULT_CODEX_BACKEND.md` faylına yaz.
- Hər dəyişiklik üçün test yaz və ya mövcud testi genişləndir (`node --import tsx --test test/*.test.ts`, `npm run check`).

## A1. Qlobal DoS (audit 1.1) — KRİTİK
`src/pilot/PilotGuard.ts:137-152`: `["fail:global", 40, 60000]` — bir IP 40 saxta token göndərsə, `preauth` bütün oyunçular üçün 429 qaytarır.
- `fail:global` budget-ini `preauth` yoxlamasından çıxar. Yalnız `fail:${bucket}` (IP bucket, `worker.ts:66 ipBucket`) bloklasın.
- Qlobal sayğac lazımdırsa, yalnız müşahidə/log üçün saxla, bloklama üçün yox.
- `pre:global` (600/dəq) da eyni riski daşıyır: hücumçu 600 sorğu ilə hamını bloklaya bilər. Onu ya çıxar, ya da çox yüksək et (məs. 20000) — qərarını RESULT faylında əsaslandır.
- Test: bir bucket-dən 50 uğursuz auth → başqa bucket-dən olan qanuni `preauth` keçməlidir.

## A2. Matç nəticəsinin itməsi (audit 1.3) — KRİTİK
Faktlar (auditdə "7 gün" səhvdir, real pəncərə `MATCH_TTL = 2 saat`, `src/pilot/policy.ts:12`):
- `finish()` (`MatchDurableObject.ts:~252`) `forwardFinalizations` çağırır, uğursuz olsa sadəcə `catch(() => 0)`.
- `schedule()` (`~213-240`) completed matç üçün növbəti alarm-ı `m.expiresAt`-a qoyur → yeni cəhd yalnız TTL bitəndə olur.
- `alarm()` (`~1171`) yenə forward edir, uğursuzluğu udur, sonra `~1255-1263` `deleteAll()` çağırır → göndərilməmiş `finalizations` sətirləri silinir.

Tələb:
1. `forwardFinalizations` göndərilməmiş sətir qaldığını bildirsin (məs. `{ sent, pending }` qaytarsın; `src/results/ResultForwarder.ts`).
2. Pending varsa alarm eksponensial backoff ilə qurulsun: 5s → 30s → 5m → 1h (sonra hər 1h), cəhd sayı storage-da saxlanılsın.
3. `deleteAll()` **yalnız** pending = 0 olanda çağırılsın. Pending qalıbsa, socket-ləri bağla, state-i saxla, retry-ı davam etdir.
4. Sonsuz saxlamaya qarşı tavan: 7 gün uğursuz cəhddən sonra payload-u `console.error` ilə tam logla (struktur JSON, `DOMINO_FINALIZATION_DROPPED`) və yalnız sonra sil.
5. Testlər: `test/result-forwarder.test.ts` / `master7-forward.test.ts` üslubunda — Supabase 3 dəfə 503 qaytarır, 4-cü dəfə 200 → nəticə qeyd olunur, storage yalnız sonra silinir; TTL keçəndə pending varsa silinmir.

## A3. Pilot limitləri (audit 1.5)
- `src/worker.ts:96` `if (rooms.length === 2) break;` → limiti env dəyişəninə çıxar (`ROOM_LIST_LIMIT`, default 20), `wrangler.jsonc`-də dəyəri yaz.
- `PILOT_MAX_ACTIVE_MATCHES` dəyərini **dəyişmə** (pilot qərarıdır) — yalnız RESULT faylında qeyd et.
- PilotGuard-a hər mesajda gedən iki RPC (`lease_check` + `gameplay`, `MatchDurableObject.ts:~998-1005`): ölçü apar, birləşdirmək və ya lease-i DO daxilində qısa müddət keşləmək mümkündürsə, **təklifi** RESULT faylına yaz. Bu mərhələdə implementasiya etmə.

## A4 (Mərhələ B). Kosmetika/hədiyyə yoxlaması (audit 2.3)
**Opus `supabase/` tərəfində RPC-ləri yazana qədər başlama.** Opus bu adları verəcək (service_role ilə çağırılır):
- `dominonline_private.verify_table_props(p_user uuid, p_keys text[]) returns text[]` — istifadəçinin sahib olduğu açarları qaytarır.
- `dominonline_private.verify_table_gift(p_sender uuid, p_event uuid, p_item_key text) returns boolean`.

Sonra:
- `set_table_props` (`MatchEngine.ts:365`, `MatchDurableObject.ts:516` və `:1069`): sahib olunmayan prop-ları boş et (rədd etmə, sadəcə göstərmə).
- `table_gift` (`MatchDurableObject.ts:~352-366`): receipt təsdiqlənməyibsə yayımlama. Supabase əlçatmazdırsa — yayımlama (fail closed), amma oyunu pozma.
- Mövcud `ResultForwarder`-in Supabase header/helper-lərini təkrar istifadə et.

## Bitmə meyarı
- `npm run check` və `npm test` keçir (çıxışın sonunu RESULT faylına yapışdır).
- RESULT faylında: dəyişən fayllar, hər tapşırıq üçün nə edildi, açıq qalan suallar.
