# Codex UI pass 2 nəticəsi — 2026-11-24

A → B → C → D → E ardıcıllığı ilə tətbiq edildi. UnrealBuildTool, build, Unreal automation testləri və commit işlədilmədi. Aşağıdakı yoxlamalar mənbə kodu üzrədir; kompilyasiya və render nəticəsi kimi təqdim edilmir.

Yalnız tapşırığın icazə verdiyi 10 source/header faylı və bu hesabat yazıldı. `DominonlineAccountWidget.h` və `DominonlineRewardPreviewPanel.h` dəyişməyə ehtiyac olmadı. Digər agentlərin mövcud/paralel dəyişikliklərinə toxunulmadı.

## A — Mağaza

### DominonlineInventoryWidget.cpp

- Əsas panel `MakeGlass(Strong)`, kartlar `MakeGlass(Panel)`, alış/hədiyyə forması `MakeGlass(Strong)` oldu. Şüşə border-lərə `SetBrush` çağırılmır.
- Başlıq `MakeScreenHeader`, solda geri oxu, sağda kiçik Ghost `Yenilə` düyməsidir.
- Üst sıra `MakeSegmentedTabs` ilə yaradılan üç real düymədən ibarətdir: Mağaza, Əşyalarım, Hədiyyələr. Göndərilən/Gələn düymələri yalnız Hədiyyələr daxilində görünür. Mövcud `View` 0/1/2/3 mənaları və SentView/ReceivedView sorğuları saxlanılıb; Hədiyyələr giriş düyməsi mövcud ReceivedView hərəkətindən istifadə edir.
- Səviyyə/XP solda `TextDim`, balans sağda Gold chip-dir. Ad önizləməsi və name renderer saxlanılıb.
- Kateqoriyalar üfüqi scroll-da bir sıradır; seçilmiş düymələr mint kənarlıdır.
- Əşyalar `UWrapBox` daxilində portretdə 2, landşaftda 3 sütunlu şüşə kartlardır. İkon, H2 ad, rarity chip, qiymət və sahiblik məlumatı, Primary Al, tooltip-i Hədiyyə olan Plus ikonlu Ghost hərəkəti mövcuddur. Geyinilmiş kart mint kənarlı və Success tokenləri ilə Geyinilib chip-lidir.
- Yeni rarity sabitləri namespace-dədir; rarity rəngi yalnız chip-dədir. Kart seçimi rarity rəngindən asılı deyil.
- Scroll content 8 vahid padding alır. Kartlar 272/360 en + hər tərəfdə 8 padding ilə 576/1128 wrap eninə yerləşir.
- EnterPanel açılış/formanın dəyişməsi, Stagger isə dolu siyahının ilk təqdimatı və görünüş/kateqoriya dəyişməsi üçündür. Adi refresh-də təkrarlanmır.
- Saxlanan adlar: əvvəlcədən açıq `FName` verilmiş inventory widget-i yox idi. `UDominonlineCosmeticActionButton` növü, Configure/HandleAction, action payload-ları, bütün ForTest metodları dəyişməyib. Cards child sayı əvvəlki kimi bir bölmə etiketi + hər əşya üçün bir uşaqdır.
- Hex: 3 köhnə `Color(TEXT(...))` istifadəsi çıxarıldı; həmin 3 icazəli rarity rəngi namespace-də adlı sabitlərə köçürüldü.
- Risk/build baxışı: 720×1280 və 1280×720-də uzun ad/təsvir, üç hərəkətli sahib olunan əşya, hədiyyə history və modal açıq halda rotasiya yoxlanmalıdır. Review-də tapılan köhnə wrap eninin modal/history-yə daşınması düzəldildi: en bütün early-return-lərdən əvvəl yenilənir.

### DominonlineInventoryWidget.h

