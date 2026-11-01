# MASTER 10.0 — VISUAL & UI POLISH REPORT

Tarix: 21 oktyabr 2026. Layihə: DOMINONLINE, Unreal Engine 5.8.

**KEÇİB (PASS)** — Bu mərhələnin lokal Unreal implementasiyası, UI regressiyaları və yeni ekran çəkilişləri tamamlandı. Sübutlar Windows D3D11-də, yaddaşda saxlanan saxta hesab servisi və ayrıca lokal oyun səhnəsi ilə yaradılıb. Şəkillərdəki profil, XP/Coin və daşlar test məlumatlarıdır; real hesaba və balanslara yazılmayıb.

## 1. Azərbaycan dili və tipoqrafiya

- **KEÇİB (PASS)** — Komanda başlıqları: `KOMANDAN` / `RƏQİBLƏR`.
- **KEÇİB (PASS)** — Set və hədəf: `Set 0 : 0 / 3-ə qədər / 101 xal`; faktiki hesab və matç hədəfi vəziyyətdən götürülür.
- **KEÇİB (PASS)** — Dörd növbə: `SOL OYNAYIR`, `SAĞ OYNAYIR`, `ORTAQ OYNAYIR`, `SİZİN NÖVBƏNİZ`.
- **KEÇİB (PASS)** — Taymer: `Qalan vaxt: 21 san`; keçid taymerinin də ayrıca tərcümə şablonu var.
- **KEÇİB (PASS)** — Masa məlumatı: `Açıq uclar: 6 / 6`.
- **KEÇİB (PASS)** — Yer adları: `Ortaq`, `Sol`, `Sağ`; vəziyyətlər: `Kompüter`, `Oynayır`, `Gözləyir`.
- **KEÇİB (PASS)** — Kamera/əməliyyat başlıqları: `Oturaq`, `Masa`, `Menyu`, `Səs`; kamera köməkçisi: `ƏTRAFA BAX`.
- **KEÇİB (PASS)** — Əl paneli: `ƏLİNİZDƏ / 7 DAŞ`; həm 1 daş, həm çoxlu daş üçün `DAŞ` saxlanır.
- **KEÇİB (PASS)** — Gözləmə köməkçisi: `Növbənizi gözləyərkən növbəti daşı seçin`.
- **KEÇİB (PASS)** — Əsas menyuda `KOSMETİKA` böyük hərflə göstərilir.
- **KEÇİB (PASS)** — Oyun kartında yazılış `KOMPÜTERLƏ OYNA` olaraq düzəldildi. Kart izahları da Azərbaycan dilindədir.
- **KEÇİB (PASS)** — Dil mövcud HUD yenidən yaradılmadan dəyişir. Azərbaycan dilinə keçid və geri ingilis dilinə dönüş lokal testlə ölçüldü. 13-xal köməkçi mətni də mərkəzi kataloqa keçirildi.

Kök səbəblərdən biri kataloq açarlarının standart `FString` müqayisəsi ilə böyük/kiçik hərfi fərqləndirməməsi idi: `YOUR TURN` və `Your turn` eyni açar kimi davranırdı. İndi müəllif mətnləri dəqiq, hərfə həssas açarlarla saxlanır. Bu dəyişiklik HUD-un böyük hərfli tərcüməsinin başqa variantla əvəzlənməsinin qarşısını alır.

## 2. Yerləşim, üst-üstə düşmə və kəsilmə

- **KEÇİB (PASS)** — `HESAB`: fon profil/coin başlığı modal açıldıqda gizlənir. `GERİ` modalın öz başlıq sətrindədir; tam ekran tünd fon tətbiq olunur. Profil avatarı şaquli dartılmır.
- **KEÇİB (PASS)** — `OYUN NÖVLƏRİ` və `AYARLAR`: əsas naviqasiya/başlıq modal arxasında aktiv görünmür; ayrıca tam ekran dimmer istifadə edilir və bağlananda təmizlənir.
- **KEÇİB (PASS)** — Üç oyun kartı portret və landşaftda sığır. Ağ scroll rail gizlədildi; uzun digər mətnlər üçün touch/wheel scroll saxlanır. Render sınağı hər kartın izahının öz sərhədindən çıxmadığını və kartlar üçün scroll tələb olunmadığını yoxlayır.
- **KEÇİB (PASS)** — Landşaft `OYNA >` düyməsi aşağıya, naviqasiya sırasının üstünə yerləşdirildi. Hero masanın mərkəzi və daş zənciri açıqdır. Düymə oyun növlərini açır; kompüter, LAN və onlayn seçimlər öz mövcud handler-lərinə bağlı qalır.
- **KEÇİB (PASS)** — LAN naviqasiyasının uzun başlığı düymənin içində yerləşir; render zamanı sərhəd yoxlaması edilir.
- **KEÇİB (PASS)** — Sol/sağ oturaq kamerada çay və şəkər qabı əl panelinin altında qalmır. Kamera üçün məsafə və FOV birlikdə tənzimləndi: landşaft mövqeyi `(-175, 0, 156)`, pitch `-22°`, FOV `100°`. Əl daşlarının touch ölçüsü kiçildilmədi, dünya masası və placement transformları dəyişdirilmədi. 1280×720 və 854×480 yan görünüşlərdə prop bounds/əl paneli kəsişməsi avtomatik yoxlanır.
- **KEÇİB (PASS)** — Portretdə `Ortaq` nişanı üzün üstündən kənara çəkildi; kamera/əməliyyat düymələri əl paneli ilə kəsişməyən ayrıca sahədə yerləşdirildi.

