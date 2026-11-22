import test from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { resolve } from "node:path";
import { readFileSync } from "node:fs";
import {
  apply,
  createMatch,
  onDeadline,
  privateState,
  publicState,
  type Match,
} from "../src/match/MatchEngine";
import {
  deck,
  deal,
  place,
  ends,
  tile,
  redeal,
  scoreHand,
  type Side,
} from "../src/match/DominoRules";

const executable = resolve(
  process.env.DOMINONLINE_NATIVE_TEST_OUTPUT ??
    fileURLToPath(new URL("../.verification/native", import.meta.url)),
  "rules-runner.exe",
);
const now = 1700000000000;
const users = [1, 2, 3, 4].map(
  (i) => `00000000-0000-4000-8000-${i.toString().padStart(12, "0")}`,
);
type Fixture = {
  board: [number, Side][];
  hands: number[][];
  actor?: number;
  turn?: number;
  carry?: number;
  first?: boolean;
  required?: number;
  scores?: [number, number];
  wins?: [number, number];
  target?: number;
  action?: "play" | "pass" | "timeout";
  tileId?: number;
  side?: Side;
  choice?: number;
};
function native(lines: string[]): any[] {
  const r = spawnSync(executable, [], {
    input: lines.join("\n") + "\n",
    encoding: "utf8",
    maxBuffer: 16 * 1024 * 1024,
  });
  assert.equal(r.status, 0, r.stderr || r.error?.message);
  return r.stdout
    .trim()
    .split("\n")
    .map((line) => JSON.parse(line));
}
function encode(f: Fixture): string {
  const fields: any[] = [
    "SCENARIO",
    f.actor ?? 0,
    f.turn ?? 0,
    f.carry ?? 0,
    f.first ? 1 : 0,
    f.required ?? 1,
    ...(f.scores ?? [0, 0]),
    ...(f.wins ?? [0, 0]),
    f.target ?? 3,
    f.choice ?? 0,
    f.board.length,
  ];
  for (const [id, side] of f.board) fields.push(id, side === "left" ? 0 : 1);
  for (const h of f.hands) fields.push(h.length, ...h);
  fields.push(
    f.action === "timeout" ? 2 : f.action === "pass" ? 1 : 0,
    f.tileId ?? 0,
    f.side === "right" ? 1 : 0,
  );
  return fields.join(" ");
}
function state(f: Fixture): Match {
  const m = createMatch("a".repeat(32), users[0], now);
  // Core scenario fixtures represent the post-GAME-003 phase. Initial13 parity has its own native sequences.
  m.initial13 = {...m.initial13!,active:false,committed:true};
  m.players = users.map((userId, seat) => ({ userId, seat, ready: true }));
  m.status = "playing";
  m.hands = structuredClone(f.hands);
  m.board = [];
  for (const [id, side] of f.board)
    m.board = place(m.board, id, side, m.board.length);
  m.sequence = f.board.length;
  m.turn = f.turn ?? 0;
  m.carry = f.carry ?? 0;
  m.firstOfSet = f.first ?? false;
  m.requiredDouble = f.required ?? 1;
  m.previousWinner = f.actor ?? 0;
  m.opening = !f.board.length;
  m.setScores = f.scores ?? [0, 0];
  m.matchWins = f.wins ?? [0, 0];
  m.target = f.target ?? 3;
  m.round = 1;
  m.deadline = now + 15000;
  return m;
}
function cloud(f: Fixture): { accepted: boolean; m: Match } {
  const before = state(f);
  try {
    const m =
      f.action === "timeout"
        ? onDeadline(before, before.deadline!, (max) => (f.choice ?? 0) % max)!
        : apply(
            before,
            users[f.actor ?? 0],
            f.action === "pass"
              ? { type: "pass_turn" }
              : {
                  type: "play_tile",
                  tileId: f.tileId ?? 0,
                  side: f.side ?? "left",
                },
            now,
          );
    return { accepted: true, m };
  } catch {
    return { accepted: false, m: before };
  }
}
function compare(f: Fixture, n: any) {
  const c = cloud(f);
  assert.equal(c.accepted, n.accepted, JSON.stringify(f));
  if (n.redeal) {
    assert.equal(c.m.board.length, 0);
    assert.equal(c.m.round, 1);
    return;
  }
  assert.deepEqual(ends(c.m.board), n.ends);
  assert.deepEqual(
    c.m.hands.map((h) => h.length),
    n.counts,
  );
  if (c.m.status === "playing") {
    assert.equal(c.m.turn, n.turn);
    if (c.accepted)
      assert.equal(
        c.m.deadline! - (f.action === "timeout" ? now + 15000 : now),
        n.duration * 1000,
      );
  }
  if (n.kind) {
    assert.equal(c.m.lastRound?.winner, n.winner < 0 ? null : n.winner);
    assert.equal(c.m.lastRound?.award, n.award);
    assert.equal(c.m.lastRound?.kind, ["", "normal", "locked", "tie"][n.kind]);
  }
  assert.equal(c.m.carry, n.carry);
  assert.deepEqual(c.m.setScores, n.setScores);
  assert.deepEqual(c.m.matchWins, n.matchWins);
  assert.equal(c.m.winner, n.matchWinner < 0 ? null : n.matchWinner);
}
function rng(seed: number) {
  return (max: number) => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed % max;
  };
}

