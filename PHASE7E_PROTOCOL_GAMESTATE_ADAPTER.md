# Phase 7E — Protokol və Match View Model

**Status:** IMPLEMENTED · COMPILED · TESTED (targeted automation)

## Nəticə

`FDominoMatchViewModel` WebSocket matçının təqdimat vəziyyətini ayrıca saxlayır. O, replicated `GameState` sahələrinə yazmır və UDP server-authority axınını dəyişmir. Axın: WebSocket callback-i → generation/world ilə qorunan game-thread dispatch → strict backend-v1 parser → snapshot/event view model → native dəyişiklik delegate-i → HUD status summary.

Adapter snapshot, public/event patch, yalnız yerli oyunçuya aid private hand, seat/player məlumatı, board, skor, round nəticəsi və davametmə vəziyyətini saxlayır. Event version/gap/stale yoxlamaları və eyni version üçün private snapshot gözləmə qaydası var. Backend müqaviləsində olmayan sıra/revision sahəsi əlavə edilməyib.

Parser seat, tile ID, canonical double-six dəyərləri, score, match ID, enum, board chain, tələb olunan sahələr və patch-in `version` uyğunluğunu yoxlayır. Naməlum və malformed payload matç vəziyyətinə tətbiq edilmir. WebSocket callback-ləri UObject-lara birbaşa toxunmur.

## Arxitektura sərhədi

- UDP rejimi mövcud replicated `GameState`/`PlayerState` və Unreal authority ilə qalır.
- WebSocket rejimi Cloudflare səlahiyyətini əvəz etmir; yeni view model presentation üçündür.
- `LocalMock` ayrıca test transportudur.
- Supabase login-dən authenticated Cloudflare session-ına hazır körpü yoxdur.

## Sübut

- Windows Editor build: COMPILED PASS; son incremental build 5 action ilə uğurlu.
- `Dominonline.Transport`: 3/3 PASS — `LocalMockProtocolFlow`, `MatchViewAndActionLifecycle`, `ProtocolValidation`.
- Son log: `Saved/Logs/Saved/Logs/Phase7E_transport_final_20261016.log`.
- Backend-v1 protokolunun Unreal parser-ə uyğunluğu mock/protocol testlərində yoxlanıb; canlı Worker inteqrasiyası TESTED deyil.

## Açıq məhdudiyyət

Render adapter tam board/seat UI deyil: HUD-da remote faza, seat/turn və cari hesab summary-si göstərilir, remote board 3D presenter-ə ötürülmür. Canlı login və server event E2E BLOCKED-dir.
