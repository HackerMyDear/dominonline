# GAME-003 — İlkin 13 xal qaydası və DominoQA

## Nəticə

UE 5.8.3 layihəsinin əsas Domino 101 `ADominoGameMode` server axınına ilkin 13 xal mərhələsi əlavə edildi. Rəsmi hesabı mövcud `FDominoSetScoreState` idarə edir; xəyali xal balansı ayrıca, yaddaşda saxlanılan `FDominoInitial13PointRule` vəziyyətidir. Bütün əl nəticələri, insan və bot gedişləri mövcud `CompleteSuccessfulAction` keçidindən keçir.

## Qaydanın davranışı

- Yeni matç 0:0 başlayanda mərhələ aktiv olur. İlk rəsmi hesabdan sonra həmin matçın qalan hissəsində mərhələ təkrar aktivləşmir.
- Eyni komandanın 1–12 xallıq tamamlanmış əlləri rəsmi hesaba deyil, xəyali balansa yazılır. Təkcə yığılmış balans 13-ə çatanda hesab rəsmiləşmir.
- Tək əlin yekun mükafatı, mövcud tie-carry daxil, ən azı 13 olduqda, həmin mükafat mövcud xəyali balansa əlavə edilir və rəsmi xal kimi yazılır.
- Eyni komandanın üçüncü ardıcıl müsbət, 13-dən aşağı əli xəyali balansı və sayğacı silir. Xalsız kilidli bərabərlik isə balansı və sayğacı dəyişmir; bu iki hal istifadəçi tərəfindən dəqiqləşdirilib.
- Rəqib xal qazananda əvvəlki komandanın xəyali balansı silinir və rəqib üçün yeni ardıcıllıq başlayır.
- Mərhələ aktivkən hər yeni qanuni paylamada real `[1|1]` daşıyan oyunçu açır. Mərhələ bitəndən sonra mövcud əvvəlki qalib və set Qoşa dövrü davam edir.
- Xəyali xal rəsmi set hesabına, 101 qalibiyyətinə, profilə, XP-yə, Coin-ə, SaveGame-ə və mükafat əməliyyatlarına ötürülmür.

## İnteqrasiya olunan fayllar

- Qayda və ssenarilər: `Source/Dominonline/DominoInitial13PointRule.h/.cpp`, `Source/Dominonline/DominoInitial13Scenarios.h/.cpp`.
- Server/GameState replikasiyası: `Source/Dominonline/DominoGameMode.h/.cpp`, `Source/Dominonline/DominoGameState.h/.cpp`, `Source/Dominonline/DominoHandEndSummary.h`.
- Nəticə/HUD təqdimatı: `Source/Dominonline/DominoHandEndWidget.cpp`, `Source/Dominonline/DominoCafeHUD.cpp`.
- QA mərkəzi və giriş qapıları: `Source/Dominonline/DominonlineQAControlCenter.h/.cpp`, `Source/Dominonline/DominonlineQASafety.h`.
- Testlər: `Source/Dominonline/DominoInitial13PointTest.cpp`, `Source/Dominonline/DominoGameFlowTest.cpp`, `Source/Dominonline/DominonlineQAControlCenterTest.cpp`.

`ADominoGameState.Initial13` yalnız server tərəfindən yazılan, clientlərə replikasiya olunan diaqnostik proyeksiyadır. Offline botlar da eyni `ADominoGameMode` keçidindən istifadə edir. Opsional Cloudflare WebSocket adapteri ayrı server-mənşəli uzaq snapshot göstərir və yerli `ADominoGameMode` qaydalarını işlətmir; həmin daşıma rejimində QA canlı göstəricini `əlçatmaz` kimi göstərir. Heç bir Cloudflare xidmətinə qoşulma və ya multiplayer E2E sınağı aparılmayıb.

## DominoQA modulu

Yeni **13 XAL / XƏYALİ XALLAR** bölməsində canlı UDP/Replication göstəriciləri yalnız oxunur. Yeddi ssenari mövcud saf xal-keçid qaydasını çağırır və gözlənilən/faktiki rəsmi hesabı, xəyali komandanı/xalı, sayğacı, mərhələni, səbəbi və PASS/FAIL nəticəsini göstərir. Yekun ssenari 64 qanuni paylamada `[1|1]`-in faktiki sahibinin açıcı seçildiyini, bütün dörd yerin yoxlandığını, əvvəlki qalibin bərpasını və növbəti setdə `[2|2]` dövrünü yoxlayır. Ssenarilər canlı matça toxunmur; Standalone PIE və hesab sessiyasının olmadığı halda işləyir.

Ssenarilər:

1. `12 + 10 + 13 → 35 XAL`
2. `12 + 10 + 9 → SIFIR`
3. `12 + 10 → RƏQİB 8`
4. `RƏQİB 8 + 13 → 21 XAL`
5. `8 + 7 + 6 → SIFIR`
6. `13 XAL → DƏRHAL AÇILIŞ`
7. `1–1 QOŞA BAŞLANĞICI`

Düymə **BÜTÜN SSENARİLƏRİ YOXLA** yeddi ssenarinin hamısını işlədir. **SİMULYASİYANI SIFIRLA** yalnız QA modelini sıfırlayır. Avtomat test əməliyyatı Unreal tamamlayana qədər `QUEUED` kimi qeyd olunur. Təmizlənmiş JSON/Markdown hesabatları ssenari ID-sini, UTC vaxtını, statusu, gözlənilən/faktiki vəziyyəti, səbəbi və diaqnostikanı saxlayır; token, hesab ID-si və giriş məlumatları çıxarılmır.

## Yoxlama

- Windows `DominonlineEditor Win64 Development` build: **PASS**.
- Unreal Automation: **51 completed, 0 failed, 0 automation-controller errors**. The completed filter included all six `Dominonline.Initial13Point.*` tests, GameFlow, hand/start rules, bot decisions, the 10-match simulation batch, QA safety gates, account/reward no-write tests, UI, transport and other selected regressions.
- Profile-safety test used an isolated mock account/store and fake HTTP transport. Profile, XP progression, SaveGame write count and HTTP request count remained unchanged during repeated scenarios.
- Editor interactive PIE and rendered screenshot verification were **not performed**. No independent multiplayer clients were launched, so multiplayer E2E is not claimed.
- Android packaging, Cloudflare deployment, live pilot, production account/economy changes, Git staging and commits were not performed.

Automation log: `Saved/Logs/GAME003_Automation_Final.log`.

## Unreal Editor-də əl ilə açmaq

1. `Play` menyusundan **New Editor Window (PIE)** seçin.
2. **Net Mode**-u **Play Standalone**, **Number of Players**-ı **1** edin.
3. Oyun pəncərəsində konsolu açıb `DominoQA` yazın.
4. QA panelində **13 XAL / XƏYALİ XALLAR** bölməsini seçin.
5. Ayrı-ayrı ssenariləri yoxlayın və ya **BÜTÜN SSENARİLƏRİ YOXLA** düyməsini basın. Nəticədə PASS/FAIL və gözlənilən/faktiki vəziyyəti yoxlayın.
6. **SİMULYASİYANI SIFIRLA** yalnız QA sınaq modelini sıfırlayır. Canlı hesab varsa, simulyasiya və automation düymələri bloklanır.

UI-ni bağlamaq üçün `DominoQA`-nı yenidən çağırın və ya `Esc` basın.
