# Məkan paketlərini Cloudflare R2-də saxlamaq — plan (2026-11-20)

Vəziyyət: məkanlar artıq ayrı paketlərdir (chunk 101–103) və əsas oyunda yoxdur. Yükləmə, mount, seçim və silmə
hazır Windows oyununda yerli serverlə sübut olunub. Oyun indi yalnız bir şey gözləyir: `Config/DefaultGame.ini` →
`[Dominonline.Venues] ContentBaseUrl=` üçün real HTTPS ünvan. Bu sənəddəki addımların heç biri hələ icra olunmayıb.

## 0. İcra vəziyyəti (2026-11-20)

- R2 aktivdir, bucket `dominonline-venues` yaradılıb.
- Pilot Worker deploy olunub: versiya `777d36e4-6cff-4922-b1e5-7456272b57f2` (əvvəlki: `f6ccef63-82d1-4d8f-b191-1455981a277a`).
  `/health` 200; boş/qadağan venue yolları 404.
- Windows paketləri yüklənib (10 fayl, 21.2 MB) və HTTPS ilə yoxlanıb.
- Hazır Windows oyunu canlı ünvanla `Dominonline.PackagedVenues.Download` testini keçdi
  (yüklə → mount → seç → sil → yenidən yüklə → sil), ensure yoxdur.
- `DefaultGame.ini`: `ContentBaseUrl` canlı ünvana bağlanıb (commit olunmayıb).
- Qalan: Android ASTC cook + split + yükləmə, telefon testi, commit.

## 1. Qərar: paketləri necə paylayaq

| Variant | Nə lazımdır | Üstünlük | Çatışmazlıq |
|---|---|---|---|
| **A. R2 bucket + öz domen** (tövsiyə) | Cloudflare-də idarə olunan domen (məs. `cdn.<domen>`) | Cloudflare CDN keşi, Worker sorğu limitinə düşmür, ən sadə | Domen lazımdır |
| B. R2 + mövcud Worker | Heç nə (indiki `workers.dev` kifayətdir) | Domensiz işləyir | Hər fayl Worker sorğusudur (pulsuz plan: gündə 100k), əlavə kod |
| C. R2 `r2.dev` ünvanı | Heç nə | Ən tez | Cloudflare bunu yalnız test üçün tövsiyə edir: sürət limiti, keş yoxdur |

**Seçildi: B** (2026-11-20, domen yoxdur). Paketlər mövcud pilot Worker-dən verilir:
`https://dominonline-secure-pilot.poslandika.workers.dev/venues/<versiya>/<platforma>/<fayl>`.
Gələcəkdə domen alınsa, A-ya keçmək yalnız `ContentBaseUrl`-u dəyişməkdir (bucket və yollar eyni qalır).

## 2. Bucket və yol quruluşu

- Bucket: `dominonline-venues` (bir dənə, bütün platformalar və versiyalar üçün).
- Yol versiyaya bağlıdır, beləliklə köhnə oyun versiyaları öz paketlərini itirmir:

```
venues/<ProjectVersion>/<Platform>/venues.json
venues/<ProjectVersion>/<Platform>/pakchunk101-<Platform>.pak|.utoc|.ucas   (Atelye)
venues/<ProjectVersion>/<Platform>/pakchunk102-...                         (Göl Sahili)
venues/<ProjectVersion>/<Platform>/pakchunk103-...                         (Nar Həyəti)
```

- `<Platform>`: telefon üçün `Android_ASTC`, test üçün `Windows`.
- Oyunda: `ContentBaseUrl=https://dominonline-secure-pilot.poslandika.workers.dev/venues/1.0.0-beta.1`. Oyun özü `/<Platform>/venues.json` əlavə edir.
- `venues.json`-dakı `build` oyunun `ProjectVersion`-u ilə eyni olmalıdır, əks halda oyun paketi götürmür.
  Bu, köhnə cook-un paketinin yeni oyuna (və tərsinə) düşməsinin qarşısını alır.

## 3. Keş və təhlükəsizlik

- Paket faylları dəyişməzdir: `Cache-Control: public, max-age=31536000, immutable`.
- `venues.json`: `Cache-Control: public, max-age=300` (5 dəqiqə) — dəyişiklik tez yayılır.
- Bütün fayllar yalnız oxumaq üçün açıqdır, bucket-ə yazmaq yalnız sənin Cloudflare hesabınla (wrangler) mümkündür.
- Bütövlük: oyun hər faylın ölçüsünü və SHA-1-ni HTTPS ilə alınan kataloqla yoxlayır; zədəli fayl silinir, Klassik kafe qalır.
- Pak-lar şifrələnməyib (indiki layihə ayarı). Bu, oyunun əsas paketi üçün də belədir; ayrıca risk yaratmır.

