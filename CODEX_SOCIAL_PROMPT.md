# Codex — Sosial sprint: tez reaksiyalar, dostlar, masada hədiyyə, birgə oyun

Dominonline, UE 5.8, C++, `D:\Games\Unreal Projects\Dominonline`. Başlanğıc: `d9e3e16` və işçi qovluqdakı commit olunmamış dəyişikliklər. Əvvəlcə bunları oxu: `TABLE_PROPS_V1.md` (Faza C), `TABLE_PROPS_B_REPORT.md` (loadout hər iki onlayn yolla necə gedir), `GIFTING_FOUNDATION.md`, `ECONOMY_FOUNDATION.md`.

Paralel olaraq Claude başqa işlər görür: matç uzunluğu, blits, onboarding, statistika, gündəlik bonus, nailiyyətlər, reytinq, tapmaca, kampaniya, son daşın vurulması, mövsümi tədbirlər, təkrar izləmə. Fayl sərhədlərinə ciddi əməl et (aşağıda).

## Hazır hook-lar (Claude yaradıb, indi sənindir)

| Fayl | Nə edir |
|---|---|
| `DominonlineSocialSubsystem.h/.cpp` | Boş `ShowFriends()`. Menyuda Dostlar paneli → **Dostlarım** düyməsi bunu çağırır. |
| `DominoQuickReactionWidget.h/.cpp` | Boş widget. Çayxana HUD-u onu bütün canvas boyu, masa və seat panellərinin üstündə, oyun menyusunun altında yerləşdirir. Görünüş `SelfHitTestInvisible`-dır, toxunmanı yalnız sənin hit-testable etdiyin uşaqlar tutur. `ConfigureForHud(Hud)` bir dəfə çağırılır. Seat paneli: `Hud->GetSeatPanelForSocial(AbsoluteSeat)`, klassik layout-da null qaytarır. |
| `DominoTextCatalogSocial.inl` | Boş. Bütün yeni mətnlərin bura gedir, formatı `DominoTextCatalog.inl` ilə eynidir. `DominoText.cpp` onu artıq include edir. |
| `DominoSeatLobbyWidget.cpp` sonunda `HandleLobbyFillBotsClicked()` | Boş handler. Header-də `LobbyFillBotsButton` və UFUNCTION hazırdır. Düyməni `BuildSeatSelectionLobby`-də yarat (bu fayl sənindir). |
| `UDominonlineAccountSubsystem::SendSocialRequest(Kind, Body, Completion)` | Supabase RPC çağırışı. `EDominonlineAccountRequest`-ə bu növlər əlavə olunub: `FriendsList`, `FriendRequest`, `FriendRespond`, `FriendRemove`, `PresenceTouch`, `RoomInviteSend`, `RoomInviteList`, `RoomInviteAccept`, `TableGiftSend`. Yolları `DominonlineAccountServices.cpp`-dədir və aşağıdakı RPC adlarına uyğundur. Account fayllarını dəyişmə. RPC adını dəyişmək lazım olsa, hesabatda yaz. |

## Tapşırıqlar (bu sıra ilə)

### R1. Tez reaksiyalar
1. 8 sabit reaksiya. Sərbəst mətn olmayacaq, hər reaksiya `uint8` id-dir: "Afərin!", "Tez ol", "Sağ ol, ortaq", "Bu nə idi?", "Uğurlar!", "Hə, hə…", "Gözəl gediş", bir də stəkanı nəlbəkiyə vurmaq (ikon və səs).
2. UI `UDominoQuickReactionWidget`-dədir. Kiçik dəyirmi düymə əl panelinin sağ üstündə, portrait və landscape-də əl daşlarını örtməməlidir. Toxunanda 8 seçimli panel açılır. Göndərəndən sonra 3 saniyə düymə soyuyur. Reaksiya göndərənin seat panelinin yanında 2.5 saniyə qabarcıq kimi görünür. Öz reaksiyan da görünür.
3. Panelin altında "Reaksiyaları gizlət" seçimi var. Yerli seçimdir, `GGameUserSettingsIni`-də saxlanır. Rəqibin qabarcığına uzun basanda həmin oturacaq bu matç üçün səssizləşir.
4. **Şəbəkə, hər iki yol.** Qayda `TABLE_PROPS_B_REPORT.md`-dəki kimidir: seat-in public state-i hansı yolla gedirsə, reaksiya da o yolla getməlidir.
   - **UE (UDP, dedicated, LAN, dost otağı):** `ADominoPlayerState` Server RPC. Server oturacağı və tezliyi yoxlayır: hər oturacaq üçün 2 saniyədə 1, 30 saniyədə 5 reaksiya. Artıq olanlar səssizcə atılır. Sonra o biri klientlərə çatdırılır.
   - **Cloudflare:** `src/protocol` + `src/match`-da yeni mesaj növü. Worker üzvlüyü və eyni tezlik limitini yoxlayır, otaq üzvlərinə yayır. Reaksiya gameplay revision-a, receipt limitinə, növbəyə və gözləyən gedişə təsir etməməlidir. Köhnə klient naməlum mesajı səhvsiz keçməlidir. Bunu test et.
