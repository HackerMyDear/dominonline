import test from "node:test";
import assert from "node:assert/strict";
import { parseEnvelope } from "../src/protocol/validation";
import { deck } from "../src/match/DominoRules";

test("MASTER5 canonical tile identities are validated at the request boundary", () => {
  const input = (tileId: unknown) => ({
    v: 1,
    type: "action",
    moveId: "master5-move-001",
    expectedVersion: 4,
    action: { type: "play_tile", tileId, side: "left" },
  });
  for (const tileId of deck())
    assert.equal(parseEnvelope(input(tileId)).action.tileId, tileId);
  for (const tileId of [
    -1,
    7,
    14,
    21,
    28,
    35,
    42,
    49,
    9007199254740991,
    1.5,
    NaN,
    Infinity,
    "20",
    null,
  ])
    assert.throws(
      () => parseEnvelope(input(tileId)),
      /malformed_message/,
      `invalid tile ${String(tileId)}`,
    );
});