## 4. Xərc (Cloudflare R2 pulsuz həddi daxilində)

- Bir versiya + bir platforma ≈ 21 MB (Windows ölçüsü; Android ASTC təxminən oxşar olacaq, cook-dan sonra dəqiqləşəcək).
- R2 pulsuz: 10 GB yaddaş, ayda 1M yazma, 10M oxuma əməliyyatı, **trafik (egress) pulsuzdur**.
- 1 yükləmə = 1 kataloq + 3 fayl ≈ 4 oxuma əməliyyatı. Ayda ~2.5 milyon məkan yükləməsinə qədər pulsuz qalır.

## 5. Addımlar (hər biri sənin icazənlə)

Hazırdır (deploy olunmayıb):
- Worker route: `Backend/CloudflareMultiplayerPoC/src/venues/VenueContent.ts`, `src/worker.ts`-də `/venues/...`.
  Yalnız `GET`/`HEAD`, yalnız `venues.json` və `pakchunk101-103-<platforma>.pak|utoc|ucas`, yalnız `Windows`/`Android_ASTC`.
  `pakchunk0` (əsas oyun), başqa açarlar, `../`, query və yazma metodları rədd olunur. Testlər: `test/venue-content.test.ts`;
  bütün Worker dəsti 175/175.
- R2 binding `VENUES` → `dominonline-venues`: `wrangler.pilot.local.jsonc` və `wrangler.pilot.example.jsonc`.
  Binding olmasa route sadəcə 404 verir (oyun "əlçatan deyil" göstərir).

Qalanlar (`Backend/CloudflareMultiplayerPoC` qovluğunda):
1. **Bucket yarat:** `npx wrangler r2 bucket create dominonline-venues`
2. **Worker-i deploy et:** əvvəl cari versiyanı qeyd et (`npx wrangler deployments list --config wrangler.pilot.local.jsonc`),
   sonra `npx wrangler deploy --config wrangler.pilot.local.jsonc`.
   Geri qaytarma: `npx wrangler rollback <əvvəlki versiya> --config wrangler.pilot.local.jsonc`.
   Deploy-dan sonra yoxla: `/health` 200, `/venues/x/Windows/venues.json` 404 (hələ boşdur).
3. **Android paketlərini hazırla (lokal):**
   ```
   RunUAT BuildCookRun -platform=Android -cookflavor=ASTC -clientconfig=Development -build -cook -stage -pak
   tools/split_venue_paks.ps1 -Platform Android_ASTC
   ```
   Sonra yoxla: `Saved/StagedBuilds/Android_ASTC/.../Paks` içində yalnız `pakchunk0` qalıb.
4. **Yüklə:** `tools/upload_venue_paks.ps1 -Platform Android_ASTC -Execute`
   - Əvvəl hər şeyi yoxlayır (build versiyası, ölçü, SHA-1), paketləri yükləyir, **`venues.json`-u ən sonda**,
     sonra Worker ünvanından HTTPS ilə hər faylı geri yoxlayır. `-Execute` olmadan yalnız göstərir.
5. **Oyunu ünvana bağla:** `ContentBaseUrl=https://dominonline-secure-pilot.poslandika.workers.dev/venues/1.0.0-beta.1`
   (commit sənin icazənlə).
6. **Telefonda yoxla** (APK paketləmə sənin icazənlə): Ayarlar → Məkan → "Yüklə (X MB)" → faiz → seçim → "Sil";
   təyyarə rejimində "Yükləmə alınmadı" və Klassik kafe.
7. **Play üçün AAB** — ayrıca icazə ilə; əsas paketdə məkanlar olmayacaq.

Limit qeydi: pulsuz Workers planı gündə 100 000 sorğudur. Bir məkan yükləməsi = 4 sorğu (kataloq + 3 fayl),
yəni gündə ~25 000 məkan yükləməsinə qədər; matç sorğuları ilə eyni limiti bölüşür. Bu hədd yaxınlaşanda A variantına
(domen + R2 custom domain) keçmək kifayətdir.

## 6. Geri qaytarma

- Bir məkanı gizlətmək: həmin versiyanın `venues.json`-undan çıxar (yüklənmiş olanlar telefonda qalır, yenisi yüklənmir).
- Hamısını bağlamaq: `venues.json`-u sil — oyun "əlçatan deyil" göstərir, Klassik kafe işləyir.
- Yeni oyun versiyası: yeni `venues/<yeni versiya>/` qovluğu; köhnə qovluq köhnə oyunçular üçün qalır.

## 7. Açıq suallar

- Android cook-u indi edim, yoxsa vizual düzəlişlərdən (işıq, parket, üçbucaq sayı) sonra?
  Vizual dəyişiklik paketləri dəyişir, ona görə yükləməni vizual işdən sonra etmək daha qənaətlidir.
