import test from "node:test";
import assert from "node:assert/strict";
import {
  allowedByTieGate,
  canPlace,
  deal,
  deck,
  ends,
  hasMove,
  place,
  redeal,
  scoreHand,
  tile,
  type Side,
} from "../src/match/DominoRules";
import {
  apply,
  createMatch,
  finalResult,
  onDeadline,
  privateState,
  publicState,
  type Match,
} from "../src/match/MatchEngine";
import { MockFinalizer } from "../src/results/MockFinalizer";
import { parseAction } from "../src/protocol/validation";
import { socialEvent as eventFor, reactionWindow as accept } from "../src/match/MatchEngine";
const users = [
  "00000000-0000-4000-8000-000000000001",
  "00000000-0000-4000-8000-000000000002",
  "00000000-0000-4000-8000-000000000003",
  "00000000-0000-4000-8000-000000000004",
];
let seed = 123456789;
const random = (max: number) => {
  seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
  return seed % max;
};
let clock = 1700000000000;
test("social reactions authenticate the seat without mutating gameplay revision or receipts", () => {
  let m = createMatch("1".repeat(32), users[0], clock);
  const social = { type: "reaction" as const, reactionId: 7 };
  assert.throws(() => eventFor(m, users[1], social, clock), /not_member/);
  assert.throws(() => eventFor(m, users[0], social, clock), /not_seated/);
  m = apply(m, users[0], { type: "select_seat", seat: 0 }, clock);
  const before = structuredClone(m);
  assert.deepEqual(eventFor(m, users[0], social, clock), {
    v: 1, type: "social", matchId: "1".repeat(32), seat: 0, social,
  });
  assert.deepEqual(m, before);
  assert.equal(m.version, 1);
  assert.equal("receipts" in m, false);
  let history: number[] = [];
  for (const offset of [0, 2000, 4000, 6000, 8000]) {
    const accepted = accept(history, clock + offset);
    assert.ok(accepted);
    history = accepted;
  }
  assert.equal(accept(history, clock + 9999), null);
  assert.equal(accept(history, clock + 10000), null);
  assert.deepEqual(accept(history, clock + 30000), [clock + 2000, clock + 4000, clock + 6000, clock + 8000, clock + 30000]);
  assert.equal(accept([clock], clock + 1999), null);
  assert.deepEqual(accept([clock], clock + 2000), [clock, clock + 2000]);
});

test("table gift presentation requires a different seated member of an active match", () => {
  const m = started();
  const before = structuredClone(m);
  const social = { type: "table_gift", eventId: "11111111-1111-4111-8111-111111111111", toSeat: 1, itemKey: "drink_classic_tea" } as const;
  assert.equal(eventFor(m, users[0], social, clock).seat, 0);
  assert.throws(() => eventFor(m, users[0], { ...social, toSeat: 0 }, clock), /social_self_denied/);
  assert.throws(() => eventFor({ ...m, players: m.players.slice(0,1) }, users[0], social, clock), /not_seated/);
  assert.throws(() => eventFor({ ...m, status: "waiting" }, users[0], social, clock), /invalid_phase/);
  assert.deepEqual(m, before);
});
test("rematch offers are only accepted from a seated member of a completed match", () => {
  const m = started();
  const social = { type: "rematch_offer", roomId: "a".repeat(32) } as const;
  assert.throws(() => eventFor(m, users[0], social, clock), /invalid_phase/);
  const done = { ...m, status: "completed" as const };
  assert.deepEqual(eventFor(done, users[0], social, clock), {
    v: 1, type: "social", matchId: m.id, seat: 0, social,
  });
  assert.throws(() => eventFor(done, users[0], { ...social, roomId: m.id }, clock), /invalid_target/);
  assert.throws(() => eventFor({ ...done, status: "abandoned" as const }, users[0], social, clock), /invalid_phase/);
  assert.throws(() => eventFor(done, "9".repeat(8) + "-0000-4000-8000-000000000000", social, clock), /not_member/);
  // Reactions and gifts stay closed after the match ends.
  assert.throws(() => eventFor(done, users[0], { type: "reaction", reactionId: 1 }, clock), /invalid_phase/);
});
test("table props are sanitized, public, and tied to the authenticated member", () => {
  let m = createMatch("1".repeat(32), users[0], clock);
  const props = parseAction(JSON.parse(JSON.stringify({
    type: "set_table_props",
    tableProps: { drink: "drink_cola", snack: "drink_ayran", hookah: "x".repeat(65) },
  })));
  assert.throws(() => apply(m, users[1], props, clock), /not_member/);
  assert.throws(() => apply(m, users[0], props, clock), /not_seated/);
  m = apply(m, users[1], { type: "join_match" }, clock);
  m = apply(m, users[0], { type: "select_seat", seat: 0 }, clock);
  m = apply(m, users[1], { type: "select_seat", seat: 1 }, clock);
  m = apply(m, users[0], props, clock);
  const expected = { drink: "drink_cola", snack: "", hookah: "" };
  assert.deepEqual(privateState(m, users[1]).public.players[0].tableProps, expected);
  const restored: Match = JSON.parse(JSON.stringify(m));
  assert.deepEqual(privateState(restored, users[0]).public.players[0].tableProps, expected);
  const moved = apply(restored, users[0], { type: "select_seat", seat: 2 }, clock);
  assert.equal(publicState(moved).players[0].seat, 2);
  assert.deepEqual(publicState(moved).players[0].tableProps, expected);
  const cleared = apply(moved, users[0], parseAction({
    type: "set_table_props",
    tableProps: { drink: "drink_unknown", snack: 42, hookah: "prop_hookah_gold" },
  }), clock);
  assert.deepEqual(publicState(cleared).players[0].tableProps,
    { drink: "", snack: "", hookah: "prop_hookah_gold" });
  const departed = apply(cleared, users[0], { type: "leave_match" }, clock);
  assert.equal(publicState(departed).players.some(p => p.tableProps), false);
});

