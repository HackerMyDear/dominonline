# MASTER 10.2 — UX, işıqlandırma və lokalizasiyanın tamamlanması

Tarix: 22 oktyabr 2026. Layihə: DOMINONLINE / Unreal Engine 5.8.3.

## PM statusları

- **KEÇİB (PASS)** — Onlayn otaq brauzeri: “Otaq yarat”, “Otaqları yenilə”, siyahıdan bir toxunuşla “Qoşul”. Mövcud üzv öz dolu/başlamış otağına “Qayıt” ilə dönə bilir. Əsas onlayn UI-də 32 simvolluq kodun daxil edilməsi və göstərilməsi aradan qaldırılıb; backend-in daxili ID formatı saxlanıb.
- **KEÇİB (PASS)** — Backend-in staging deploy-u və lokal testləri: **145/145**, 0 uğursuz; TypeScript və fixture-free build policy keçib. Aktiv staging versiyası: `edfd55df-20cf-4da3-916a-383097376f49`, 100% trafik.
- **KEÇİB (PASS)** — İşıqlandırma mənbədə və lokal renderdə yeniləndi: ümumi sabit exposure +0.5 EV, isti fon və oturaq/mobil fill gücləndirildi. Hero masa, Lounge, LeftSeat və RightSeat eyni exposure siyasətindən istifadə edir.
- **KEÇİB (PASS)** — Lokalizasiya: **1083 ikidilli kataloq girişi**, birbaşa `DominoText` çağırışlarında 0 çatışmayan açar. Mövcud widget/error/formatted text üzərində təkrar AZ↔EN keçidi, kanonik alias və otaq siyahısı müqaviləsi yoxlanıb. Unreal regressiya **39/39**, D3D11 render **1/1**, **50 şəkil**, 0 test warning/uğursuzluq.
- **BLOKLANIB (BLOCKED)** — Real hesablarla staging qəbulunu tam bağlayan təmiz `cleanupState` hələ yoxdur. Diskə düşən MASTER 10.1 canlı nəticəsi 28 raund / 112 HTTP / 112 WSS privacy yoxlamasının keçdiyini, lakin vaxt limitində terminal matça çatmadığını göstərir. Tarixi MASTER 9.9 otağının cleanup-u PASS, həmin yeni test matçının cleanup-u isə `UNRESOLVED`-dur. Yeni otaq yaratma mövcud staging admission limitinə tabedir; məcburi purge/reset edilməyib.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — Dörd real hesabla yeni Unreal otaq brauzerindən tam create/list/join/return axını, dörd müstəqil şəbəkə, HONOR üzərində real touch/render/parlaqlıq/performans və bütün canlı provider xətalarının hər UI yolunda görünüşü. Bu mərhələ üçün yeni Android APK build/install icra edilməyib; MASTER 10.1 APK-si bu yeni mənbə dəyişikliklərini ehtiva etmir.

## 1. Onlayn otaq brauzeri

4 rəqəmli kodun əvəzinə public otaq brauzeri seçildi. İstifadəçi onlayn menyunu açanda otaqlar yüklənir; yaratma və yeniləmə düymələri, oyunçu sayı və birbaşa qoşulma/qayıtma sətrləri göstərilir. Kod yazmaq və uzun hex ID-ni kopyalamaq tələb olunmur. LAN otaq və parol axını ayrıca saxlanır.

Yeni authenticated `GET /matches` mövcud Supabase JWT yoxlamasından, allowlist-dən, IP/auth və HTTP rate limit-lərindən keçir. PilotGuard mövcud aktiv reservation-lardan ən çox 2 ID seçir. Worker hər matçın private-binding `lobby-preview` proyeksiyasını yoxlayır. Cavab yalnız `{matchId, players, capacity, resume}` verir; profil adları, user ID-ləri, əllər, tokenlər və raund nəticələri bu siyahıya daxil edilmir. `resume` yalnız cari authenticated üzvün həmin matça qayıda biləcəyini bildirir.

