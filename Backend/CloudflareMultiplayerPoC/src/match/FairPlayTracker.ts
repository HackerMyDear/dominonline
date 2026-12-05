// "Ədalətli stol" (fair play) telemetry for one match Durable Object.
//
// The tracker is deliberately outside MatchEngine: it never changes gameplay,
// the public state, event patches or the signed canonical result. It counts per
// human seat how often the server had to auto-play a legal tile on the turn
// deadline (AFK signal), how often the player acted manually, and how long the
// player's socket was gone during an active match (rage-quit signal). At
// completion the summary rides along in the finalization outbox payload as
// `fairPlay`; Supabase decides reliability, withheld rewards and admin flags.
//
// Remaining players get a `seat_presence` message, only on sockets that opted
// in with the `x-domino-fair-play: 1` header (older clients fail closed on
// unknown message types, so they never receive it).
import { hasMove } from "./DominoRules";
import type { Match } from "./MatchEngine";

type Sql = { exec(query: string, ...bindings: unknown[]): { toArray(): unknown[] } };
type Row = {
  user: string;
  auto_plays: number;
  manual_plays: number;
  auto_streak: number;
  away_ms: number;
  away_since: number | null;
  disconnects: number;
};

export const FAIR_PLAY_HEADER = "x-domino-fair-play";
/** A seat shows as "not responding" after this many auto-played turns in a row. */
export const AFK_STREAK = 2;
const ACTIVE = new Set(["dealing", "playing", "round_completed", "starting_next_round", "extension_vote"]);
const clampInt = (v: number) => Math.max(0, Math.min(2_000_000_000, Math.floor(v)));

export type FairPlaySeat = {
  seat: number;
  userId: string;
  autoPlays: number;
  manualPlays: number;
  awayMs: number;
  disconnects: number;
  leftAtEnd: boolean;
};
export type FairPlaySummary = { v: 1; durationMs: number; seats: FairPlaySeat[] };
export type SeatPresence = { seat: number; away: boolean; awaySeconds: number; notResponding: boolean };

export function ensureFairPlay(sql: Sql) {
  sql.exec(
    "CREATE TABLE IF NOT EXISTS fair_play (user TEXT PRIMARY KEY, auto_plays INTEGER NOT NULL DEFAULT 0, manual_plays INTEGER NOT NULL DEFAULT 0, auto_streak INTEGER NOT NULL DEFAULT 0, away_ms INTEGER NOT NULL DEFAULT 0, away_since INTEGER, disconnects INTEGER NOT NULL DEFAULT 0)",
  );
  sql.exec("CREATE TABLE IF NOT EXISTS fair_play_meta (id INTEGER PRIMARY KEY CHECK(id=1), started_at INTEGER NOT NULL)");
}

const humanSeat = (m: Match, user: string): number | null => {
  const p = m.players.find(x => x.userId === user);
  if (!p || p.seat === null || m.botSeats?.includes(p.seat)) return null;
  return p.seat;
};
const read = (sql: Sql, user: string) =>
  sql.exec("SELECT * FROM fair_play WHERE user=?", user).toArray()[0] as Row | undefined;
const touch = (sql: Sql, user: string) =>
  sql.exec("INSERT OR IGNORE INTO fair_play(user) VALUES(?)", user);

/** Records the first moment the match was in play (match duration base). */
export function noteTransition(sql: Sql, after: Match, now: number) {
  ensureFairPlay(sql);
  if (after.status === "playing")
    sql.exec("INSERT OR IGNORE INTO fair_play_meta(id,started_at) VALUES(1,?)", now);
}

/** A human seat played or passed on its own. */
export function noteManual(sql: Sql, m: Match, user: string) {
  if (humanSeat(m, user) === null) return false;
  ensureFairPlay(sql);
  touch(sql, user);
  const streak = read(sql, user)?.auto_streak ?? 0;
  sql.exec("UPDATE fair_play SET manual_plays=manual_plays+1, auto_streak=0 WHERE user=?", user);
  return streak >= AFK_STREAK;
}

/**
 * The deadline handler moved for a human seat. Only an auto-played legal tile
 * counts: a forced pass with no legal move is not evidence of absence.
 * Returns true when the visible "not responding" state changed.
 */
