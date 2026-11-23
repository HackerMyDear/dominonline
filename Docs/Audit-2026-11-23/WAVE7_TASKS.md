# Wave 7: yeni oyun növləri + menyu düzəlişləri (23.11.2026)

İstifadəçi: "niyə əlavə oyun növləri hələ yoxdur", "hər şey sadə, dağınıq, sönük". Planlanan növlər (`Docs/22.11.2026 NEON Auidit.MD`, Hissə 2, Faza 3): **1v1 Bazar**, **Klassik Blok**, **All Fives (Beşlər)**.

## Qaydalar
- **ETMƏ:** commit, push, deploy, APK. UE build-i Opus edir.
- Mövcud 4 nəfərlik Azərbaycan domino rejimini və onun testlərini **pozma**.
- Oyunçu mətnləri Azərbaycanca olsun.
- Nəticə `RESULT_CODEX_W7.md`-ə yazılır.

## C-M0. Menyu mətnlərinin daşması (təcili)
Telefonda (portret və landşaft) ana menyuda iki mətn düymədən çıxır:
- "OYNA" düyməsinin alt yazısı "Kompüter, onlayn və yerli şəbəkə";
- "Sürətli oyun" düyməsinin alt yazısı "Tez 2x2 onlayn matç".

Bütün əsas sıra düymələrində (OYNA, Sürətli oyun, Dostla botlara qarşı, Təlim) mətn düymənin içində qalmalıdır: wrap, ölçünü kiçiltmə və ya qısa mətn.
Test: `Dominonline.Menu.Wave6.ModeAvailability`-ə daşma yoxlaması əlavə et. Hər mətnin desired size-ı valideyninin ölçüsündən böyük olmasın: 720x1280 və 1280x720.

## C-M1. Yeni oyun növləri (kompüterə qarşı, offline)
Üç rejim olacaq. Hər biri 1 oyunçu + 1 kompüter rəqib, 2 nəfərlik. Mövcud 3D masa və daş görünüşü istifadə olunsun.

1. **1v1 Bazar (Draw)**
   - Dəst: 28 daş.
   - Paylama: hər oyunçuya 7 daş, qalanı bazardır.
   - Başlanğıc: ən böyük cütü olan başlayır. Cüt yoxdursa, ən böyük daşı olan başlayır.
   - Gediş: uyğun daş yoxdursa, uyğun daş tapılana qədər bazardan çəkilir. Bazar bitibsə, pas.
   - Əl qələbəsi: əlini bitirən rəqibin əlindəki xalları alır.
   - Bağlı əl ("balıq"): xalı az olan qazanır və rəqibin xalını alır. Bərabərdirsə, xal yoxdur.
   - Matç: 101 xala qədər.
2. **Klassik Blok**
   - Bazar kimidir, amma çəkmə yoxdur: 14 daş kənarda qalır.
   - Uyğun daş yoxdursa, pas.
   - Matç: 101 xala qədər.
3. **Beşlər (All Fives)**
   - Bazar kimidir (çəkmə var).
   - Hər gedişdən sonra açıq uclarının cəmi 5-in misli olarsa, oyunçu həmin cəmi xal kimi alır.
   - Uclarda cüt varsa, cütün hər iki yarısı sayılır. İlk cüt dörd tərəfə açılmır: sadə 2 uc.
   - Əl qələbəsi: rəqibin xalı ən yaxın 5-ə yuvarlaqlaşdırılıb verilir.
   - Matç: 150 xala qədər.

**Tələblər:**
- *Qaydalar mühərriki:* UI-dan ayrı, deterministik və test edilə bilən olsun (məsələn `DominoVariantRules.*`).
- *Unit testlər:* hər rejim üçün paylama, çəkmə, pas, xal, bağlı əl və matç sonu.
- *Kompüter rəqib:* sadə evristika (ən çox xal verən və ya ən ağır daş). Gecikmə 0.6–1.2 s.
- *UI:*
  - ana menyuda "Yeni oyun növləri" bölməsi və ya OYNA panelində "Oyun növü" seçimi;
  - hər rejim üçün kart: ad, 2 sətirlik qayda xülasəsi, "Qaydalar" (tam mətn) və "Başla";
  - HUD-da bazarda qalan daş sayı və Beşlər-də "+10" kimi xal göstəricisi.
- *Coin:* bu rejimlər hələlik coin, XP və reytinq **vermir* (sınaq). Ekranda kiçik "Sınaq rejimi" nişanı göstər.
- *Analytics:* `variant_start`, `variant_end` (`mode` parametri ilə).
- *İmkan olmadıqda:* mövcud `ADominoGameMode` 4 nəfərə bağlıdırsa və 2 nəfərlik dəstəyi riskli olarsa, ayrıca `ADominoVariantGameMode` və ya standalone controller yaz. Mövcud kodu dağıtma. Seçimini RESULT-da izah et.