test("native C++ dealer and opening starter match 32 deterministic shuffle tapes", () => {
  const seeds = Array.from({ length: 32 }, (_, i) => i + 1),
    results = native(seeds.map((s) => `DEAL ${s}`));
  seeds.forEach((seed, i) => {
    const h = deal(rng(seed));
    assert.deepEqual(h, results[i].hands);
    assert.equal(
      results[i].starter,
      h.findIndex((hand) => hand.includes(tile(1, 1))),
    );
    assert.equal(new Set(h.flat()).size, 28);
  });
});
test("native initial-hand redeal rules and residual score fixtures", () => {
  const hs = [
    [0, 1, 2, 3, 4, 10, 18],
    [0, 1, 2, 3, 4, 5, 6],
    [0, 8, 16, 24, 32, 1, 2],
    [0, 8, 16, 24, 1, 2, 3],
  ];
  const out = native(hs.map((h) => `HAND ${h.length} ${h.join(" ")}`));
  hs.forEach((h, i) => {
    assert.equal(redeal(h), out[i].redeal);
    assert.equal(scoreHand(h), out[i].score);
  });
});
test("1512 native placement scenarios compare acceptance, endpoints, turn, counts and scoring", () => {
  const fs: Fixture[] = [];
  for (const initial of deck())
    for (const candidate of deck())
      if (initial !== candidate)
        for (const side of ["left", "right"] as Side[]) {
          const rest = deck().filter(
            (id) => id !== initial && id !== candidate,
          );
          fs.push({
            board: [[initial, "left"]],
            hands: [[candidate], [rest[0]], [rest[1]], [rest[2]]],
            tileId: candidate,
            side,
          });
        }
  const out = native(fs.map(encode));
  fs.forEach((f, i) => compare(f, out[i]));
  assert.equal(fs.length, 1512);
});
test("PASS, wrong turn, ownership, mandatory opening and timeout fixtures", () => {
  const fs: Fixture[] = [
    {
      board: [[tile(6, 6), "left"]],
      hands: [[tile(0, 1)], [tile(1, 2)], [tile(2, 3)], [tile(3, 4)]],
      action: "pass",
    },
    {
      board: [[tile(1, 1), "left"]],
      hands: [[tile(1, 2)], [tile(2, 3)], [tile(3, 4)], [tile(4, 5)]],
      action: "pass",
    },
    {
      board: [[tile(1, 1), "left"]],
      hands: [[tile(1, 2)], [tile(2, 3)], [tile(3, 4)], [tile(4, 5)]],
      actor: 1,
      tileId: tile(2, 3),
    },
    {
      board: [[tile(1, 1), "left"]],
      hands: [[tile(1, 2)], [tile(2, 3)], [tile(3, 4)], [tile(4, 5)]],
      tileId: tile(1, 3),
    },
    {
      board: [],
      hands: [
        [tile(1, 1), tile(1, 2)],
        [tile(2, 3)],
        [tile(3, 4)],
        [tile(4, 5)],
      ],
      first: true,
      tileId: tile(1, 2),
    },
    {
      board: [],
      hands: [
        [tile(1, 1), tile(1, 2)],
        [tile(2, 3)],
        [tile(3, 4)],
        [tile(4, 5)],
      ],
      first: true,
      action: "timeout",
    },
    {
      board: [],
      hands: [
        [tile(0, 1), tile(1, 2)],
        [tile(0, 2)],
        [tile(3, 4)],
        [tile(1, 3)],
      ],
      action: "timeout",
      choice: 1,
    },
    {
      board: [[tile(1, 1), "left"]],
      hands: [
        [tile(1, 2), tile(1, 3)],
        [tile(2, 3)],
        [tile(3, 4)],
        [tile(4, 5)],
      ],
      action: "timeout",
      choice: 1,
    },
  ];
  // Later-round first-response redeal, its first-set exemption, and all timer bands.
  for (const first of [false, true])
    fs.push({
      board: [],
      hands: [
        [tile(1, 1), tile(1, 2)],
        [tile(2, 3)],
        [tile(1, 4)],
        [tile(4, 5)],
      ],
      first,
      tileId: tile(1, 1),
    });
  for (const hands of [
    [
      [tile(1, 2), tile(1, 3), tile(1, 4), tile(1, 5)],
      [tile(2, 3), tile(2, 4), tile(2, 5), tile(2, 6)],
      [tile(3, 4)],
      [tile(4, 5)],
    ],
    [[tile(1, 2)], [tile(3, 4), tile(3, 5)], [tile(1, 4)], [tile(4, 5)]],
    [[tile(0, 0)], [tile(2, 3), tile(3, 5)], [tile(1, 4)], [tile(4, 5)]],
  ])
    fs.push({ board: [[tile(1, 1), "left"]], hands, action: "timeout" });
  const out = native(fs.map(encode));
  fs.forEach((f, i) => compare(f, out[i]));
});
test("timeout ranks legal moves by pips, double, canonical tile id and side without randomness", () => {
  const cases: { name: string; fixture: Fixture; selected: number; side: Side }[] = [
    {
      name: "C7b [1|2, 1|3] chooses 1|3",
      fixture: { board: [[8, "left"]], hands: [[9, 10], [17], [25], [33]], action: "timeout" },
      selected: 10, side: "left",
    },
    {
      name: "double wins equal pip sum even with a larger tile id",
      fixture: { board: [], hands: [[12, 24], [25], [33], [41]], action: "timeout" },
      selected: 24, side: "left",
    },
    {
      name: "equal non-doubles use tile id before side and hand order",
      fixture: { board: [[9, "left"]], hands: [[19, 13], [25], [33], [41]], action: "timeout" },
      selected: 13, side: "left",
    },
    {
      name: "higher pip sum wins over a lower double",
      fixture: { board: [], hands: [[24, 20], [25], [33], [41]], action: "timeout" },
      selected: 20, side: "left",
    },
    {
      name: "unplayable high tile is excluded and right-only placement remains legal",
      fixture: { board: [[9, "left"]], hands: [[48, 1, 20], [25], [33], [41]], action: "timeout" },
      selected: 20, side: "right",
    },
    {
      name: "mandatory opening precedes pip ranking",
      fixture: { board: [], hands: [[48, 8], [25], [33], [41]], first: true, action: "timeout" },
      selected: 8, side: "left",
    },
    {
      name: "forbidden higher-pip tie lock is filtered before ranking",
      fixture: { board: [[9, "left"]], hands: [[10, 11], [26], [41], [0]], carry: 12, action: "timeout" },
      selected: 10, side: "left",
    },
  ];
  for (const { name, fixture, selected, side } of cases) {
    for (const hand of [fixture.hands[0], [...fixture.hands[0]].reverse()]) {
      for (const choice of [0, 1, 2, 3, 999]) {
        const f = { ...fixture, hands: [hand, ...fixture.hands.slice(1)], choice };
        const n = native([encode(f)])[0];
        assert.equal(n.accepted, true, name);
        assert.equal(hand[n.selected], selected, name);
        const c = cloud(f);
        assert.equal(c.accepted, true, name);
        const played = c.m.board.find((entry) => entry.sequence === fixture.board.length);
        assert.equal(played?.id, selected, name);
        assert.equal(played?.side, side, name);
        compare(f, n);
      }
    }
  }
  const f = cases[0].fixture;
  const before = state(f);
  const after = onDeadline(before, before.deadline!, () => {
    assert.fail("auto-move selection must not consume randomness");
  })!;
  assert.deepEqual(ends(after.board), [3, 1]);
  assert.deepEqual(before.hands[0], [9, 10]);
  assert.equal("hands" in publicState(after), false);
  for (let seat = 0; seat < 4; ++seat) {
    const snapshot = privateState(after, users[seat]);
    assert.deepEqual(snapshot.hand, after.hands[seat]);
    assert.equal("hands" in snapshot, false);
    assert.equal("hand" in snapshot.public, false);
    assert.equal("hands" in snapshot.public, false);
  }
});

