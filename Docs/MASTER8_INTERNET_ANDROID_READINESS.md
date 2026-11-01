# MASTER 8.0 — deployment və Android cihaz sınağına hazırlıq

Bu siyahı icra icazəsi deyil. Production NO-GO; internetdən giriş BLOCKED. Bu mərhələdə deploy, pilot açılması, public listener/tunnel və Android build/cook/package/sign əməliyyatları qadağandır.

## İnternetə çıxışdan əvvəl tələb olunan sübutlar

- Ayrı icazəli staging mühiti, həqiqi domen/DNS, HTTPS/WSS sertifikat zənciri, Unreal cihazında sertifikat yoxlaması və qəbul edilmiş endpoint konfiqurasiyası.
- Real auth issuer/audience/JWKS rotation, revocation və hesab dəyişmə sınaqları; süni lokal JWT sübutu bunları əvəz etmir.
- Production pilot allowlist/cap/rate siyasətinin ayrıca təsdiqi. Hazırkı production konfiqurasiyasının bağlı qalması qorunmalıdır.
- Cloudflare ingress-dən etibarlı IP identifikasiyası, oyunçu başına resurs limitləri, malformed/abusive frame büdcələri, DO eviction/restart və alarm davranışı.
- Otaq retention, intentional leave və host/owner ayrılması siyasəti; reconnect retention və hesab təhlükəsizliyi üzrə əməliyyat qərarları.
- Mövcud v1 strict client-lərin yeni resolved-result sahələri ilə uyğun build istifadə etməsi; versiya dəyişikliyi və rollback qaydası.
- Etibarlı outbox consumer, server credential storage/rotation, transactional provider receipt writer, own-profile SQL/RLS, real mükafat policy-si və əməliyyat idempotency sübutu.
- Müxtəlif şəbəkələrdə dörd real cihaz, NAT/CGNAT/mobil operator, Wi-Fi↔mobil keçidi, yüksək gecikmə/paket itkisi və firewall/proxy üzərindən WSS yoxlaması.
- Metrics və token/əl/açar sızdırmayan loglar; alert, incident ownership, servis bərpası, xərclər/kvotalar, backpressure və rollback sınağı.

Buraxılış qərarına əlavə olunmalı ölçülər: gündəlik istifadəçi və matç sayı, matç müddəti, oyunçu başına HTTP/ticket/WS frame sayı, eyni vaxtda otaqlar, DO storage/retention, reconnect büdcəsi və auth/profile trafikidir. Bu ölçülər üzrə cari provayder tarifləri ayrıca təsdiqlənməli, aylıq büdcə və limit xəbərdarlıqları yazılmalıdır. Bu tapşırıqda canlı billing hesabı oxunmayıb və pul məbləği üzrə xərc proqnozu təsdiqlənməyib.

Rollback qəbul planında uyğun client/protocol build, Worker versiyası, DO schema/state uyğunluğu və reward receipt-lərinin geriyə qayıdış zamanı təkrarlanmaması ayrıca yoxlanmalıdır. Lobby-dən qəsdən çıxış və tətbiqi yenidən başladıqdan sonra əvvəlki üzvlüyə giriş siyasəti də ayrıca bağlanmalıdır; avtomatik aktiv-sessiya reconnect-i bu halların tam sübutu deyil. İctimai TLS, DNS, firewall/proxy və müstəqil şəbəkə yoxlamaları lokal loopback nəticəsindən çıxarıla bilməz.

## Android cihazı üçün növbəti yoxlama planı

Qablaşdırmadan əvvəl Windows-da mövcud toxunma və P0 gesture reqressiyası, portrait/landscape safe area, klaviatura/fokus, 44 px toxunma hədəfləri və menu lifecycle yoxlanmalıdır. Sonrakı ayrıca icazəli mərhələdə Android packaging üçün SDK/NDK/JDK, arm64, manifest/network security, sertifikat store, lifecycle və performans büdcəsi nəzərdən keçirilməlidir.

Real cihaz qəbul sınağı: hesab girişi → online create/join → seat/ready → tam 3D matç; [0|0], [1|5], [2|6], [3|3], [6|6] daşlarında toxunma seçimi/drag/endpoints; kənar daşlara çatma; orientation və resize; fon/ön plan; ekran kilidi; Wi-Fi itkisi və mobil keçid; pending gediş zamanı reconnect; yekun nəticə və təmiz menyu. Dörd cihazın ayrıca logları və eyni authority revision-ları saxlanmalıdır.

Bu tapşırıqda APK/AAB/OBB, signing və real Android cihaz nəticəsi yaradılmır. Belə nəticələr NOT TESTED olaraq göstərilməlidir.
