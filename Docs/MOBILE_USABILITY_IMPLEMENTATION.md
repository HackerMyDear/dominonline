# DOMINONLINE — mobil istifadəyə rahatlıq düzəlişləri

Tarix: 2026-10-14. Unreal Engine 5.8.3. Bu iş Android paketi yaratmır.

## Dəyişikliklər

- Dost otağında dörd açıq yer: 0 və 2 Komanda 0, 1 və 3 Komanda 1. Oyunçu yerini özü seçir, ayağa qalxa və oyun başlamamış yerini dəyişə bilir. Server yeni yeri yoxladıqdan sonra əvvəlki yeri buraxır; rədd edilən sorğu əvvəlki yeri saxlayır.
- Qoşulan, hələ oturmayan oyunçular da dörd nəfərlik tutuma daxildir. Başlamaq üçün dörd müxtəlif qoşulmuş insan oturmalı və hazır olmalıdır. Başlatma səlahiyyəti hosta məxsusdur. Ad, yer, komanda və hazır statusu replikasiya olunur. Dost otağı VS COMPUTER ilə doldurulmur; əlaqəsi kəsilən dosta bot təyin olunmur. Mövcud server hərəkət/PASS vaxtları qüvvədə qalır.
- Lobbi kartları masanın ətrafında komanda münasibətinə uyğun düzülüb. Ayağa qalxma, hazır statusu, başlatma və dəvət köçürmə düymələri sürüşdürülə bilən paneldədir.
- Öz aktiv növbəsində masanın boş sahəsinə iki toxunuş PASS istəyir. 70–320 ms interval, 24 px yaxınlıq, qısa tək toxunuş və hərəkət həddi tətbiq edilir. UI, daş, yerləşdirmə hədəfi, sürükləmə, çoxbarmaqlı jest və ekran istiqaməti dəyişməsi bu namizədi ləğv edir. Sorğu növbə/oynanmış daş sayı/server vaxtı ilə yoxlanır. Qanunsuz və gecikmiş sorğular növbəni dəyişmir.
- Görünən PASS düyməsi yalnız mövcud replikasiya edilmiş qaydalara görə keçmək mümkün olduqda aktivdir. Bu qayda dəsti 28 daşı paylayır və ehtiyat daş yığını saxlamır. Serverin uğurlu PASS hadisəsi mövcud orijinal SW_V2_Pass səsini 130 ms ara ilə iki dəfə səsləndirir. Qanunsuz sorğu uğurlu səs hadisəsi yaratmır.
- Kamera iki barmaqla zoom və pan qəbul edir. Mövcud birbarmaqlı orbit və giroskop saxlanıb. Fit Table yerləşdirilmiş daşların həqiqi layout sərhədlərini və fiziki oyunçu əlini nəzərə alır, UE 5.8-in portret FOV proyeksiyasına uyğun hesablanır və masaya yuxarıdan baxır. Reset Camera üstün tutulan görünüşü qaytarır. Zoom, pan və orbit hədlənib; statik həndəsəyə sweep tətbiq olunur. V2 otaq dekorunun collision-u söndürülmüş olduğundan kamera ayrıca otaq divarları daxilində və lokal 108–290 sm hündürlükdə saxlanır; fit görünüşünün FOV-u həmin təhlükəsiz mövqedən bütün sərhədləri göstərmək üçün genişləndirilir. Dekor/furniture asset-ləri dəyişdirilməyib. Kamera vəziyyəti lokaldır.
- Mövcud zəncir layout-u masanın sərhədlərində döngə və sarınma yaradır. Daş ölçüləri, piplər, UV-lər, mesh/material və oyun qaydaları dəyişdirilməyib.
- Mərkəzi az/en kataloqu Unreal polyglot localization istifadə edir. Yeni istifadəçidə az ilkin seçimdir; dil GameUserSettings-də ayrıca saxlanır. Menyu, hesab/OTP/Google, dost otağı, lobbi, HUD, ayarlar, nəticə/mükafat, mağaza və turnir interfeysinin müəllif mətnləri bu kataloqdan keçir. İstifadəçi/otaq adları, giriş sahələri və oyunçu hədiyyə mətnləri olduğu kimi saxlanır.
- Ayarlarda dil, Fit Table və Reset Camera düymələri var. Açıq panel dil dəyişəndə yenilənir, uzun panellər sürüşdürülür və mövcud safe area tətbiq olunur. Ə/ə üçün layihədəki OFL fontundan fallback istifadə edilir; əsas font və premium palitra saxlanır.

## Bu işdə toxunulan fayl qrupları

