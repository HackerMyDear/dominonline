# Dominonline auditinin üç fazası

Əsas sənəd [audit planıdır](2026-11-16-audit-roadmap.md). Bu sənəd həmin planın Antigravity və Codex arasında iş bölgüsüdür.

## Faza 1 — Onlayn sabitlik və beta uyğunluğu

**Codex**

- Worker-də Supabase başlıqlarını düzəlt, AdMob SSV, çay hədiyyəsi və nəticə ötürülməsini mövcud testlər və yeni reqressiya ssenariləri ilə yoxla.
- `RESULT_FORWARDING` üçün test mühitində matç, Elo/XP, təkrar çatdırılma və geri qaytarma yoxlamalarını apar. Production vəziyyətini və buraxılış üçün qalan addımları ayrıca qeyd et.
- Versiyalı otaq siyahısının Worker, Unreal parser və mobil görünüş dəyişikliklərini bir paketdə götür. Hazırkı beta üçün iki otaqlı cavab, yeni klient üçün 20-yə qədər otaq və Worker rollback ilə uyğunluq sınaqdan keçirilsin.

**Antigravity — ilk icra paketi**

- D diskindəki cari layihədə `Content/Polyphoria` və `Saved`, C diskindəki köhnə Dominonline layihəsində `Saved` üçün oxuma rejimində inventar hazırla. Qovluq ölçülərini, aktiv beta paketlərini, save-ləri, test sübutlarını və mümkün arxiv namizədlərini göstər.
- Polyphoria üçün mətn istinadlarına və mümkün olduqda Unreal Asset Registry və ya Reference Viewer nəticələrinə bax. Hansı sərt və yumşaq istinadların yoxlandığını yaz. Asset səviyyəsində yoxlama mümkün deyilsə, boşluğu qeyd et.
- `Dominonline.uproject` daxilində auditdə göstərilən editor plugin-lərinin asılılıqlarını yoxla. Plugin adı, istifadə sübutu, asılılıq və deaktivetmə üçün lazım olan sınağı qeyd et.
- `c1.ps1` və `c2.ps1` lokal fayllarını PowerShell parseri ilə icrasız yoxla. Kökdəki tarixi sprint sənədlərindən kiçik bir arxiv partiyası təklif et və köçürüləndə düzəlməli linkləri göstər.

**Keçid meyarı** — Worker reqressiyaları və köhnə/yeni klient otaq müqaviləsi yoxlanılıb. Antigravity hesabatında arxiv namizədləri, saxlanmalı fayllar və açıq texniki suallar görünür.

## Faza 2 — Mobil rahatlıq, təmizlik və təqdimat

**Antigravity**

- Faza 1 inventarı əsasında Polyphoria-nı geri qaytarıla bilən şəkildə layihə xaricinə çıxar və Android cook-u yoxla. `Saved` üçün seçilmiş arxivləri, kök sənədlərinin köçürülməsini, PowerShell skriptlərinin düzəlişini və editor plugin dəyişikliklərini ayrı paketlərdə götür.
- `DominoGameMode.cpp` üzrə yalnız qəsdən yaradılmış botların tempini dəyiş. Məcburi başlanğıc, pas, Blits və əlaqəsi kəsilmiş insan oyunçuların timeout davranışını yoxla.
- `DominoCafeMenu.cpp` üzrə `OYNA` və dost axınını sadələşdir. Kompüter, yerli şəbəkə, onlayn və dəvət girişlərini mobil ekranda sına.
- Mövcud mocap və səs planına əsasən istifadəçinin çəkilişləri və səs yazıları hazır olanda animasiya, əl IK-sı və daş/stəkan səslərini işlət. Musiqi və üz detallarını ayrıca yoxla.

**Codex**

- Elo/XP işləyəndən sonra `online_match_complete` coin qaydasını, uyğunluq və təkrar ödəniş qorumasını test et. Coin məbləği razılaşdırılanda aktivləşdirmə addımlarını hazırla.
- Mövsümi tədbirin tarixini və mükafatını dəqiqləşdir. Təsdiqlənmiş sosial linkləri sayta əlavə et.
- Birləşdirilmiş Android beta dəyişikliyini otaq siyahısı, hesab, reklam və əsas oyun axınları ilə yoxla.

**Keçid meyarı** — Android build və cook yoxlaması keçib. Əsas mobil axınlar işləyir. Təmizlik addımları, arxiv yerləri və fiziki cihazda sınaq nəticələri qeyd olunub. Çəkiliş və səs yazısı gözləyən işlər öz asılılığı ilə izlənir.

## Faza 3 — Yeni funksiyalar

1. **Tez Oyna — Codex.** Elo əsaslı dörd nəfərlik növbə, ləğv, reconnect və növbə davranışı.
2. **Daş dəstləri və masa örtüyü — Antigravity və Codex.** Antigravity assetləri, materialları və klient görünüşünü hazırlayır. Codex protokol və otaq sahibinin örtüyünün sinxronunu götürür. Klient və backend fayl sərhədləri işə başlamazdan əvvəl müəyyənləşdirilir.
3. **1v1 Bazar — Codex.** Oyun qaydaları, oflayn axın, onlayn protokol və turnir inteqrasiyası bir sahibdə qalır.
4. **Mağaza və Google Play Billing — Antigravity və Codex.** Antigravity mağaza vitrini və inventar UI-sini hazırlayır. Codex Billing və serverdə alış təsdiqini götürür.
5. **Tamaşaçı — Codex.** `SPECTATOR_DESIGN.md` üzrə 30 saniyə gecikmə, giriş icazəsi və gizli daşların qorunması.
6. **Push bildirişləri — Codex.** FCM, dost dəvəti və gündəlik bonus seriyası. Android bildiriş icazəsi və təkrar hadisələr yoxlanır.

Hər yeni funksiya ayrıca dəyişiklik və ayrıca sınaqla işlənir. Faza 3-ün bəndləri avtomatik olaraq Faza 1 promptuna daxil edilmir.

## İş və təhvil qaydası

- Hər paketə başlamazdan əvvəl cari Git statusunu və mövcud istifadəçi dəyişikliklərini yoxla. Eyni fayla toxunacaq işlərin sırasını əvvəlcədən müəyyən et.
- Antigravity ilk paketini `Docs/superpowers/plans/2026-11-16-antigravity-phase-1-result.md` faylında təhvil verir. Hesabatda yoxlanan yollar, tapıntılar, istifadə olunan komandalar və nəticələri, yoxlanmamış məqamlar və Faza 2 üçün konkret növbəti addımlar göstərilir.
- Codex öz paketlərini ayrıca Codex söhbətlərində aparır. Hər söhbət dəyişiklikləri, yoxlama nəticələrini, branch və commit varsa onların istinadını, qalan bloklayıcıları bildirir. Bu əsas söhbətdə nəticələr və paketlər arasındakı asılılıqlar cəmlənir.