test("normal/locked/tie carry scores and 101 set versus match completion", () => {
  const fs: Fixture[] = [];
  for (const carry of [0, 12, 30])
    for (const scores of [
      [0, 0],
      [100, 2],
      [100, 0],
    ] as [number, number][])
      for (const wins of [
        [0, 0],
        [2, 0],
      ] as [number, number][])
        fs.push({
          board: [[tile(1, 1), "left"]],
          hands: [[tile(1, 2)], [tile(2, 3)], [tile(0, 0)], [tile(4, 5)]],
          carry,
          scores,
          wins,
          tileId: tile(1, 2),
          side: "right",
        });
  fs.push({
    board: [[tile(6, 6), "left"]],
    hands: [[tile(0, 1)], [tile(0, 2)], [tile(2, 3)], [tile(1, 3)]],
    carry: 30,
    action: "pass",
  });
  for (const carry of [0, 8])
    fs.push({
      board: [[tile(6, 6), "left"]],
      hands: [[tile(0, 1)], [tile(0, 2)], [tile(2, 3)], [tile(1, 3)]],
      carry,
      action: "pass",
    });
  fs.push({
    board: [[tile(6, 6), "left"]],
    hands: [[tile(3, 5)], [tile(0, 1)], [tile(2, 4)], [tile(0, 2)]],
    carry: 12,
    action: "pass",
  });
  const out = native(fs.map(encode));
  fs.forEach((f, i) => compare(f, out[i]));
});

