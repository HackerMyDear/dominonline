# Həftəsonu Çay Kuboku — nəticə (plan, bənd 11)

Tarix: 2026-12-01. Heç nə commit, push, `db push` və ya deploy olunmayıb.

## Nə qurulub (sadə dildə)

- **Hər həftə öz-özünə gedən kubok.** Admin heç nə etmir. Kubok hər **şənbə saat 20:00-da (Bakı vaxtı)** başlayır.
  - Qeydiyyat bütün həftə açıqdır və saat **19:50-də** bağlanır.
  - Kubok mövcud turnir sistemi üzərində qurulub: cədvəllər, 2x2 bracket, hazırlıq pəncərəsi, `tournament_tick`.
- **Giriş pulsuzdur.** Mükafatlar yalnız kosmetika və XP-dir, coin yoxdur:
  - çempion: «Çay Kubokunun Çempionu» titulu, **qızıl armudu stəkan** və 150 XP;
  - finalçı: «Kubok finalçısı» nişanı və 80 XP;
  - hər iştirakçı: «Çay kuboku iştirakçısı» nişanı və 40 XP.
- **Tək gəl, cütünü çayxana tapar.** Oyunçu təkbaşına yazılır. Qeydiyyat bağlananda server cütləri düzəldir:
  - ən güclü oyunçu ən təzə oyunçu ilə bir komandaya düşür;
  - komandalara çay adları verilir: «Samovar», «Armudu Stəkan», «Qənd Parçası»…
  - Dostu ilə gəlmək istəyən mövcud komanda axını ilə (komanda qur, dəvət et, yazdır) yazıla bilər.
- **Oyunçu az olanda:**
  - Bracket özü kiçilir: 2 komanda olsa yalnız final oynanır, 3 komanda olsa biri bye ilə keçir.
  - Tək sayda oyunçu qalsa, ən son yazılan «gözləmə siyahısına» düşür. Onun yeri avtomatik **gələn həftənin kubokuna** köçür, yenidən yazılmağa ehtiyac yoxdur.
  - 4 nəfərdən az olsa, kubok xoş mesajla ləğv olunur. **Hamının yeri gələn həftəyə köçür.**
- **Gəlməyən komanda:** möhlət bitəndə «hazıram» deyən oyunçusu çox olan tərəf keçir.
  - Bərabərlik olsa, bir dəfə «ikinci çağırış» edilir: yeni 15 dəqiqəlik pəncərə açılır.
  - Yenə bərabərlik olsa, A tərəfi keçir. Belə kubok həmişə öz-özünə bitir.
- **Push:** qeydiyyatdan keçmiş oyunçuya mövcud sistem 10 dəqiqə qalmış push göndərir.
  - Yeni əlavə: əvvəlki kuboklarda oynamış, amma bu həftə yazılmamış «daimi» oyunçulara başlamadan 2 saat əvvəl bir push gedir.
  - Bu push üçün mövcud `tournament_start` növü işlədilir, ona görə gecə sakitliyi, gündəlik limit və oyunçunun ayarı qüvvədədir.
- **Ekranda:** turnir ekranının yuxarısında kubok banneri var. Orada başlıq, oyunçunun öz vəziyyəti, geri sayım və bir düymə görünür: «ÇAY KUBOKUNA QOŞUL» və ya «KUBOKA BAX».
  - Kubokun detal səhifəsində «Tək gəl…» mətni və qoşul/çıx düymələri var.

## Fayllar