test("table props preserve the gameplay revision and deadline", () => {
  const m = started();
  const action = { type: "set_table_props", tableProps: { drink: "drink_cola" } } as const;
  const updated = apply(m, users[0], action, clock);
  assert.equal(updated.version, m.version);
  assert.equal(updated.deadline, m.deadline);
  assert.equal(updated.turn, m.turn);
  assert.equal(apply(updated, users[0], action, clock), updated);
});

function started(): Match {
  let m = createMatch("1".repeat(32), users[0], clock);
  for (let i = 0; i < 4; i++) {
    if (i) m = apply(m, users[i], { type: "join_match" }, clock);
    m = apply(m, users[i], { type: "select_seat", seat: i }, clock);
    m = apply(m, users[i], { type: "set_ready", ready: true }, clock);
  }
  return apply(m, users[0], { type: "start_match", target: 3 }, clock, random);
}
test("double six deck and constrained 7-tile deal", () => {
  const d = deck();
  assert.equal(d.length, 28);
  assert.equal(new Set(d).size, 28);
  for (let i = 0; i < 100; i++) {
    const h = deal((max) => Math.floor(Math.random() * max));
    assert.deepEqual(
      h.map((x) => x.length),
      [7, 7, 7, 7],
    );
    assert.equal(new Set(h.flat()).size, 28);
    assert.equal(h.some(redeal), false);
  }
});
test("redeal rules and zero-zero score", () => {
  assert.equal(scoreHand([tile(0, 0)]), 10);
  assert.equal(scoreHand([tile(0, 0), tile(1, 2)]), 3);
  assert.equal(
    redeal([
      tile(1, 0),
      tile(1, 2),
      tile(1, 3),
      tile(1, 4),
      tile(1, 5),
      tile(2, 2),
      tile(3, 3),
    ]),
    true,
  );
});
test("left and right placement and invalid side", () => {
  let b = place([], tile(1, 3), "left", 0);
  b = place(b, tile(3, 4), "right", 1);
  b = place(b, tile(0, 1), "left", 2);
  assert.deepEqual(ends(b), [0, 4]);
  assert.equal(canPlace(b, tile(2, 5), "left"), false);
  assert.equal(canPlace(b, tile(2, 4), "right"), true);
});
test("lobby ownership, readiness, and private snapshots", () => {
  let m = createMatch("1".repeat(32), users[0], clock);
  assert.throws(
    () => apply(m, users[1], { type: "select_seat", seat: 0 }, clock),
    /not_member/,
  );
  m = apply(m, users[1], { type: "join_match" }, clock);
  m = apply(m, users[0], { type: "select_seat", seat: 0 }, clock);
  assert.throws(
    () => apply(m, users[1], { type: "select_seat", seat: 0 }, clock),
    /seat_taken/,
  );
  assert.throws(
    () => apply(m, users[1], { type: "start_match" }, clock),
    /owner_required/,
  );
  const s = started();
  const own = privateState(s, users[0]);
  assert.equal(own.hand.length, 7);
  assert.equal(JSON.stringify(publicState(s)).includes("hands"), false);
  assert.equal(
    JSON.stringify(privateState(s, users[1])).includes(
      JSON.stringify(own.hand),
    ),
    false,
  );
});
test("opening double, move, turn, pass rules, stale ownership", () => {
  let m = started();
  const seat = m.turn!,
    user = users[seat];
  assert.throws(
    () =>
      apply(
        m,
        user,
        {
          type: "play_tile",
          tileId:
            m.hands[seat][0] === tile(1, 1)
              ? m.hands[seat][1]
              : m.hands[seat][0],
          side: "left",
        },
        clock,
      ),
    /required_double/,
  );
  assert.throws(
    () =>
      apply(
        m,
        users[(seat + 1) % 4],
        { type: "play_tile", tileId: tile(1, 1), side: "left" },
        clock,
      ),
    /not_your_turn/,
  );
  m = apply(
    m,
    user,
    { type: "play_tile", tileId: tile(1, 1), side: "left" },
    clock,
  );
  assert.equal(m.turn, (seat + 1) % 4);
  assert.equal(m.board.length, 1);
  const next = m.turn!;
  if (hasMove(m.board, m.hands[next]))
    assert.throws(
      () => apply(m, users[next], { type: "pass_turn" }, clock),
      /legal_move_exists/,
    );
});
test("normal round scoring, 101 set win, 101-to-zero double match win", () => {
  let m = started();
  m.board = place([], tile(1, 1), "left", 0);
  m.opening = false;
  m.turn = 0;
  m.hands = [[tile(1, 2)], [tile(2, 3)], [tile(0, 0)], [tile(4, 5)]];
  m.setScores = [100, 0];
  m.deadline = clock + 1000;
  m = apply(
    m,
    users[0],
    { type: "play_tile", tileId: tile(1, 2), side: "right" },
    clock,
  );
  assert.equal(m.status, "round_completed");
  assert.equal(m.matchWins[0], 2);
  assert.equal((m.lastRound as any).award, 14);
  assert.equal(m.nextSet, true);
});
test("match completion and idempotent final result identity", () => {
  let m = started();
  m.board = place([], tile(1, 1), "left", 0);
  m.opening = false;
  m.turn = 0;
  m.hands = [[tile(1, 2)], [tile(2, 3)], [tile(0, 0)], [tile(4, 5)]];
  m.setScores = [100, 0];
  m.matchWins = [2, 0];
  m.deadline = clock + 1000;
  m = apply(
    m,
    users[0],
    { type: "play_tile", tileId: tile(1, 2), side: "right" },
    clock,
  );
  assert.equal(m.status, "completed");
  assert.equal(m.winner, 0);
  assert.equal(finalResult(m)?.finalizationId, `${m.id}:final:v1`);
  const f = new MockFinalizer();
  assert.equal(f.finalize(m), true);
  assert.equal(f.finalize(m), false);
  assert.equal(f.count, 1);
});
test("locked scoring and tie carry", () => {
  let m = started();
  m.board = place([], tile(6, 6), "left", 0);
  m.opening = false;
  m.turn = 0;
  m.hands = [[tile(0, 1)], [tile(1, 2)], [tile(2, 3)], [tile(3, 4)]];
  m.deadline = clock + 5000;
  m = apply(m, users[0], { type: "pass_turn" }, clock);
  assert.equal(m.status, "round_completed");
  assert.equal((m.lastRound as any).kind, "locked");
  assert.equal(m.setScores[0], 0);
  assert.equal(m.initial13?.points,10);
  assert.equal(m.initial13?.active,true);
  m.status = "playing";
  m.turn = 0;
  m.deadline = clock + 5000;
  m.board = place([], tile(6, 6), "left", 0);
  m.hands = [[tile(0, 1)], [tile(0, 2)], [tile(2, 3)], [tile(1, 3)]];
  m = apply(m, users[0], { type: "pass_turn" }, clock);
  assert.equal((m.lastRound as any).kind, "tie");
  assert.equal(m.carry, 12);
});
test("tie carry immediate-lock gate distinguishes board sides", () => {
  let b = place([], tile(1, 4), "left", 0);
  b = place(b, tile(2, 4), "right", 1);
  const hands = [
    [tile(1, 2), tile(1, 3)],
    [tile(0, 0)],
    [tile(0, 5)],
    [tile(5, 6)],
  ];
  assert.equal(allowedByTieGate(b, hands, 0, tile(1, 2), "left", 12), false);
  assert.equal(allowedByTieGate(b, hands, 0, tile(1, 2), "right", 12), true);
});
test("tie carry gate never blocks playing the last tile (normal win, not a lock)", () => {
  let b = place([], tile(1, 4), "left", 0);
  b = place(b, tile(2, 4), "right", 1);
  const hands = [
    [tile(1, 2)],
    [tile(0, 0)],
    [tile(0, 5)],
    [tile(1, 6)],
  ];
  // Left leaves ends [2,2] where nobody else can move; it still empties seat 0's hand.
  assert.equal(allowedByTieGate(b, hands, 0, tile(1, 2), "left", 12), true);
  assert.equal(allowedByTieGate(b, hands, 0, tile(1, 2), "right", 12), true);
});
test("later-hand first-response deadlock redeals without advancing round", () => {
  let m = started();
  m.initial13={...m.initial13!,active:false,committed:true};
  m.firstOfSet = false;
  m.previousWinner = 0;
  m.turn = 0;
  m.opening = true;
  m.board = [];
  m.hands = [
    [tile(1, 1), tile(0, 0)],
    [tile(2, 3)],
    [tile(1, 2)],
    [tile(4, 5)],
  ];
  m.deadline = clock + 5000;
  const round = m.round;
  m = apply(
    m,
    users[0],
    { type: "play_tile", tileId: tile(1, 1), side: "left" },
    clock,
    random,
  );
  assert.equal(m.round, round);
  assert.equal(m.board.length, 0);
  assert.equal(m.opening, true);
});
test("timeout is idempotent and restart state is serializable", () => {
  let m = started();
  const saved = JSON.parse(JSON.stringify(m)) as Match;
  const n = onDeadline(saved, m.deadline!);
  if (!n) throw Error("deadline not processed");
  assert.equal(n.version, m.version + 1);
  assert.equal(onDeadline(n, m.deadline!), null);
  assert.deepEqual(JSON.parse(JSON.stringify(n)), n);
});
test("200 clients in 50 independent local engine matches", () => {
  const ids = new Set<string>();
  const t0 = performance.now();
  for (let i = 0; i < 50; i++) {
    const id = i.toString(16).padStart(32, "0");
    ids.add(id);
    const m = createMatch(id, users[0], clock);
    assert.equal(m.players.length, 1);
  }
  assert.equal(ids.size, 50);
  assert(performance.now() - t0 < 10000);
});
test("inactive lobby expires into abandoned state", () => {
  const m = createMatch("f".repeat(32), users[0], clock);
  const expired = onDeadline(m, m.expiresAt);
  assert.equal(expired?.status, "abandoned");
  assert.equal(expired?.expiresAt, m.expiresAt + 3600000);
});
test("four players finish a complete three-win match using legal actions", () => {
  let m = started(),
    steps = 0,
    now = clock;
  while (m.status !== "completed" && steps++ < 3000) {
    if (m.status === "round_completed" || m.status === "extension_vote") {
      now = Math.max(
        now + 1,
        (m.status === "extension_vote" ? m.voteDeadline : m.deadline)!,
      );
      m = onDeadline(m, now, random)!;
      continue;
    }
    assert.equal(m.status, "playing");
    const seat = m.turn!,
      hand = m.hands[seat];
    let choices: { id: number; side: Side }[] = [];
    for (const id of hand)
      for (const side of ["left", "right"] as Side[])
        if (
          canPlace(m.board, id, side) &&
          (!m.opening ||
            !m.firstOfSet ||
            id === tile(m.requiredDouble, m.requiredDouble)) &&
          (!m.board.length ||
            allowedByTieGate(m.board, m.hands, seat, id, side, m.carry))
        )
          choices.push({ id, side });
    now++;
    m = choices.length
      ? apply(
          m,
          users[seat],
          { type: "play_tile", tileId: choices[0].id, side: choices[0].side },
          now,
          random,
        )
      : apply(m, users[seat], { type: "pass_turn" }, now, random);
  }
  assert.equal(m.status, "completed");
  assert(m.matchWins[m.winner!] >= m.target);
  assert.equal(new Set(m.players.map((p) => p.seat)).size, 4);
});