Yeni oyunçuya yalnız başlamamış və boş yeri olan otaq göstərilir. Mövcud üzvə öz davam edən/dolu otağı göstərilir; qoşulma yenə authoritative membership və session yoxlamasından keçir. Bitmiş, tərk edilmiş və vaxtı keçmiş otaqlar siyahıya çıxmır. Private `lobby-preview` internetdən açıq route kimi yayımlanmır.

Siyahı `no-store` qaytarır. Serverdə refresh 12/dəqiqə, client-də minimum 5 saniyə aralıqlıdır; avtomatik fasiləsiz polling yoxdur. Sign-out, geri çıxış və transport dəyişməsi pending siyahı sorğusunu və əvvəlki otaqları təmizləyir. Client səhv və ya məxfi əlavə sahəli JSON cavabını bütövlükdə rədd edir.

Onlayn yarat/yenilə/qoşul/qayıt düymələri 68 design vahidindən kiçik deyil. Render testi beş viewport-da otaq sətrlərinin ən azı 44 faktiki piksel hündürlüyünü, click delegate-in bağlı olduğunu və label-də daxili ID göstərilmədiyini yoxlayır. Oyun içi dəvət mətni dostları otaq siyahısına yönləndirir; online clipboard mesajı da hex kod daşımır.

Mövcud staging `PILOT_MAX_ACTIVE_MATCHES=1` və 4 icazəli hesab həddi dəyişdirilməyib. Brauzer ümumi açıq production matchmaking xidməti və ya limitsiz otaq tutumu iddiası vermir. Render nümunəsindəki 2 otaq lokal sintetik fixture-dir.

## 2. İşıqlandırma və mobil oxunaqlılıq

- Sabit `ExposureBias`: **1.35 → 1.85 EV**. Kamera bucağına görə auto-exposure pumping əlavə edilməyib.
- Desktop fon fill: **3400 → 4400**, **3800 → 4000 K**.
- Oturaq fill: **450 → 800**, **5800 → 5100 K**.
- Hero/Lounge bounce: **1000 → 1250**, **5200 → 4900 K**.
- Mobil point-fill fallback: **1200 → 1700**, **5100 → 4800 K**.
- İsti niche/fon hovuzları: **850/1050 → 1100/1350**, **3400 K** saxlanır.

Dəyişikliklər saxlanmış xəritənin köhnə serialized light parametrlərinin üzərinə runtime-da yenidən tətbiq edilir. Yeni dinamik kölgə işığı və runtime noise shader əlavə edilməyib; mövcud aşağı keyfiyyət/mobile point-fill yolu saxlanıb. Masa placement transformları, material roughness və kamera input qaydaları dəyişdirilməyib.

Yekun görüntülər MASTER 10.0 şəkilləri ilə eyni mərkəzi ROI-də müqayisə edilir. `brightness-comparison.json` encoded Rec.709 ekran luma-sını və near-white/near-black payını verir. Bu ölçü ekran nits-i və ya HONOR panelinin ölçümü deyil. İsti ağac/xalça rəngləri və tünd künclər vizual yoxlamada saxlanır; masa və personajlar aydınlaşdırılıb.

Yekun mərkəzi ROI müqayisəsində encoded orta luma: Lounge **+41.5%**, masa **+36.4%**, LeftSeat **+43.7%**, RightSeat **+43.5%**, HeroTable yaxın plan **+34.2%**. Kafe fonunda near-black piksel payı **36.544% → 18.236%** düşüb. Ölçülmüş 6 ROI-də near-white payı maksimum **0.008%** olub. Bunlar müqayisəli lokal screenshot göstəriciləridir; eyni olmayan idle pozaları və sintetik əllər səbəbindən pixel-identical A/B ölçümü iddiası yoxdur.

## 3. İngilis və Azərbaycan dili

Tamamlanan boşluqlar: onlayn/LAN başlıqları və helper-lər, create/join/return/refresh, qonaq xətası, hesab səviyyəsi və Coin etiketi, gözləmə statusu, ilkin 13-xal mərhələsi və növbəti əl izahları, raundsonu xüsusi qayda mətni və reconnect statusu.

