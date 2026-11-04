# Yeni funksiyalar — 2026-11-04

İş bölgüsü:
- **Codex:** tez reaksiyalar və sosial hissə. Tapşırıq faylı `CODEX_SOCIAL_PROMPT.md`-dir.
- **Claude:** qalan hər şey. Bu fayl Claude-un hissəsinin hesabatıdır.

Heç nə commit edilməyib.

## Codex üçün hazırlanan hook-lar

Bu hook-lar Codex-in Claude fayllarına toxunmaması üçün əvvəlcədən qoyulub.

| Hook | Yer |
|---|---|
| Boş `UDominonlineSocialSubsystem::ShowFriends()` | `DominonlineSocialSubsystem.*`. Menyuda Dostlar → **Dostlarım** düyməsi onu çağırır (`DominoCafeMenu.cpp`). |
| Boş reaksiya qatı `UDominoQuickReactionWidget` | `DominoQuickReactionWidget.*`. Çayxana HUD-u onu canvas boyu yerləşdirir. Seat panelləri `GetSeatPanelForSocial` ilə oxunur. |
| `DominoTextCatalogSocial.inl` | `DominoText.cpp` onu include edir. |
| Boş `HandleLobbyFillBotsClicked` və `LobbyFillBotsButton` | `DominoSeatLobbyWidget.cpp`, header-də. |
| Sosial RPC növləri və `SendSocialRequest` | `DominonlineAccountServices.*`, `DominonlineAccountSubsystem.*`. |

## Claude-un etdikləri

### 1. Matç uzunluğu və blits
- Kompüter səviyyələri panelində iki düymə var:
  - **Matç: 1 set / 3 set**;
  - **Blits: bağlı / açıq, 8 san**.
- Seçimlər `GGameUserSettingsIni`-də saxlanır (`DominoMatchOptions.*`).
- Blitsdə gediş 8 saniyə, keçid 3 saniyədir (`FDominoTurnTimerRules::ApplyBlitz`).
- Server seçimi matç başlamazdan əvvəl alır (`ServerRequestStartVsComputer(..., bBlitz)`). Blits yalnız qəsdən bot olan oturacaq varsa işləyir (`ADominoGameMode::IsBlitzActive`), ona görə onlayn matçlara keçmir.

### 2. İlk oyun ipucları
- İlk kompüter matçında əlin üstündə üç addım göstərilir:
  1. işıqlı daşa toxun;
  2. masada işıqlanan yerə toxun;
  3. "Afərin! …".
- İpucuya toxunanda ipucular birdəfəlik bağlanır.
- Kod: `DominoOnboarding.*`, HUD-da `UpdateCoach`.

### 3. Statistika və nailiyyətlər
- Hər bitən əl və matç cihazda yazılır (`DominoPlayerStats.*`). Yazılır:
  - matçlar, qələbələr, seriyalar;
  - əllər, son daşla bitirilən əllər, balıq, quru set, ən böyük əl;
  - onlayn matçlar, səviyyələr üzrə qələbələr, blits qələbələri.
- Sənin qoşulmadan əvvəl bitmiş əl sayılmır.
- 12 nailiyyət var (`DominoAchievements.*`). Qazanılanda oyunda "Nailiyyət qazanıldı: …" yazısı çıxır.
- Əsas menyuda yeni **Nailiyyətlər** kartı açılır. Orada statistika, onlayn reytinq və nailiyyətlərin siyahısı (irəliləyiş ilə) var. Hesabı olan oyunçu qazandığı nailiyyətin coin-ini **+N** düyməsi ilə alır.

### 4. Gündəlik bonus, tapşırıqlar və tapmaca
- Yeni **Gündəlik** kartı əlavə olundu.
- **Bonus:** 7 günlük pilləkəndir, coin-lər 20 → 150. Bir gün buraxılsa, 1-ci günə qayıdır. Gün Bakı vaxtı ilə dəyişir. Bonusu yalnız server hesablayır.
- **Tapşırıqlar:** hər gün hamıya eyni 3 tapşırıq düşür, hər biri 25–40 coin verir. İrəliləyiş tapşırıqların həmin gün ilk göründüyü andan sayılır.
- **Günün tapmacası:** masada bir dubl var, əldəki 7 daşın hamısını iki uca qoymaq lazımdır. Diqqətsiz ardıcıllıq çıxılmaza aparır. Tapmaca hər tarix üçün hamıya eynidir və internetsiz, qonaq üçün də işləyir. Ardıcıl həll günləri seriya kimi sayılır.
- Kod:
  - `supabase/migrations/20261104160000_daily_rewards_achievements.sql`;
  - `DominonlineDailySubsystem.*`, `DominoDailyTasks.*`, `DominoDailyPuzzle.*`;
  - `DominoClubMenu.cpp` (panellər).

