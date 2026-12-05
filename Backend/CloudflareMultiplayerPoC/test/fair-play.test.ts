import assert from "node:assert/strict";
import { test } from "node:test";
import { DatabaseSync } from "node:sqlite";
import { apply, createMatch, onDeadline, type Match } from "../src/match/MatchEngine";
import {
  AFK_STREAK, fairPlaySummary, noteAway, noteBack, noteDeadline, noteManual, noteTransition,
  presenceMessage, stripFairPlay, withFairPlay,
} from "../src/match/FairPlayTracker";
import { LOW_TIER_SEPARATION, tiersCompatible } from "../src/quickplay/ReliabilityTier";
import { forwardFinalizations } from "../src/results/ResultForwarder";
import { attestAuthorityFinalization, type TrustedResult } from "../src/results/TrustedResult";

// The Durable Object SQL API, backed by an in-memory SQLite database.
function sqlite() {
  const db = new DatabaseSync(":memory:");
  return {
    exec(query: string, ...bindings: unknown[]) {
      const statement = db.prepare(query);
      const rows = /^\s*SELECT/i.test(query)
        ? statement.all(...(bindings as never[])).map(r => ({ ...r }))
        : (statement.run(...(bindings as never[])), []);
      return { toArray: () => rows as unknown[] };
    },
  };
}
const U = ["00000000-0000-4000-8000-000000000001", "00000000-0000-4000-8000-000000000002",
  "00000000-0000-4000-8000-000000000003", "00000000-0000-4000-8000-000000000004"];

function started(now: number, bots: number[] = []): Match {
  const m = createMatch("f".repeat(32), U[0], now);
  m.players = U.map((userId, seat) => ({ userId, seat, ready: true }));
  m.botSeats = bots;
  m.status = "lobby_ready";
  return apply(m, U[0], { type: "start_match" }, now);
}
const humanTurn = (m: Match) => m.players.find(p => p.seat === m.turn)!.userId;

test("fair play: deadline auto-plays count per human seat, bots never count", () => {
  const sql = sqlite();
  let now = 1_000_000;
  let m = started(now);
  noteTransition(sql, m, now);
  const afkUser = humanTurn(m);
  let changed = false;
  for (let i = 0; i < AFK_STREAK; i++) {
    // The same human keeps missing turns; other seats play their auto-move too.
    for (let guard = 0; guard < 4 && humanTurn(m) !== afkUser; guard++) {
      now = m.deadline!;
      const next = onDeadline(m, now)!;
      noteDeadline(sql, m, next, now);
      m = next;
    }
    now = m.deadline!;
    const next = onDeadline(m, now)!;
    changed = noteDeadline(sql, m, next, now);
    m = next;
  }
  assert.equal(changed, true, "crossing the AFK streak changes the visible state");
  const seat = fairPlaySummary(sql, m, now).seats.find(s => s.userId === afkUser)!;
  assert.ok(seat.autoPlays >= AFK_STREAK);
  assert.equal(presenceMessage(sql, m, now).seats.find(s => s.seat === seat.seat)!.notResponding, true);
  assert.equal(noteManual(sql, m, afkUser), true, "a manual move clears the not-responding state");
  assert.equal(presenceMessage(sql, m, now).seats.find(s => s.seat === seat.seat)!.notResponding, false);
  assert.equal(fairPlaySummary(sql, m, now).seats.find(s => s.userId === afkUser)!.manualPlays, 1);

  // A deadline that did not move (stale alarm) and a bot seat are ignored.
  const bots = sqlite();
  let b = started(now, [0, 1, 2, 3].filter(s => s !== 0));
  for (let k = 0; k < 6 && b.status === "playing"; k++) {
    const t = b.deadline!;
    const next = onDeadline(b, t);
    if (b.turn !== 0) assert.equal(noteDeadline(bots, b, next, t), false);
    assert.equal(noteDeadline(bots, b, next, t - 1), false, "before the deadline nothing counts");
    b = next!;
  }
  assert.deepEqual(fairPlaySummary(bots, b, now).seats.map(s => s.seat), [0], "bots are not in the summary");
});