5. Reaksiya gələndə həmin oturacağın 3D personajı uyğun üz ifadəsini göstərir (`DominoCharacterPresentation`, ifadələr artıq var).
6. Kompüterə qarşı oyunda botlar arabir reaksiya verir: ortaq əli bağlayanda "Afərin!", rəqib keçəndə "Hə, hə…". Hər bot hər əldə ən çox 1 dəfə. Bu, yalnız klientdə presentation state dəyişikliyinə görə edilir, `DominoGameMode`-a ehtiyac yoxdur.
7. Səs: `UDominoPresentationAudio`-nun public getter-ləri ilə (`IsSoundEnabled`, `GetUIVolume` və s.) səs səviyyəsinə hörmət et. Faylı dəyişmə. Səs faylı lazımdırsa, `Content/Audio/Social/`-a qoy və mənbəyini və lisenziyasını `THIRD_PARTY_ASSET_CREDITS.md`-ə yaz. Sintez etmək də olar.

### S1. Dostlar və otağa dəvət
1. **Supabase migration** (`supabase/migrations/20261105xxxxxx_social_friends.sql`):
   - `friendships`: requester, addressee, status `pending/accepted`, created_at. RLS aktivdir, yalnız iştirakçılar görür.
   - RPC-lər: `send_friend_request(target_display_name)`, `respond_friend_request(id, accept)`, `remove_friend(id)`, `list_friends()`.
   - `list_friends()` qaytarır: ad, səviyyə, onlayn statusu, istək istiqaməti.
   - Onlayn statusu: `touch_presence()` tətbiq açıq olanda 60 saniyədən bir çağırılır. Son 2 dəqiqə ərzində görünən oyunçu onlayn sayılır.
   - `room_invites`: from, to, room_code, expires_at (10 dəqiqə). RPC-lər: `send_room_invite(friend_id, room_code)`, `list_my_invites()`, `accept_room_invite(id)`.
   - `accept_room_invite` otağa parolsuz qoşulmaq üçün `join_friend_room`-un verdiyi grant-ı qaytarmalıdır. Dəvət parol yoxlamasını əvəz edir. `player_hosted_friend_rooms` migration-una bax.
   - Limitlər: 200 dost, 20 gözləyən göndərilmiş istək, saatda 30 dəvət. Özünə istək göndərmək olmaz. Admin hesabları da adi oyunçu kimidir.
   - Hesab silinəndə dostluqlar və dəvətlər də silinməlidir (`self_service_account_deletion` migration-una bax).
2. **Klient:** `UDominonlineSocialSubsystem` + yeni `UDominonlineSocialWidget` sheet. Nümunə: `UDominonlineTournamentSubsystem::Show` (`CreateWidget` → `AddToViewport(180)`).
   - Sheet-də iki tab var: Dostlar və İstəklər.
   - Yuxarıda ad ilə dost əlavə etmək sahəsi var.
   - Hər dost sətrində: ad, səviyyə, onlayn nöqtəsi, **Dəvət et** və **Sil**. **Dəvət et** yalnız mən dost otağı açmışamsa aktivdir (`UDominonlineFriendRoomSubsystem::IsHosting`).
   - Android geri düyməsi sheet-i bağlayır. Portrait və landscape-də işləməlidir.
