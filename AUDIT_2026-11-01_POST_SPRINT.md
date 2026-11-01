# Audit — paralel sprintdən sonra (2026-11-01)

Bu auditdə əvvəlki auditdə baxılan HUD düzülüşü, menyu kartları, zəncirin mərkəzi, örtük rəngi və kamera FOV-u yenidən yoxlanmadı. Diqqət Codex-in işinin qəbuluna və əvvəl baxılmamış sahələrə yönəldi: səs, toxunma hissi, oyun axını, overlay ekranları, personaj detalı, lokalizasiya, onboarding və mobil performans.

## 1. Codex Task A — qəbul

| Yoxlama | Nəticə | Sübut |
|---|---|---|
| Hesabat | Var: `VISUAL3D_SPRINT_REPORT.md` | — |
| Fayl sərhədi | Pozulmayıb. Manifestdə yalnız Codex-in faylları var, UI fayllarına yazılmayıb. | `Saved/Visual3D_Sprint/change-manifest.json` |
| Build (birləşmiş) | PASS. Yeni compile tələb olunmadı, binary hər iki işi əhatə edir. | Bu sessiya |
| Birləşmiş testlər | **27/27 PASS**: Visual3D (4), BoardLayout (13), OfflineBot (3), AndroidHotfix.Unit (5), DominoVsComputer, DominoGameFlow | `Saved/CombinedCheck/unreal.log` |
| Codex-in öz sübutu | Regression 55/55, UX 39/39, Related 29/29, GAME002B render 1/1 (65 PNG), ES31 landscape/portrait PASS | `Saved/Visual3D_Sprint/FinalRender`, `FinalRelated` index.json yoxlanıldı |
| Vizual | Zəncir mərkəzdədir və 25% böyükdür. Rəqib daşlarının arxası tünd yaşıl daş kimi oxunur. Örtük tünd yaşıldır. Geniş telefonda masa kadrı daha çox doldurur. | `Saved/GAME002B/Rendered_20261101_014925` |

**Qərar:** Task A qəbul olunur. Prioritet 2-nin (personajlar) yalnız material və mikro-hərəkət hissəsi edilib. Personajlar hələ də səhnənin ən zəif hissəsidir (aşağıda A1-ə bax).

## 2. Bu auditdə düzəldilənlər (Claude, UI)

1. **Geniş telefonda overlay kölgəsi kənarlara çatmırdı.** MatchEnd, HandEnd və Reward ekranları 16:9 canvas istifadə edirdi. 2000×920 ölçüsündə sol və sağda təxminən 180px zolaq tündləşmirdi və HUD panelləri modalın arxasından parlaq görünürdü. Üç widget HUD ilə eyni `HudDesignSize` canvas-a keçirildi, kartlar mərkəzə yerləşdirildi. 16:9-da mövqelər əvvəlki kimi qalır: 330,110 / 240,… / 320,48.
2. **Portrait-da yan oyunçu panelləri zənciri örtürdü.** "Sol" və "Sağ" panelləri masanın ortasında idi (y≈610). Onlar növbə sırasının altına keçirildi: (24,168) və (512,168).
3. **Qrammatika səhvi.** Əl bitəndə "Sən son daşı qoydu" yazılırdı. Oyunçunun özü üçün ayrıca mətn əlavə olundu: "Son daşı sən qoydun".

## 3. Yeni tapşırıqlar

Prioritet: **P0** — oyunun hissinə ən çox təsir edən, **P1** — keyfiyyət sıçrayışı, **P2** — cilalama. Sahib sütunu əvvəlki sprintdəki fayl bölgüsünə əsaslanır.

### P0

