import test from "node:test";
import assert from "node:assert/strict";
import { createMatch } from "../src/match/MatchEngine";
import { users } from "./pilot-fixtures";
import { existsSync } from "node:fs";

test("trusted social roster bridge disables gifts without a secret or on failed synchronization", async () => {
  const path = new URL("../src/match/SocialRoster.ts", import.meta.url);
  assert.ok(existsSync(path), "trusted roster bridge module is required");
  const { syncSocialRoster } = await import(path.href);
  const m = createMatch("a".repeat(32), users[0], Date.now());
  m.players = users.map((userId, seat) => ({ userId, seat, ready: true }));
  m.status = "playing";
  let calls = 0;
  assert.equal(await syncSocialRoster({}, m, async () => { calls++; throw Error("must not call"); }), false);
  assert.equal(calls, 0);
  const env = { SUPABASE_URL: "https://social-fixture.supabase.co", SUPABASE_SERVICE_ROLE_KEY: "eyJfixture-service-secret" };
  const sent: any[] = [];
  const fetcher = (async (url: URL, init: RequestInit) => {
    sent.push({ url: String(url), init });
    const request = JSON.parse(String(init.body));
    return Response.json({ match_id: request.match_id, active: request.active, expires_at: new Date(Date.now()+120000).toISOString() });
  }) as typeof fetch;
  assert.equal(await syncSocialRoster(env, m, fetcher), true);
  assert.equal(sent[0].url, "https://social-fixture.supabase.co/rest/v1/rpc/sync_social_match_roster");
  assert.equal(sent[0].init.headers.authorization, "Bearer eyJfixture-service-secret");
  assert.equal(sent[0].init.headers.apikey, "eyJfixture-service-secret");
  assert.equal(sent[0].init.headers["content-type"], "application/json");
  assert.deepEqual(JSON.parse(sent[0].init.body), {
    match_id: "aaaaaaaa-aaaa-aaaa-aaaa-aaaaaaaaaaaa", active: true,
    roster: users.map((userId, seat) => ({ userId, seat })),
  });
  assert.equal(await syncSocialRoster(env, m, (async () => new Response("unavailable", { status: 503 })) as typeof fetch), false);
  assert.equal(await syncSocialRoster(env, m, (async () => { throw Error("offline"); }) as typeof fetch), false);
  assert.equal(await syncSocialRoster(env, m, (async () => Response.json({ error: "rejected" })) as typeof fetch), false);
  assert.equal(await syncSocialRoster(env, { ...m, status: "completed" }, fetcher), false);
  assert.deepEqual(JSON.parse(sent[1].init.body), { match_id: "aaaaaaaa-aaaa-aaaa-aaaa-aaaaaaaaaaaa", active: false, roster: [] });

  // New sb_secret keys are refused by Supabase as a Bearer token; they must travel only as apikey.
  const secretSent: RequestInit[] = [];
  const secretFetcher = (async (url: URL, init: RequestInit) => { secretSent.push(init); return fetcher(url, init); }) as typeof fetch;
  assert.equal(await syncSocialRoster({ ...env, SUPABASE_SERVICE_ROLE_KEY: "sb_secret_abc" }, m, secretFetcher), true);
  assert.deepEqual(secretSent[0].headers, { apikey: "sb_secret_abc", "content-type": "application/json" });
});
