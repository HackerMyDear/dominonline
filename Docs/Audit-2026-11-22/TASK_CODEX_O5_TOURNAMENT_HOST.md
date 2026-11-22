# Tapşırıq (Codex, Backend): 2x2 turnir matçını Worker-də host et (audit 1.7, O5-in davamı)

Növbə: C5–C9-dan sonra (Supervisor qərarı).

Opus tərəfindən yazılıb, 22.11.2026. Supabase hissəsi hazırdır: `supabase/migrations/20261122130000_tournament_scheduler_tick.sql`. Lokal testlər keçir, amma `db push` hələ edilməyib.

## Supabase artıq nə edir
- `pg_cron` hər dəqiqə `dominonline_private.tournament_tick()` funksiyasını service role ilə işə salır. pg_cron yoxdursa, Worker cron `POST /rest/v1/rpc/tournament_tick` çağırmalıdır (body `{}`, service key).
- Tick oyunçuları hazır olan turnir matçı üçün `match_sessions` sətri açır: `session_type='tournament'`, `status='requested'`, seat roster `match_session_players`-dədir. Oyunçular `match_starting` bildirişini alır.
- **Çatışmayan:** bu sessiyanı götürüb oyunu host edən heç kim yoxdur. Dizayn ayrıca dedicated UE serveri gözləyirdi, amma o yoxdur.

## Worker-dən gözlənilən
1. Worker `scheduled` handler (cron, hər dəqiqə): `POST /rest/v1/rpc/list_pending_tournament_sessions` `{"p_limit": 20}` (service role) çağırır. Cavab belədir: `[{session_id, tournament_id, tournament_match_id, expected_player_count, expires_at, players:[{user_id, seat, team}]}]`.
2. **Yalnız 2x2.** Main sessiyanın qərarı (22.11.2026): turnirlər hələlik yalnız 2x2-dir, 1x1 roadmap-dadır ("1v1 Bazar"). `20261122130200_tournaments_team_2v2_only.sql` 1x1 turnir yaradılmasını və start olunmasını bloklayır, 2 nəfərlik turnir sessiyası açılmır. Ona görə pending siyahısında yalnız `expected_player_count = 4` olur. Müdafiə üçün 4-dən fərqli sessiyanı yenə də götürmə və log yaz.
   - Sessiya id-sindən deterministik `MatchDurableObject` yarat. Roster sabitdir: yalnız həmin user_id-lər həmin seat-larda.
   - DO təsadüfi `instance_id` (uuid), `startup_nonce` (uuid) və `server_proof` (64 hex, 32 bayt) yaradıb öz storage-ində saxlayır. Retry həmişə eyni dəyərlərlə olmalıdır.
   - `POST /rest/v1/rpc/claim_match_server` `{session_id, instance_id, startup_nonce, server_proof}`. Bu çağırış `tournament_matches.game_session_id`-ni bağlayır.
   - Sonra `match_server_command(session_id, instance_id, server_proof, action, payload)` ilə mövcud həyat dövrü işlənir: `register`, `heartbeat` (≤ 90 s), `validate_join`, `connected`/`disconnected`, `result`, `completion_ack`, `failure`. Payload formatı: `supabase/migrations/20261009163208_dedicated_match_sessions.sql` və `20261010052205_encrypted_transport_recovery.sql`.
3. Nəticə `match_server_command(..., 'result', ...)` ilə yazılsın, `record_online_match_result` ilə **yox**. Turnir matçı Elo və online coin reward-a düşməməlidir.
4. Client tərəfi (G7, Gemini) `get_match_routing(tournament_match_id)` + `request_match_join(session_id)` ilə qoşulur. Routing-də Worker ünvanı (`host`/`port` və ya Worker URL) olmalıdır. Hansı sahədə veriləcəyini RESULT-da Gemini üçün yaz.

## Bitmə meyarı
- `npm run check` və `npm test` keçir. Cron handler üçün unit test yazılsın: pending → claim → register; idempotent retry; 4 nəfərdən fərqli sessiya götürülmür.
- `wrangler.jsonc`-də cron trigger əlavə olunsun. Deploy etmə.
- RESULT faylı: dəyişən fayllar, açıq suallar.
