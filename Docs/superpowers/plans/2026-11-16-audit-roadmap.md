# Dominonline auditindən sonra iş planı

**Məqsəd** — Android betada onlayn oyunun əsas axınlarını sabitləşdirmək, sonra auditdəki işləri kiçik və ayrıca yoxlana bilən mərhələlərlə bitirmək.

**Əhatə** — Unreal C++, Cloudflare Worker və Durable Objects, Supabase, Android beta, Firebase-də yayımlanan sayt.

**Başlanğıc vəziyyəti** — 16 noyabr 2026 tarixində lokal mənbə kodu və konfiqurasiya yoxlanılıb. Android konfiqurasiyasında `1.0.0-beta.1` və `StoreVersion=3` göstərilir. Canlı Worker binding-ləri, Supabase qaydalarının canlı dəyərləri və Play Console vəziyyəti bu yoxlamaya daxil olmayıb.

## 1. Worker hotfix

### 1.1. Supabase servis başlıqları

- [ ] `Backend/CloudflareMultiplayerPoC` qovluğunda `npm.cmd run check` və `npm.cmd test` ilə başlanğıc vəziyyətini yoxla.
- [ ] `test/result-forwarder.test.ts` və `test/social-roster.test.ts` testlərində hər iki açar formatını yoxla. `sb_secret_` açarı yalnız `apikey` başlığında, köhnə JWT servis açarı həm `apikey`, həm də `Authorization: Bearer` başlığında olmalıdır. Hər iki sorğu `application/json` göndərməlidir.
- [ ] `src/ads/AdMobSsv.ts` daxilindəki `serviceHeaders(key: string): Record<string, string>` funksiyasını ortaq Supabase moduluna çıxar. AdMob SSV, `src/results/ResultForwarder.ts` və `src/match/SocialRoster.ts` həmin funksiyadan istifadə etsin. [Supabase API açarları](https://supabase.com/docs/guides/getting-started/api-keys)
- [ ] Mövcud AdMob, nəticə və sosial testlərini işə sal. Uğursuz roster sinxronu oyunu və reaksiyaları dayandırmamalıdır. Nəticə yalnız Supabase `recorded` və ya `duplicate` qaytardıqda göndərilmiş sayılmalıdır.

### 1.2. Nəticə ötürülməsinin aktivləşdirilməsi

- [ ] Hədəf Worker-in aktiv versiyasını və binding-lərini adları ilə, gizli dəyərləri çıxarmadan yoxla. Əlaqəli Supabase layihəsində `record_online_match_result` və `sync_social_match_roster` RPC-lərinin tətbiqini və servis icazələrini təsdiqlə.
- [ ] Test mühitində `RESULT_FORWARDING=on` ilə dörd fərqli insan hesabının bitirdiyi matçı yoxla. Elo və XP qeydləri bir dəfə yazılmalı, eyni nəticənin təkrar çatdırılması onları dəyişməməlidir. Botlu və yarımçıq matçların davranışını mövcud qaydaya uyğun yoxla. Aktivləşdirmədən əvvəl saxlanmış nəticələrin hansı hallarda yenidən göndərilə bildiyini müəyyənləşdir.
- [ ] Çay hədiyyəsini iki test hesabı ilə yoxla. Qəbul edən tərəfdə hədiyyə görünməli və balans əməliyyatı bir dəfə qeydə alınmalıdır. Rewarded reklam üçün mövcud SSV axınını da yoxla.
- [ ] Canlı buraxılış üçün `npm.cmd run check`, `npm.cmd test`, `npm.cmd run pilot:check -- wrangler.pilot.local.jsonc` və Wrangler deploy dry-run nəticələrini qeyd et. `wrangler.pilot.local.jsonc` Git tərəfindən ignore olunur. Buna görə deploy zamanı `RESULT_FORWARDING=on` parametrini ayrıca təsdiqlə.
- [ ] Buraxılışın ardından canlı test matçı və hədiyyə əməliyyatı ilə nəticəni yoxla. Problem yaranarsa forwarding parametrini söndür və ya əvvəlki Worker versiyasına qayıt. Artıq yazılmış Elo və XP qeydlərini ayrıca qiymətləndir.

## 2. Beta klienti və otaq siyahısı

- [ ] Yeni Android klienti üçün `GET /matches` sorğusunda otaq siyahısı versiyasını ayrıca başlıqla bildir. Başlıqsız sorğular mövcud cavab formatında ən çox iki otaq alsın. Yeni versiya maksimum 20 görünən otağı dəstəkləsin. Worker-də query parametrlərinə tətbiq edilən mövcud məhdudiyyəti nəzərə al.
- [ ] `src/worker.ts`, `DominoOnlineTransport.cpp` və `DominoMainMenuWidget.cpp` üzrə protokol, parser və mobil siyahını birlikdə yoxla. Yeni klient Worker-in köhnə iki otaqlı cavabını da qəbul etsin ki, rollback zamanı siyahı işləsin.
- [ ] `test/pilot.test.ts` və `DominoMaster102Test.cpp` daxilində 0, 2, 3 və 20 otaqlı cavabları, həddən artıq və təkrarlanan sətirləri yoxla. Dolu otaq yalnız geri qayıda bilən üzvə görünməlidir. Canlı açıq otaqların sayı az olduqda 20 sətirlik mobil sınağı lokal fixture ilə apar.
- [ ] Otaq siyahısından sonra bot tempi üçün ayrıca dəyişiklik hazırla. `DominoGameMode.cpp` daxilində qəsdən yaradılmış botların gecikməsini mümkün gediş sayına və çətinliyə görə 0,55–1,75 saniyə aralığında dəyiş. Məcburi başlanğıc, pas, Blits və əlaqəsi kəsilən insan oyunçunun timeout-u ayrıca yoxlanmalıdır.
- [ ] Menyunu ayrıca dəyişiklikdə sadələşdir. `DominoCafeMenu.cpp` üzrə təklif olunan seçim əsas oyun girişini `OYNA` altında saxlamaq, dost funksiyalarına isə bir aydın giriş verməkdir. Kompüter, yerli şəbəkə, onlayn və dəvət axınlarını real telefonda yoxla.

## 3. Layihə və disk təmizliyi

- [ ] `Content/Polyphoria` üçün Unreal Asset Registry və Reference Viewer ilə sərt və yumşaq asset istinadlarını yoxla. Qovluğu əvvəlcə layihə xaricində arxivlə. Xəritə, asset yükləmə və Android cook uğurla keçəndən sonra arxivin taleyini müəyyənləşdir.
- [ ] D və C disklərindəki `Saved` qovluqlarını ayrıca inventarlaşdır. Köhnə build və ekran görüntülərini ölçüsü ilə siyahıya al. Aktiv beta paketlərini, lazım olan yerli save-ləri və reproduksiya üçün istifadə olunan logları yoxla. Silinəcək arxivi inventara əsasən müəyyənləşdir.
- [ ] Lokal `c1.ps1` və `c2.ps1` fayllarındakı Markdown hasarlarını təmizlə və skriptləri icra etmədən PowerShell parseri ilə yoxla. Tarixi sprint hesabatlarını `Docs/Archive` altına hissə-hissə köçür və nisbi linkləri yenilə.
- [ ] `Dominonline.uproject` üzrə auditdə göstərilən editor plugin-lərinin asset və plugin asılılıqlarını yoxla. Asılılığı təsdiqlənməyən plugin-ləri kiçik qruplarla deaktiv et. Editor açılışı, PCH/RAM ölçüsü, C++ build və Android cook ilə nəticəni müqayisə et.

## 4. Mükafatlar, tədbirlər və təqdimat

- [ ] Elo/XP axını təsdiqlənəndən sonra `online_match_complete` üçün canlı qaydanı yoxla. Auditin istinad etdiyi miqrasiyada XP qaydaları aktiv, coin qaydası bağlı başlayır. Coin məbləği, uyğun matçlar və təkrar/mükafat toplama qaydası dəqiqləşəndən sonra coin-i ayrıca dəyişiklikdə sınaqdan keçir.
- [ ] `DominoSeasonalEvents.cpp` üzrə noyabr–dekabr üçün kiçik həftəsonu tədbirinin tarixini, Bakı vaxtını və mükafatını müəyyənləşdir. Tədbirin başlanğıc və bitiş sərhədlərini yoxla. `Web/assets/config.js` faylına təsdiqlənmiş rəsmi Telegram və sosial linkləri əlavə et və yayımdan sonra keçidləri yoxla.
- [ ] `MOCAP_AND_CUSTOM_AUDIO_PLAN.md` üzrə çəkiliş və səs yazıları hazır olanda sol, orta və sağ daş qoyuluşunu, əl IK-sını, daşın buraxılma kadrını və üz detallarını real telefonda yoxla. Domino və stəkan yazılarını inteqrasiya et. Çayxana musiqisi üçün istifadə hüququ, səs səviyyəsi və ayarlarda açıb-bağlama davranışı müəyyənləşsin.

## 5. Yeni funksiyaların sırası

1. **Tez Oyna.** Elo axını işləyəndən sonra dörd nəfərlik növbə prototipi. Eyni anda iki növbəyə düşmə, ləğv, əlaqənin kəsilməsi və dörd nəfər tapılmaması ssenarilərini yoxla. Gözləmə vaxtını beta testində ölç.
2. **Daş dəstləri və masa örtüyü.** Əvvəl bir daş dəsti və sahibin örtüyünün bütün klientlərdə görünməsi. Piplərin oxunaqlığını və köhnə klientdə standart görünüşü yoxla. Sonra digər dəstləri əlavə et.
3. **1v1 Bazar.** Əvvəl yeddi daşla paylama, bazardan daş çəkmə, pas və xal qaydalarını yazılı müəyyən et. Sonra oflayn oyun, onlayn protokol və turnir inteqrasiyası.
4. **Mağaza və Google Play Billing.** Əvvəl vitrin və inventar axını. Sonra coin paketləri və reklamsız hüquq üçün alışın serverdə təsdiqi, təkrar çatdırılma, bərpa və geri ödəniş sınaqları.
5. **Tamaşaçı.** `SPECTATOR_DESIGN.md` əsasında 30 saniyə gecikmə, giriş icazəsi və gizli daşların qorunması ilə pilot.
6. **Push bildirişləri.** Əvvəl dost dəvəti, sonra gündəlik bonus seriyası. Bildiriş icazəsi, istifadəçi seçimi və təkrarlanan bildirişlər yoxlanmalıdır.

**İlk iş paketi** — 1.1 və 1.2. Qalan mərhələlər üçün ayrıca icra detalları onların növbəsi çatanda yazılır. Hər dəyişiklik öz sınağından keçəndən sonra növbəti işə keçilir.