- Adsız struktur Cards konteyneri tələb olunan grid üçün `UVerticalBox` əvəzinə `UWrapBox` oldu; testlə axtarılan adlı widget növləri dəyişmədi. Header-ə `Components/WrapBox.h` əlavə edildi, çünki mövcud friend testləri Cards üzərində birbaşa metod çağırır.
- CoinBalance, GiftNavigation və yalnız görünüş animasiyasını izləyən state əlavə edildi. View/modal/gameplay state mənaları saxlanılıb.
- Hex: 0. ForTest blokları dəyişməyib. Build-də mövcud Master105Guest friend accessor-ları və InventoryLive child-count testləri yoxlanmalıdır.

## B — Hesab / profil / giriş

### DominonlineAccountWidget.cpp

- Auth və utility formaları Strong glass, profil başlıq kartı Panel glass oldu. Başlıqlar MakeScreenHeader, əsas giriş düyməsi Primary-dir; seçimlər mint StyleTile istifadə edir.
- StyleAccountInput artıq ortaq Input() üslubunu tətbiq edir və mövcud font/padding/foreground-u saxlayır.
- AuthBackgroundBlur eyni ağac mövqeyində, AuthScroll-un valideyni olaraq qaldı. Blur söndürüləndə strength 0-dır; arxada GlassFillStrong brush və low-quality fallback brush var. Blur/content gizlədilmir. CVar vəziyyəti Refresh-də yenidən oxunur.
- Google rəngləri GoogleWhite, GoogleHover, GooglePressedFill, GoogleInk adlı namespace sabitlərinə çıxarıldı; rəsmi Google texture və auth delegate-i saxlanılıb.
- Profilin avatar/ad/səviyyə quruluşu saxlanılıb; statistika passiv, chevron-suz MakeListRow məzmunu daxilindədir. Profil hərəkətləri MakeListRow ilə qurulur; destructive hərəkət Danger üslubundadır. XP vurğusu mint-dir.
- Düymələrə press feedback, formalara keçiddə EnterPanel əlavə edildi. Utility animasiyası hər profile refresh-də yenidən başlamır.
- Saxlanan ad/növlər: AuthBackgroundBlur — UBackgroundBlur; ProfileAccountShortcut və ProfileSettingsShortcut — UButton. Giriş, OTP, parol, qonaq rejimi, Google, logout/delete callback-ləri və bütün ForTest metodları dəyişməyib.
- Rəng sayımı: HEAD-də 17 `Color(TEXT(...))` çağırışı vardı, hamısı tokenlərə keçirildi. Bundan əlavə 1 inline FLinearColor seçim rəngi tokenlə əvəz edildi; 3 Google numeric rəngi adlı brend sabitlərinə çıxarıldı. Tapşırıqda deyilən 21 inline rəng sahəsi belə əhatə olundu.
- Risk/build baxışı: blur 0/1, Google hover/pressed, uzun profil adı, utility scroll, OTP və Android klaviaturası ilə görünmə/fokus testləri. BackgroundBlur setter-ləri quraşdırılmış UE 5.8 header-ində yoxlanıb.

### DominonlineAccountWidget.h

- Dəyişməyib. Hex: 0. Mövcud widget property-ləri, delegate-lər və test API-si saxlanılıb.

## C — Dostlar

### DominonlineSocialWidget.cpp

