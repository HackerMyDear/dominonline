# Tamaşaçı rejimi — dizayn təklifi

Tarix: 2026-11-04. Layihə: Dominonline, Unreal Engine 5.8.

**Vəziyyət:** yalnız dizayn. Bu sənəd tamaşaçı rejimini tətbiq etmir, mövcud qoşulma icazələrini genişləndirmir və heç bir backend xidmətini aktivləşdirmir. Aşağıdakı gecikmə, limit və protokol adları gələcək implementasiya üçün təklifdir. Trafik və yaddaş hesabları ölçmə nəticəsi deyil.

## Məqsəd və ilkin seçim

Oyunçu dörd oturacaqdan birinə sahib olur və yalnız öz gizli əlini alır. Tamaşaçı ayrıca, yalnız oxuma icazəli sessiya almalıdır: oturacağı, komandası, gizli əli, gediş göndərmək, səsvermə, hazır olmaq, hədiyyə almaq/göndərmək və ya oyunçunun reconnect hüququ olmur.

Hər iki nəqliyyatda server eyni məna daşıyan, kiçik və açıq sahələrdən qurulmuş tamaşaçı vəziyyəti yayımlamalıdır. UE-nin bütün GameState obyektini və ya Worker-in oyunçu snapshot-ını tamaşaçıya ötürmək düzgün başlanğıc deyil.

İlkin tövsiyə:

- Adi dost/LAN otağı: host ayrıca tamaşaçı qəbulunu açdıqda **0 saniyə** gecikmə; əks halda qəbul bağlıdır.
- Turnir: təşkilatçının icazəsi ilə **ən azı 30 saniyə və tamamlanmış gediş sərhədi**. Turnir siyasəti 60 saniyəyə qaldırıla bilər.
- İlkin otaq limitləri: UE listen server-də **8**, dedicated server-də **32**, Cloudflare otağında **32 tamaşaçı**. Bunlar yoxlanmış tutum deyil, yük sınağı üçün başlanğıc tavanlardır.
- Oyunçuların mövcud dörd yerlik tutumu və qəbul prioriteti dəyişmir. Tamaşaçı üçün yer ayrılması oyunçu yerini tuta bilməz.

## Mövcud kodda faktiki sərhədlər

[DominoPlayerState.h](Source/Dominonline/DominoPlayerState.h) və [DominoPlayerState.cpp](Source/Dominonline/DominoPlayerState.cpp) canlı `PrivateHand` və `OwnerRevision` üçün `COND_OwnerOnly` istifadə edir. Seat, komanda, əlaqə, bot nəzarəti, əl sayı və masa əşyaları ayrıca açıq replikasiyadır. Bu qoruma saxlanmalıdır; heç bir oyunçunun PlayerState sahibi tamaşaçı controller-inə dəyişdirilməməlidir.

Ancaq owner-only əl təkbaşına kifayət etmir. [DominoGameState.h](Source/Dominonline/DominoGameState.h) içində `LastHandResult.Summary` var və [DominoHandEndSummary.h](Source/Dominonline/DominoHandEndSummary.h) tamamlanmış əldə hər oturacağın `RemainingTiles` massivini saxlayır. GameState bu nəticəni mövcud oyunçulara replika edir. Tamaşaçıya adi GameState kanalı açmaq həmin xam daşları da çatdırar. Yeni tamaşaçı axını tamamlanmış əllərin belə xam daşlarını ötürməməlidir.

[MatchEngine.ts](Backend/CloudflareMultiplayerPoC/src/match/MatchEngine.ts) iki proyeksiya ayırır: `publicState()` açıq lövhə, əl sayları və hesabları; `privateState()` isə buna həmin istifadəçinin seat və əlini əlavə edir. `publicLastRound()` əvvəlki saxlanmış məlumatları da sahə siyahısı və tip yoxlaması ilə təmizləyir; xam əllər buradan çıxmır. Bu, tamaşaçı proyeksiyası üçün faydalı nümunədir, amma yeni spectator müqaviləsi ayrıca və daha dar olmalıdır.