- Server/replikasiya: `Source/Dominonline/DominoGameMode.{h,cpp}`, `DominoGameState.{h,cpp}`, `DominoPlayerState.{h,cpp}`.
- Giriş/kamera: `DominoPlayerController.{h,cpp}`, `DominoViewRig.{h,cpp}`, `DominoMobilePresentation.h`, `DominoPlacementWidget.cpp`.
- Lobbi/HUD/ayarlar: yeni `DominoSeatLobbyWidget.cpp`; `DominoPrototypeHUDWidget.{h,cpp}`, `DominoCafeHUD.cpp`, `DominoCafeMenu.cpp`, `DominoMainMenuWidget.cpp`, `DominoPresentationStyle.h`.
- Lokalizasiya: yeni `DominoText.{h,cpp}`, `DominoTextCatalog.inl`; `DominonlineSecureGameInstance.cpp`, `DominonlineAccountWidget.cpp`, `DominoHandEndWidget.{h,cpp}`, `DominonlineRewardWidget.cpp`, `DominonlineInventoryWidget.cpp`, `DominonlineTournamentWidget.{h,cpp}`, `DominonlineTournamentOperationsWidget.cpp`, `Config/DefaultGame.ini`.
- Dost otağı qoşulma/üzvlük: `DominonlineFriendRoomSubsystem.cpp`. Supabase discovery və authentication müqaviləsi saxlanır; müştərinin uğurlu qoşulması açıq yer seçiminə mane olmur.
- PASS səsi: `DominoPresentationAudio.{h,cpp}`; mövcud audio asset təkrar istifadə edilir.
- Testlər: yeni `DominoSeatSelectionTest.cpp`, opt-in `DominoNetworkFixture.cpp`; `DominoAndroidHotfixVisualTest.cpp`, `DominoPrototypeHUDTest.cpp`.

Layihədə əvvəlcədən çoxlu modified/untracked fayl var idi. Bu siyahı həmin əvvəlki bütün dəyişikliklərin müəllifliyini iddia etmir. Git stage/commit/reset/clean/restore edilməyib; əvvəlki APK və istifadəçi faylları saxlanıb.

## Yoxlama nəticələri

- Editor Win64 Development: uğurlu. `Saved/UsabilityValidation/EditorBuild14.log`.
- Oyun Win64 Development: uğurlu. `Saved/UsabilityValidation/Win64FinalVerified.log`. Çıxış: `Binaries/Win64/Dominonline.exe`.
- Son regresiya runu: **51 uğurlu, 0 uğursuz**, exit code 0. `Saved/UsabilityValidation/RegressionFinalVerified.log`.
- Son D3D11 vizual runu: **uğurlu**, exit code 0. `Saved/UsabilityValidation/VisualFinalVerified.log`; `Saved/UsabilityValidation/ScreensComplete` qovluğunda 30 Windows renderi var. Portret/uzun portret/landşaft, az/en ayarlar və lobbi, sürüşdürülmüş düymələr və sintetik 28 daşlı zəncir yoxlanıb. Uzun zəncirin bütün layout küncləri real oyun ekran proyeksiyası ilə portret və landşaftda ekran daxilində və HUD boşluqlarında qalıb. Şəkillər ayrıca açılaraq tavan və kənar kəsilmə də yoxlanıb. Bu, Android cihaz nəticəsi deyil.
- Əhatə: yer dəyişmə/ilk iddianın qalib gəlməsi/rədd edilən dəyişmənin atomikliyi, komanda bölgüsü, lobbi disconnect/reconnect, hazır statusu, host-only start, dost otağında bot qadağası, qanuni/qanunsuz/təkrarlanan/gecikmiş PASS, təsdiqlənmiş səs hadisəsi, jest vaxt/hərəkət hədləri, kamera sərhədləri və üç ekran nisbətində fit, dil yaddaşı və canlı FText dəyişməsi, VS COMPUTER, auth və friend-room contract testləri, replikasiya, daş yerləşdirmə, audio asset bütövlüyü və 13 board-layout test halı.
- **Dörd real proses, loopback şifrəli transport:** bir listen host + üç müştəri, real CafeGameplay_V2 xəritəsi. Dördünün də açıq vəziyyətində connected=4, bütün yerlər occupied/ready, komanda 0/1/0/1, gameplay phase=3, cari növbə=2 və lokal private_hand_count=7 uyğun gəldi. `Saved/UsabilityValidation/Network5/PublicResults.json` və `Host.log`, `Client1.log`, `Client2.log`, `Client3.log`.
- Bu transport fixture Supabase sorğusu göndərmir. CSPRNG otaq açarı, mövcud encrypted join və real replikasiya yolundan istifadə edir. Ayrı UserDir-lərlə işlədilib; müvəqqəti açar grant faylları sınaqdan sonra silinib. Məxfi daş məzmunu çıxışa yazılmayıb.
- İlk fixture cəhdləri uğursuz idi: test portunu elan etmək `?Port=19877` ilə faktiki UDP bind portunu dəyişmirdi; uğurlu run hosta ayrıca `-port=19877` verdi. Eyni vaxtda dörd ağır səhnənin ilkin açılışı yaddaş xəbərdarlıqları da yaratdı. Uğurlu run host hazır olduqdan sonra müştəriləri qoşdu və son iki müştərini 20 FPS ilə məhdudlaşdırdı. İstifadəçinin otaq axını əvvəlki sabit UDP 7777 portundan istifadə edir.