İki sistem səbəbi düzəldildi:

1. Reverse Azərbaycan alias-ları sonradan gələn title-case/enum açarları ilə kanonik ingilis başlığını əvəz edirdi. Native açarlar əvvəl qurulur, reverse alias üçün ilk kanonik söz seçilir. `KOSMETİKA` ingilis dilində `COSMETICS` olaraq qalır.
2. `FString`-ə əvvəlcədən formatlanan mətnlər `FText::FromString` ilə donurdu. Formatlama indi Unreal `FText::Format` history-sini qoruyur; legacy string çağırışları üçün limitli, yaddaşdaxili körpü widget-ə canlı `FText` verir. Mövcud görünən rəqəmli label və error dili widget yenidən qurulmadan dəyişir. Literal player/numeric arqumentlər tərcümə üçün axtarılmır.

Account, inventory, tournament və reward görünüşləri culture-change zamanı yalnız lokal presentation cache-lərini yeniləyir. Tournament seçimlərinin raw dəyərləri və form girişləri saxlanır. Bu callback-lər purchase, reward claim, XP/Coin yazısı və ya backend mutation çağırmır.

Avtomatlaşdırma bütün 1083 kataloq girişini EN/AZ-də, geniş guide açarlarını oxunaqlı mətn olaraq və mövcud formatted widget/error üzərində 3 AZ↔EN dövrünü yoxlayır. Statik audit yalnız authored çağırışlar üçün ölçüdür; player adları, backend ID/kodları və daxili diaqnostika “tərcümə edilməli UI” kimi götürülmür. Bütün mümkün canlı provider/şəbəkə cavablarının real cihazda 100% icra edildiyi iddia olunmur.

## 4. Yoxlamalar və sübutlar

Əsas layihə yolu: `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline`.

- Yekun Unreal Editor Win64 Development build — **PASS**: `Saved/Master10_2/build-verified.log`.
- [39/39 regressiya nəticəsi](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Regression-20261022T181456Z-93d2db28823340ed833c1152a191270e/summary.json>).
- [50 ekran şəklinin qovluğu](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261022T181515Z-c292cf5e8319489c9ecb1c072ce4e6d3/Screens>).
- [Render PASS nəticəsi](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261022T181515Z-c292cf5e8319489c9ecb1c072ce4e6d3/summary.json>).
- [Şəkil ölçü/fayl manifesti](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261022T181515Z-c292cf5e8319489c9ecb1c072ce4e6d3/screenshot-manifest.json>).
- [Parlaqlıq müqayisəsi](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261022T181515Z-c292cf5e8319489c9ecb1c072ce4e6d3/brightness-comparison.json>).

Matris: **1280×720, 854×480, 540×960, 540×1070, 720×1070**. Hər ölçüdə 5 menyu və 4 gameplay görünüşü, əlavə English-switch gameplay və 4 detail görüntüsü. PNG ölçüləri fayldan oxunaraq viewport adı ilə tutuşdurulub. Fixture-də hesab, balanslar, otaqlar və daşlar sintetikdir; real hesaba yazı yoxdur. Aralıq icralar da diskdə saxlanır; yekun sübut yuxarıdakı dəqiq icradır.

PM üçün nümunələr:

- [Portret otaq brauzeri — 540×960](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261022T181515Z-c292cf5e8319489c9ecb1c072ce4e6d3/Screens/Menu_540x960_OnlineRooms.png>).
- [Aşağı ölçüdə Qoşul/Qayıt — 854×480](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261022T181515Z-c292cf5e8319489c9ecb1c072ce4e6d3/Screens/Menu_854x480_OnlineRooms.png>).
- [İşıqlı Lounge — 1280×720](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261022T181515Z-c292cf5e8319489c9ecb1c072ce4e6d3/Screens/Menu_1280x720_Lounge.png>).
- [Sol oturaq görünüş — 1280×720](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261022T181515Z-c292cf5e8319489c9ecb1c072ce4e6d3/Screens/Gameplay_1280x720_LeftSeat.png>).
- [Sağ oturaq görünüş — 1280×720](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261022T181515Z-c292cf5e8319489c9ecb1c072ce4e6d3/Screens/Gameplay_1280x720_RightSeat.png>).
- [İngilis dilinə canlı keçid](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_2/Rendered-20261022T181515Z-c292cf5e8319489c9ecb1c072ce4e6d3/Screens/Gameplay_1280x720_EnglishSwitch.png>).