[MatchDurableObject.ts](Backend/CloudflareMultiplayerPoC/src/match/MatchDurableObject.ts) hazırda WSS qoşulmasında oyunçu üzvlüyü yoxlayır. İlk snapshot, tələb edilmiş snapshot və yeni paylanma zamanı göndərilən `private_snapshot` oyunçuya məxsus `privateState()` ilə qurulur. Sessiyalar, biletlər, əlaqə lease-ləri və göndərilmə dövrü oyunçu axını üçün nəzərdə tutulub. Boş `seat` dəyərini tamaşaçı hesab etmək bu yoxlamaları əvəz etmir.

[worker.ts](Backend/CloudflareMultiplayerPoC/src/worker.ts) açıq internet sorğularını yoxlayıb DO-ya özü `x-user`, `x-match`, `x-exp` başlıqları yaradır. DO-nun daxili ünvanı ayrıca açıq spectator giriş nöqtəsi kimi təqdim edilməməlidir. [policy.ts](Backend/CloudflareMultiplayerPoC/src/pilot/policy.ts) içindəki pilot icazəsi və limitləri yeni tamaşaçı rolunu hazırda təsvir etmir; mövcud dörd nəfərlik allowlist avtomatik olaraq 32 tamaşaçı hüququ vermir.

[DominonlineMatchRoutingSubsystem.cpp](Source/Dominonline/DominonlineMatchRoutingSubsystem.cpp) hazırda hesab sahibinin turnir təyinatını, session/build/protocol uyğunluğunu və `assigned`/`disconnected` oyunçu vəziyyətini yoxlayır. `MatchJoin` cavabı oturacaq, komanda və şifrəli travel məlumatı daşıyır. Tamaşaçı bu oyunçu biletini və ya `join_friend_room` oturacaq grant-ını istifadə etməməlidir.

## Açıq tamaşaçı məlumat müqaviləsi

Yeni `spectator_public_v1` proyeksiyası serverdə yalnız aşağıdakı icazəli sahələrdən qurulmalıdır:

- Açıq matç identifikatoru, təsadüfi stream instance identifikatoru, sxem versiyası, monoton `spectatorSequence`, mənbə vəziyyətinin versiyası, hadisə vaxtı və buraxılma vaxtı.
- Fazanın kodu, hazırda görünən gediş sahibi, açıq zəncirin daşları və yerləşdirmə istiqaməti, açıq uclar, gediş/pass hadisəsi, hər oturacağın **yalnız daş sayı**.
- Oturacaq indeksi, komanda, təmizlənmiş görünən ad, bağlantı/bot göstəricisi, təsdiqlənmiş açıq kosmetik açarlar. Ad uzunluğu və idarəedici simvollar serverdə məhdudlaşdırılır.
- Dəst hesabı, matç qələbələri, hədəf, açıq qayda göstəriciləri, rəsmi nəticənin növü və hesab artımı. Tamamlanmış əl üçün yalnız oturacaq üzrə xal/pip cəmi kimi say göstəriciləri.
- İctimai reaksiya üçün oturacaq və sabit reaksiya id-si; hədiyyə görünüşü üçün göndərən/alıcı oturacağı və içki açarı. Bunlar eyni gecikdirilmiş təqdimat vaxtına bağlanır.

Hər sahənin tipi, say həddi və sətir uzunluğu ayrıca yoxlanmalıdır. Obyekti köçürüb bir neçə qadağan sahəni silmək əvəzinə yeni obyekt icazəli sahələrdən sıfırdan yaradılır. Naməlum/nested obyekt, yanlış tip və ya həddi aşan massiv göndərilmir; pozulmuş snapshot rədd edilir.

Göndərilməyən məlumatlar: `PrivateHand`, serverin bütün `ServerHands`/`hands` massivləri, `RemainingTiles`, tamamlanmış əl xülasəsində xam daşlar, xam nəticə/metaməlumat obyektləri, oyunçunun legal-move siyahısı, RNG/seed, daxili auth/sub/session məlumatı, reconnect challenge/signature, join/encryption açarları və biletləri. Sərbəst mətnli köhnə xülasə sahəsi daş məlumatı daşıya biləcəyi üçün birbaşa ötürülmür; tamaşaçı mətni təhlükəsiz nəticə kodlarından yaradılır.

