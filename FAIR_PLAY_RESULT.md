# Ədalətli stol (fair play): result

Plan item 13 of `OYUN_YENILIKLER_PLANI.md`. The work is done and the tests are green. Nothing is committed, deployed or `db push`ed, and Unreal was not built.

## Qısa xülasə (sahib üçün)
- **Oyundan çıxan və ya oynamayan oyunçunu server indi hiss edir.**
  - Kimsə matçın ortasında çıxanda server onun yerinə oynayır, əvvəlki kimi.
  - Yeni olan budur: stoldakılara "Rauf stoldan çıxdı, onun daşlarını server oynayır, nəticən sayılır" yazısı gedir. Bu yazı yeni client hook-ları qoşulandan sonra görünəcək.
- **Mükafat kəsilir:**
  - kim oyunu yarımçıq atıb gedirsə, ona coin verilmir;
  - kim gedişlərinin çoxunu oynamır (AFK), ona da coin verilmir;
  - qalan oyunçular mükafatını tam alır.
- **Sövdələşmə (2x2 qəsdən uduzmaq):** eyni qalib cüt eyni uduzan cütə 7 gündə 3 dəfə qalib gəlsə və hər dəfə uduzan tərəf oynamayıbsa (AFK və ya çıxıb), qaliblərə mükafat verilmir və matç reytinqə yazılmır.
- **Dostlar cəzalanmır.** Tez-tez birlikdə oynamaq heç vaxt cəza səbəbi deyil. Cəza üçün həmişə "oynamadı" sübutu lazımdır.
- **Yeni (alt) hesablar:** bu cür sövdələşmədə uduzan hesab yenidirsə, admin "alt hesab" bayrağı görür.
- **"Etibarlı oyunçu" nişanı:** son oyunların ≥ 90%-ni sona çatdıran oyunçuya verilir. Tez oyun etibarlı oyunçuları bir-birinə yaxın tutur.
- **Admin üçün:**
  - bütün bayraqları görür, "bağışla" və ya "təsdiqlə" edə bilir;
  - bir düymə ilə cəzaları söndürə bilir (yalnız müşahidə rejimi).

## Thresholds and why

| Rule | Threshold | Why it avoids false positives |
|---|---|---|
| **AFK** (reward withheld for that player) | ≥ 6 tiles auto-played by the server on the turn deadline **and** ≥ 75% of the player's tile plays | Forced passes (no legal move) never count. A slow player who misses a few 15/30 s timers stays far below 75%. A whole match is 100+ plays. |
| **Left the match** (reward withheld) | Socket still gone at the end **and** away ≥ 120 s or ≥ 25% of the match | A phone dying 30 s before the end, or reconnect blips, are not abandons. The test covers a 30 s blip. |
| **Win trading: watch** | The same winner set and the same loser set, 2 losses in 7 days with throw evidence (a loser AFK or left) | Only an admin flag (severity 1). Nobody is punished. |
| **Win trading: action** | 3 or more such thrown losses in 7 days | Winners' reward withheld and the match unrated; flag severity 2. Three independent "loser did not play" signals with the same people are very unlikely by chance. |
| **Alt farming** (label) | A win-trading pattern where a loser account is < 14 days old with ≤ 20 online matches | It only changes the flag kind. It is never an extra penalty. |
| **Repeat AFK / rage quit** (admin watch only) | AFK in 3 of the last 10 tracked matches; left in 3 of the last 20 | It only adds visibility for an admin. |
| **Reliability tier** | Over the last 30 tracked matches (90 days): `new` < 5 matches; `good` ≥ 10 matches and ≥ 90% clean; `low` ≥ 3 bad and < 75% clean; else `normal` | Only matches with the new telemetry count. Nobody starts as "unreliable", and old history is never judged. |
| **Quick play** | A `low` ticket only meets other `low` tickets for its first 10 s. After that, and at the 15 s bot fill, everyone mixes. `good` prefers `good` before rating distance | Nobody starves. If the RPC is down, the player is treated as `normal` and the queue never breaks. |

Same friends winning 6 times in a row while everyone plays normally gets **zero** flags. This is tested.

All numbers live in `dominonline_private.fair_play_config` and can be tuned without a migration. `enforce=false` keeps stats and flags but withholds nothing.

## What was built

### Match server (`Backend/CloudflareMultiplayerPoC`)
- **New: `src/match/FairPlayTracker.ts`.** Per-seat telemetry in Durable Object SQL, outside `MatchEngine`. So gameplay, public state, event patches and the HMAC canonical result are unchanged.
  - It counts deadline auto-plays of a legal tile, manual plays, the AFK streak, away time and disconnects during an active match, and left-at-end.
- **New: `src/quickplay/ReliabilityTier.ts`.** Tier compatibility rules.
- **`MatchDurableObject.ts`:**
  - records manual moves in `mutate`, deadline auto-plays in `alarm`, away in `release()` (only for the current session, so a superseded socket is not an abandon) and back on WebSocket accept;
  - appends `fairPlay` to the finalization outbox payload in both completion paths;
  - **strips `fairPlay` from `GET /result`** (privacy, and old clients use strict key checks);
  - adds `fairPlayNotice` (own reason only) for clients that send `X-Domino-Fair-Play: 1`;
  - broadcasts `seat_presence` only to sockets that sent that header. Old clients fail closed on unknown message types, so they never receive it.