### 5. Reytinqli liqa
- **Worker:** `src/results/ResultForwarder.ts` bitən matçı Supabase-ə bir dəfə göndərir. Bunun üçün `MatchDurableObject.ts`-də iki sətir var: `finish` və `alarm`. Göndərmə yalnız `RESULT_FORWARDING=on` və service key olanda işləyir, əks halda heç nə dəyişmir.
- **Supabase** (`20261104170000_online_results_rating.sql`):
  - `record_online_match_result` yalnız service role üçündür;
  - matçı bir dəfə yazır;
  - hər oyunçu üçün mükafat hadisəsi qeyd edir;
  - komanda Elo-sunu yeniləyir: başlanğıc 1000, K=48 (ilk 10 matç), sonra 32.
- Liqalar: Bürünc, Gümüş (1100), Qızıl (1300), Platin (1500), Usta (1700).
- RPC-lər: `get_my_rating`, `get_rating_leaderboard`. Admin hesabları cədvəldə göstərilmir.
- **Oyun:** reytinq Nailiyyətlər panelində görünür.
- **Sayt:** `Web/leaderboard` səhifəsində iki tab var: "Liqa reytinqi" və "Səviyyə (XP)".
- Botlu matçlar reytinqə düşmür, çünki Worker yalnız 4 insan olan matçı yekunlaşdırır.

### 6. Son daşın vurulması
- Əli boşaldan son daş üç dəfə hündürdən (11 sm) daha çox fırlanaraq düşür.
- Toxunanda ağır səs çıxır: yerləşdirmə səsi daha yüksək və daha alçaq tonda çalınır.
- Telefon 0.16 saniyə titrəyir və zəncirdəki digər daşlar bir an sıçrayır.
- Kod: `Domino3DPrototype.*`, `DominoPresentationAudio.*`.

### 7. Çayxana yolu (kampaniya)
- Hər səviyyənin öz məkanı və rəqib cütü var:
  - Məhəllə çayxanası (Rəşid və Kamal);
  - Bulvar çayxanası;
  - İçərişəhər həyəti;
  - Şəki karvansarası;
  - Lənkəran çay bağı;
  - Qəbələ dağ evi;
  - Ustadlar masası (Sadiq usta və Həmid usta).
- Səviyyə kartında məkan, səviyyə adı, rəqiblər və oyun tərzi göstərilir.
- Matç başlayanda "Şəki karvansarası: bu gün rəqiblərin …" yazısı çıxır. HUD-da səviyyə nömrəsinin yerinə məkan görünür.

### 8. Mövsümi tədbirlər və masa örtüyü
- Tədbirlər:
  - Novruz: 14–24 mart;
  - Göyçay nar bayramı: 26 oktyabr – 10 noyabr, bu gün aktivdir;
  - Yeni il: 25 dekabr – 7 yanvar.
- Tədbir zamanı menyunun başlığında təbrik görünür.
- Ayarlarda **Masa örtüyü** düyməsi var. Seçimlər: klassik yaşıl, albalı rəngi, gecə mavisi, qoz qəhvəyi və tədbir zamanı bayram örtüyü.
- Örtük felt materialının `Color` parametri ilə rənglənir. Klassik seçimdə təsdiqlənmiş material dəyişmir.

### 9. Əli təkrar izləmək
- Əl sonu panelində **TƏKRAR İZLƏ** düyməsi var. Panel kənara çəkilir, son əlin zənciri masada hər 0.4 saniyədən bir daş olmaqla yenidən qurulur, sonda son daş vurulur.

## Yoxlama

Bütün loglar `Saved/Features2026` və `Saved/Automation` qovluqlarındadır.

