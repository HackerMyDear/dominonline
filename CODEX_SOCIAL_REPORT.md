# Dominonline sosial sprint hesabatı

Spesifikasiya: `CODEX_SOCIAL_PROMPT.md`. İşi Codex başladı, limiti bitəndə Claude tamamladı (2026-11-04).
Codex-in gedişat log-ları: `Saved/Social/`. Commit edilməyib, migration-lar tətbiq olunmayıb, production xidmətlər çağırılmayıb.

## Nə hazırdır

| Tapşırıq | Vəziyyət |
|---|---|
| R1 tez reaksiyalar | 8 sabit reaksiya. Göndərəndən sonra 3 s soyuma, qabarcıq 2.5 s görünür, oturacağa uzun basanda o oturacaq səssizləşir, "Reaksiyaları gizlət" ayarı var. UE yolu: `ADominoPlayerState` server RPC. Cloudflare yolu: `social` frame. Bu frame gameplay revision-a və pending gameplay sorğularına toxunmur. Worker-də oturacaq başına limit (`social_rate`). Botlar yalnız lokal oyunda, nadir hallarda reaksiya verir. Xarakter jesti və fincan səsi (lokal sintez) var. |
| S1 dostlar və dəvət | Migration `20261105120000_social_friends.sql`: friendships, social_presence, room_invites, RLS, limitlər, hesab silinəndə hər şey silinir. Dostlar paneli (`DominonlineSocialWidget`) və dəvət banneri var. Dəvət qəbul olunanda Cloudflare lobbisindən təsdiqlənmiş çıxış alınır, yalnız sonra UDP otağına keçilir. |
| S2 masada çay | Migration `20261105130000_social_table_gifts.sql`: coin çıxılır (idempotent açar), gündə 10 hədiyyə limiti, yalnız aktiv matç üzvünə göndərilir. Klient niyyəti diskdə saxlayır və çatdırılma təsdiqlənənə qədər silmir. Hədiyyə edilən içki `GiftedDrinkKey` ilə göstərilir. Controller-də yalnız `UpdateTablePropPresentation` dəyişib. |
| S3 botlarla başla | Yalnız host, yalnız oyunçunun açdığı (listen) otaqda. Boş yerlərə 4-cü səviyyə botlar oturur. İnsanın yeri reconnect üçün saxlanır. Cloudflare otağında düymə görünmür. Reytinq və mükafat qaydaları dəyişməyib: listen otaqlar Worker-dən keçmir, ona görə reytinqə düşmür. |
| S4 tamaşaçı rejimi | Yalnız dizayn: `SPECTATOR_DESIGN.md`. |

## Claude-un tamamladıqları

- Codex-in son build-i alınmamışdı. Səbəb kodda deyildi: 2.5 GB-lıq UnrealEd PCH faylı az boş RAM-da (~2.8 GB) 4 paralel kompilyatorla açılmırdı. Build `-MaxParallelActions=2` ilə aparıldı.
- Lobbidə bot düyməsi RPC-ni presentation struct-ında çağırırdı. Artıq əsl `ADominoPlayerState` üzərində çağırılır (`DominoSeatLobbyWidget.cpp`).
- `DominoQuickReactionWidget.cpp` (C4456) və `DominonlineFriendRoomSubsystem.cpp` (C4458) fayllarında lokal dəyişən eyni adlı dəyişəni və ya class üzvünü gizlədirdi, bu da build-i dayandırırdı. Düzəldildi.
- Codex-in öz review-undakı 4 problemin (`Saved/Social/review.md`) kodda düzəldildiyi yoxlanıldı: hədiyyə çatdırılma təsdiqi, 64 simvollu adlar, Cloudflare-dən dəvətə keçid, SQL-də kilid altında yenidən yoxlama.
- Codex SQL testlərini yalnız statik yoxlaya bilmişdi. Yeni `supabase/tests/run-local-social.cjs` bütün migration-ları PGlite-də tətbiq edir və hər iki pgTAP faylını kiçik pgTAP əvəzedicisi ilə real işlədir.

## Yoxlama

- UE build: `DominonlineEditor Win64 Development`, `-NoUBA -MaxParallelActions=2`: **Succeeded** (`Saved/Social/claude-build-5.log`).
- `Dominonline.Social` (headless): **11/11**. `Dominonline.Social.Visual` (rendered): **1/1**.
- `tools/validate_master108_theme.ps1 -Suite Regression`: **57/57**.
- Gündəlik/statistika/blits/replay testləri: **13/13**.
- Account, FriendRooms, Transport, Server, Tournament, Gift, Inventory, Master6–8 və s. (headless): **86 keçdi, 15 düşdü**. 14-ü "Live" testləridir: real fixture credential və ya loopback Worker skripti tələb edir, dizayn üzrə dayanır. 15-cisi `FriendRooms.Visual.Menu`-dur: GPU-suz rejimdə viewport ölçüsü 0 olur. Bu test rendered rejimdə də bu sprintdən əvvəl düşürdü, əsas versiya ilə müqayisə edilməyib.
- Testlərdə tapılıb düzəldilənlər:
  - `FriendProtocol` və `GiftDeliveryAcknowledgement` subsystem-i `UGameInstance` olmadan yaradırdı, UE assert ilə crash verirdi.
  - Klient sosial frame-də `"0"` sətrini reaksiya ID-si kimi qəbul edirdi, çünki UE rəqəmə çevrilə bilən sətri rəqəm sayır. İndi `reactionId` və `toSeat` yalnız JSON rəqəmi ola bilər (`DominoTransportProtocol.cpp`).

- SQL: `node supabase/tests/run-local-social.cjs Saved/GoogleSignin/pglite-deps`: **118/118**. Bütün 26 migration təmiz bazaya ardıcıl tətbiq olundu.
- Worker: `tsc --noEmit` xətasız; `node --import tsx --test test/*.test.ts`: **161/161**.

## HƏLƏ YOXLANMAYIB

- Fiziki Android, portrait və landscape-də reaksiya və hədiyyə düymələrinin real ekranda görünüşü.
- İki real cihazla reaksiya, hədiyyə və dəvət.
- Real Supabase: migration-lar tətbiq olunmayıb. pgTAP real extension ilə deyil, əvəzedici ilə işlədi. Paralel ödəniş yarışı yalnız kod səviyyəsində yoxlanıb.
- Hədiyyənin sübutu kosmetikdir (V1-də qəbul edilmiş məhdudiyyət).

## Sahibin addımları

1. Migration-ları sıra ilə tətbiq et: `20261105120000_social_friends.sql`, sonra `20261105130000_social_table_gifts.sql`. Bundan əvvəl 2026-11-04 tarixli iki migration tətbiq olunmalıdır.
2. Cloudflare matçında hədiyyə üçün Worker-də `SUPABASE_SERVICE_ROLE_KEY` secret-i lazımdır. Bu, reytinq üçün lazım olan secret-in eynisidir. Secret olmadan hədiyyə söndürülür, reaksiyalar isə işləyir.