- **`worker.ts`:** forwards the `x-domino-fair-play` header.
- **`ResultForwarder.ts`:** stores the sanitized `fair_play_withheld` map from the RPC response.
- **`QuickPlayQueue.ts`:** optional `get_quickplay_reliability` call behind the env flag **`FAIR_PLAY_QUICKPLAY=on`** (default off), plus tier-aware matching.

### Database: `supabase/migrations/20261202400000_fair_play.sql`
- **Tables:**
  - `fair_play_config`, `fair_play_match_stats`, `fair_play_matches` and `fair_play_flags`, all private;
  - telemetry and flags cascade on account deletion.
- **`record_online_match_result` = an exact copy of the latest body** (`20261201100000_friend_rivalry.sql`) plus only lines marked `-- fair play`. I checked this with a diff.
  - The verdict and storage run inside `begin … exception` blocks, so bad or missing telemetry never blocks a result. Old Workers keep working.
  - Participants are still inserted with one statement, so the clubs and season triggers are untouched.
  - Withheld users go into the existing `unpaid_users`, and the response also gets `fair_play_withheld`.
- **New RPCs:**
  - `get_fair_play_badges(uuid[])` (authenticated, max 8, tier + clean % only);
  - `get_my_fair_play()`;
  - `get_quickplay_reliability(uuid)` (service_role);
  - `admin_list_fair_play_flags`, `admin_review_fair_play_flag` and `admin_set_fair_play_enforce` (they use `require_admin()`).
- I did **not** change `get_quickplay_profile`: `tests/quickplay_bots.sql` checks its exact JSON.

### Client (not built; the main session builds)
- New files:
  - `Source/Dominonline/DominoFairPlay.h/.cpp`: strict `seat_presence` validator, table status line, badge parsing, badge and profile text, withheld-reward text;
  - `Source/Dominonline/DominoFairPlayTest.cpp`: automation tests `Dominonline.FairPlay.Presence` and `Dominonline.FairPlay.Badges`.
- `DominoTextCatalogSafety.inl`: 10 new English keys with Azerbaijani text. `Player` already existed.
- **No existing widget or transport file was edited.**

## Hooks for the main session (small, do all of 1–3 together)
1. **`DominoTransportSubsystem.cpp` ~line 723,** next to `X-Domino-Room-Modes`:
   `Headers.Add(DominoFairPlay::HeaderName(), TEXT("1"));`
   Send the header on the `/result` GET as well, if you want `fairPlayNotice`.
2. **`DominoTransportProtocol.cpp::ValidateInboundMessage`,** before `ValidateEnvelopeKeys`:
   `if (OutType == TEXT("seat_presence")) { TArray<FDominoSeatPresence> S; return DominoFairPlay::ValidatePresenceMessage(OutMessage, ExpectedMatchId, S, OutError); }`
3. **`DominoTransportSubsystem::ProcessInboundFrame`:** route `seat_presence` like `social` (`OnProtocolMessageReceived.Broadcast(Parsed); return true;`).
4. **HUD:** on that broadcast, show `DominoFairPlay::TableStatusText(seats, namesBySeat)` in the status line, and clear it when the text is empty.
5. **Lobby/profile:** call `get_fair_play_badges` or `get_my_fair_play` and show `BadgeText` / `ReliabilityLine`.
6. **Match end:** show `WithheldRewardText(fairPlayNotice)` when present.

## Tests
- **Backend:** `npm test` passes **276/276** (269 before, plus 7 new).
  - `test/fair-play.test.ts`: tracker, signature unchanged, forwarder sanitizing, tiers.
  - Two Miniflare tests in `test/quickplay.test.ts`: presence only on opted-in sockets, leave and return; tier separation and fail-open. `tsc --noEmit` is clean.
- **PGlite:** all 15 `supabase/tests/run-local-*.cjs` pass, including the new `run-local-fairplay.cjs`. It runs every migration and has 12 groups: verdicts, no false positives, win trading 1/2/3, alt farming, forged and absent telemetry, duplicates, tiers and badges, admin review, observe-only, privacy and grants, deletion cascade. The economy audit is still 418/418.

## Deploy order (needs the owner's OK)
1. `db push` the migration. The old Worker is unaffected, because the recorder ignores the missing `fairPlay`.
2. Deploy the Worker. Telemetry starts and `seat_presence` is sent only to new clients.
3. Optional: set `FAIR_PLAY_QUICKPLAY=on` once the RPC is live.

## Known limits / follow-ups
- **Abandoned matches are not recorded.** If every human leaves, the match is abandoned by the inactivity watchdog and no result is recorded, so nobody is tracked for that match. Only completed matches carry telemetry.
- **Quick play no-shows are not counted.** A player who is matched but never connects is replaced by a bot without a reliability record.
- **No same-network check for alt accounts.** Players in the same café share an IP, so a network signal would create false positives. Alt farming relies on account age plus throw evidence only.
- **Thrown games while connected and playing.** Someone can lose on purpose while still making moves (fast bad moves). This is not detected: there is no reliable signal without false positives.
