import test from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { createMatch } from "../src/match/MatchEngine";
import {
  attestAuthorityMatch,
  awardFor,
  levelForXp,
} from "../src/results/TrustedResult";
import { LocalRewardLedger } from "../scripts/local-reward-ledger";
import { users } from "./pilot-fixtures";

function completed() {
  const m = createMatch("a".repeat(32), users[0], Date.now());
  m.players = users.map((userId, seat) => ({ userId, seat, ready: true }));
  m.status = "completed";
  m.winner = 0;
  m.completedAt = Date.now();
  m.finalizationId = m.id + ":final:v1";
  m.matchWins = [3, 0];
  m.setScores = [101, 20];
  return m;
}
test("MASTER7 trusted results reject forged/incomplete identity, winner and match; awards follow server policy", async () => {
  const key = crypto.getRandomValues(new Uint8Array(32)),
    m = completed(),
    a = await attestAuthorityMatch(m, key);
  assert.deepEqual(awardFor(a.payload, users[0]), {
    policy: 1,
    xp: 15,
    coins: 0,
  });
  assert.equal(awardFor(a.payload, users[1]).xp, 10);
  assert.throws(() => awardFor(a.payload, "other"), /not_participant/);
  for (const mutate of [
    (x: any) => (x.id = "invented"),
    (x: any) => (x.players[1].userId = x.players[0].userId),
    (x: any) => (x.winner = 1),
    (x: any) => (x.status = "playing"),
  ]) {
    const n = structuredClone(m);
    mutate(n);
    await assert.rejects(attestAuthorityMatch(n, key));
  }
  assert.equal(levelForXp(99, [0, 100, 200, 300, 400]), 1);
  assert.equal(levelForXp(100, [0, 100, 200, 300, 400]), 2);
  assert.equal(levelForXp(400, [0, 100, 200, 300, 400]), 5);
  assert.throws(() => levelForXp(-1, [0, 100]));
});
test("MASTER7 local SQLite atomically persists four own receipts across restart, replay, timeout and concurrent retry", async () => {
  const key = crypto.getRandomValues(new Uint8Array(32)),
    m = completed(),
    a = await attestAuthorityMatch(m, key),
    path = join(
      mkdtempSync(join(tmpdir(), "domino-master7-")),
      "receipts.sqlite",
    );
  let ledger = new LocalRewardLedger(path, key);
  try {
    await assert.rejects(ledger.record(a, true), /persistence_interruption/);
    assert.equal(ledger.count, 0);
    assert.equal(await ledger.record(a), true);
    assert.equal(ledger.count, 4);
    assert.equal(await ledger.record(a), false); // result response lost: retry is safe
    const copies = await Promise.all(
      Array.from({ length: 8 }, () => ledger.record(a)),
    );
    assert.ok(copies.every((x) => x === false));
    assert.equal(ledger.count, 4);
    const conflict = structuredClone(m);
    conflict.setScores = [101, 30];
    await assert.rejects(
      ledger.record(await attestAuthorityMatch(conflict, key)),
      /conflicting_result/,
    );
    const forged = structuredClone(a);
    forged.payload.finalSetScores = [101, 40];
    await assert.rejects(ledger.record(forged), /forged_result/);
    await assert.rejects(
      ledger.record(
        await attestAuthorityMatch(
          m,
          crypto.getRandomValues(new Uint8Array(32)),
        ),
      ),
      /forged_result/,
    );
    assert.throws(
      () => ledger.ownReceipt(m.id, { user: users[0], expires: 1 }),
      /auth_expired/,
    );
    assert.throws(
      () =>
        ledger.ownReceipt(m.id, {
          user: "wrong-account",
          expires: Date.now() + 1000,
        }),
      /receipt_unavailable/,
    );
    assert.throws(
      () =>
        ledger.ownReceipt("invalid", {
          user: users[0],
          expires: Date.now() + 1000,
        }),
      /receipt_unavailable/,
    );
    ledger.close();
    ledger = new LocalRewardLedger(path, key);
    assert.equal(ledger.count, 4);
    assert.equal(
      ledger.ownReceipt(m.id, { user: users[0], expires: Date.now() + 1000 })
        .xp,
      15,
    );
    assert.equal(
      ledger.ownReceipt(m.id, { user: users[1], expires: Date.now() + 1000 })
        .xp,
      10,
    );
  } finally {
    ledger.close();
  }
});
