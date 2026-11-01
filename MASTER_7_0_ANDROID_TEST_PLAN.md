# MASTER 7.0 — Android hazırlığı və sonrakı cihaz sınağı

Status: **NOT TESTED** — bu mərhələdə Android qurulmayıb, cook/package/sign edilməyib və cihaz sınağı aparılmayıb. Aşağıdakı plan yalnız sonrakı, ayrıca icazəli mərhələyə aiddir.

## Hazırkı lokal əsas

- Mövcud touch seçim/drag/release və iki barmaq kamera idarəetməsi saxlanılıb. P0 preview koduna toxunulmayıb. Siçan testi fiziki touch sübutu sayılmır.
- Landşaft oyun, portret menyu və 720×1280 təqdimat mövcud mobil təqdimat kodu ilə yoxlanmalıdır; Editor ölçü testi cihaz safe-area sınağı deyil.
- Reconnect fərdi Ed25519 açarını və otağın şifrələmə materialını yalnız proses yaddaşında saxlayır. Tətbiqin fon rejimindən həmin proseslə qayıtması nəzərdə tutulur. Android prosesinin öldürülməsindən sonra əvvəlki oturacaq bərpası **BLOCKED**; ayrıca etibarlı yenidən autentifikasiya/admission lazımdır.
- 90 saniyəlik server rezervasiyası, 10 saniyəlik challenge, 15 saniyəlik cəhd və ən çox 6 bərpa cəhdi var. Taymerlər gameplay qaydalarını dəyişmir. Fon rejimində engine/ticker davranışı cihazda yoxlanmalıdır.
- INTERNET icazəsinin faktiki manifestdə olması, target SDK, mobil OpenSSL/Ed25519, UDP şifrələmə, TLS və WebSocket dəstəyi sonrakı qurulmuş məhsulda yoxlanmalıdır. Mənbə/plugin mövcudluğu manifest və ya cihaz PASS-i deyil.
- NullRHI Windows prosesinin yaddaşı və vaxtları mobil GPU/termal performans ölçüsü deyil. Mobil materiallar, şüşə, işıqlandırma və miqyaslama real renderer-də yoxlanmalıdır.

## İcazəli paketləmədən sonra konkret sınaq

1. Ən azı iki Android cihazı seçin: 720×1280 aşağı yaddaşlı model və cutout/gesture navigation olan daha yeni model. OS/API, GPU, RAM, build ID və ekran ölçüsünü nəticəyə əlavə edin. Digər iki iştirakçı Windows və ya əlavə cihazlar ola bilər.
2. Təmiz test hesabları və yalnız izolə backend istifadə edin. Production balansları və deploy bu sınağın ilkin şərti deyil. APK/AAB qurulması üçün ayrıca icazə alınmalıdır.
3. Menyuda giriş, otaq yaratma/join, hər dörd yerin seçilməsi və komanda 0/2–1/3 uyğunluğunu ekran videosu və server logu ilə qeydə alın. Toxunma hədəfləri ən azı mövcud 44 məntiqi piksel dizayn həddində qalmalıdır.
4. 0|0, 1|2, 2|5, 6|6 və 0|6 daşını hər iki lövhə ucunda tutub sürüşdürün. Pip üzü, istiqamət, barmaq altında görünmə, preview ölçüsü və release mövqeyini yoxlayın. Qanunsuz son və masadan kənar release daş yerləşdirməməlidir.
5. 720×1280 portret və 1280×720 landşaftda menyu/HUD/nəticə/QA/banner oxunaqlılığını yoxlayın. Cutout, status bar, navigation bar, fırlanma, klaviatura və geri düyməsi input-u ilişdirməməlidir.
6. İlk gedişdən əvvəl, öz növbəsində, başqa oyunçunun növbəsində, daş yerləşdirmədən dərhal sonra, əl nəticəsində və matç nəticəsində Wi-Fi-ni 5/15/45 saniyə kəsin. Host dəyişmədən əvvəlki hesab/yer, yeni connection ID/epoch və eyni matç ID ilə bərpanı təsdiqləyin.
7. Fasilə zamanı hostda real bağlantının getdiyini, deadline siyasətinin işlədiyini və əlavə bot/ikinci idarəçi yaranmadığını yoxlayın. Bərpa edən cihazda digər oyunçuların dəqiq əl daşları görünməməlidir. Reviziya və owner-snapshot digest-i uyğun gəlməmiş əmrlər göndərilməməlidir.
8. Fasiləni 90 saniyədən çox saxlayın. Sınırlı cəhddən sonra aydın Azərbaycan dilində uğursuzluq və işlək əsas menyu olmalıdır; sonsuz spinner və phantom seat olmamalıdır.
9. Proqramı 5/30/100 saniyə fona keçirin, ekranı kilidləyin və qayıdın. Sistem saatının dəyişməsi rezervasiyanı uzatmamalıdır. Proses öldürülməsini ayrıca qeyd edin: hazırkı versiyada köhnə yerə səssiz giriş gözlənilmir.
10. Host tətbiqini bağlayın. Client-lərdə timeout, məxfi məlumatın təmizlənməsi və menyuya qayıdış qeydə alın. Host migration mövcud deyil.
11. Eyni key/match/epoch ilə köhnə əmrlər, təkrar move ID/sequence, yanlış imza və iki paralel sahiblik cəhdi izolə QA ilə yoxlanmalıdır. Səhv hesabın mövcud profilinə mükafat yazılmamalıdır.
12. Ən azı 20 dəqiqə tam matç oynayın. Frame-time, pik/proses yaddaşı, temperatur, batareya və draw-call göstəricilərini ölçün. Özəl piksel/pip oxunaqlılığı saxlanaraq aşağı/orta mobil scalability-ni qiymətləndirin.
13. Matç tamamlandıqda dörd nəticənin eyniliyini yoxlayın. Lokal listen-host nəticəsindən real XP/Coin yazılması gözlənilmir. İzolə reward-ledger testi hesab balansına inteqrasiya sübutu deyil.
14. Dörd client menyuya qayıtsın. Otaq metadata-sı, controller/widget-lər, pending action, ticker/delegate və socket təmizliyini yoxlayın. Eyni tətbiqdən yeni otağa giriş edin.

Hər ssenari üçün yalnız PASS / FAIL / BLOCKED / NOT TESTED / UNRESOLVED istifadə edin; build ID, UTC vaxtı, cihaz modeli, client/server logları, video/screenshot və əvvəl/sonra reviziyaları saxlayın. Əsl cihaz sübutu olmadan PASS yazılmamalıdır.