3. **Dəvət gəlməsi:** əsas menyuda və otaq lobbisində `list_my_invites` 20 saniyədən bir yoxlanır. Dəvət gələndə yuxarıda "X səni masaya çağırır" bildirişi və **Qoşul** düyməsi çıxır. Düymə `accept_room_invite`-i, sonra mövcud qoşulma axınını çağırır. Matç gedəndə bildiriş göstərilmir.
4. Qonaq hesablarda dost funksiyası yoxdur. Menyu bunu artıq bloklayır, subsystem də sorğu göndərməməlidir.

### S2. Masada çay göndərmək (TABLE_PROPS_V1.md, Faza C)
1. Onlayn insan matçında başqa oyunçunun seat panelinə toxunanda kiçik menyu açılır. Seçimlər: "Çay göndər (20 coin)", "Limonlu çay (30)", "Türk qəhvəsi (40)".
2. Hədiyyə müvəqqətidir, yalnız həmin matç üçündür. Coin server tərəfində çıxılır: Supabase RPC `send_table_gift(match_id, to_user, item_key, idempotency_key)`. Mövcud coin ledger-dən istifadə et (`reward_coin_economy_foundation`). Gündə ən çox 10 hədiyyə. Özünə hədiyyə olmaz. Alıcı eyni aktiv matçın üzvü olmalıdır.
3. RPC uğurlu olandan sonra hədiyyə R1-in kanalı ilə matçdakı hamıya gedir. Alıcının içki yerində matçın sonuna qədər hədiyyə edilən içki görünür. Hamıda "X Y-ə çay göndərdi" qabarcığı çıxır.
4. `FDominoPresentationState`-ə hər oturacaq üçün `GiftedDrinkKey` əlavə et. `ADominoPlayerController::UpdateTablePropPresentation`-da hədiyyə varsa, içki slotunda onu göstər. **Bu, `DominoPlayerController.cpp`-də icazə verilən yeganə dəyişiklikdir.** O funksiyadan kənara çıxma.
5. V1 riski (loadout-dakı kimi): matç kanalı hədiyyənin ödənildiyini yoxlamır. Dəyişdirilmiş klient ödəmədən hədiyyə göstərə bilər, amma bu yalnız görünüşdür. Hesabatda bunu qeyd et. Worker-də yoxlama asandırsa, et.

### S3. Dostunla birlikdə botlara qarşı
1. Oyunçunun açdığı otaqda (dost otağı və LAN, UE listen server) host **Botlarla başla** düyməsini görür. Ən azı 1 insan oturubsa, boş oturacaqlara kompüter oyunçusu oturur və matç başlayır. Bot səviyyəsi 4-dür.
2. Server sorğusu `ADominoPlayerState` Server RPC-si ilə gedir. Controller Claude-a aiddir. Yalnız host sorğu göndərə bilər.
3. Bot oturacağı mövcud mexanizmlə idarə olunur (`bIntentionalBotSeats`). Bir insan matç ərzində çıxıb qayıdanda öz oturacağını geri almalıdır. Mövcud reconnect qaydaları pozulmamalıdır.
4. Cloudflare onlayn otaqlarında bot yoxdursa, bu tapşırığa daxil deyil. Hesabatda vəziyyəti yaz.
5. Belə matçlarda mükafat: serverin indiki qaydası nədirsə, onu yoxla və hesabatda yaz. Dəyişmə. Reytinq qaydasını Claude qoyacaq: botlu matçlar reytinqə düşmür.

### S4. Tamaşaçı rejimi: yalnız dizayn
Kod yazma. `SPECTATOR_DESIGN.md` yaz. Tamaşaçı hər iki onlayn yolda public state-i necə alır? Gizli əllər necə gizli qalır? Gecikmə (məsələn, 1 gediş) lazımdırmı? Turnir matçına necə qoşulmaq olar? Neçə tamaşaçıya icazə var? Yük nə qədər olar?

## Fayl sərhədləri