| Fayl | Nə edir |
|---|---|
| `supabase/migrations/20261202200000_weekly_tea_cup.sql` | Konfiq cədvəli, 4 kosmetik mükafat, həftəlik tick, solo qoşulma/çıxma, xülasə RPC, pg_cron işi |
| `supabase/tests/run-local-weekly-cup.cjs` | Bütün həftənin PGlite testi (9 addım) |
| `Backend/CloudflareMultiplayerPoC/src/tournaments/TournamentHost.ts` | Worker ehtiyat tick-i (`TOURNAMENT_TICK_FALLBACK=on`) əvvəlcə `weekly_cup_tick`, sonra `tournament_tick` çağırır |
| `Backend/CloudflareMultiplayerPoC/test/tournament-host.test.ts` | Sıra testi, «kubok tick-i yıxılsa hosting dayanmır» və «flag olmadan çağırılmır» testləri |
| `Source/Dominonline/DominonlineTournamentWeeklyCup.h/.cpp` (yeni) | Kubok modeli, parse, qaydalar, Bakı vaxtı, geri sayım, mətnlər |
| `Source/Dominonline/DominonlineTournamentWeeklyCupTest.cpp` (yeni) | 2 avtomatlaşdırma testi: `Dominonline.Tournament.WeeklyCup.Unit.*` |
| `Source/Dominonline/DominonlineTournamentSubsystem.h/.cpp` | `GetWeeklyCup`, `JoinWeeklyCup`, `LeaveWeeklyCup`, `ShouldHighlightWeeklyCup`, `GetWeeklyCupHeadline`, `GetWeeklyCupStateLine`, `RefreshWeeklyCup`; `CanJoin` kubok üçün də işləyir |
| `Source/Dominonline/DominonlineTournamentWidget.cpp` | Siyahının üstündə banner; detal səhifəsində qoşul/çıx; banner olanda portretdə səhifədə 1 kart (scroll olmasın) |
| `Source/Dominonline/DominoTextCatalogEconomy.inl` | 31 yeni mətn (İngiliscə açar → Azərbaycanca) |

### Server dizaynı (qısa)

- Kubok `public.tournaments` cədvəlində adi bir sətirdir.
  - `metadata.weekly_cup = true`, açar `weekly_cup_YYYYMMDD`.
  - Format: `team_2v2`, single elimination, `operations_enabled`, check-in yoxdur, max 32 oyunçu.
- Sürücü `dominonline_private.weekly_cup_tick_at(now)` funksiyasıdır. O, `pg_cron` ilə hər dəqiqə `dominonline-weekly-cup-tick` işi kimi işləyir.
  - Ehtiyat yolu Worker-dir: `public.weekly_cup_tick()`.
  - Hər addım öz sub-tranzaksiyasındadır, ona görə bir kubokun xətası o birilərini dayandırmır.
- Klientin endpoint-i dəyişməyib. Yalnız 3 **public wrapper** dəyişdirilib:
  - `register_for_tournament`: kubokdursa, pulsuz solo qoşulma işləyir;
  - `withdraw_from_tournament`: kubokdursa, solo çıxış işləyir və oyunçu püşkə qədər geri qayıda bilər;
  - `get_tournaments`: cavaba `weekly_cup` xülasəsi əlavə olunur.
  - Yeni əlavə: `public.get_weekly_cup()`.
- Konfiq `dominonline_private.weekly_cup_config` cədvəlindədir: gün, saat, ölçü, `enabled`. SQL ilə dəyişdirilir.

## Necə test etmək

```powershell
node supabase/tests/run-local-weekly-cup.cjs Saved/GoogleSignin/pglite-deps
```
Nəticə: 8 PASS sətri, xəta yoxdur. Ssenari belədir:
1. kubok yaradılır;
2. solo qoşulma işləyir;
3. 7 nəfərdən 3 komanda yaranır, 1 nəfər gözləmə siyahısına düşür;
4. kubok başlayır, gəlməyən komanda forfeit olur;
5. bərabərlikdə ikinci çağırış olur, sonra final keçir və mükafatlar verilir;
6. 2 nəfər olanda kubok ləğv olunur və hamı gələn həftəyə köçür;
7. push gedir və təkrarlanmır;
8. hüquqlar yoxlanılır və konfiq söndürülə bilir.

```powershell
node supabase/tests/run-local-economy-audit.cjs Saved/GoogleSignin/pglite-deps
```
Nəticə: 418 keçdi, 0 xəta (bütün miqrasiyalar + `tournament_tick` dəsti).

```powershell
cd Backend/CloudflareMultiplayerPoC; node --import tsx --test test/*.test.ts
```
Nəticə: 269/269 keçdi.

Unreal testləri: `Dominonline.Tournament.WeeklyCup.Unit.ParsingAndRules` və `...BakuTimeAndAzerbaijaniTexts`. Hələ kompilyasiya olunmayıb.

## Əsas sessiyanın etməli olduqları