`BackendUserId`, Worker `userId`, `SocialSeatUsers`, ödəniş receipt-i, idempotency açarı və istifadəçi UUID-si tamaşaçı üçün lazım deyil. Hədiyyənin görüntüsünü göstərmək onun ödəmə sənədini və ya UUID–oturacaq xəritəsini açıqlamağı tələb etmir. Coin balansları və iqtisadiyyat sorğuları tamaşaçı axınına daxil deyil.

Açıq gedişlərdən rəqib əlini məntiqi olaraq təxmin etmək oyunun öz məlumatından yaranır; bu müqavilə həqiqi gizli daşların ötürülməsini qadağan edir, belə təxminləri tam aradan qaldırdığını iddia etmir.

## UE: qəbul və replika

Qəbul zamanı şəbəkə bağlantısına server tərəfindən dəyişməz `Spectator` rolu verilir. Bu seçim normal `PostLogin`/oturacaq təyinatından **əvvəl** yoxlanmalıdır. İndiki GameMode oyunçu qoşulmasını olduğu kimi çağırmaq olmaz: o, controller-i oyunçu siyahısına və ya oturacaq axınına daxil edə bilər.

Tamaşaçı üçün ayrı controller/presentation yolu və ayrıca açıq feed actor təklif olunur. Onun seat-i `INDEX_NONE` qalır. `ControllerSeats`, `ConnectedLobbyControllers`, dörd oyunçulu tutum, `ReconnectRegistry`-nin oyunçu sessiyaları, turnirin təyin olunmuş roster-i və nəticənin iştirakçı siyahısı dəyişmir. Tamaşaçının əlaqədən çıxması `HandlePlayerDisconnected()` çağırmır və bot yaratmır.

Heç bir iştirakçının PlayerState `Owner`-i tamaşaçıya verilməz. Tamaşaçı bağlantısının öz nəzarət kanalı yalnız həmin əlaqənin idarəsi və açıq feed üçün istifadə olunur; ona oyunçunun owner-only RPC/əl kanalı bağlanmır. Native spectator camera rejimini aktivləşdirmək təkbaşına giriş nəzarəti sayılmır.

Mövcud canlı GameState, PlayerState və gedişi göstərə bilən digər replika actor-ları tamaşaçı bağlantısına aid relevance/filter marşrutundan çıxarılmalıdır. `bAlwaysRelevant` GameState və onun multicast reaksiyaları da bu qaydaya daxildir. Lazım olan viewer world məlumatı ayrı, təmiz təqdimat obyektinə yazılır. Bu seçim üçün connection rolunu tanıyan replication graph/kanal filtri və ayrıca player/spectator qəbulunun layihələndirilməsi lazımdır; sadəcə UMG-də gizli əli çəkməmək kifayət etmir.

Server əvvəlcə təhlükəsiz açıq proyeksiyanı yaradır, sonra seçilmiş gecikmə ilə göndərir. Tamaşaçı lövhəsi, saatı, avatar reaksiyası və içki vəziyyəti bu feed-dən lokal qurulur. Gecikdirilmiş görüntünün üstünə canlı lövhə actor-u, canlı sayğac və ya canlı multicast əlavə edilmir. Açıq mühit/işıq kimi matç sirri daşımayan statik səhnə yerli yüklənə bilər.

Listen server sahibi onsuz da bütün server vəziyyətinə nəzarət edir; tamaşaçı dizaynı dəyişdirilmiş host proqramının ədalətini təmin etmir. Səkkiz tamaşaçı tavanı host-un upload-u və mobil cihazın yükü ölçüləndən sonra aşağı salına bilər. Oyunçu trafiki həmişə daha yüksək prioritetdə qalır.

## Cloudflare: ayrıca viewer kanalı

Yeni spectator ticket/snapshot/WSS girişləri oyunçunun `join`, `action`, `ticket`, `/snapshot` müqaviləsindən ayrılır. Adlar hələ API deyil; implementasiyada ayrıca `spectator-ticket`, `spectator-snapshot`, `spectator-ws` müqaviləsi və `role: spectator` yoxlaması tələb olunur.

