import test from "node:test";
import assert from "node:assert/strict";
import {
  ADMOB_KEYS_URL,
  derToRawSignature,
  handleAdMobSsv,
  resetAdMobKeyCacheForTest,
  serviceHeaders,
  ssvEnabled,
  verifySsv,
} from "../src/ads/AdMobSsv";

const env = {
  ADMOB_SSV: "on",
  SUPABASE_URL: "https://example.supabase.co",
  SUPABASE_SERVICE_ROLE_KEY: "eyJservice-secret",
};
const grant = "22222222-2222-4222-8222-222222222222";
const user = "11111111-1111-4111-8111-111111111111";
const base = "https://worker.example/ads/admob-ssv";

function b64url(bytes: Uint8Array): string {
  return Buffer.from(bytes).toString("base64").replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
}

/** WebCrypto signs r||s; Google sends DER, so encode like Google does. */
function rawToDer(raw: Uint8Array): Uint8Array {
  const integer = (value: Uint8Array) => {
    let v = value;
    while (v.length > 1 && v[0] === 0 && !(v[1] & 0x80)) v = v.subarray(1);
    if (v[0] & 0x80) v = Uint8Array.from([0, ...v]);
    return Uint8Array.from([0x02, v.length, ...v]);
  };
  const body = Uint8Array.from([...integer(raw.subarray(0, 32)), ...integer(raw.subarray(32))]);
  return Uint8Array.from([0x30, body.length, ...body]);
}

async function signer(keyId = "3335741209") {
  const pair = (await crypto.subtle.generateKey({ name: "ECDSA", namedCurve: "P-256" }, true, ["sign", "verify"])) as CryptoKeyPair;
  const spki = new Uint8Array(await crypto.subtle.exportKey("spki", pair.publicKey));
  const keysJson = JSON.stringify({ keys: [{ keyId: Number(keyId), pem: "unused", base64: Buffer.from(spki).toString("base64") }] });
  async function url(fields: Record<string, string>, signingKeyId = keyId) {
    // Encoded the way AdMob sends it; the signature covers these exact bytes.
    const message = Object.entries(fields)
      .map(([k, v]) => `${k}=${encodeURIComponent(v)}`)
      .join("&");
    const raw = new Uint8Array(await crypto.subtle.sign({ name: "ECDSA", hash: "SHA-256" }, pair.privateKey, new TextEncoder().encode(message)));
    return `${base}?${message}&signature=${b64url(rawToDer(raw))}&key_id=${signingKeyId}`;
  }
  return { keysJson, url };
}

const fields = (extra: Record<string, string> = {}) => ({
  ad_network: "5450213213286189855",
  ad_unit: "1234567890",
  custom_data: grant,
  reward_amount: "1",
  reward_item: "coin",
  timestamp: "1762300000000",
  transaction_id: "123456789abcdef",
  user_id: user,
  ...extra,
});

function fakeFetch(keysJson: string, store: (body: any) => Response | Promise<Response>) {
  const calls: { url: string; body?: any; headers?: any }[] = [];
  const impl = (async (input: RequestInfo | URL, init?: RequestInit) => {
    const url = String(input);
    calls.push({ url, body: init?.body ? JSON.parse(String(init.body)) : undefined, headers: init?.headers });
    if (url === ADMOB_KEYS_URL) return new Response(keysJson);
    return store(calls[calls.length - 1].body);
  }) as typeof fetch;
  return { impl, calls };
}

test("the callback stays closed without the switch", async () => {
  assert.equal(ssvEnabled({ ...env, ADMOB_SSV: undefined }), false);
  assert.equal(ssvEnabled({ ...env, ADMOB_SSV: "true" }), false);
  const response = await handleAdMobSsv(new Request(`${base}?x=1`), { SUPABASE_URL: env.SUPABASE_URL });
  assert.equal(response.status, 404);
});