export function noteDeadline(sql: Sql, before: Match, after: Match | null, now: number) {
  if (!after || after.status === "abandoned" || before.status !== "playing") return false;
  if (after.version === before.version || before.turn === null || before.deadline === null || now < before.deadline)
    return false;
  if (before.botSeats?.includes(before.turn)) return false;
  if (!hasMove(before.board, before.hands[before.turn])) return false;
  const player = before.players.find(p => p.seat === before.turn);
  if (!player) return false;
  ensureFairPlay(sql);
  touch(sql, player.userId);
  sql.exec("UPDATE fair_play SET auto_plays=auto_plays+1, auto_streak=auto_streak+1 WHERE user=?", player.userId);
  return (read(sql, player.userId)?.auto_streak ?? 0) === AFK_STREAK;
}

/** The player's last live socket closed. Only counted during an active match. */
export function noteAway(sql: Sql, m: Match, user: string, now: number) {
  if (humanSeat(m, user) === null || !ACTIVE.has(m.status)) return false;
  ensureFairPlay(sql);
  touch(sql, user);
  const row = read(sql, user)!;
  if (row.away_since !== null) return false;
  sql.exec("UPDATE fair_play SET away_since=?, disconnects=disconnects+1 WHERE user=?", now, user);
  return true;
}

/** The player is connected again. */
export function noteBack(sql: Sql, m: Match, user: string, now: number) {
  if (humanSeat(m, user) === null) return false;
  ensureFairPlay(sql);
  const row = read(sql, user);
  if (!row || row.away_since === null) return false;
  sql.exec("UPDATE fair_play SET away_ms=away_ms+?, away_since=NULL WHERE user=?", clampInt(now - row.away_since), user);
  return true;
}

function rows(sql: Sql) {
  ensureFairPlay(sql);
  return new Map((sql.exec("SELECT * FROM fair_play").toArray() as Row[]).map(r => [r.user, r]));
}

/** Summary forwarded with the finalization; human seats only, seat order. */
export function fairPlaySummary(sql: Sql, m: Match, now: number): FairPlaySummary {
  const all = rows(sql);
  const meta = sql.exec("SELECT started_at FROM fair_play_meta WHERE id=1").toArray()[0] as { started_at: number } | undefined;
  const end = m.completedAt ?? now;
  return {
    v: 1,
    durationMs: meta ? clampInt(end - meta.started_at) : 0,
    seats: m.players
      .filter(p => p.seat !== null && !m.botSeats?.includes(p.seat))
      .sort((a, b) => a.seat! - b.seat!)
      .map(p => {
        const r = all.get(p.userId);
        const ongoing = r?.away_since != null ? clampInt(end - r.away_since) : 0;
        return {
          seat: p.seat!,
          userId: p.userId,
          autoPlays: r?.auto_plays ?? 0,
          manualPlays: r?.manual_plays ?? 0,
          awayMs: clampInt((r?.away_ms ?? 0) + ongoing),
          disconnects: r?.disconnects ?? 0,
          leftAtEnd: r?.away_since != null,
        };
      }),
  };
}

/** What every remaining player may see: who is gone and who is not responding. */
export function seatPresence(sql: Sql, m: Match, now: number): SeatPresence[] {
  const all = rows(sql);
  return m.players
    .filter(p => p.seat !== null && !m.botSeats?.includes(p.seat))
    .sort((a, b) => a.seat! - b.seat!)
    .map(p => {
      const r = all.get(p.userId);
      const away = r?.away_since != null && ACTIVE.has(m.status);
      return {
        seat: p.seat!,
        away,
        awaySeconds: away ? Math.min(86400, Math.floor((now - r!.away_since!) / 1000)) : 0,
        notResponding: (r?.auto_streak ?? 0) >= AFK_STREAK && ACTIVE.has(m.status),
      };
    });
}

export const presenceMessage = (sql: Sql, m: Match, now: number) => ({
  v: 1 as const,
  type: "seat_presence" as const,
  matchId: m.id,
  seats: seatPresence(sql, m, now),
});

/** Finalization payload: the canonical result plus the fair-play summary. */
export const withFairPlay = <T extends object>(result: T, sql: Sql, m: Match, now: number) =>
  ({ ...result, fairPlay: fairPlaySummary(sql, m, now) });

/** The client-facing /result payload never exposes other players' telemetry. */
export function stripFairPlay(payload: Record<string, unknown>) {
  const { fairPlay: _hidden, ...rest } = payload;
  return rest;
}