- Backend TypeScript: `Saved/Master10_2/backend-check.log` — **KEÇİB (PASS)**.
- Backend tam dəst: `Saved/Master10_2/backend-tests.log` — **145/145 PASS**.
- Staging build policy: `Saved/Master10_2/staging-build-policy.log` — **PASS**, 0 test import.
- Son deploy: `Saved/Master10_2/staging-deploy-final.log`.
- Remote audit: `Saved/Master10_2/staging-before.json`, `Saved/Master10_2/staging-after-final.json`.
- Pilot deployment, staging namespace və secret adlarının dəyişməməsi: `Saved/Master10_2/deployment-preservation.json` — bütün müqayisələr **PASS**.
- Lokalizasiya statik audit: `Saved/Master10_2/localization-audit.json` — **1083 giriş, 0 direct missing**.
- Təkrar Unreal yoxlaması: `tools/validate_master102_ux.ps1`, render üçün `-Capture`.
- Parlaqlıq müqayisəsi: `tools/measure_master102_brightness.py`.

## 5. Dəyişən mənbələr

- Backend: `src/worker.ts`, `src/pilot/PilotGuard.ts`, `src/match/MatchDurableObject.ts`; browser/privacy testləri `test/pilot.test.ts`, `test/reliability.test.ts`; read-only audit helper-də bundle marker-i.
- Unreal: `DominoOnlineTransport.cpp`, `DominoTransportSubsystem.cpp/.h`, `DominoMainMenuWidget.cpp/.h`, `DominoSeatLobbyWidget.cpp`, `DominoCafeHUD.cpp`.
- İşıq: `DominoCafeEnvironmentV2.cpp`, `DominoPremiumTablePresentation.h`.
- Lokalizasiya: `DominoText.cpp/.h`, `DominoTextCatalog.inl`, `DominoHandEndWidget.cpp`, `DominoReconnectStatusWidget.cpp`, `DominonlineAccountWidget.cpp`, `DominonlineInventoryWidget.cpp`, `DominonlineTournamentWidget.cpp`, `DominonlineRewardWidget.cpp`.
- Yoxlama: yeni `DominoMaster102Test.cpp`, genişləndirilmiş `DominoAndroidHotfixVisualTest.cpp`, yeni `tools/validate_master102_ux.ps1`, `tools/audit_master102_localization.py`, `tools/measure_master102_brightness.py`.

Başlanğıc Git statusu və ilkin əsas fayl surətləri `Saved/Master10_2/git-status-before.txt` və `Saved/Master10_2/Before/` içindədir. Əvvəlki dəyişikliklər reset edilməyib.

Diskə sonradan daxil olmuş canlı nəticəni əks etdirmək üçün `MASTER_10_1_SECURITY_AND_APK_REPORT.md` və onun delivery statusu da yenilənib; əvvəlki canlı JSON sübutları dəyişdirilməyib.

## 6. Qorunan sərhədlər

Yalnız staging Worker deploy edilib. Production/pilot Worker deploy-u, billing, Supabase schema/data mutation, real XP/Coin balansı, admission secret, Android install və ya məcburi otaq purge/reset əməliyyatı yoxdur. Mövcud namespace-lər və migration-lar saxlanıb. Sübutlara parol, JWT, refresh token və ya secret dəyəri yazılmır. Windows staging client-i üçün mövcud `-DominonlineStaging` və Android Development üçün compiled staging pin siyasəti dəyişdirilməyib.