Edge hesabı və tamaşaçı grant-ını yoxlayır, müştərinin daxili `x-user`/rol başlığını etibarlı saymır və DO-ya yalnız özü yaratdığı təsdiqlənmiş konteksti ötürür. DO grant-ı matç, session instance, rol, istifadəçi, siyasət və son istifadə vaxtı ilə yenidən bağlayır. Oyunçu ticket-i spectator endpoint-də, spectator ticket-i oyunçu endpoint-də qəbul olunmur.

Viewer attachment-i ayrı discriminated tip olmalıdır. Oyunçu sessiyasını əvəz edən mövcud `sessions(user)` yazısı tamaşaçı üçün istifadə olunmur; rol və viewer sessiyası ayrıca namespace/cədvəldə saxlanır. Köhnə viewer bağlantısını bağlamaq oyunçu WSS sessiyasını supersede etməməlidir. Əsas fanout əvvəlcə attachment roluna görə qapalı şəkildə şaxələnir: spectator üçün `privateState()` və `private_snapshot` yoluna keçid olmur. Naməlum və ya köhnə uyğunsuz attachment rədd edilir.

Tamaşaçı mesajları yalnız öz limitli ping/resume/public-snapshot tələbləri ola bilər. `parseEnvelope()` və `mutate()` oyunçu komandalarına düşən fallback tamaşaçı üçün yoxdur. `join_match`, `select_seat`, `set_ready`, gediş, pass, səsvermə, davam et, reaksiya və hədiyyə göndərişi dərhal rədd edilir. Oyunçu ack-ları, move id-ləri, request receipt-ləri, `MAX_RECEIPTS`, gameplay revision, finalization və coin/XP hesabatı dəyişmir. Viewer üçün sequence gameplay revision-dan ayrıdır.

Viewer ticket-ləri, lease-ləri, rate limit-ləri və egress büdcəsi oyunçu büdcəsindən ayrılır. Qəbul/yenidən qoşulma saxlaması sərhədlidir; tamaşaçı açmaq player roster-ə əlavə, `touchActivity()` və ya matçın inactivity TTL uzadılması demək deyil. Pilotun dayandırılması spectator request-i ilə oyun taymerlərini resume etməməlidir. Match/room bağlananda viewer də bağlanır.

Gecikmə növbəsi DO hibernation zamanı itirilməsin deyə kiçik, vaxtı məhdud açıq ring jurnalında saxlanıla bilər. Mövcud tək alarm üçün növbəti iş vaxtı gameplay deadline, ictimai buraxılma və təmizləmə vaxtlarının minimumudur; eyni vaxtda hazır olan viewer-lər bir batch-də buraxılır. Hər viewer üçün ayrıca alarm/polling dövrü yaradılmır. Gameplay deadline işi üstün tutulur və spectator işi oyun vaxtını dəyişmir.

## Gecikmə və kənardan yardım riski

Tək tamamlanmış gediş gecikməsi kiçik müşahidə fərqi yaradır, amma kənardan məsləhət/collusion üçün etibarlı sərhəd deyil. Bir gediş çox tez baş verə bilər və növbəti oyunçunun qərar pəncərəsi hələ açıq qalar. Gizli əl heç vaxt göstərilməsə də, açıq lövhə, keçid və vaxt məlumatı canlı yardım üçün istifadə oluna bilər.

Turnir üçün təklif olunan standart buraxılma qaydası: hadisə serverdə tamamlanmış gediş sərhədinə aid olmalı və onun qeydə alındığı vaxtdan **ən azı 30 saniyə** keçməlidir. Hər iki şərt ödənmədən həmin yeni açıq vəziyyət verilməz. Siyasət daha yüksək riskli turnirdə 60 saniyəni seçə bilər; 30–60 saniyə də insan ünsiyyətini tam dayandırdığı barədə zəmanət deyil. Ən sərt tədbir təşkilatçının yalnız matç bitəndən sonra yayıma icazə verməsidir.