| # | Tapşırıq | Nə gördüm | Sahib |
|---|---|---|---|
| S1 | **Çayxana fon səsi və musiqi** | `SetAmbience()` heç yerdən çağırılmır və ambience səs faylı yoxdur. Yalnız `SC_V2_Ambience` sound class-ı var. Oyunda fon səsi tamamilə yoxdur: nə çayxana uğultusu, nə stəkan-nəlbəki səsi, nə uzaq söhbət, nə musiqi. Ambience səs səviyyəsi üçün API var (`SetAmbienceVolume`), amma ayarlarda onun düyməsi yoxdur. | Claude (audio subsystem + menyu) + səs faylları (lisenziyalı və ya sintez) |
| S2 | **Növbə siqnalı** | Növbə oyunçuya keçəndə nə səs, nə vibrasiya olur. Taymerin son 5 saniyəsində yalnız mətnin rəngi dəyişir. Telefonda oyunçu növbəsini qaçırır. Lazımdır: "sənin növbəndir" səsi, son 5 saniyədə tıqqıltı, taymer halqası. | Claude |
| S3 | **Vibrasiya (haptics) yoxdur** | Kodda heç bir force feedback/vibrasiya çağırışı yoxdur. Daş qoyanda, səhv hərəkətdə və növbə gələndə qısa vibrasiya olmalıdır. Ayarlarda söndürmək mümkün olmalıdır. | Claude (+ Android icazəsi Config-də) |
| S4 | **Səhv hərəkət cue-su istifadə olunmur** | `EDominoPresentationCue::InvalidAction` və `SW_V2_InvalidAction` var, amma heç yerdən çağırılmır. Uyğun olmayan daşa toxunanda səssiz heç nə baş vermir. Daş titrəməli, səs çıxmalı və qısa ipucu görünməlidir. | Claude |
| A0 | **Portrait-da zəncir ekrandan çıxır (Codex sprintindən reqressiya)** | Daşlar 25% böyüdü, amma portrait üstdən kamera əvvəlki hündürlükdə qaldı. 720×1070 Table çəkilişində uzun zəncirin sol ucundakı daş ekranın kənarında kəsilir və DEV düyməsinin altına düşür. Sprintdən əvvəlki çəkilişdə zəncir sığırdı. Kamera hündürlüyü/FOV zəncirin AABB-sinə görə uyğunlaşmalıdır (portrait və landscape). Bunun üçün test lazımdır: 28 daşlıq zəncir viewport-un içində qalmalıdır. | Codex (ViewRig) |
| A1 | **Personajların görünüşü** | Ortağın saç geometriyası yoxdur (saç rəngi təyin olunub, amma keçəl görünür). Qaş, saç kölgəsi və dəri detalı (normal map, məsamə) yoxdur. Üz mobil close-up-da manekenə bənzəyir. Material düzəlişi kifayət etmir, model işi lazımdır: saç/papaq kartları, qaş, bığ kartı və 2–3 ifadə morph-u (düşünür, sevinir, narazı). | Codex (Content/Art, ArtSource) |

### P1

| # | Tapşırıq | Nə gördüm | Sahib |
|---|---|---|---|
| G1 | **Bot "düşünmə" vaxtı** | Bütün botlar hər hərəkəti dəqiq 1.0 saniyəyə edir (`ScheduleBotAction`), bu da mexaniki hiss verir. Təklif: 0.6–1.8 san təsadüfi. Tək seçim olanda daha tez, yüksək səviyyələrdə çətin qərarda daha uzun. Personaj bu vaxt "düşünən" poz alır. | GameMode (sahibsiz, istifadəçi icazəsi lazımdır) + Codex (poz) |
| G2 | **İlk açılışda onboarding** | "Necə oynamalı" mətni var, amma yalnız menyudan açılır. İlk oyunda 3 addımlıq ipucu yoxdur: daşı seç, işıqlanan yerə toxun, keç. Səviyyə 1 bunun üçün ideal yerdir. | Claude |
| G3 | **Matç uzunluğu seçimi** | Kompüterə qarşı matç həmişə 3 setlikdir (`RequestStartVsComputerFromHUD(3)` sabitdir). Telefonda qısa oyun üçün 1 set seçimi olmalıdır. | Claude (menyu) + PlayerController |
| G4 | **Səviyyə açılışının real matç testi** | Unlock məntiqi unit testlə və GAME002B-də statik ekran kimi yoxlanıb. Tam matç bitəndə `RecordComputerMatchResult` → NEXT LEVEL → yeni səviyyənin yüklənməsi axını üçün end-to-end avtomatik test yoxdur. | Claude |
| A2 | **Oturaq görünüşdə zəncir hələ kiçikdir** | Mobil ES31 oturaq kadrda zəncir masanın ortasında kiçik zolaq kimi görünür. Kadrın altdakı dörddə birini oyunçunun öz kreslosu tutur. Kamera bir az irəli və aşağı əyilə bilər, ya da oturaq görünüşdə zəncirə avtomatik zoom edilə bilər. | Codex (ViewRig) |
| P1 | **Fiziki telefonda performans ölçümü** | Device profile-da 30/60 FPS limiti var, amma heç bir real cihazda frame time, istilik və ya batareya ölçüsü yoxdur. Virtual shadow mobil üçün söndürülüb (yaxşıdır). Lazımdır: `stat unit` + Android GPU Inspector ilə 10 dəqiqəlik oyun. | İstifadəçi (cihaz) + hər ikisi |

### P2

