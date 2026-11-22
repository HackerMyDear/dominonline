import test from "node:test";
import assert from "node:assert/strict";
import { verifyTableGift, verifyTableProps } from "../src/match/TableCosmeticVerification";
import { users } from "./pilot-fixtures";

const env = { SUPABASE_URL: "https://fixture.supabase.co", SUPABASE_SERVICE_ROLE_KEY: "eyJfixture" };
const event = "11111111-1111-4111-8111-111111111111";
const props = { drink: "drink_classic_tea", snack: "snack_nuts", hookah: "prop_hookah_royal" };
const empty = { drink: "", snack: "", hookah: "" };

test("cosmetic RPCs use public wrappers and the shared service key headers", async () => {
  const sent: { url: string; init: RequestInit }[] = [];
  const fetcher = (async (url: unknown, init: RequestInit) => {
    sent.push({ url: String(url), init });
    return Response.json(String(url).endsWith("verify_table_props") ? ["snack_nuts", "drink_cola"] : true);
  }) as typeof fetch;
  assert.deepEqual(await verifyTableProps(env, users[0], props, fetcher), { ...empty, snack: "snack_nuts" });
  assert.equal(await verifyTableGift(env, users[0], event, "drink_lemon_tea", fetcher), true);
  assert.deepEqual(sent.map(r => r.url), ["https://fixture.supabase.co/rest/v1/rpc/verify_table_props",
    "https://fixture.supabase.co/rest/v1/rpc/verify_table_gift"]);
  assert.deepEqual(JSON.parse(String(sent[1].init.body)),
    { p_sender: users[0], p_event: event, p_item_key: "drink_lemon_tea" });
  for (const { init } of sent) {
    assert.equal(init.method, "POST");
    assert.deepEqual(init.headers, { apikey: "eyJfixture", authorization: "Bearer eyJfixture", "content-type": "application/json" });
  }
  await verifyTableGift({ ...env, SUPABASE_SERVICE_ROLE_KEY: "sb_secret_fixture" }, users[0], event, "drink_lemon_tea", fetcher);
  assert.deepEqual(sent[2].init.headers, { apikey: "sb_secret_fixture", "content-type": "application/json" });
});

test("missing configuration and insecure or invalid URLs cannot verify cosmetics", async () => {
  for (const config of [{}, { SUPABASE_URL: env.SUPABASE_URL },
    { ...env, SUPABASE_URL: "http://fixture.supabase.co" }, { ...env, SUPABASE_URL: "invalid" }]) {
    let calls = 0;
    const fetcher = (async () => { calls++; return Response.json(true); }) as typeof fetch;
    assert.equal(await verifyTableGift(config, users[0], event, "drink_lemon_tea", fetcher), false);
    assert.deepEqual(await verifyTableProps(config, users[0], props, fetcher), empty);
    assert.equal(calls, 0);
  }
});

test("only a literal boolean true verifies a gift and malformed ownership responses clear slots", async () => {
  for (const result of [false, null, "true", 1, {}, { verified: true }, [true]]) {
    const fetcher = (async () => Response.json(result)) as typeof fetch;
    assert.equal(await verifyTableGift(env, users[0], event, "drink_lemon_tea", fetcher), false);
    assert.deepEqual(await verifyTableProps(env, users[0], props, fetcher), empty);
  }
});

test("network errors, HTTP errors and invalid JSON fail closed for both cosmetic checks", async () => {
  for (const fetcher of [async () => { throw Error("offline"); },
    async () => new Response("unavailable", { status: 503 }), async () => new Response("invalid JSON")]) {
    assert.equal(await verifyTableGift(env, users[0], event, "drink_lemon_tea", fetcher as typeof fetch), false);
    assert.deepEqual(await verifyTableProps(env, users[0], props, fetcher as typeof fetch), empty);
  }
});

test("the service deadline aborts a stalled gift and prop request", async () => {
  let aborted = 0;
  const fetcher = ((_url: unknown, init: RequestInit) => new Promise<Response>((_resolve, reject) => {
    init.signal!.addEventListener("abort", () => { aborted++; reject(Error("aborted")); }, { once: true });
  })) as typeof fetch;
  const [gift, owned] = await Promise.all([verifyTableGift(env, users[0], event, "drink_lemon_tea", fetcher),
    verifyTableProps(env, users[0], props, fetcher)]);
  assert.equal(gift, false);
  assert.deepEqual(owned, empty);
  assert.equal(aborted, 2);
});