Son buraxılmış vəziyyət görünməyə davam edir; dərhal ən son matç görüntüsünə keçilmir. Pass/auto-move həmin tamamlanmış sərhədlərə daxildir. Əl və matç nəticəsi, reaksiyalar, hədiyyələr və nəticə səsi də aid olduqları proyeksiya ilə eyni gecikməni daşıyır. Gedişdənkənar ictimai hadisə üçün də minimum vaxt yoxlanır; o, daha yeni gameplay cursor-unu açıqlamır.

Viewer UI gecikdirilmiş server vaxtı əsasında sayğac çəkir və “30 saniyə gecikmiş yayım” kimi aydın göstərici verir. Canlı rəqəm və ya real vaxtda dəyişən turn göstəricisi gecikməni deşməməlidir. Turnirin delay siyasəti matçdan əvvəl sabitləşdirilir; davam edən matçda gecikməni azaltmaq təklif edilmir. Matç sonu da yığılmış delay aradan qaldırılmadan göstərilir.

## Turnirə tamaşaçı kimi qoşulma

Turnir ekranında ayrıca “İzlə” əməliyyatı nəzərdə tutulur. Nəticə və ya turnir identifikatoru bilinməsi özlüyündə izləmə hüququ vermir. Backend hesabın etibarlılığını, turnirin görünürlüyünü, təşkilatçının spectator siyasətini, ban/limitləri, uyğun build/protocol-u və matçın həqiqi aktiv session/instance əlaqəsini yoxlayır. Xüsusi şərhçi/təşkilatçı istisnası varsa, ayrıca server icazəsi kimi təsvir olunmalıdır.

Təklif edilən ayrıca admission RPC-si qısaömürlü, bir dəfə işlənən `spectator` grant-ı qaytarır; bu, mövcud `MatchJoin` RPC-sinin artıq işləməsi barədə iddia deyil. Grant daxilində rol, hesab subyekti, matç/session/instance, seçilmiş delay siyasəti, expiry və nonce bağlanır. Başlanğıc tövsiyə admission üçün 60 saniyə TTL, açıldıqdan sonra isə maksimum 5 dəqiqəlik, yenidən icazə yoxlanan viewer lease-dir. Logout, ban, icazənin ləğvi və session dəyişməsi bu sessiyanı bağlayır.

Aktiv həmin matçın təyin olunmuş oyunçusu eyni hesabla əlavə spectator sessiyası açmamalıdır. Bu məhdudiyyət başqa hesab/telefonla əməkdaşlığı aradan qaldırmır; vaxt gecikməsi ona görə ayrıca lazımdır. Oyunçu reconnect bileti, assigned roster sətri, komanda təyinatı və şifrəli oyunçu travel məlumatı dəyişmir. Viewer üçün ayrıca şifrəli nəqliyyat icazəsi hazırlanmalıdır; oyunçunun encryption token-i təkrar istifadə olunmur.

Menyu və bracket keçidi yalnız adi matç/turnir identifikatorunu daşıya bilər. Paylaşılan keçiddə auth bearer, one-use grant, WebSocket ticket, şifrələmə açarı və ya real işlək credential olmur. İstifadəçi keçidi açdıqdan sonra hesabı ilə yeni grant istəyir. Credential diskə, screenshot-a və log-a yazılmır. Bu sənəddə real credential daşıyan URL nümunəsi yoxdur.

Adi dost otağında da ayrıca host opt-in və spectator grant tələb olunur; dostluq və otaq kodu avtomatik oyunçu qəbuluna çevrilmir. İnternet üçün ilkin təklif autentifikasiya olunmuş hesablardır; autentifikasiyasız LAN viewer rejimi bu mərhələyə daxil deyil. Listen host-a backend service secret vermədən grant yoxlama mexanizmi, məsələn broker-in imzaladığı qısaömürlü və açıq açarla yoxlanan icazə, ayrıca qurulmalıdır.

Sosial hədiyyə üçün listen server-də etibarlı SQL roster/ödəniş bağlanması hazırda təmin edilmədiyindən bu axın orada bağlı qalır. Tamaşaçı admission-ı bu məhdudiyyəti həll etmir və hədiyyə ödənişi hüququ vermir. Açıq təsdiqlənmiş görünüş varsa göstərilə bilər; viewer-dən coin RPC-si və ya hədiyyə recipient xəritəsi tələb olunmur.

