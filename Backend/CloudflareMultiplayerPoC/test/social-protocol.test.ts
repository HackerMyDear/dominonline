import test from "node:test";
import assert from "node:assert/strict";
import { parseEnvelope, parseSocialEnvelope as parse, parseSocialHello } from "../src/protocol/validation";

test("social reactions roundtrip without accepting gameplay or authority fields", () => {
  for (let reactionId = 0; reactionId < 8; reactionId++) {
    const social = { type: "reaction", reactionId };
    assert.deepEqual(parse(JSON.parse(JSON.stringify({ v: 1, type: "social", social }))), social);
  }
  for (const social of [null, [], { type: "reaction", reactionId: -1 },
    { type: "reaction", reactionId: 8 }, { type: "reaction", reactionId: 1.5 },
    { type: "reaction", reactionId: "1" }, { type: "reaction", reactionId: 0, text: "hi" },
    { type: "table_gift", reactionId: 0 }])
    assert.throws(() => parse({ v: 1, type: "social", social }), /malformed_message/);
  for (const extra of [{ seat: 3 }, { moveId: "reaction-123" }, { expectedVersion: 1 }, { v: 2 }])
    assert.throws(() => parse({ v: 1, type: "social", social: { type: "reaction", reactionId: 0 }, ...extra }), /malformed_message/);
  assert.throws(() => parseEnvelope({ v: 1, type: "social", social: { type: "reaction", reactionId: 0 } }), /malformed_message/);
  assert.doesNotThrow(() => parseSocialHello({ v: 1, type: "social_hello" }));
  for (const hello of [null, [], { v: 2, type: "social_hello" },
    { v: 1, type: "social_hello", seat: 0 }, { v: 1, type: "social" }])
    assert.throws(() => parseSocialHello(hello), /malformed_message/);
});

test("table gifts parse only whitelisted drinks, target seats and receipt UUIDs", () => {
  const social = { type: "table_gift", eventId: "11111111-1111-4111-8111-111111111111", toSeat: 2, itemKey: "drink_lemon_tea" };
  assert.deepEqual(parse({ v: 1, type: "social", social }), social);
  for (const extra of [{ toSeat: 4 }, { toSeat: -1 }, { toSeat: 1.5 }, { eventId: "unpaid" },
    { itemKey: "drink_cola" }, { itemKey: "drink_lemon_tea", price: 0 }])
    assert.throws(() => parse({ v: 1, type: "social", social: { ...social, ...extra } }), /malformed_message/);
});

test("rematch offers carry only a lowercase 32-hex room id", () => {
  const social = { type: "rematch_offer", roomId: "0123456789abcdef0123456789abcdef" };
  assert.deepEqual(parse({ v: 1, type: "social", social }), social);
  for (const bad of [{ roomId: "0123456789ABCDEF0123456789ABCDEF" }, { roomId: "abc" }, { roomId: 1 },
    { roomId: "0123456789abcdef0123456789abcdef", seat: 1 }])
    assert.throws(() => parse({ v: 1, type: "social", social: { ...social, ...bad } }), /malformed_message/);
});