## Qalan məhdudiyyətlər

- Dörd fiziki Android cihazında internet oyunu yoxlanmayıb. Yuxarıdakı real şəbəkə nəticəsi eyni kompüterdə lokal bağlantıdır. Supabase discovery/password axını bu run-da canlı backend ilə yoxlanmayıb; mövcud contract testləri keçib.
- LAN üçün hostun eyni Wi-Fi şəbəkəsindəki IP ünvanı lazımdır. Xarici internet üçün hostun əlçatan public IP/DNS ünvanı və UDP 7777 yönləndirməsi/firewall icazəsi lazımdır. CGNAT buna mane ola bilər. Supabase otaq kataloqu oyun paketlərini relay etmir.
- Oyun başlamamış reconnect təhlükəsizdir və yenidən açıq yer seçmək tələb olunur. Başlamış dost otağı yeni/geri gələn bağlantıları mövcud `FRIEND_ROOM_STARTED` qaydası ilə rədd edir; aktiv matçın identifikasiya edilmiş reconnect axını bu tapşırıqda qurulmayıb. Host çıxanda listen-server oyunu dayanır; host migration yoxdur.
- Həqiqi iki barmaqlı Android giriş yönləndirilməsi, giroskop sensoru, orientation/safe-area/notch, daş hit-testing-in hər cihazda dəqiqliyi və iki taxta döyüntünün eşitmə keyfiyyəti cihazda yoxlanmalıdır. NullRHI/nosound testləri səslənmə keyfiyyətini təsdiqləmir.
- UE-nin experimental editor Python toolset-ləri başlanğıcda `unreal.AgentSkill` / `ToolsetDefinition` atribut xəbərdarlıq/xətaları çıxarır. Build və avtomatlaşdırılmış testlər uğurludur; bu engine plugin problemi ayrıca saxlanıb.

## Android cihaz yoxlaması — növbəti açıq packaging icazəsindən sonra

1. 9:16 və uzun portretdə fiziki əl və uzun zəncirin iki ucu görünürmü? Fit Table və Reset Camera-nı yoxlayın.
2. Giroskop açıq/söndürülmüş, neutral reset və həssaslıq; bir barmaqlı orbit və iki barmaqlı pinch/pan. UI və daş toxunuşları kameranı hərəkət etdirməməlidir.
3. Zoom/pan-dan sonra daş seçimi və işıqlandırılan yerləşdirmə hədəfi doğru işləyirmi? Sürükləmə və iki barmaq təsadüfi yerləşdirmə/PASS etməməlidir.
4. Qanuni PASS: boş masaya iki toxunuş və PASS düyməsi yalnız bir növbə dəyişməsi və iki qısa səs yaratmalıdır. Oynana bilən daş varsa lokal dildə xəta və dəyişməyən növbə olmalıdır.
5. Ad/parolla otaq açın, kodla qoşulun. Dörd nəfər yerlərini təkrar dəyişsin; eyni yerə eyni anda istək, ayağa qalxma, disconnect/reconnect və hazır statusunu yoxlayın. Yalnız host dörd hazır insanla başlada bilməlidir.
6. Dörd telefonda özəl 7 daşın göstərilməsi, vahid növbə, daş yerləşdirməsi, PASS, vaxt aşımı və nəticə sinxronlaşmasını yoxlayın. LAN və xarici interneti ayrıca sınayın.
7. az/en seçimini tətbiq restartından sonra və portret/landşaftda yoxlayın; ayarların bütün düymələrinə sürüşdürmə ilə çatmaq mümkün olmalıdır. Google login və email OTP-ni real hesabda ayrıca yoxlayın.

Bu dəyişikliklərdən sonra avtomatik Android packaging nəzərdə tutulmur. Yeni APK/AAB/OBB üçün yeni açıq istifadəçi göstərişi lazımdır.