## Yenidən qoşulma və sərhədli saxlanma

Tamaşaçı reconnect ayrıca viewer lease/grant-ı yenidən yoxlayır və yalnız öz açıq cursor-unu təqdim edir. Bu cursor oyunçu seat/reconnect biletinə çevrilmir. Serverin buraxdığı ən son sequence yuxarı həddir; müştərinin gələcək sequence göndərməsi canlı snapshot almağa imkan vermir. Müştəri matç/session instance dəyişibsə əvvəlki stream-i tam bağlayır.

Təklif: maksimum **120 saniyəlik ümumi açıq ring**, otağa bir nüsxə; viewer üçün ayrıca bütün tarix saxlanmır. 60 saniyə gecikmə və qısa bağlantı qırılması bu pəncərəyə sığa bilər. Köhnə cursor ring-dən çıxıbsa yalnız həmin an **artıq buraxılmağa icazəli** ən yeni tam snapshot verilir. Canlı snapshot, private snapshot və vaxtı hələ çatmamış nəticə verilmir. Təkrar animasiyalar sequence ilə deduplikasiya edilir; gecikmiş reaksiya spamı toplu replay edilmir.

Yavaş viewer üçün maksimum 64 KiB göndərilmə növbəsi və qısa yazma timeout-u təklif olunur. Hədd keçəndə ara deltalara qoşulmuş köhnə animasiyalar atılıb təhlükəsiz tam snapshot-a qayıtmaq olar; yenə çatdıra bilməyən viewer bağlanır. Oyunçu ack-ını gözlətmək, bütün otağı bloklamaq və ya sınırsız queue yaratmaq olmaz. Reconnect zamanı dərhal 120 saniyəlik tarixi sürətlə tökmək əvəzinə ən yeni buraxılmış snapshot seçilməsi ilkin sadə seçimdir.

## İlkin yük hesabı və limitlər

Bu bölmədəki ədədlər **fərziyyədir, benchmark və ya provayder qiyməti deyil**. UE actor replikasının həqiqi paket ölçüsü və Worker WSS sıxılması ayrıca ölçülməlidir. Hesab yalnız kiçik public feed üçündür; 3D asset yüklənməsi, normal dörd oyunçunun trafiki, TCP/UDP yenidən ötürməsi və proses yaddaşı daxil deyil.

Orta hesab üçün hər viewer-ə saniyədə iki 512 bayt delta, hər 10 saniyədə bir 4096 bayt tam snapshot və saniyədə orta 0,5 ədəd 128 bayt sosial hadisə fərz edək:

- Delta: `2 × 512 = 1024 bayt/s`.
- Snapshot: `4096 / 10 = 409,6 bayt/s`.
- Sosial hadisə: `0,5 × 128 = 64 bayt/s`.
- Cəm: `1497,6 bayt/s`; şərti 30% nəqliyyat əlavə payı ilə `1946,88 bayt/s`, yəni təxminən **1,90 KiB/s/viewer**.
- Listen otağında 8 viewer: təxminən **15,2 KiB/s əlavə upload**. Dedicated və ya CF otağında 32 viewer: təxminən **60,8 KiB/s əlavə çıxış trafiki**.
- 32 viewer-in 20 dəqiqə izləməsi bu fərziyyələrlə təxminən **71,3 MiB/otaq** çıxışdır. 50 eyni dolu otaq olsaydı spectator hissəsi təxminən **2,97 MiB/s** çıxış edərdi; mövcud pilotda 50 otağın aktiv olması barədə iddia deyil.

Sosial tezlik, reconnect burst-ü, böyük xülasə və JSON/UE overhead real yükü artıra bilər. 512/4096 ölçüləri maksimum deyil, bu hesabın orta fərziyyəsidir. İlkin müqavilə üçün sıxılmamış tam snapshot-a 8 KiB, delta/hadisəyə 2 KiB sərt sərhəd, viewer başına orta 2 KiB/s və 8 KiB qısamüddətli burst büdcəsi təklif olunur. 32 viewer üçün bu, nominal 64 KiB/s public egress büdcəsidir. Hədlər real ölçməyə görə dəyişməlidir; oyunçunun paketini atmaqla spectator büdcəsi qorunmur.

