# Dostlarla oynamaq

1. Oyunçu hesabına daxil ol.
2. **OTAQ AÇ** düyməsini seç, otağa ad və parol yaz. Sadə `1234` parolu da qəbul olunur.
3. **OTAĞI AÇ** düyməsini bas. Cihazın oyunun hostu olur; oyunu açıq saxla.
4. Gözləmə ekranında **DOSTUNU DƏVƏT ET** düyməsi otağın adını və altı simvolluq kodunu kopyalayır. Bu mətni və seçdiyin parolu dostuna göndər.
5. Dostun **DOSTA QOŞUL** bölməsində otağı siyahıdan seçir və ya kodu yazır, sonra parolu daxil edib **QOŞUL** düyməsini basır.
6. Dörd oyunçu qoşulduqda host matçı başladır.

Otaq adı 1–40, otaq parolu 4–32 simvoldur. Parolu göstərmək düyməsi var; göndərildikdən və ya paneldən çıxıldıqdan sonra parol sahəsi təmizlənir.

## Bağlantı

Otaq siyahısı və parol yoxlaması Supabase üzərindən işləyir. Domino oyunu hostun cihazında işləyir.

- Eyni Wi-Fi-da **BAĞLANTI AYARLARI** bölməsini boş saxla; yerli IPv4 ünvanı avtomatik seçilir. Hesab və otaq siyahısı üçün internet lazımdır.
- Ayrı şəbəkələrdə hostun public IP və ya domenini əlavə bağlantı ayarlarında yaz. Routerdə UDP 7777 host cihazına yönləndirilməlidir. CGNAT olan şəbəkədə relay və ya VPN lazım ola bilər.
- Host menyuya qayıdanda otaq bağlanır. Dostlardan birinin bağlantısının qopması digər oyunçuların otağını bağlamır.
- Hostun interneti uzun müddət kəsilərsə otaq siyahıdan silinir. Bu halda yeni dost çağırmaq üçün menyuya qayıdıb otağı yenidən aç.

Bu dəyişiklik üçün yeni APK hazırlanmayıb.