test("without the service key the console probe passes and real grants are retried later", async () => {
  resetAdMobKeyCacheForTest();
  const s = await signer();
  const { impl, calls } = fakeFetch(s.keysJson, () => Response.json({ result: "granted" }));
  const keyless = { ADMOB_SSV: "on", SUPABASE_URL: env.SUPABASE_URL };
  const probe = { ...fields() } as Record<string, string>;
  delete probe.custom_data;
  delete probe.user_id;
  assert.deepEqual(await (await handleAdMobSsv(new Request(await s.url(probe)), keyless, impl)).json(), { ok: true, ignored: "no_grant" });
  assert.equal((await handleAdMobSsv(new Request(await s.url(fields())), keyless, impl)).status, 503);
  assert.equal((await handleAdMobSsv(new Request(await s.url(fields()).then(u => u.replace("user_id=", "user_id=x"))), keyless, impl)).status, 403);
  assert.equal(calls.filter(c => c.url.includes("confirm_ad_reward")).length, 0);
});

test("a valid Google signature confirms the grant with the database's own amount", async () => {
  resetAdMobKeyCacheForTest();
  const s = await signer();
  const { impl, calls } = fakeFetch(s.keysJson, () => Response.json({ result: "granted", coins: 25 }));
  const response = await handleAdMobSsv(new Request(await s.url(fields({ reward_amount: "999999" }))), env, impl);
  assert.equal(response.status, 200);
  assert.deepEqual(await response.json(), { ok: true, result: "granted" });
  const rpc = calls.find(c => c.url.endsWith("/rest/v1/rpc/confirm_ad_reward"))!;
  assert.deepEqual(rpc.body, { p_grant: grant, p_user: user, p_transaction: "123456789abcdef", p_ad_unit: "1234567890" });
  assert.equal(rpc.headers.authorization, "Bearer eyJservice-secret");
  assert.equal(rpc.headers.apikey, "eyJservice-secret");
  assert.ok(!JSON.stringify(rpc.body).includes("999999"), "the callback's reward amount is never forwarded");
});

test("tampered, unsigned or foreign-key callbacks are refused before the database", async () => {
  resetAdMobKeyCacheForTest();
  const s = await signer();
  const other = await signer();
  const { impl, calls } = fakeFetch(s.keysJson, () => Response.json({ result: "granted" }));
  const good = await s.url(fields());
  const tampered = good.replace(`user_id=${user}`, "user_id=33333333-3333-4333-8333-333333333333");
  assert.equal((await handleAdMobSsv(new Request(tampered), env, impl)).status, 403);
  assert.equal((await handleAdMobSsv(new Request(good.replace(/&signature=.*/, "")), env, impl)).status, 403);
  assert.equal((await handleAdMobSsv(new Request(await other.url(fields())), env, impl)).status, 403);
  const unknownKey = await handleAdMobSsv(new Request(await s.url(fields(), "42")), env, impl);
  assert.equal(unknownKey.status, 403);
  assert.deepEqual(await unknownKey.json(), { error: "unknown_key" });
  assert.equal(calls.filter(c => c.url.includes("confirm_ad_reward")).length, 0);
  assert.equal((await handleAdMobSsv(new Request(good, { method: "POST" }), env, impl)).status, 405);
});

test("Google's keys are cached and fetched again for a new key id", async () => {
  resetAdMobKeyCacheForTest();
  const s = await signer();
  const { impl, calls } = fakeFetch(s.keysJson, () => Response.json({ result: "duplicate" }));
  await verifySsv(await s.url(fields()), impl);
  await verifySsv(await s.url(fields({ transaction_id: "second" })), impl);
  assert.equal(calls.filter(c => c.url === ADMOB_KEYS_URL).length, 1);
  await verifySsv(await s.url(fields(), "77"), impl);
  assert.equal(calls.filter(c => c.url === ADMOB_KEYS_URL).length, 2);
  const failing = (async () => new Response("down", { status: 500 })) as unknown as typeof fetch;
  resetAdMobKeyCacheForTest();
  assert.equal((await handleAdMobSsv(new Request(await s.url(fields())), env, failing)).status, 503);
});