120 saniyəlik ring üçün yuxarıdakı fərziyyələr: `240 × 512 = 122880` bayt delta, `12 × 4096 = 49152` bayt snapshot, `60 × 128 = 7680` bayt sosial məlumat; cəm **179712 bayt**, təxminən **175,5 KiB/otaq** xam məlumatdır. İndeks/obyekt/serializasiya üçün şərti ikiqat payla təxminən **351 KiB/otaq** nəzərdə tutmaq olar. 32 viewer üçün 64 KiB queue tavanları ayrıca ən pis halda **2 MiB** edir. Buna socket/runtime, mövcud engine vəziyyəti və SQL/proses overhead əlavə olunur; bunlar yaddaş zəmanəti deyil.

İlkin qoruyucu seçimlər: viewer başına bir aktiv sessiya, ayrı qəbul/yenidən qoşulma tezlik həddi, 15 saniyədən tez olmayan heartbeat, sorğu ilə snapshot üçün ayrıca məhdudiyyət, 8/32/32 otaq tavanı və ümumi deployment viewer tavanı. Gameplay üçün olan rate limiter və receipt büdcəsi spectator-la paylaşılmır. Host zəifdirsə yeni tamaşaçı qəbulunu dayandırmaq və ya onların yeniləmə tezliyini azaltmaq olar; artıq oynayanları çıxarmaq olmaz.

## Tətbiqdən əvvəl tələb olunan yoxlamalar

1. UE raw network capture və client obyekt yoxlaması: viewer heç bir opponent `PrivateHand`, `OwnerRevision`, `RemainingTiles`, istifadəçi UUID-si və credential almır. Adi GameState/PlayerState relevance və multicast bypass-ı ayrıca yoxlanır.
2. Worker üçün canary private tile/token sahələri həm canlı match state-ə, həm köhnə persisted `lastRound` içərisinə yerləşdirilir. Viewer snapshot, delta, xülasə, sosial frame və xəta cavabının heç birində canary çıxmamalıdır. Tipi pozulmuş numeric/nested sahələr də sınağa daxildir.
3. Hər iki istiqamətdə rol ticket-i qarışdırmaq, expiry, bir dəfə istifadə, logout, ban, köhnə instance və gələcək cursor rədd edilir. Tamaşaçı bütün player action növlərini göndərir; seat, timer, revision, receipt, gameplay ack və mükafat sayı dəyişməz qalır.
4. Turnir clock-u sərhədlərində 29,999/30,000 saniyə, ardıcıl sürətli və uzun gediş, pass, auto-move, əl sonu, hədiyyə/reaksiya və reconnect snapshot-ı yoxlanır. Ən yeni gələn viewer də eyni delay-i gözləyir.
5. 8/32 dolu viewer, 33-cü viewer, bütün viewer-lərin eyni vaxtda reconnect-i, yavaş socket və queue dolması ilə dörd real oyunçunun gediş/gecikmə göstəriciləri ölçülür. Oyunçu reconnect-i viewer queue-sundan prioritetli qalır.
6. DO hibernation/eviction, alarm yenidən başlama, park/resume, inactivity expiry və matç bağlanması spectator-ın taymerləri və nəticə göndərişini dəyişmədiyini göstərməlidir.
7. Portrait/landscape, Android geri düyməsi, göstərilən delay, təhlükəsiz loading vəziyyəti və yalnız açıq board təqdimatı real render və fiziki cihazda yoxlanmalıdır.

## HƏLƏ YOXLANMAYIB

Tamaşaçı protokolu, qəbul RPC-si, UE replication filtri, viewer UI, Worker spectator sockets və gecikmə jurnalı **yazılmayıb**. 8/32/32 tutum, trafik, CPU, mobil host upload-u, DO alarm xərci, yaddaş və kənardan yardımın azalması ölçülməyib. Production Supabase/Cloudflare dəyişdirilməyib və bu dizayn üçün build/test icra olunmayıb. Fiziki Android yoxlaması aparılmayıb.