test("fair play: away time is only counted during an active match", () => {
  const sql = sqlite();
  const lobby = createMatch("e".repeat(32), U[0], 0);
  lobby.players = U.map((userId, seat) => ({ userId, seat, ready: false }));
  assert.equal(noteAway(sql, lobby, U[1], 10), false, "leaving a lobby is not an abandon");
  const m = started(1000);
  noteTransition(sql, m, 1000);
  assert.equal(noteAway(sql, m, U[1], 2000), true);
  assert.equal(noteAway(sql, m, U[1], 2500), false, "duplicate close callbacks are idempotent");
  assert.equal(presenceMessage(sql, m, 7000).seats[1].away, true);
  assert.equal(presenceMessage(sql, m, 7000).seats[1].awaySeconds, 5);
  assert.equal(noteBack(sql, m, U[1], 12000), true);
  assert.equal(noteBack(sql, m, U[1], 12500), false);
  assert.equal(noteAway(sql, m, U[1], 20000), true);
  assert.equal(noteAway(sql, m, "not-a-member", 20000), false);
  const done = { ...m, status: "completed" as const, completedAt: 50000 };
  const summary = fairPlaySummary(sql, done, 99999);
  assert.equal(summary.durationMs, 49000);
  assert.deepEqual(summary.seats[1], { seat: 1, userId: U[1], autoPlays: 0, manualPlays: 0,
    awayMs: 10000 + 30000, disconnects: 2, leftAtEnd: true });
  assert.equal(summary.seats[0].leftAtEnd, false);
  assert.ok(presenceMessage(sql, done, 60000).seats.every(s => !s.away), "a finished table shows nobody as away");
});

test("fair play: telemetry rides outside the signed result and never reaches /result", async () => {
  const sql = sqlite();
  const m = started(1000);
  const result: TrustedResult = {
    matchId: m.id, finalizationId: `${m.id}:final:v1`,
    players: U.map((userId, seat) => ({ userId, seat, team: seat % 2 })),
    finalSetScores: [101, 40], matchWins: [6, 2], winner: 0, loser: 1, completedAt: 5000,
  } as TrustedResult;
  const payload = withFairPlay(result, sql, m, 5000);
  assert.equal(payload.fairPlay.seats.length, 4);
  const key = new Uint8Array(32).fill(7);
  assert.equal((await attestAuthorityFinalization(payload as TrustedResult, key)).signature,
    (await attestAuthorityFinalization(result, key)).signature);
  assert.deepEqual(stripFairPlay(payload), result);
});

test("fair play: forwarder keeps only well-formed withheld reasons", async () => {
  const sql = sqlite();
  sql.exec("CREATE TABLE finalizations (id TEXT PRIMARY KEY, payload TEXT NOT NULL)");
  sql.exec("INSERT INTO finalizations(id,payload) VALUES(?,?)", "a:final:v1", "{}");
  const fetchImpl = (async () => Response.json({ recorded: true, unpaid_users: [U[1]],
    fair_play_withheld: { [U[1]]: "afk", [U[2]]: "<script>", "bad": "left" } })) as unknown as typeof fetch;
  const r = await forwardFinalizations(sql, { RESULT_FORWARDING: "on", SUPABASE_URL: "https://x.supabase.co",
    SUPABASE_SERVICE_ROLE_KEY: "k" }, fetchImpl);
  assert.deepEqual(r, { sent: 1, pending: 0 });
  const row = sql.exec("SELECT data FROM finalization_fair_play WHERE id=?", "a:final:v1").toArray()[0] as { data: string };
  assert.deepEqual(JSON.parse(row.data), { [U[1]]: "afk" });
});

test("fair play: quick play tiers separate frequent leavers only while they are fresh", () => {
  const t = (tier: "good" | "normal" | "low" | undefined, joinedAt = 0) =>
    ({ id: "x", userId: "u", displayName: "", rating: 1000, joinedAt, expiresAt: 1e12, ...(tier ? { tier } : {}) }) as never;
  assert.equal(tiersCompatible(t("good"), t("normal"), 0), true);
  assert.equal(tiersCompatible(t(undefined), t("good"), 0), true);
  assert.equal(tiersCompatible(t("low"), t("low"), 0), true);
  assert.equal(tiersCompatible(t("good"), t("low"), LOW_TIER_SEPARATION - 1), false);
  assert.equal(tiersCompatible(t("low"), t("good", 5000), LOW_TIER_SEPARATION), true);
});
