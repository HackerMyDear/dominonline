# Supervisor qeydləri

## Audit 3.3 — `DominoOnlineEndpoint` Windows/iOS Shipping-də online-ı bloklayırmı?

**Nəticə: İDDİA DOĞRUDUR.** Bu bug deyil, şüurlu pilot məhdudiyyətidir. Windows/iOS buraxılışından əvvəl istifadəçi qərar verməlidir.

### Sübut (`Source/Dominonline/DominoOnlineEndpoint.cpp`)
- `:43-47`: Android-də bütün build-lər (Development və Shipping) `bDevelopmentBuild=true` ilə compiled staging origin-ə icazə alır. **Android online işləyir.**
- `:49-53`: yalnız `UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS` + `-DominonlineStaging`.
- `:62-68`: Android olmayan Shipping (Windows, iOS) `#else` budağına düşür və `IsAllowed(..., bDevelopmentBuild=false, ...)` çağırılır.
- `:12-13`: `!bDevelopmentBuild` olduqda dərhal `false` qaytarılır. Local fixture istisnası (`:11`) yalnız `WITH_EDITOR` build-lərdə aktivdir, Shipping-də ola bilməz.

### Təsir
`IsAllowedByCurrentBuild` aşağıdakı yerlərdə gate kimi işləyir:
- `DominoOnlineTransport.cpp:94,113,125`;
- `DominoTransportSubsystem.cpp:409`;
- `DominonlineAccountServices.cpp:79,109,129`;
- `DominoBranding.cpp:284`.

Ona görə Windows/iOS Shipping-də online matç, Worker-ə bağlı hesab xidmətləri və region branding endpoint-i bloklanır. Offline oyun işləyir.

### Tövsiyə (heç kim icra etməsin, istifadəçi qərarı)
- İndiki buraxılış yalnız Android-dir və iOS ON HOLD-dadır, ona görə təcili düzəliş lazım deyil.
- Windows/iOS Shipping buraxılışından əvvəl `:62-68` hissəsini `PLATFORM_ANDROID` qolu kimi compiled production/staging origin-ə bağlamaq lazımdır. Runtime INI ilə host seçimi açılmamalıdır. Unit testi `DominoMaster95AccountConfigTest.cpp:58-60` genişləndirilməlidir.
- FINAL_REPORT statusu: **istifadəçi qərarı lazımdır** (platforma genişlənməsi).

### Qərar (main sessiya, 22.11.2026)
**3.3 qəsdən saxlanıldı.** Android əsas platformadır, iOS gözləmədədir, Windows Shipping məhsul deyil. Kodda dəyişiklik edilməyəcək. FINAL_REPORT statusu: "qəsdən saxlanıldı".

## Offline coin qərarı üzrə risk qeydi (Opus economy təkrar review-dan əvvəl)
Qərar: kompüterə qarşı matç 10 coin, online matç 5 coin. Offline matçlar nailiyyət və gündəlik tapşırıqlarda sayılır.
Fakt: hazırda heç bir kod `vs_computer` matçını qeydə almır. `register_match_reward` yalnız `service_role`-a açıqdır (`20261008122058...sql:117`). Backend-də və `Source/`-da vs_computer çağırışı yoxdur. Offline matçı server sübut edə bilməz. Ona görə yeni client RPC-si saxtalaşdırıla bilər və 1.4 coin farming yenidən açılır.
Opus review zamanı tələb edəcəyim minimum müdafiə:
- vs_computer coin-i üçün gündəlik limit (server, Bakı günü);
- server vaxt damğası ilə minimum matç müddəti (start/finish iki çağırış, match_id server tərəfindən verilir);
- achievement və daily task claim-ləri üçün offline qeydlərə də limit;
- `gift_cosmetic` qadağası qalmalıdır;
- idempotentlik və rate-limit testləri.

### Main sessiyanın təsdiqlədiyi rəqəmlər (Opus təkrar review yoxlama siyahısı)
- [ ] vs_computer: server begin (match_id server verir) → finish; müddət ≥ 3 dəq və ≤ 2 saat, əks halda coin yoxdur.
- [ ] Gündəlik limit (Bakı günü): ≤ 15 coin mükafatı və ≤ 150 coin.
- [ ] Limitdən sonra finish uğurlu olur, matç achievement/daily sayına düşür, amma coin verilmir.
- [ ] Online matç: 5 coin (O1-dəki 10 əvəzinə yeni miqrasiya ilə; köhnə fayl redaktə olunmamalıdır).
- [ ] Gift gate: yalnız online matç sayı (≥ 5) və ya hesab yaşı (≥ 3 gün); offline sayılmır.
- [ ] Achievement/daily: bir dəfəlik / gündə bir dəfə qaydası qalır, ona görə offline sayın ödənişi məhduddur.
- [ ] Testlər: idempotent finish, qısa/uzun matç rəddi, limitin 16-cı matçı, gift gate offline-ı saymır, köhnə regresiya suite-ləri.

## Turnir formatı qərarı (main sessiya, 22.11.2026)
- Hələlik yalnız 2x2. 1x1 + Worker-in 2 nəfərlik rejimi roadmap-dadır ("1v1 Bazar"). FINAL_REPORT statusu: **roadmap**.
- Opus: yeni 1x1 turnir yaratmaq DB-də və admin UI-da bağlanır, mövcud 1x1 qeydləri silinmir, amma start olunmur. Yoxlama: test + köhnə sətirlər qalır.
- Codex: `TASK_CODEX_O5_TOURNAMENT_HOST.md` yalnız 2x2 üçündür, C5–C9-dan sonra.

## Gift gate və rewards.sql qərarı (main sessiya, 22.11.2026)
- Gift gate: yalnız ≥ 5 online matç. "Hesab yaşı ≥ 3 gün" alternativi çıxarılır (Opus).
- `supabase/tests/rewards.sql` yeni məbləğlərə uyğun yenilənir (Opus, admin.js NaN düzəlişi ilə birlikdə).
- FINAL_REPORT: **qəbul edilmiş qalıq risk** — offline coin script ilə toplana bilər, amma hədiyyə ilə başqa hesaba köçürülə bilmir.
- Növbəti Opus review yoxlama siyahısı:
  - [ ] `gift_cosmetic` hesab yaşına baxmır;
  - [ ] testdə köhnə, amma online matçı olmayan hesab `gift_sender_too_new` alır;
  - [ ] `rewards.sql` 10/5 məbləğlərini gözləyir;
  - [ ] admin.js-də rəqəm olmayan gün sayı rədd olunur;
  - [ ] 1x1 yaratma və start bağlanıb, köhnə sətirlər qalır.

## 3.2 və Content/Polyphoria (supervisor yoxladı, 22.11.2026)
- `Backend/CloudflareMultiplayerPoC/.gitignore:2` → `.verification/` var. `git ls-files .verification` = 0. **C9 lazım deyil, audit iddiası köhnəlib.** Lokal qovluq ~1010 MB tutur. Silmək istifadəçinin işidir (istəyə bağlı).
- `Content/Polyphoria`: `git ls-files` = 0, yəni git-də track olunmur. Bu qovluğa `Source/` və `Config/` daxilində istinad yoxdur. Polyphoria-dan kənar heç bir `.uasset/.umap` faylında `/Game/Polyphoria` sətri tapılmadı (binary grep). Silmək təhlükəsiz görünür. FINAL_REPORT-da istifadəçi addımı kimi qeyd olunur: əvvəl editor-da Reference Viewer ilə son yoxlama, sonra silmə.