function conservedTieFixture(): Fixture {
  const f = JSON.parse(
    readFileSync(new URL("./fixtures/tie-carry.json", import.meta.url), "utf8"),
  ) as Fixture;
  const tiles = [...f.board.map((x) => x[0]), ...f.hands.flat()];
  assert.equal(tiles.length, 28);
  assert.equal(new Set(tiles).size, 28);
  return f;
}
test("regression: Unreal timeout selection filters forbidden tie-locks to match Cloudflare", () => {
  const f = conservedTieFixture(),
    before = state(f);
  assert.deepEqual(ends(before.board), [1, 2]);
  const n = native([encode(f)])[0],
    c = cloud(f);
  assert.ok(n.options > 0);
  assert.equal(n.gateAllowed, true);
  assert.equal(n.accepted, true);
  assert.deepEqual(n.ends, ends(c.m.board));
  assert.equal(n.turn, c.m.turn);
  assert.equal(c.accepted, true);
  // 1|3 on the left is permitted and outranks the old random 1|2 on the right.
  assert.equal(n.selected, 1);
  assert.deepEqual(ends(c.m.board), [3, 2]);
  assert.equal(c.m.turn, 1);
  assert.deepEqual(
    c.m.hands.map((h) => h.length),
    [1, 1, 1, 1],
  );
  // Both implementations agree for explicit player intentions in the same state.
  for (const side of ["left", "right"] as Side[]) {
    const manual: Fixture = { ...f, action: "play", tileId: tile(1, 2), side };
    compare(manual, native([encode(manual)])[0]);
  }
  // If every board-legal option locks, the carry gate must allow the lock.
  const mandatory: Fixture = {
    board: [[tile(6, 6), "left"]],
    hands: [[tile(5, 6), tile(1, 2)], [tile(0, 1)], [tile(2, 3)], [tile(3, 4)]],
    carry: 12,
    action: "play",
    tileId: tile(5, 6),
    side: "left",
  };
  const mandatoryNative = native([encode(mandatory)])[0];
  assert.equal(mandatoryNative.gateAllowed, true);
  assert.equal(mandatoryNative.accepted, true);
  compare(mandatory, mandatoryNative);
});