- Əsas panel Strong glass; geri düyməsi solda saxlanılıb, başlıq MakeScreenHeader-dir.
- Dost sətirləri MakeListRow ikon/ad/status/trailing quruluşundan istifadə edir. Sətir özü passiv glass kartdır: daxili action düymələri başqa clickable düymənin içinə qoyulmur. Portretdə hərəkətlər ayrıca alt sıraya keçir.
- Status TextDim, tab seçimi mint, scroll content padding 8-dir. İlk dolu siyahı/tab dəyişikliyi Stagger alır.
- SocialInviteBanner Raised glass + mint accent rim-dir; yeni invite ID gələndə EnterPanel oynayır, 1 saniyəlik expiry refresh-i animasiyanı təkrarlamır.
- Saxlanan ad/növlər: SocialBack, SocialAdd, SocialFriendsTab, SocialRequestsTab, SocialInviteJoin — əvvəlki UDominonlineSocialActionButton; SocialScroll — UScrollBox; SocialRows — UVerticalBox; SocialDisplayName — UEditableTextBox. SocialInviteBanner UBorder alt sinfi olan UDominoGlassBorder-dir. Action/payload, exact-name input və fokus/scroll saxlanma məntiqi dəyişməyib.
- Hex: 3 yerli rəng istifadəsi çıxarıldı, tokenlərlə əvəz edildi.
- Risk/build baxışı: Social.Widget.ResponsiveAndInput, BackKeys, RowActions və SocialVisual testləri; uzun istifadəçi adları və portret action sətirləri.

### DominonlineSocialWidget.h

- Yalnız AnimatedTab/AnimatedInvite presentation state-i əlavə edildi. Hex: 0. Mövcud test friend-ləri və action subclass-ları saxlanılıb.

## D — Turnirlər

### DominonlineTournamentWidget.cpp

- Strong kök panel, Panel siyahı kartları, Raised bracket kartları, MakeScreenHeader tətbiq edildi.
- Aktiv status Gold, gözləyən status Neutral chip-dir. Təsdiqlənmiş details snapshot-da qeydiyyat Success tokenli chip ilə göstərilir. Siyahı modelində bRegistered olmadığı üçün qeydiyyat vəziyyəti təxmin edilmir.
- Öz bracket matçı mint kənarlıdır; qalib tərəf Success rənglidir. Sadəcə ətraflı baxış açan düymə Secondary-dir.
- Bütün action düymələrində press feedback var. Siyahı/view/filter/selected dəyişəndə Stagger tətbiq olunur. Adi poll refresh və mövcud formaların input-preservation early-return-ləri saxlanılıb.
- Admin inputları əvvəlki Input() helper-indən istifadə etməyə davam edir. Scroll content padding 8-dir.
- Header geri düyməsi yalnız mövcud Act("back") hərəkətinə yönləndirən BackFromHeader presentation callback-i ilə işləyir.
- Saxlanan adlar: əvvəlcədən açıq adlı tournament widget-i yox idi. Dinamik action düymələri UDominonlineTournamentActionButton olaraq qaldı. Text/Button/Details metodlarında dəyişikliklər görünüş üçündür; əməliyyat, polling, form save, field/choice və ForTest məntiqi dəyişməyib.
- Hex: 4 yerli Color(TEXT(...)) istifadəsi çıxarıldı.
- Risk/build baxışı: admin draft inputlarının refresh/rotasiyada qalması, routing controls, bracket match action-ları və Tournament Live/Operations/Match testləri. ScopeExit include-u əlavə edilib.

### DominonlineTournamentWidget.h

- AnimatedView state-i və BackFromHeader UFUNCTION əlavə edildi. Hex: 0. Mövcud test blokları dəyişməyib.

## E — Mükafatlar

### DominonlineRewardWidget.cpp

- MatchRewardFrame və XP/Coin kartları Strong glass + GoldGlow 1.5 accent rim-dir. Başlıq MakeScreenHeader, Normal claim Primary, Close Ghost olaraq qalır.
- Açılışda EnterPanel, bütün düymələrdə press feedback, scroll content-də 8 padding tətbiq edildi.
- Coin CountUp yalnız event/məbləğ dəyişəndə başlayır. Müsbət məbləğlər 1-dən sayılır: mövcud +1 receipt-in dərhal oxunması və testləri saxlanır. Ortaq CountUp int32 olduğu üçün daha böyük int64 məbləğlər animasiyasız, dəqiq server rəqəmi ilə göstərilir. Culture dəyişikliyi sayğacı yeniləyir.
- Developer preview-nun mövcud UpdatePreviewAnimation rutini dəyişməyib; live counter ilə yarışmır.
- Saxlanan ad/növlər: MatchRewardFrame, XPRewardCard, CoinRewardCard — UBorder alt sinfi glass border; ResultScroll — UScrollBox; RewardFooter — UVerticalBox; RewardCards — UHorizontalBox. Claim/ad/retry/close, preview hərəkətləri və ForTest metodları dəyişməyib.
- Hex: əvvəl 0, sonra 0.
- Risk/build baxışı: pending/claimed +1 card testləri, böyük coin dəyərləri, culture dəyişikliyi, reduce-motion, developer preview replay və result kartının iki orientasiyada hündürlüyü.

