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
| S4 | **Uyğun olmayan daşa toxunanda əks-əlaqə yoxdur** | *Düzəliş:* `InvalidAction` cue-su əslində `SetFeedbackText` xətasında çalınır (DominoPrototypeHUDWidget.cpp). Əsl boşluq başqa yerdədir: öz növbəndə solğun (uyğun olmayan) daşa toxunanda daş sadəcə seçilir və yalnız "seçim" səsi çıxır. Daş titrəməli, səs çıxmalı və qısa ipucu görünməlidir. | Claude |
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
Dominonline (UE 5.8, C++), D:\Games\Unreal Projects\Dominonline. PARALLEL_VISUAL_SPRINT.md-dəki fayl sərhədləri və ortaq qaydalar eynən qüvvədədir (render build ilə eyni vaxtda işləmir, git reset/clean/stash yoxdur, commit yoxdur). Baza commit: f228c54.
Claude paralel olaraq S1–S4 (səs, növbə siqnalı, vibrasiya) üzərində işləyir: DominoPresentationAudio.*, DominoCafeHUD.*, DominoPrototypeHUDWidget.*, DominoCafeMenu.*, DominoPlayerController.*, DominoTextCatalog.inl, Content/Audio və Config/ — bu fayllara toxunma.

1. A0 (reqressiya, ən birinci): 25% böyüdülmüş daşlarla portrait 720x1070 üstdən görünüşdə uzun zəncir ekrandan çıxır və sol uc kəsilir (Saved/Master10_2/Rendered-20261101T082927Z-*/Screens/Gameplay_720x1070_Table.png). Üstdən kamera hündürlüyünü zəncirin bütöv AABB-sinə görə uyğunlaşdır (portrait + landscape), HUD-un tutduğu üst ~160 və alt ~200 design px-i nəzərə al. Əvvəlcə test yaz: sintetik 28 daşlıq zəncir 720x1070, 1280x720 və 2000x920 ölçülərində viewport-un təhlükəsiz sahəsində qalmalıdır.
2. A2: oturaq görünüşdə zəncir kiçikdir. Kadrın altdakı ~25%-ni oyunçunun öz kreslosu tutur. Kameranı bir az irəli/aşağı əy ki, zəncir kadrın mərkəzində daha böyük görünsün. 16:9 və geniş telefonda test et.
3. A1: personajlar. Ortağın (Across) saç geometriyası yoxdur. Hər üç rəqibə saç/papaq kartları, qaş, dəri üçün normal/detail map və 2-3 ifadə morph-u (düşünür / sevinir / narazı) əlavə et. ES3.1-də üz close-up-ları (Saved/Visual3D_Sprint/MobileLightingFixed testi) PASS qalmalıdır.
Hesabatı VISUAL3D_SPRINT2_REPORT.md faylına yaz: əvvəl/sonra şəkilləri, test logları və "HƏLƏ YOXLANMAYIB" bölməsi.
```

## 4a. S1–S4 statusu (Claude, 2026-11-01, commit f228c54-dən sonra)

| # | Edilən | Sübut |
|---|---|---|
| S1 | `SW_V2_CafeAmbience`: real yazı. Freesound #789044, TheFieldRecordist-in "Turkish Cafe Breakfast Ambience" yazısı, CC BY 4.0. Səs mono, 32 kHz, 60 s-lik loop-dur. 96–159-cu saniyələrdən kəsilib, səviyyəsi -25 dBFS RMS-ə gətirilib. Sintez variant dəniz səsinə bənzədiyi üçün əvəz olundu. Attribution `THIRD_PARTY_ASSET_CREDITS.md`-dədir, buraxılışdan əvvəl oyunda kreditlərdə göstərilməlidir. V2 oyun dünyasında özü başlayır və səviyyə dəyişəndə yenidən başlayır. Menyuda "Çayxana fonu: bağlı / sakit / canlı" seçimi var. | `V2_AMBIENCE_STARTED Sound=SW_V2_CafeAmbience Gain=0.096 Playing=1` (GAME002B run), `TurnAndAmbienceAudio` PASS |
| S2 | Növbə sənə keçəndə `SW_V2_YourTurn` səsi çalınır, vibrasiya olur və "SƏNİN NÖVBƏN" yazısı böyüyüb-kiçilir. Son 5 saniyədə hər saniyə `SW_V2_TimerTick` səsi çalınır və taymer yazısı böyüyüb-kiçilir. | Build, Regression 55/55, UX 39/39 |
| S3 | `PlayHaptic` (Tap/Turn/Invalid) `PlayDynamicForceFeedback` vasitəsilə işləyir. Vibrasiya növbə gələndə, öz daşın düşəndə və səhv hərəkətdə olur. Menyuda "Vibrasiya: açıq/bağlı" seçimi var (yalnız Android). `VIBRATE` icazəsini engine özü əlavə edir. | Kod; telefonda **HƏLƏ YOXLANMAYIB** |
| S4 | Öz növbəndə solğun daşa toxunanda daş seçilmir. Daş titrəyir, "Bu daş heç bir uca uyğun gəlmir" ipucu görünür, InvalidAction səsi çalınır və vibrasiya olur. | Build, UX 39/39 |
| — | Musiqi əlavə olunmayıb. Lisenziyalı və ya xüsusi yazılmış trek lazımdır, bu istifadəçinin qərarıdır. | — |

Yan düzəliş: commit-dən sonra adaptive unity build `DominonlineQAControlCenter.cpp`-ni başqa blob-a saldı və `Ivory` birmənalı olmadı. `DominoPresentationStyle::Ivory` kimi tam adla yazıldı.

## 4b. Gözləmədə olan plan

- **A3, rəqiblərin daş oynama animasiyası:** telefon videosu ilə mocap. **S5, öz səslərimiz:** istifadəçi yazacaq. Tam plan [MOCAP_AND_CUSTOM_AUDIO_PLAN.md](MOCAP_AND_CUSTOM_AUDIO_PLAN.md) faylındadır. Video və səs faylları gəlməyincə bu işlər başlamır.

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

---

## 6. Codex Sprint 2-nin qəbulu və növbəti mərhələ: UI və detallar (2026-11-01, axşam)

### 6.1 Codex Sprint 2: qəbul olundu

| Yoxlama | Nəticə |
|---|---|
| Fayl sərhədləri | Codex yalnız `Domino3DPrototype.*`, `DominoViewRig.cpp`, `DominoCharacterPresentation.cpp`, `DominoVisual3DTest.cpp`, 2 yeni test faylı və öz art/Blender fayllarına yazıb. HUD/audio fayllarımda yalnız mənim dəyişikliklərim var. |
| Birləşmiş ağac (Claude S1–S4 + Codex Sprint 2) | Build PASS. 29/29 test PASS: Visual3D + Sprint2 5, BoardLayout 13, audio 2, OfflineBot 3, GameFlow, VsComputer və s. |
| A0 | Portrait 720×1070 üstdən görünüşdə uzun zəncir tam sığır, sol uc kəsilmir. |
| A2 | Oturaq görünüşdə zəncirin ekran payı 2000×920-də 27→37%. Renderdə təsdiqlənir. |
| A1 | Ortağın saçı, üç personajda qaş və bığ, 3 ifadə morph-u var. Üzlər yaxından hələ sadə görünür, amma əvvəlkindən yaxşıdır. |

### 6.2 Yeni tapıntılar (əvvəlki auditlərdə yoxlanmayan sahələr)

Mənbə: Codex-in son Capture çəkilişi (`Rendered-20261101T124322Z-…`), GAME002B `Rendered_20261101_124649` və kod.

#### P1

| # | Tapşırıq | Nə gördüm | Sahib |
|---|---|---|---|
| U4 | **Kiçik landscape telefonda (854×480) HUD yazıları oxunmur** | HUD 1280×720 dizayndan 0.67 miqyasla kiçilir. 13 px-lik yazılar ~9 px olur: "SOL OYNAYIR", "Qalan vaxt", seat panelləri, "ƏLİNİZDƏ / 7 DAŞ". Hesab ekranının düymələri də çox kiçikdir. Kiçik viewport üçün dizayn ölçüsü azaldılmalıdır (məsələn, hündürlük 600) və ya minimum font qoyulmalıdır. | Claude (`DominoMobilePresentation`, HUD) |
| U5 | **Ayarlar iki yerdə fərqlidir** | Əsas menyuda: Səs açıq/bağlı, səviyyə − / + ("Səs 80%"), dil. Oyundaxili menyuda: Səs, Çayxana fonu, Vibrasiya, dil, kamera; ümumi səs səviyyəsi yoxdur. Bir ayarlar bloku olmalıdır: səs, səviyyə, fon, vibrasiya, dil. Oyundaxili menyuya əlavə olaraq kamera bölməsi. | Claude |
| U6 | **Android "geri" düyməsi oyunda heç nə etmir** | Menyu widget-ləri `Android_Back`-i tutur. Oyun HUD-u isə yalnız `Escape`-i tutur (`DominoCafeHUD.cpp:539`). "Geri" açıq pəncərəni (ayarlar, əl sonu) bağlamalı, heç nə açıq deyilsə oyun menyusunu açmalıdır. | Claude |
| U7 | **Kreditlər ekranı yoxdur** | Çayxana fonu CC BY 4.0-dır, müəllif adı oyunda və ya mağazada göstərilməlidir. Poly Haven və şriftlər (OFL) üçün də yaxşı olar. Ayarlarda "Haqqında / Kreditlər" bölməsi, orada versiya nömrəsi. | Claude |
| A4 | **540×960 portrait oturaq görünüşdə zəncirin sol ucu ekrandan çıxır** | A0 düzəlişi üstdən görünüşü əhatə edir. Dar portrait oturaq kadrda (`Gameplay_540x960_Seated.png`) uzun zəncir sol kənardan kəsilir. 720×1070-də problem yoxdur. A0 testi oturaq portrait üçün də genişləndirilməlidir. | Codex (ViewRig) |

#### P2

| # | Tapşırıq | Nə gördüm | Sahib |
|---|---|---|---|
| U8 | "Keç" düyməsi demək olar ki, həmişə söndürülmüş görünür | Keç yalnız `bPassRequired` olanda aktivdir. Bu halda oyun özü keçir ("Passing automatically"). Növbə sırasında ən görünən yeri boz, işləməyən düymə tutur. Lazım olmayanda gizlədilməli və ya auto-pass geri sayımı ilə birləşdirilməlidir. | Claude |
| U9 | Oyun növləri (portrait): ikonlar boş, enli çərçivələrin içindədir | `Menu_540x960_PlayModes.png`: hər kartda ikon üçün ayrıca enli kənarlı qutu var, yarımçıq görünür. | Claude |
| U10 | "GERİ" düymələri ekrandan ekrana fərqli ölçüdədir | Hesab ekranında böyük, Onlayn/Oyun növləri/Ayarlar ekranlarında kiçik. Eyni komponent olmalıdır. | Claude |
| U11 | Kateqoriya başlıqları ("SƏS", "DİL") və "Səs 80%" yazısı çox kiçikdir | Əsas ayarlarda 854×480-də ~9 px olur. | Claude |
| U12 | Onlayn otaq siyahısı adi mətn sətirləridir | "Otaq 2 · 4/4 oyunçu · QAYIT" iki sətrə bölünür. Doluluq və status üçün chip, düymə ayrıca olmalıdır. | Claude |
| U13 | Portrait-da seat panelləri asimmetrikdir | Sol və Sağ yuxarıda, Ortaq isə Sol-un altındadır. Ortaq yuxarıda, ortada (rəqib rəfinin üstündə) daha məntiqli olardı. | Codex (A4 ilə birlikdə, `CODEX_SPRINT3_PROMPT.md`) |

#### Yoxlanıb, problem yoxdur
- DEV düyməsi/paneli: plugin yalnız `Development` konfiqurasiyasında yüklənir. Kod `!UE_BUILD_SHIPPING` ilə qorunur, Shipping-də görünmür.
- Tətbiq arxa plana keçəndə Android oyun dövrünü dayandırır. Oflayn taymer world time ilə işləyir və dayanır. Ön plana qayıdanda toxunma və giroskop sıfırlanır.
- 854×480 hesab kartındakı boz qutu xəta deyil: render zamanı siçan üstündə qalıb və tooltip açılıb. Telefonda hover yoxdur.

### 6.3 Codex üçün prompt (A4)

```
Dominonline (UE 5.8, C++). PARALLEL_VISUAL_SPRINT.md fayl sərhədləri və ortaq qaydalar qüvvədədir (render build ilə eyni vaxtda işləmir, git reset/clean/stash yoxdur, commit yoxdur).
Claude UI (HUD, menyular, ayarlar, DominoMobilePresentation, TextCatalog) üzərində işləyir — o fayllara toxunma.
A4: Sprint 2-dəki A0 "bütöv zəncir viewport-da" uyğunlaşdırması yalnız üstdən (Table) görünüşü əhatə edir. Dar portrait oturaq görünüşdə uzun zəncirin sol ucu ekrandan çıxır (Saved/Master10_2/Rendered-20261101T124322Z-120262d7589b4f60ae0c6c24ed6e3173/Screens/Gameplay_540x960_Seated.png); 720x1070 oturaqda problem yoxdur. Əvvəlcə WholeChainSafeViewport testini oturaq portrait (540x960, 540x1070, 720x1070) üçün genişləndir və RED göstər, sonra ViewRig-də oturaq portrait kameranı zəncirin AABB-sinə görə uyğunlaşdır (HUD üst ~230, alt ~200 design px). Landscape oturaq kompozisiyası (A2) dəyişməməlidir.
Hesabatı VISUAL3D_SPRINT3_REPORT.md-yə yaz: əvvəl/sonra şəkilləri, test logları, "HƏLƏ YOXLANMAYIB".
```

### 6.4 P1 statusu (Claude, commit a85a8e0-dan sonra)

| # | Status | Edilən |
|---|---|---|
| U6 | Edildi | Oyunda Android "geri" və Escape açıq oyun menyusunu bağlayır, menyu bağlıdırsa onu açır. Oyun menyusunda "Ana menyuya qayıt" var. HUD fokusda olanda `NativeOnPreviewKeyDown` işləyir. Fokus viewport-da olanda `ADominoPlayerController::HandleBackKey` ehtiyat binding-i işləyir. |
| U5 | Edildi | Hər iki ayarlar ekranı eyni səs seçimlərini verir: səs açıq/bağlı, səviyyə − / +, çayxana fonu (bağlı/sakit/canlı), vibrasiya (yalnız Android) və dil. Oyundaxili menyuda bunlardan əlavə kamera bölməsi var. Fonun keçid məntiqi və adı bir yerdədir: `UDominoPresentationAudio::CycleAmbienceLevel` və `AmbienceLevelName`. |
| U7 | Edildi | Əsas menyu → Ayarlar → **HAQQINDA** bölməsində versiya və kreditlər var: Freesound CC BY attribution, Poly Haven CC0 və OFL şriftləri. Versiya `GeneralProjectSettings.ProjectVersion`-dan oxunur. Config-də versiya təyin olunmayıb, ona görə engine-in standart dəyəri `1.0.0.0` göstərilir. Buraxılışdan əvvəl real versiya təyin edilməlidir (Config, istifadəçinin qərarı). |
| U11 | Qismən | Əsas ayarlarda "SƏS", "DİL" başlıqları 15→18, "Səs 80%" yazısı 16→18. |
| U4 | **Dəyişdirilmədi, telefonda yoxlanmalı** | 854×480 renderdəki kiçik yazı piksel ölçüsüdür, fiziki ölçü deyil. Əvvəl istifadəçi real telefonda HUD ikonlarını "böyük" adlandırmışdı. Ona görə geniş telefonda HUD bilərəkdən 800 hündürlüklü canvas ilə kiçik göstərilir. Bu qərarı dəyişmədim. Telefonda yalnız ən kiçik yazılar yoxlanmalıdır: "Açıq uclar", seat panelləri, "ƏLİNİZDƏ / 7 DAŞ". |

### 6.5 P2 statusu (Claude, commit e4f43c2-dən sonra)

| # | Status | Edilən |
|---|---|---|
| U8 | Edildi | Çayxana HUD-unda "Keç" yalnız istifadə oluna biləndə görünür: öz növbən, uyğun daş yoxdur, giriş aktivdir. Qalan vaxt gizlidir. Klassik HUD dəyişmədi. Test: `CafeV2.ProductHUD` adi gedişdə gizli olduğunu, Pass rejimində görünən və aktiv olduğunu yoxlayır. |
| U9 | Edildi | Oyun növü kartlarında ikonun ətrafındakı daxili çərçivə götürüldü, ikon birbaşa kartın üstündədir. İkonlar da dəyişdi: Yerli şəbəkə üçün "insanlar" (əvvəl qıfıl idi), Onlayn üçün "qlobus". |
| U10 | Qismən | Menyu panelindəki GERİ Hesab ekranındakı kimi qalın brend şriftindədir (16 → Bold 19). Hesab ekranında GERİ hələ də böyük görünür. Səbəb düymə deyil: Hesab paneli portrait-da bütövlükdə daha böyük miqyasla çəkilir, başlıq da ("HESAB") böyükdür. Bu, panel miqyası məsələsidir, ayrıca qərar tələb edir. |
| U12 | Edildi | Onlayn otaq sətri: solda "Otaq N", yanında oyunçu sayı çipi (dolu otaq qızılı), sağda ayrıca QOŞUL/QAYIT düyməsi. Sətir iki sətrə bölünmür. Test (`AndroidHotfix` render) indi sətrin bütün yazılarını yoxlayır: otaq ID-si görünmür, "/4" var. |
| U13 | Codex-də | `CODEX_SPRINT3_PROMPT.md` (A4 ilə birlikdə). |

Yoxlama: build Succeeded; UX 39/39; Regression 55/55; əlaqəli unit testlər 29/29; UX capture PASS, 50 şəkil (`Saved/Master10_2/Rendered-20261101T164147Z-5ce55319350d475ab63b6daed9e73b43`); GAME002B PASS, 69 PNG (`Saved/GAME002B/Rendered_20261101_164554`). Telefonda: HƏLƏ YOXLANMAYIB.

## 7. İş bölgüsü və Codex növbəsi (2026-11-01)

**Rollar:** kodu Claude da, Codex də yazır və iş fayl sərhədlərinə görə bölünür. Bundan əlavə Claude audit edir, qərar verir və Codex-in işini qəbul edir. Sahibə aid addımlar istifadəçidədir: keystore, Supabase paneli, Play Console və telefon testi.

| Sıra | Tapşırıq | İcraçı | Fayl |
|---|---|---|---|
| 0 | A4 (portrait oturaq zəncir) + U13 (Ortaq paneli) | Codex | `CODEX_SPRINT3_PROMPT.md` |
| 1 | U10: menyu panellərində vahid miqyas | Codex | `CODEX_SPRINT4_PROMPT.md` |
| 2 | Hesab silmə təsdiq ekranının render yoxlaması | Codex | `CODEX_SPRINT4_PROMPT.md` |
| 3 | Shipping AAB paketi (imzasız), DevQA-nın Shipping-də olmadığının sübutu | Codex | `CODEX_SPRINT4_PROMPT.md` |
| — | Supabase redirect + silmə funksiyası, keystore, veb səhifələr, Play Console, telefon | İstifadəçi | `GOOGLE_PLAY_BETA_CHECKLIST.md` |

Hazırda edilib (Claude): versiya `1.0.0-beta.1`, paket adı `com.poslandika.dominonline`, oyunda və vebdə hesab silmə, məxfilik siyasətinin qaralaması. Yoxlama: build Succeeded; Account.Unit 14/14; Regression 56/56; UX 39/39. Live hesab testləri real Supabase-ə qoşulduğu üçün işə salınmadı.