Oturaq portret görünüşü yaxın baxış olaraq qalır; uzun zəncirin bütün uclarını eyni anda göstərmək üçün mövcud masa/fit/pan idarələri nəzərdə tutulub. Bu hesabat portret oturaq kamerada istənilən uzunluqlu zəncirin avtomatik tam sığdığı iddiasını vermir.

## 3. 3D prop, material və işıq

- **KEÇİB (PASS)** — Şəkər: yeni orijinal mesh, 0.65 mm yumşaldılmış kub kənarları, ağ dənəvər tekstura, roughness `0.94`, zəif subsurface materialı. Tekstura kiçik və mipmapped-dir; runtime procedural noise shader əlavə edilmədi.
- **KEÇİB (PASS)** — Qab: 96-seqmentli hamar profil, isti brass rəngi, metallic `0.78`, roughness `0.29`, müəllif normal/tangent-ləri. Unreal LOD0 mesh 3236 üçbucaqdır; kolliziya əlavə olunmayıb.
- **KEÇİB (PASS)** — Üst-üstə səth qüsurunun kök səbəbi: saxlanmış xəritədə eyni transformda `LocalSugarDish` və `LocalSugarDish1` vardı. Yeni və köhnə səthlər birlikdə çəkilirdi. Yalnız kanonik yeni komponent göstərilir; köhnə dublikat silinmədən gizlədilir və kolliziyası bağlı qalır. Render testi yalnız bir şəkər qabının çəkildiyini yoxlayır.
- **KEÇİB (PASS)** — Fon kafe işığı: isti fill, sconce və masa işıq hovuzları; arxa personajlar da düzgün işıq kanalını alır. Desktop fon kanalı hero masadan ayrıdır. Mövcud aşağı keyfiyyət/mobile fallback və sabit exposure saxlanır.
- **KEÇİB (PASS)** — Dəri: üç personaj materialında roughness `0.86`, specular `0.14`; albedo, normal teksturaları və UV-lər saxlanır.
- **KEÇİB (PASS)** — İstirahət əl pozası: hər idle klipində 30 mövcud barmaq rotasiya track-i yüngül və qeyri-bərabər əyilmə ilə yumşaldıldı. Bilək/qol yerləşməsi, translation/scale, skelet, mesh, baş/göz animasiyası, `PlayDomino` və `Shuffle` klipləri dəyişdirilmədi. Yaxın plan səhnəsi real Unreal renderidir.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — Bütün animasiya fazalarında və real Android cihazında universal barmaq/daş kəsişməzliyi və render performansı. Seçilmiş lokal idle görüntüsü bütün animasiyalar üçün sübut sayılmır.

## 4. Ölçülmüş nəticələr

- **KEÇİB (PASS)** — Unreal Editor Win64 Development kompilyasiyası. XGE ilkin cəhddə virtual yaddaş limitinə çatdı; sistem/security ayarları dəyişdirilmədən `-NoXGE -NoUBA -MaxParallelActions=1` ilə keçdi.
- **KEÇİB (PASS)** — Lokal UI/protokol dəsti: **37/37**, 0 uğursuz, 0 test warning. Dinamik HUD tərcüməsi, responsiv naviqasiya, touch/placement, kamera, privacy protokolu və staging konfiqurasiyası daxildir.
- **KEÇİB (PASS)** — D3D11 tam render sınağı: **1/1**, **45 şəkil**. PNG ölçüləri fayldan oxunaraq adındakı tələb olunan viewport ilə müqayisə edildi.
- **KEÇİB (PASS)** — P0 drag-preview PIE: **1/1**, **30 əlavə şəkil**, faktiki Slate mouse down/move/up və capture. Yeni lokal görüntülər P0 davranışının yerli regressiya yoxlamasını əvəz etmir; o da ayrıca icra olunub.
- **KEÇİB (PASS)** — Android staging source izolyasiyası: **25/25**. Mövcud staging endpoint/provider və qorunan cache ayrılığı saxlanır.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — Bu vizual dəyişikliklərin HONOR üzərində real touch/render yoxlaması. Bu mərhələdə yeni APK build/install edilməyib.
- **HƏLƏ YOXLANMAYIB (UNTESTED)** — Canlı staging/raundsonu və dörd fərqli şəbəkədə gameplay yenidən yoxlaması; istifadəçinin göstərişi ilə dayandırılıb.

