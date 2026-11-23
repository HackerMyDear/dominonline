import { test } from "node:test";
import assert from "node:assert/strict";
import { playerAccess } from "../src/auth/PlayerAccess";

test("access verdicts are cached per user, expire, and fail open on RPC errors", async () => {
  const env = { SUPABASE_URL: "https://access.example", SUPABASE_SERVICE_ROLE_KEY: "secret" };
  let count = 0;
  const rpc = async (_request: RequestInfo | URL, init?: RequestInit) => {
    count++;
    const { p_user } = JSON.parse(String(init?.body));
    const banned = p_user === "banned";
    return Response.json({ banned, banned_until: null, anonymous: false, exists: true });
  };
  assert.equal((await playerAccess(env, "banned", 0, rpc))?.banned, true);
  assert.equal((await playerAccess(env, "banned", 59999, rpc))?.banned, true);
  assert.equal((await playerAccess(env, "other", 59999, rpc))?.banned, false);
  assert.equal(count, 2);
  assert.equal(await playerAccess(env, "banned", 60000, async () => new Response(null, { status: 503 })), null);
  assert.equal((await playerAccess(env, "banned", 60001, rpc))?.banned, true);
  assert.equal(count, 3);
});
