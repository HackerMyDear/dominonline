# DOMINONLINE — Phase 7E–7H və 8A–8F yekun hesabatı

**Tarix:** 2026-10-16 · **Engine:** Unreal Engine 5.8.3 · **Layihə:** `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline`

## Hazırlıq və başlanğıc vəziyyət

İşdən əvvəl mövcud 5.6/5.7/6A/6B və 7A–7D mənbələri, backend protokol müqaviləsi, UDP oyun axını, WebSocket/LocalMock, UI, board/camera/audio və automation-lar yoxlanıb. Başlanğıcda recorded Git status 283 sətir idi (60 tracked modified, 223 untracked); bu istifadəçi işi qorunub. İndi statusda 291 sətir (63 modified, 228 untracked) görünür; yeni kod/hesabatlar və mövcud iş ağacı birlikdədir. Heç bir Git reset/clean/stage/commit edilməyib.

## Arxitektura tapıntısı

UDP və WebSocket authority ayrı saxlanır. UDP-də GameMode/GameState server-authoritative və replicate olunur. Cloudflare WebSocket protokolu üçün ayrıca `FDominoMatchViewModel` yaradılıb; private hand local seat-ə məhdudlaşdırılır. Yol: socket callback → generation/world fence + game thread dispatch → backend-v1 strict parser → view model → native delegate → HUD summary. `GameState`-ə remote client tərəfindən yazılmır. LocalMock ayrıca test yoludur. Supabase auth-dan authenticated Cloudflare WS session-a inteqrasiya mövcud deyil; real login əvvəlki bilinən blokerdir.

## Yaradılmış və dəyişdirilmiş mənbələr

Phase 7E–8F üçün yaradılmış əsas C++ mənbələr:

- `Source/Dominonline/DominoMatchViewModel.h/.cpp`
- `Source/Dominonline/DominoTransportProtocol.h/.cpp`
- `Source/Dominonline/DominoTransportSubsystem.h/.cpp`
- `Source/Dominonline/DominoMockMatch.h/.cpp`
- `Source/Dominonline/DominoTransportTest.cpp`
- `Source/Dominonline/DominoOfflineBotRules.h/.cpp`
- `Source/Dominonline/DominoOfflineBotTest.cpp`

Dəyişdirilmiş gameplay/presentation mənbələri:

- `Source/Dominonline/DominoAutoMoveRules.h/.cpp`, `DominoAutoMoveTest.cpp`
- `Source/Dominonline/DominoGameMode.h/.cpp`
- `Source/Dominonline/DominoPrototypeHUDWidget.h/.cpp`
- `Source/Dominonline/DominoTextCatalog.inl` — Azərbaycan dili transport/HUD yazıları.
- `Backend/CloudflareMultiplayerPoC/test/native/runner.cpp`, `test/differential.test.ts` — tie-carry parity harness/regression.

Bu siyahı faza üzrə toxunulan mənbələrdir, bütün əvvəlki istifadəçi dəyişikliklərinin siyahısı deyil. İstifadəçi asset-lərinə, login semantikasına, backend production worker-ə toxunulmayıb.

## Faktiki implementasiya və paket nəticələri

| Paket | Nəticə |
|---|---|
| 7E | Strict backend-v1 parser və ayrı remote match view model IMPLEMENTED; malformed/stale/gap/version/seat/tile/score yoxlamaları; game-thread lifecycle fence. COMPILED, targeted TESTED. |
| 7F | Local legality, owner/turn checks, pending/accepted/rejected/retry action lifecycle IMPLEMENTED; optimistic authoritative board update yoxdur. API TESTED, amma mövcud 3D input action API-yə bağlanmayıb. |
| 7G | HUD-da Azərbaycan dilində phase/seat/turn/score status summary və recovery status mapping; tam dörd-seat/board/round/final-result remote UI yoxdur. UI compile keçib, render NOT VERIFIED. |
| 7H | LocalMock snapshot → private hand → move → PASS → round score → next round/private snapshot → recovery E2E PASS. Bu MOCK E2E-dir; Unreal ↔ local Worker E2E və live E2E deyil. |
| 8A | Tie-carry timeout mismatch düzəldilib. DominoGameFlow/Hand/Set, timeout və differential testlər PASS. |
| 8B | Seeded Easy/Medium/Hard offline bot qərar engine-i IMPLEMENTED; gizli əl oxumur; intentional offline bot seat-lərə qoşulub. Qərar/VS Computer testləri PASS. Tam practice round NOT VERIFIED. |
| 8C | Board transform/layout regression-ləri 13/13 PASS; görünüş, uzun zəncir/clipping viewport-da NOT VERIFIED. Asset və material redesign yoxdur. |
| 8D | Mövcud kamera/audio davranışı audit edildi; yeni audio/visual effect əlavə edilməyib. In-game playback NOT VERIFIED. |
| 8E | Remote status summary/localization compile edildi; focus, safe-area, touch, visual overflow sınaqları NOT EXECUTED. |
| 8F | Callback/delegate lifecycle qorunması compile və targeted testdən keçib; FPS/RAM/frame-time ölçüləri yoxdur. |

## Build və avtomatlaşdırılmış yoxlama