Standart matrisin hər ölçüsündə 4 menyu və 4 gameplay görünüşü var: **1280×720, 854×480, 540×960, 540×1070, 720×1070**. Əlavə 5 şəkil: ingilis dilinə canlı keçid və 4 yaxın plan.

Texniki qeyd: mövcud editor toolset plaginləri `-game` startup-da `ToolsetDefinition`/`PythonTestRunner` diaqnostikaları yazır. Bu plaginlər dəyişdirilməyib. Yuxarıdakı PASS məhz tamamlanmış oyun/UI automation nəticələrinə aiddir; startup loglarının bütünlüklə xətasız olduğu iddia edilmir.

## 5. Sübut və şəkil yolları

Əsas 45 şəklin qovluğu:

`C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Saved\Master10_0\Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8\Screens`

- [Tam ölçü/fayl manifesti](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/screenshot-manifest.json>)
- [Render nəticəsi](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/summary.json>)
- [37-test nəticəsi](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Regression-20261021T181841Z-2a7f87de7b9f4a5eb16e590146fb7b62/summary.json>)
- [P0 nəticəsi və 30 şəklin yeri](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master8/P0PIE-699378c08c1b41119b19ca0be3c71016/summary.json>)
- [Material/animasiya audit məlumatı](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/asset_changes.json>)

Nümunə görüntülər:

- [Landşaft lounge — 1280×720](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Menu_1280x720_Lounge.png>)
- [Hesab — 540×960](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Menu_540x960_Account.png>)
- [Oyun növləri — 540×960](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Menu_540x960_PlayModes.png>)
- [Sol kamera — 1280×720](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Gameplay_1280x720_LeftSeat.png>)
- [Sağ kamera — 1280×720](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Gameplay_1280x720_RightSeat.png>)
- [Aşağı ölçülü gameplay — 854×480](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Gameplay_854x480_Table.png>)
- [Uzun portret — 540×1070](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Gameplay_540x1070_Seated.png>)
- [Oyun növləri — 720×1070](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Menu_720x1070_PlayModes.png>)
- [Şəkər qabı yaxın planı](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Detail_1280x720_SugarDish.png>)
- [Ortağın əlləri yaxın planı](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Detail_1280x720_PartnerHands.png>)
- [Kafe fonu və işıq](<C:/Users/Senan Ehmedov/Documents/Unreal Projects/Dominonline/Saved/Master10_0/Rendered-20261021T181901Z-de5b91400c4740c3a459a25eab08c5b8/Screens/Detail_1280x720_CafeEnvironment.png>)

## 6. Dəyişən əsas fayllar və təkrar yoxlama

`Source/Dominonline/`: `DominoText.cpp`, `DominoTextCatalog.inl`, `DominoCafeHUD.cpp`, `DominoCafeMenu.cpp`, `DominoMainMenuWidget.cpp/.h`, `DominonlineAccountWidget.cpp`, `DominoViewRig.cpp`, `DominoCafeEnvironmentV2.cpp`, `DominoCharacterPresentation.cpp`, `DominoCafeProductTest.cpp`, `DominoPremiumMenuTest.cpp`, `DominoAndroidHotfixVisualTest.cpp`.

Yeni alət: `tools/validate_master100_visuals.ps1`. Yeni mənbələr: `ArtSource/Blender/Scripts/create_master100_sugar.py`, `ArtSource/ThirdParty/configure_master100_visuals.py`; yeni prop/material/teksturalar `Content/Art/V2/Master10/` altındadır. Üç mövcud dəri materialı və üç idle animasiyası dəyişib; orijinallar `Saved/Master10_0/AssetBaseline/` içində saxlanıb. Əvvəlki mənbə surətləri `Saved/Master10_0/Before-20261021T173506Z/` içindədir. Uğursuz aralıq yoxlamalar ayrıca qovluqlarda saxlanıb; yekun sübut yuxarıdakı dəqiq icradır.

Layihə qovluğunda:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\validate_master100_visuals.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\validate_master100_visuals.ps1 -Capture
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\validate_master8_p0.ps1
```

## 7. Layihə təhlükəsizliyi

**KEÇİB (PASS)** — Production/pilot Worker, Cloudflare/Supabase resursları, billing, real XP/Coin və autentifikasiya sirləri üzrə əməliyyat edilmədi. Canlı MASTER 9.9 yoxlaması işə salınmadı. Yeni APK, install, Shipping və Google Play əməliyyatı yoxdur. Mövcud dəyişikliklər sıfırlanmadı və destruktiv Git əmri işlədilmədi.