### DominonlineRewardWidget.h

- Yalnız AnimatedEvent/AnimatedCoins presentation state əlavə edildi. Hex: 0. Test API-si dəyişməyib.

### DominonlineRewardPreviewPanel.cpp

- Strong glass + GoldGlow 1.5 rim, MakeScreenHeader, EnterPanel, press feedback və wrap edən düymə mətni əlavə edildi.
- Məzmun scroll-a keçirildi ki, başlıq və beş preview hərəkəti 660×510 paneldən daşmasın. Scroll content 8 padding alır.
- PreviewVictory/Defeat/LevelUp/Reset/Close funksiyaları dəyişməyib. Əvvəlcədən açıq adlı widget yox idi.
- Hex: əvvəl 0, sonra 0. Build-də WITH_EDITOR && !UE_BUILD_SHIPPING guard-ları və bütün preview düymələrinin scroll ilə əlçatanlığı yoxlanmalıdır.

### DominonlineRewardPreviewPanel.h

- Dəyişməyib. Hex: 0. Public/protected API saxlanılıb.

## Lokal API uyğunlaşdırmaları

- Faktiki EChipTone API-sində Success yoxdur. Inventory və tournament daxilində MakeChip(Neutral) yaradılıb, adi UBorder chip-i SuccessFill/Success tokenləri ilə üslublandırılıb. Shared kit dəyişdirilməyib.
- MakeListRow məzmunu social və profil statistikasında passiv karta köçürülür; əlavə iç-içə clickable sahə yaradılmır.
- MakeChip/MakeScreenHeader output-ları əvvəl lokal raw pointer-ə alınır, sonra TObjectPtr property-yə yazılır.
- Yeni kit/glass/motion və uyğun komponent include-ları yoxlanılıb. WrapBox və BackgroundBlur setter-ləri yerli UE 5.8 header-ləri ilə tutuşdurulub.

## Aparılmış yoxlamalar

- İcazəli source/header fayllarında `git diff --check`: uğurlu, whitespace xətası yoxdur.
- Altı .cpp üzrə dəyişən metodların siyahısı yoxlanıldı: yalnız nəzərdə tutulan presentation/build/refresh metodları dəyişib; mövcud business action metodları və bütün ForTest metodları eynidir.
- Altı header üzrə mövcud WITH_DEV_AUTOMATION_TESTS blokları mətn səviyyəsində dəyişməyib.
- Altı .cpp üzrə delimiter balansı, zədələnmiş mətn literal-ları və qalan Color(TEXT(...)) istifadəsi yoxlanıldı: uğurlu.
- Kart eni hesablaması: 2 × (272 + 16) = 576; 3 × (360 + 16) = 1128. Modal/history-dən əvvəl wrap eninin yenilənməsi yoxlanıldı.
- Read-only reviewer bir konkret rotasiya problemi tapdı; yuxarıda göstərildiyi kimi düzəldildi və update ordering yenidən yoxlanıldı.

Kompilyasiya, Unreal automation suite və 720×1280 / 1280×720 render QA hələ Opus tərəfindən edilməlidir. Bu hesabat testlərin runtime-da keçdiyi iddiasını etmir.
