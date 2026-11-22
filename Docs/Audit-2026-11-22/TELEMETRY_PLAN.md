# Telemetriya planı (audit 2.5) — Opus, 22.11.2026

Hazırda layihədə crash, xəta və ya analytics toplanmır. Bu sənəd plandır. **Kod yalnız istifadəçi hesab açıb açarları verəndən sonra yazılacaq.**

## Layihənin vəziyyəti (kodda yoxlanıb)
- Engine: UE 5.8 (`Dominonline.uproject`). Android-də AdMob, hesab və brand üçün UPL (`Source/Dominonline/*_Android.xml`) var. Gradle `implementation(...)` asılılıqları artıq bu yolla işləyir.
- Backend: Cloudflare Worker (`Backend/CloudflareMultiplayerPoC`). Sayt Firebase Hosting-dədir (`Web/firebase.json`).
- iOS kodu var, amma hələ compile olunmayıb (Mac yoxdur). Ona görə Android birinci gəlir.

## Müqayisə

| | Sentry | Firebase Crashlytics |
|---|---|---|
| UE inteqrasiyası | Rəsmi `sentry-unreal` plugin: Android, iOS, Windows. Native (NDK) crash, `ensure`/log xətaları, breadcrumb | Rəsmi UE SDK yoxdur. UPL ilə əl inteqrasiyası (Gradle plugin, `google-services.json`, NDK) və ya pullu marketplace plugin |
| NDK simvolları | `sentry-cli` / plugin build zamanı yükləyir (auth token lazımdır) | `firebase-crashlytics-gradle` `uploadCrashlyticsSymbolFile*` task-ı. UE-nin yaratdığı Gradle layihəsinə UPL ilə bağlanmalıdır |
| Eyni alətlə backend və sayt | Bəli: Worker üçün `@sentry/cloudflare`, sayt üçün browser SDK | Xeyr: yalnız mobil |
| Analytics (DAU, retention, funnel) | Yoxdur, yalnız xəta və performans | Firebase/GA4 Analytics eyni SDK ilə gəlir |
| Qiymət | Pulsuz tier var, limitlidir (aylıq hadisə kvotası). Hazırkı limiti hesab açanda yoxla | Crashlytics pulsuzdur |
| Gizlilik | DSN client-də görünür, bu normaldır. PII default olaraq göndərilmir (`send_default_pii=false`) | Google Play Data Safety: "Crash logs", "Diagnostics" |

## Tövsiyə
**Crash və xətalar üçün Sentry.** Səbəblər:
1. UE üçün rəsmi plugin var. Crashlytics üçün UE-də əl ilə Gradle/NDK inteqrasiyası lazımdır, bu da hər engine yenilənməsində qırıla bilər.
2. Bir paneldə client crash, Worker xətaları (audit 1.3-dəki itən nəticələr kimi) və admin sayt xətaları görünür.

**Analytics** (retention, matç sayı) ayrıca qərardır. Sonra lazım olarsa GA4/Firebase Analytics UPL ilə əlavə oluna bilər. Indiki ehtiyac crash görünürlüyüdür.

Risk: `sentry-unreal`-in son buraxılışı UE 5.8-i dəstəkləyirmi, yoxlanmayıb. Plugin Marketplace/GitHub release-də 5.8 yoxdursa, mənbədən build olunacaq. Bu, ilk addımda yoxlanacaq.

## İnteqrasiya planı (açarlar gələndən sonra)
1. **Plugin:** `sentry-unreal` → `Plugins/Sentry/` (GitHub release, UE 5.8 versiyası). `.uproject`-də yalnız Game hədəfi üçün enabled. Development-də ayrıca environment (`development` / `production`).
2. **Konfiqurasiya:** `Config/DefaultEngine.ini` → `[/Script/Sentry.SentrySettings]`: DSN, `Environment`, `Release=dominonline@<versionName>+<versionCode>`, `SendDefaultPii=False`, `AttachScreenshot=False`, `SampleRate=1.0`, `TracesSampleRate=0` (performans sonra).
3. **Kontekst:** login olandan sonra `SetUser(id = Supabase user UUID)`, e-poçt və ad yox. Breadcrumb-lar: venue yüklənməsi, online qoşulma, matç başlanğıcı/sonu. Ayrıca event: transport və nəticə xətaları.
4. **Android simvolları:** build pipeline-da `SENTRY_AUTH_TOKEN` env dəyişəni (repoya yazılmır). Plugin symbol upload-u aktivləşir. Paketləmə yalnız istifadəçi istəyəndə.
5. **Worker (Codex):** `@sentry/cloudflare` ilə `withSentry`, ayrıca DSN (layihə `dominonline-worker`), `forwardFinalizations` xətaları üçün event.
6. **Hüquqi:** `Web/privacy` (Codex) — crash diagnostikası bəndi. Play Console Data Safety: "Crash logs" + "Diagnostics" (toplanır, şifrələnir, paylaşılmır, məqsəd: app functionality / analytics).
7. **Test:** Development build-də `dom.SentryTestCrash` console əmri. Event panelə düşür, simvollar həll olunur. Bunu yoxladıqdan sonra Shipping-də aktiv edilir.

## İstifadəçinin addımları
1. sentry.io-da hesab və organization yarat (region: EU, data residency üçün daha uyğundur).
2. İki layihə yarat: `dominonline-unreal` (platform: Unreal Engine) və `dominonline-worker` (platform: Cloudflare Workers).
3. Hər layihənin **DSN**-ini ver. DSN gizli deyil, client-ə yazılır.
4. **Auth token** yarat (Settings → Auth Tokens, scope: `project:releases`, `project:write`). Bunu chat-a yazma. Windows env dəyişəni kimi saxla: `SENTRY_AUTH_TOKEN`. Build skripti oradan oxuyacaq.
5. Pulsuz tier limitinə bax, ayda neçə crash gözlənildiyinə görə plan seç.
6. Play Console → App content → Data safety formunu yenilə (kod gələndən sonra).

Crashlytics seçilsə: Firebase layihəsi, Android app (`package name`), `google-services.json` faylı. Fayl repoya düşməsin, bunun üçün `.gitignore` qaydası əlavə olunacaq.