- **Build:** `DominonlineEditor Win64 Development` keçdi (son build: `build-6.log`).
- **Yeni və əlaqəli Unreal testləri:** 18/18 PASS (`Saved/Automation/Features2026c`). Yeni testlər: MatchOptions, Onboarding, Stats.Record, Stats.Achievements, Daily.Protocol, Daily.Tasks, Daily.Puzzle, Seasonal.EventsAndCloths, HandReplay. Mövcud testlər: OfflineBot, DominoTurnTimer, PremiumMenu2 ×3, MainMenu, TableProps.
- **Regression suite:** son build ilə 57/57 PASS.
- **Qalan unit/oyun testləri:** 93/93 PASS (`Saved/Automation/RemainingUnit`). Bunlar qaydalar, oyun axını, HUD, replikasiya, transport, turnir, server və tam matç simulyasiyasıdır.
- **Tam dövrə (`StartsWith:Dominonline`, nullrhi):**
  - GPU tələb edən `Palette.Visual.Surfaces` testində çökdü;
  - ona qədər sınanlar yalnız mühit tələb edən testlərdir: `*.Live.*` (real Supabase), `*.Visual.*` / `Rendered` / `ES31` (GPU), `Manual`, `Worker.Contract`.
- **Render testləri (d3d11):**
  - `HandEnd.Visual.Panel`, `Master10_3.Runtime`, `Palette.Visual.Runtime` və `Palette.Visual.Surfaces` keçdi;
  - `FriendRooms.Visual.Menu` sındı: "Qoşul" düyməsi scroll pəncərəsində kəsilir;
  - bu test sonuncu dəfə 2026-10-13-də keçib, ondan sonra menyular dəfələrlə dəyişib;
  - mən otaq panelinə toxunmamışam, amma baseline ilə müqayisə etmədim. Ona görə səbəb **təsdiqlənməyib**.
- **SQL (PGlite):**
  - `run-local-daily-rewards.cjs` 8/8 PASS;
  - `run-local-online-rating.cjs` 6/6 PASS.
- **Worker:**
  - `tsc --noEmit` təmizdir;
  - `result-forwarder.test.ts` 3/3 və `engine.test.ts` 16/16 PASS.
- **Sayt:** brauzerdə yoxlandı. XP tabı real məlumatla işləyir. Reytinq tabı migration tətbiq olunana qədər "hələ aktiv deyil" göstərir.

## Sahibin etməli olduğu addımlar

1. İki migration-u Supabase-ə tətbiq et:
   - `20261104160000_daily_rewards_achievements.sql`;
   - `20261104170000_online_results_rating.sql`.
2. Worker-də reytinqi işə salmaq üçün:
   - secret `SUPABASE_SERVICE_ROLE_KEY`;
   - var `RESULT_FORWARDING=on`.
3. Onlayn matç mükafatlarının alınması üçün `coin_reward_rules`-da `online_match_complete` qaydasını aç (`enabled`, `normal_amount > 0`). Hazırda o söndürülüb və bu, iqtisadiyyat qərarıdır. Qayda açılmasa, reytinq yenə işləyir, amma onlayn mükafat iddia edilə bilməz.

## V1 riskləri
- **Tapşırıqlar və nailiyyətlər:** irəliləyişi klient bildirir. Dəyişdirilmiş klient coin-i tez ala bilər, amma vicdanlı oyunçunun alacağından artıq ala bilməz. Hər iddia açarla serverdə saxlanır.
- **Masa örtüyü:** yalnız yerli seçimdir. Onlayn matçda hər oyunçu öz seçdiyi örtüyü görür. Otaq sahibinin seçiminin sinxronu Codex-in şəbəkə tərəfinə aid ayrıca işdir.

## HƏLƏ YOXLANMAYIB
- Telefonda heç biri yoxlanmayıb: ipucuların yeri, panellər, örtük rəngi, son daş titrəməsi.
- GAME002B və ES31 render testləri işə salınmayıb. Ən çox bunlar yoxlanmalıdır:
  - portrait HUD-da məkan adı səviyyə nömrəsindən uzundur;
  - ipucu panelinin yeri;
  - Gündəlik və Nailiyyətlər panelləri.
- `FriendRooms.Visual.Menu` xətası (yuxarıda).
- Real Supabase-də RPC-lər və real Worker-dən göndərmə yoxlanmayıb, çünki migration-lar tətbiq olunmayıb.
- Daş dəstləri edilmədi. Daşlar teksturalı "pack" materialındadır və rəng variantları üçün art işi lazımdır.
