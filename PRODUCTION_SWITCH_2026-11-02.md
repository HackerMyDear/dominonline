# Production keçidi — 2026-11-02

Məqsəd: sayt və Android beta eyni hesab bazasından (production Supabase `cgrwidizrbruqaturueb`) istifadə etsin, Google ilə giriş hər ikisində işləsin.

## Səbəb (Google girişi niyə işləmirdi)

1. **Supabase Redirect URLs** siyahısında yalnız köhnə `com.yourcompany.dominonline.auth://…` var idi. Paket adı `com.poslandika` olandan sonra Supabase oyunu və saytı tanımırdı və istifadəçini Site URL-ə (`http://localhost:3000`) göndərirdi.
2. Production-da `20261011181500_google_oauth_profile_contract` miqrasiyası tətbiq olunmamışdı. Google ilə ilk dəfə gələn istifadəçi üçün profil yaradılmırdı (username tələbi).
3. Android beta **staging** layihəsinə (`hlqwjmijgnodkrzsabpm`) bağlı idi və orada Google provider ümumiyyətlə söndürülüb.

## Edilənlər

| Addım | Vəziyyət |
|---|---|
| Production Redirect URLs: `com.poslandika.dominonline.auth://oauth/callback/**` və müvəqqəti tunnel ünvanı | ✅ əlavə olundu, test sorğusu ilə yoxlandı |
| Miqrasiyalar: Google profil, hesab silmə (`delete_my_account`), açıq reytinq (`get_leaderboard`) | ✅ production-a tətbiq olundu, RPC-lər cavab verir |
| Worker `dominonline-secure-pilot` cari kodla yenidən deploy (148 test keçdi) | ✅ versiya `d0ad9486`, gizli açarlara toxunulmayıb |
| Android pinləri production-a: `DominoOnlineEndpoint.h`, `AndroidGame.ini`, network security config, testlər | ✅ kodda |

## Sizin etməli olduğunuz addımlar

### 1. Onlayn oyun serverinin açarları (Worker secrets)

Server pilot rejimindədir: ən çox **4 oyunçu** (allowlist) və eyni anda 1 matç. Staging-dəki allowlist staging hesablarının UUID-ləri idi, production-da isə hesablar fərqlidir. Testçilər production-da (sayt və ya yeni APK) hesab yaradandan sonra onların UUID-lərini götürün: Supabase → Authentication → Users.

```
cd Backend/CloudflareMultiplayerPoC
./node_modules/.bin/wrangler.cmd secret put PILOT_ALLOWLIST --config wrangler.pilot.local.jsonc
./node_modules/.bin/wrangler.cmd secret put PILOT_IP_HASH_KEY --config wrangler.pilot.local.jsonc
./node_modules/.bin/wrangler.cmd secret put PILOT_ENABLED --config wrangler.pilot.local.jsonc
```

- `PILOT_ALLOWLIST`: `["uuid1","uuid2","uuid3","uuid4"]` formatında JSON siyahı (ən çox 4).
- `PILOT_IP_HASH_KEY`: ən azı 32 simvolluq yeni təsadüfi sətir.
- `PILOT_ENABLED`: `true`.

Dəyərləri yalnız wrangler soruşanda daxil edin, çata və ya fayla yazmayın. Dost otaqları (friend rooms) Supabase üzərindən işləyir və bu açarlardan asılı deyil.

### 2. Yeni APK

Android build-i yenidən yığıb telefona qurun. Köhnə APK staging-ə qoşulur, staging hesabları da production-a köçmür. Testçilər yeni APK-da yenidən qeydiyyatdan keçməli və ya Google ilə daxil olmalıdırlar.

### 3. Supabase URL Configuration (sonra)

- Sayt Firebase-ə yüklənəndən sonra: **Site URL** = `https://<layihə>.web.app`, Redirect URLs-a `https://<layihə>.web.app/**` əlavə edin.
- Müvəqqəti `https://temperature-planets-tons-physical.trycloudflare.com/**` ünvanını və köhnə `com.yourcompany…` sətrini silin.

### 4. Reytinqdəki test hesabları

Reytinqdə `preview_…` və `dost_test_…` kimi test hesabları görünür. Lazım deyilsə, onları Supabase → Authentication → Users bölməsindən silin.