- Unreal Windows Editor build: **COMPILED PASS**, son build 5 action ilə uğurlu; UE 5.8.3.
- Targeted Unreal automation: **26/26 PASS** — Transport 3, AutoMove 1, DominoGameFlow 1, Hand 3, Set 3, OfflineBot 1, VS Computer 1, BoardLayout 13.
- Log-lar `Saved/Logs/Saved/Logs/Phase7E_transport_final_20261016.log` və müvafiq `Phase8A_*`, `Phase8B_*`, `Phase8C_board_layout_20261016.log` fayllarındadır.
- Backend TypeScript check: **PASS** (`npm run check`).
- Backend test suite: **81/81 PASS** (`npm test`, ikinci tam icra). Birinci tam icrada reliability testində transient undici `ECONNRESET` olub; isolated test və son tam rerun keçib.
- Native differential harness: **PASS**, 1,512 placement variantı və tie-carry/timeout/pass/opening/scoring regressions.
- Geniş Unreal 155-test headless batch: **BLOCKED/ABORTED**, live credential tələb edən testlər opt-in olmadan keçə bilmədi, viewport vizual testləri null-RHI ilə uyğun deyil və `HandEnd.Visual.Panel` (`DominoHandEndTest.cpp:254`) access violation ilə proses dayandı. Bu, targeted 26 PASS-a daxil deyil və cari dəyişikliklərin kök səbəbi təsdiqlənməyib.

## Uyğunluq, correctness və düzəldilən qüsurlar

- Patch `version`-ı event `stateVersion`-ı ilə uyğunlaşdırıldı; mock əvvəl uyğun olmayan patch vermirdi.
- Mock domino ID-ləri canonical double-six dəyərlərinə keçirildi; next round opening double ID `48` ([6|6]) oldu.
- Tie-carry active ikən timeout selector lock move-u digər uyğun seçimlərdən üstün tuta bilirdi; carry-aware filter və C++/TS differential regression əlavə olundu.
- Pending action/reconnect və stale response qorunması əlavə edildi; WebSocket callback-lərinin UObject lifetime riski generation/world/game-thread gate ilə məhdudlaşdırıldı.
- Bot call typo-nun build xətası düzəldilib; final build PASS. İlkin test fixture uyğun namizəd yaratmadığı üçün düzəldilib; son regression PASS.
- Production backend command/protocol dəyişməyib; unknown schema invent edilmir.

## UI/animasiya, performans, məlum problemlər

HUD summary/localized status dəyişikliyi UI inteqrasiyasıdır, tam oyun UI deyil. Kamera 0.32s absolute-time smoothstep+slerp-dir; audio one-shot limit 8, de-dupe 45ms, sound cache müşahidə olunub. Bunlar source inspection-dır, FRAME-RATE/AUDIO PASS deyil. Board visualizer tick/history scan və dəyişəndə destroy/spawn saxlanıb.

Render viewport yoxlaması, remote board input, full result UI, final practice round, real network latency, memory/GC/FPS profiling **NOT VERIFIED/NOT EXECUTED**. İlk backend rerun transient failure və headless broad-suite crash məlum test problemləridir; targeted/son rerun keçib.

## Bloklar və təhlükəsizlik sərhədi

- Canlı Cloudflare auth/Worker inteqrasiyası və pilot: **BLOCKED / NOT EXECUTED**; deployment/secrets/pilot dəyişdirilməyib.
- Supabase production: dəyişdirilməyib.
- Android build/cook/package: **NOT EXECUTED**.
- Git staging/commit/destructive cleanup: edilməyib; bütün dirty/untracked istifadəçi işi saxlanılıb.
- `git diff --check` source/report dəyişikliklərində əlavə boşluq xətası göstərmədi; əvvəlcədən dirty `Config/DefaultEditor.ini` faylında 6-cı sətirdə əlavə boş EOF sətri var və bu fazada dəyişdirilməyib.

## Tövsiyə olunan növbəti mərhələ və readiness

Növbəti təhlükəsiz mərhələ: authenticated backend session üçün ayrıca test harness və explicit test-only credentials ilə Unreal ↔ local fixture inteqrasiyası; sonra real viewport remote-board presenter/action UI, headless olmayan visual automation, tam offline practice-round testi və Windows/mobil profil ölçümü. Bu addımlar live pilot və Android package olmadan, ilkin olaraq lokal fixture-da aparılmalıdır.

**Hazırlıq qiymətləndirməsi:** lokal Unreal source prototype **IMPLEMENTED + COMPILED**, seçilmiş qayda/transport/layout/bot testləri **PASS**. Cloudflare/account inteqrasiyası, remote gameplay UI və rendered/mobile/performance təsdiqi olmadığına görə bu **production-ready multiplayer build deyil**. Live pilot üçün hazır deyil.

## Paket hesabatları

- [Phase 7E — Protocol adapter](PHASE7E_PROTOCOL_GAMESTATE_ADAPTER.md)
- [Phase 7F — Authoritative actions](PHASE7F_AUTHORITATIVE_ACTIONS.md)
- [Phase 7G — UI və recovery](PHASE7G_MULTIPLAYER_UI_RECOVERY.md)
- [Phase 7H — Offline E2E](PHASE7H_OFFLINE_E2E_RESULTS.md)
- [Phase 8A — Qaydalar](PHASE8A_RULES_AND_SCORING_AUDIT.md)
- [Phase 8B — Offline bots](PHASE8B_OFFLINE_BOT_SYSTEM.md)
- [Phase 8C — 3D təqdimat](PHASE8C_3D_PRESENTATION_AUDIT.md)
- [Phase 8D — Game feel/audio](PHASE8D_GAME_FEEL_AND_AUDIO.md)
- [Phase 8E — UI/UX](PHASE8E_UI_UX_ACCESSIBILITY.md)
- [Phase 8F — Performance/stability](PHASE8F_PERFORMANCE_AND_STABILITY.md)