| # | Tapşırıq | Nə gördüm | Sahib |
|---|---|---|---|
| U1 | Reward (GAME-001) kartında "Test məlumatı" sətri ilə səviyyə zolağı arasında ~150px boş yer qalır | 2000×920 Victory | Claude |
| U2 | Tez reaksiya/emoji (çayxana ruhu: "Afərin!", "Tez ol", çay stəkanı) | Kataloqda emote/quick chat yoxdur, onlayn oyunda sosial hiss yoxdur | Claude + şəbəkə (sahibsiz) |
| U3 | Statistika ekranı: oynanan və qazanılan matçlar, ən yaxşı seriya, hər səviyyədə qələbə | Səviyyə sistemi qələbələri saxlayır, amma göstərilmir | Claude |
| T1 | Editor başlayanda `StateTreeToolset` Python plugin xətası (`unreal.ToolsetDefinition` yoxdur) loglara düşür | Engine plugin-dir, oyuna təsiri yoxdur. `.uproject`-də söndürmək olar (Config sahibsizdir, icazə lazımdır). | İstifadəçi qərarı |
| L1 | Lokalizasiya: 1195 giriş, istifadə olunan bütün açarlar kataloqda var. EN=AZ eyni olan 9 giriş adlardır (English, Solo 1v1 və s.). Problem yoxdur. | — | — |

## 4. Növbəti sprint üçün Codex prompt-u (A0 → A2 → A1)

```
Dominonline (UE 5.8, C++), D:\Games\Unreal Projects\Dominonline. PARALLEL_VISUAL_SPRINT.md-dəki fayl sərhədləri və ortaq qaydalar eynən qüvvədədir (render build ilə eyni vaxtda işləmir, git reset/clean/stash yoxdur, commit yoxdur).

1. A0 (reqressiya, ən birinci): 25% böyüdülmüş daşlarla portrait 720x1070 üstdən görünüşdə uzun zəncir ekrandan çıxır və sol uc kəsilir (Saved/Master10_2/Rendered-20261101T082927Z-*/Screens/Gameplay_720x1070_Table.png). Üstdən kamera hündürlüyünü zəncirin bütöv AABB-sinə görə uyğunlaşdır (portrait + landscape), HUD-un tutduğu üst ~160 və alt ~200 design px-i nəzərə al. Əvvəlcə test yaz: sintetik 28 daşlıq zəncir 720x1070, 1280x720 və 2000x920 ölçülərində viewport-un təhlükəsiz sahəsində qalmalıdır.
2. A2: oturaq görünüşdə zəncir kiçikdir. Kadrın altdakı ~25%-ni oyunçunun öz kreslosu tutur. Kameranı bir az irəli/aşağı əy ki, zəncir kadrın mərkəzində daha böyük görünsün. 16:9 və geniş telefonda test et.
3. A1: personajlar. Ortağın (Across) saç geometriyası yoxdur. Hər üç rəqibə saç/papaq kartları, qaş, dəri üçün normal/detail map və 2-3 ifadə morph-u (düşünür / sevinir / narazı) əlavə et. ES3.1-də üz close-up-ları (Saved/Visual3D_Sprint/MobileLightingFixed testi) PASS qalmalıdır.
Hesabatı VISUAL3D_SPRINT2_REPORT.md faylına yaz: əvvəl/sonra şəkilləri, test logları və "HƏLƏ YOXLANMAYIB" bölməsi.
```

## 5. Yoxlanmayanlar

- Fiziki Android: **HƏLƏ YOXLANMAYIB** (layout, vibrasiya, performans, səs).
- 2-ci bölmədəki düzəlişlər yalnız build, unit və render testləri ilə yoxlanıb. Nəticə aşağıdakı "Sübut" bölməsindədir.

## Sübut

Düzəlişlərdən sonra (2026-11-01 08:2x–08:5x, testlər ardıcıl işlədi):
- Build: PASS (DominoCafeHUD, MatchEnd, HandEnd, Reward, TextCatalog yenidən compile olundu).
- Regression 55/55 PASS, UX 39/39 PASS.
- GAME002B rendered review: PASS, 4 ölçü (2000×920 daxil). `Saved/GAME002B/Rendered_20261101_084027`. 2000×920 MatchEnd-də kölgə artıq ekranın enini tam örtür.
- Capture 50/50 PASS. `Saved/Master10_2/Rendered-20261101T084424Z-b5cf3ee1b46845989eb9c5e57307e7f1`. Portrait-da yan panellər yuxarıdadır. A0 (zəncirin kəsilməsi) Codex-ə aid olduğu üçün hələ açıqdır.
- Birləşmiş unit/flow: 27/27 PASS (`Saved/CombinedCheck/unreal.log`). Bu, düzəlişlərdən əvvəlki binary üzərində işlədi. Düzəlişlər yalnız UI fayllarına aiddir.