1. **Unreal build + avtomatlaşdırma testləri.** Mən build etməmişəm. Yeni fayllar `DominonlineTournamentWeeklyCup.*`-dir; build sistemi onları özü tapmalıdır.
2. **Ana ekran banneri.** `DominoMainMenuWidget` mənim fayllarım deyil, ona görə bannerin ana ekrana qoşulması sizdədir:
   - menyu açılanda `UDominonlineTournamentSubsystem::RefreshWeeklyCup()` çağırın;
   - `ShouldHighlightWeeklyCup()` true olanda `GetWeeklyCupHeadline()` və `GetWeeklyCupStateLine()` mətnlərini göstərin;
   - düyməyə `Show()` bağlayın, və ya `CanJoinWeeklyCup()` true olanda `JoinWeeklyCup()` bağlayın;
   - yeniləmə `OnTournamentChanged` hadisəsi ilə gəlir.
3. **Sahibin icazəsi ilə:** `supabase db push` (bir miqrasiya) və Worker deploy.
   - Deploy yalnız ehtiyat tick üçün lazımdır; Supabase-də pg_cron olduğu üçün kubok onsuz da işləyəcək.
4. **Qızıl armudu stəkan modeli.** İndilik `SM_TP_Drink_LemonTea` meshi və `"tint":"gold"` işarəsi istifadə olunur.
   - Əsl qızılı mesh və ya material lazımdır.
   - Klient `tint` sahəsini oxumursa, stəkan adi limonlu çay kimi görünəcək.
5. **Push növü.** Push-a `data.weekly_cup=true` əlavə olunub, hədəf `tournament:<id>`-dir.
   - `FDominoPushDeepLink` bu hədəfi oxuyur (`DominoPushTest`).
   - Telefonda yoxlayın ki, push-a toxunanda turnir ekranı açılır.

## Tapılan köhnə problemlər (mən düzəltmədim)

- **Komanda yoxlaması itib.** `20261123110000_ban_and_guest_access.sql` faylı `dominonline_private.register_for_tournament` funksiyasını köhnə mətnlə əvəz edib.
  - Bunun nəticəsində `operations_enabled` olan 2x2 turnirlərdə yoxlama itib, oyunçu komandasız tək yazıla bilir.
  - Bracket sonra `tournament_invalid_team` xətası verir.
  - Kubokda bu problem yoxdur, çünki solo oyunçuları cütləyirik. Adi admin turnirləri üçün isə düzəliş lazımdır.
- **Köhnə testlər.** `supabase/tests/tournament.sql` və `tournament_operations.sql` 1x1 turnir yaradır, ona görə `tournament_solo_roadmap` xətası ilə dayanırlar (2x2 qaydasından sonra).
  - Bu xəta mənim miqrasiyamdan əvvəl də eyni idi; PGlite-də hər iki halda yoxladım.
- **İlişib qalan matç.** Matç sessiyası açılıb, sonra server tərəfdən yıxılsa (`failed`/`expired`), turnir matçı `in_progress` vəziyyətində qalır.
  - Bunu indi də admin həll edir. Kubok üçün də belədir.

## Əlavə ideyalar (növbəti addımlar)

- **«Çayxana divarı»:** keçmiş çempionların şəkilli lövhəsi, kafedə divarda asılı.
- **Çempion stəkanı masada:** qızıl armudu stəkan bir həftə avtomatik çempionun masasında görünsün.
- **Rəqib-dost cütü:** iki dost «bir yerdə» düyməsi ilə solo yazılsın, cütləşmə onları ayırmasın.
- **Mövsüm sayğacı:** 4 həftədə 3 kubok oynayana «Daimi müştəri» nişanı.
- **Bazar günü «təsəlli masası»:** gözləmə siyahısına düşənlər üçün kiçik dostluq matçı.
- **Rejim fırlanması:** oyunçu sayı artanda hər ayın son həftəsi «Klassik Blok» kuboku.
  - Bunun üçün `metadata.mode` artıq qoyulub, amma Worker hələ yalnız əsas rejimi oynadır.
- **Tamaşaçı rejimi bağlantısı:** item 7 hazır olanda finalı hamı izləyə bilsin, bannerdə «Finala bax» düyməsi olsun.