test("the console's verify-URL test and foreign ad units are acknowledged without paying", async () => {
  resetAdMobKeyCacheForTest();
  const s = await signer();
  const { impl, calls } = fakeFetch(s.keysJson, () => Response.json({ result: "granted" }));
  const probe = { ...fields() } as Record<string, string>;
  delete probe.custom_data;
  delete probe.user_id;
  const response = await handleAdMobSsv(new Request(await s.url(probe)), env, impl);
  assert.equal(response.status, 200);
  assert.deepEqual(await response.json(), { ok: true, ignored: "no_grant" });
  const scoped = { ...env, ADMOB_REWARDED_AD_UNITS: "ca-app-pub-0000000000000000/5555555555" };
  assert.deepEqual(await (await handleAdMobSsv(new Request(await s.url(fields())), scoped, impl)).json(), { ok: true, ignored: "ad_unit" });
  const allowed = { ...env, ADMOB_REWARDED_AD_UNITS: "ca-app-pub-0000000000000000/1234567890" };
  assert.deepEqual(await (await handleAdMobSsv(new Request(await s.url(fields())), allowed, impl)).json(), { ok: true, result: "granted" });
  assert.equal(calls.filter(c => c.url.includes("confirm_ad_reward")).length, 1);
});

test("database outcomes are final for Google; outages ask Google to retry", async () => {
  resetAdMobKeyCacheForTest();
  const s = await signer();
  for (const result of ["duplicate", "already_resolved", "rejected", "unknown_grant", "invalid"]) {
    const { impl } = fakeFetch(s.keysJson, () => Response.json({ result }));
    const response = await handleAdMobSsv(new Request(await s.url(fields())), env, impl);
    assert.equal(response.status, 200, result);
  }
  for (const store of [() => new Response("nope", { status: 500 }), () => new Response("not json"), () => { throw new Error("offline"); }]) {
    const { impl } = fakeFetch(s.keysJson, store as () => Response);
    assert.equal((await handleAdMobSsv(new Request(await s.url(fields())), env, impl)).status, 503);
  }
});

test("DER signatures with padded and short integers convert to r||s", () => {
  const r = new Uint8Array(32).fill(0x81);
  const sShort = new Uint8Array(32);
  sShort.set([0x01, 0x02], 30);
  const raw = Uint8Array.from([...r, ...sShort]);
  assert.deepEqual(derToRawSignature(rawToDer(raw)), raw);
  assert.equal(derToRawSignature(Uint8Array.from([0x31, 0x00])), null);
  assert.equal(derToRawSignature(Uint8Array.from([0x30, 0x06, 0x02, 0x01, 0x01, 0x02, 0x01])), null);
});

test("new sb_secret keys go only in apikey; legacy JWT keys also go as Bearer", () => {
  assert.deepEqual(serviceHeaders("sb_secret_abc"), { apikey: "sb_secret_abc", "content-type": "application/json" });
  assert.equal(serviceHeaders("eyJabc").authorization, "Bearer eyJabc");
});
test("rejects fields outside the signed parameter block", async () => {
  resetAdMobKeyCacheForTest();
  const sign = await signer();
  const { impl, calls } = fakeFetch(sign.keysJson, () => Response.json({ result: "confirmed" }));
  const probe = await sign.url({ timestamp: "1762300000000" });
  const response = await handleAdMobSsv(new Request(probe + "&custom_data=" + grant), env, impl);
  assert.equal(response.status, 403);
  assert.deepEqual(await response.json(), { error: "malformed" });
  assert.equal(calls.length, 0);
});

test("rejects duplicate decoded parameter names in the signed block", async () => {
  const sign = await signer();
  const { impl } = fakeFetch(sign.keysJson, () => Response.json({ result: "confirmed" }));
  const url = await sign.url(fields({ "%63ustom_data": grant }));
  const response = await handleAdMobSsv(new Request(url), env, impl);
  assert.deepEqual(await response.json(), { error: "malformed" });
});