**Sənin fayllarındır:**
- yuxarıdakı hook faylları;
- yeni `DominonlineSocial*`, `DominoQuickReaction*`, `DominoSocial*Test.cpp` faylları;
- `DominoPlayerState.*`, `DominoGameMode.*`, `DominoGameState.*`, `DominoPresentationState.*`;
- `DominoTransportProtocol.*`, `DominoTransportSubsystem.*`, `DominoOnlineTransport.*`, `DominoOnlineEndpoint.*`, `DominoSeatCosmeticsTransport.*`;
- `DominonlineFriendRoomSubsystem.*`, `DominoSeatLobbyWidget.cpp`, `DominoCharacterPresentation.*`;
- `Backend/CloudflareMultiplayerPoC/src/match/**`, `src/protocol/**`, `test/**`;
- `supabase/migrations/*_social_*.sql`, `Content/Audio/Social/**`.

**Toxunma (Claude işləyir):**
- `DominoMainMenuWidget.*`, `DominoCafeMenu.cpp`, `DominoCafeHUD.cpp`, `DominoPrototypeHUDWidget.*`;
- `DominoPlayerController.*` (istisna: S2.4-dəki tək funksiya);
- `DominoTextCatalog.inl`, `DominoText.cpp`, `DominoTurnTimerRules.*`, `DominoComputerLevels.*`, `DominoTableProps.*`, `DominoPresentationAudio.*`, `Domino3DPrototype.*`, `DominoCafeEnvironment*`;
- `Dominonline{Reward,Account,Inventory}*`;
- `Backend/.../src/results/**`, `Web/**`, sosial olmayan migration-lar.

Bu fayllarda dəyişiklik lazım olsa, etmə. Hesabatda "X faylında Y lazımdır" kimi yaz.

`DominoGameMode`-da Claude blits hook-u qoyub (`SetBlitzTurns`, `IsBlitzActive`, `GetCurrentTurnTimerDecision`). O hissəni saxla.

## Qaydalar
- Git: `reset`, `checkout -- .`, `clean`, `stash`, force push və fayl silmək qadağandır. Commit və staging etmə. İşçi qovluqdakı başqa commit olunmamış işə toxunma.
- Build: `Build.bat DominonlineEditor Win64 Development "-Project=<uproject>" -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=2`. Claude da build edir.
  - Başlamazdan əvvəl `Get-Process UnrealBuildTool,UnrealEditor* -ErrorAction SilentlyContinue` yoxla. Proses varsa, bitməsini gözlə.
  - Build sənin toxunmadığın faylda sınarsa, onu düzəltmə. 2–3 dəqiqə gözlə və yenidən cəhd et.
- Testlər red-first yazılır:
  - reaksiya protokolunun serializasiyası və parse-ı;
  - tezlik limiti;
  - naməlum mesajın köhnə klientdə təhlükəsiz keçməsi;
  - Worker `engine.test.ts`: reaksiya revision-ı dəyişmir;
  - dost RPC-lərinin SQL testləri (mövcud migration testləri necə yazılıbsa);
  - mövcud loopback-də iki klientin bir-birinin reaksiyasını görməsi;
  - botla doldurulan otaqda reconnect.
  - Mövcud regression də keçməlidir: `tools/validate_master108_theme.ps1 -Suite Regression`, Worker `npm run check` və testləri.
- Real Supabase-ə, production Worker-ə, billing-ə və real Coin/XP-yə toxunma. Migration-ları yaz, amma tətbiq etmə. Tətbiq etmək istifadəçinin işidir.
- Sübutsuz PASS yazma. Telefon yoxlaması həmişə "HƏLƏ YOXLANMAYIB" kimi qeyd olunur.

## Hesabat
`CODEX_SOCIAL_REPORT.md`. Hər tapşırıq üçün yaz:
- dəyişən fayllar;
- test nəticələri (log yolları ilə);
- screenshot yolları (reaksiya paneli, qabarcıq, dost sheet-i, hədiyyə menyusu; portrait və landscape);
- V1 riskləri;
- Claude-un fayllarında lazım olan dəyişikliklər;
- "HƏLƏ YOXLANMAYIB" bölməsi.
