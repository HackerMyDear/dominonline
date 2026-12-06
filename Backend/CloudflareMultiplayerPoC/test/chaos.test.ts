import test from "node:test";
import assert from "node:assert/strict";
import { place, tile } from "../src/match/DominoRules";
import {
  apply,
  CHAOS_BIG_BONUS,
  CHAOS_BLITZ_SECONDS,
  chaosAward,
  createMatch,
  finalResult,
  publicState,
  type ChaosRule,
  type Match,
} from "../src/match/MatchEngine";
import { forwardFinalizations } from "../src/results/ResultForwarder";
import { validateCreateRequest } from "../src/protocol/validation";

const users = [1, 2, 3, 4].map((n) => `00000000-0000-4000-8000-00000000000${n}`);
const clock = 1700000000000;
let seed = 42;
const random = (max: number) => {
  seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
  return seed % max;
};

function started(chaos: boolean): Match {
  let m = createMatch("c".repeat(32), users[0], clock);
  if (chaos) m.chaos = true;
  for (let i = 0; i < 4; i++) {
    if (i) m = apply(m, users[i], { type: "join_match" }, clock);
    m = apply(m, users[i], { type: "select_seat", seat: i }, clock);
    m = apply(m, users[i], { type: "set_ready", ready: true }, clock);
  }
  return apply(m, users[0], { type: "start_match", target: 3 }, clock, random);
}

/** Seat 0 plays its last tile (1|2) on a 1|1 board; the others hold 2|3, 0|0 and 4|5 (base 14). */
function finish(m: Match, rule: ChaosRule | null): Match {
  m.board = place([], tile(1, 1), "left", 0);
  m.opening = false;
  m.turn = 0;
  m.hands = [[tile(1, 2)], [tile(2, 3)], [tile(0, 0)], [tile(4, 5)]];
  m.chaosRule = rule;
  m.deadline = clock + 1000;
  return apply(m, users[0], { type: "play_tile", tileId: tile(1, 2), side: "right" }, clock, random);
}

test("create request accepts the chaos mode and nothing else new", async () => {
  const req = (body: string) => new Request("https://x/matches", { method: "POST", body });
  assert.equal(await validateCreateRequest(req('{"mode":"chaos"}')), "chaos");
  assert.equal(await validateCreateRequest(req('{"mode":"friends_vs_bots"}')), "friends_vs_bots");
  await assert.rejects(validateCreateRequest(req('{"mode":"chaos","x":1}')), /malformed_message/);
  await assert.rejects(validateCreateRequest(req('{"mode":"wild"}')), /malformed_message/);
});

test("chaos rooms pick a rule every round and never repeat it back to back", () => {
  const m = started(true);
  assert.ok(m.chaosRule);
  let last: ChaosRule = m.chaosRule!;
  let next = m;
  const seen = new Set<string>([last]);
  for (let round = 0; round < 30; round++) {
    next = finish(structuredClone(next), last);
    assert.equal(next.status, "round_completed");
    for (const user of users) if (next.status === "round_completed")
      next = apply(next, user, { type: "start_next_round" }, clock + 1, random);
    assert.equal(next.status, "playing");
    assert.notEqual(next.chaosRule, last);
    seen.add(next.chaosRule!);
    last = next.chaosRule!;
    next.setScores = [0, 0];
  }
  assert.ok(seen.size >= 2);
});

test("normal rooms never get a chaos rule or chaos fields", () => {
  const m = started(false);
  assert.equal(m.chaosRule, undefined);
  assert.equal("chaos" in publicState(m, true, true), false);
});

test("chaos rules change the award; blitz shortens the turn", () => {
  assert.equal((finish(started(true), "double_stakes").lastRound as any).award, 28);
  assert.equal((finish(started(true), "big_bonus").lastRound as any).award, 14 + CHAOS_BIG_BONUS);
  assert.equal((finish(started(true), "blitz").lastRound as any).award, 14);
  assert.equal(chaosAward("big_bonus", "locked", 10), 10);
  const blitz = started(true);
  blitz.chaosRule = "blitz";
  blitz.board = place([], tile(6, 6), "left", 0);
  blitz.opening = false;
  blitz.turn = 0;
  blitz.hands = [[tile(6, 1), tile(2, 2), tile(3, 3), tile(4, 4)], [tile(5, 5)], [tile(0, 1)], [tile(0, 2)]];
  blitz.deadline = clock + 1000;
  const after = apply(blitz, users[0], { type: "play_tile", tileId: tile(6, 1), side: "right" }, clock, random);
  // Seat 1 holds no legal tile, so it keeps the 5 s pass delay; check the rule through a legal seat instead.
  assert.ok(after.deadline! - clock <= Math.max(CHAOS_BLITZ_SECONDS, 5) * 1000);
  const legal = started(true);
  legal.chaosRule = "blitz";
  legal.board = place([], tile(6, 6), "left", 0);
  legal.opening = false;
  legal.turn = 0;
  legal.hands = [[tile(6, 1), tile(2, 2)], [tile(1, 5), tile(3, 3), tile(4, 4), tile(5, 5)], [tile(0, 1)], [tile(0, 2)]];
  legal.deadline = clock + 1000;
  const turn1 = apply(legal, users[0], { type: "play_tile", tileId: tile(6, 1), side: "right" }, clock, random);
  assert.equal(turn1.turn, 1);
  assert.equal(turn1.deadline, clock + CHAOS_BLITZ_SECONDS * 1000);
});

test("chaos state is public only to mode-aware clients", () => {
  const m = started(true);
  assert.equal("chaos" in publicState(m, true, true), false);
  const state = publicState(m, true, "chaos") as Record<string, unknown>;
  assert.equal(state.chaos, true);
  assert.equal(state.chaosRule, m.chaosRule);
  assert.equal("chaos" in publicState(m, true, false), false);
});

test("chaos results are never forwarded for rating", async () => {
  const m = started(true);
  m.status = "completed";
  m.winner = 0;
  m.completedAt = clock;
  m.finalizationId = `${m.id}:final:v1`;
  const result = finalResult(m)!;
  assert.equal((result as any).chaos, true);
  const tables = new Map<string, Map<string, string>>();
  const rows: { id: string; payload: string }[] = [{ id: m.finalizationId, payload: JSON.stringify(result) }];
  const sql = {
    exec(query: string, ...bindings: unknown[]) {
      if (query.startsWith("INSERT OR IGNORE INTO rejected_finalizations")) {
        const t = tables.get("rejected") ?? new Map();
        t.set(bindings[0] as string, bindings[1] as string);
        tables.set("rejected", t);
      }
      if (query.startsWith("SELECT"))
        return { toArray: () => rows.filter((r) => !tables.get("rejected")?.has(r.id)) };
      return { toArray: () => [] };
    },
  };
  let calls = 0;
  const outcome = await forwardFinalizations(
    sql,
    { RESULT_FORWARDING: "on", SUPABASE_URL: "https://example.supabase.co", SUPABASE_SERVICE_ROLE_KEY: "k" } as any,
    (async () => { calls++; return new Response("{}"); }) as typeof fetch,
  );
  assert.equal(calls, 0);
  assert.equal(outcome.pending, 0);
  assert.equal(tables.get("rejected")?.get(m.finalizationId), "chaos_unrated");
});
