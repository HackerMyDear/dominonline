import test, { before, beforeEach, afterEach } from "node:test";
import assert from "node:assert/strict";
import { fileURLToPath } from "node:url";
import { build } from "esbuild";
import { Miniflare, createFetchMock } from "miniflare";
import { generateKeyPair, exportJWK, SignJWT } from "jose";
import { INACTIVITY_TTL } from "../src/pilot/policy";
import { pilotBindings, users } from "./pilot-fixtures";

let mf: Miniflare, script: string, privateKey: CryptoKey, jwk: any;
const authUrl = "https://watchdog-isolated.supabase.co";
let bindings: Record<string, string>;

function runtime() {
  const mock = createFetchMock();
  mock.disableNetConnect();
  mock
    .get(authUrl)
    .intercept({ path: "/auth/v1/.well-known/jwks.json" })
    .reply(
      200,
      { keys: [jwk] },
      { headers: { "content-type": "application/json" } },
    )
    .persist();
  return new Miniflare({
    modules: true,
    script,
    compatibilityDate: "2026-07-30",
    bindings,
    durableObjects: {
      MATCHES: { className: "WatchdogTestMatch", useSQLite: true },
      PILOT_GUARD: { className: "VerificationPilotGuard", useSQLite: true },
    },
    fetchMock: mock,
  });
}

before(async () => {
  const pair = await generateKeyPair("ES256");
  privateKey = pair.privateKey;
  jwk = { ...(await exportJWK(pair.publicKey)), alg: "ES256", kid: "watchdog" };
  const wrapper = `
    import phase3, { VerificationPilotGuard } from "./phase3-worker";
    import { MatchDurableObject } from "../src/match/MatchDurableObject";
    export { VerificationPilotGuard };
    export class WatchdogTestMatch extends MatchDurableObject {
      private clockOffset = 0;
      protected override now(): number {
        return Date.now() + this.clockOffset;
      }
      override async fetch(request: Request): Promise<Response> {
        const path = new URL(request.url).pathname;
        if (path === "/__test/advance") {
          const { advanceMs } = (await request.json()) as { advanceMs: number };
          this.clockOffset += advanceMs;
          return Response.json({ ok: true, now: this.now() });
        }
        if (path === "/__test/alarm") {
          await this.alarm();
          return Response.json({ ok: true });
        }
        if (path === "/__test/alarm_time") {
          return Response.json({ alarm: await this.ctx.storage.getAlarm(), now: this.now() });
        }
        return super.fetch(request);
      }
    }
    export default phase3;
  `;
  const result = await build({
    stdin: {
      contents: wrapper,
      resolveDir: fileURLToPath(new URL(".", import.meta.url)),
      sourcefile: "watchdog-entry.ts",
      loader: "ts",
    },
    bundle: true,
    format: "esm",
    platform: "browser",
    external: ["cloudflare:workers"],
    write: false,
  });
  script = result.outputFiles[0].text;
});

beforeEach(async () => {
  bindings = {
    ...pilotBindings,
    SUPABASE_URL: authUrl,
    SUPABASE_PUBLISHABLE_KEY: "local-public-key",
  };
  mf = runtime();
  await mf.ready;
});

afterEach(async () => mf?.dispose());

async function token(user = users[0]) {
  return new SignJWT({
    sub: user,
    role: "authenticated",
  })
    .setProtectedHeader({ alg: "ES256", kid: "watchdog" })
    .setIssuer(authUrl + "/auth/v1")
    .setAudience("authenticated")
    .setExpirationTime(Math.floor(Date.now() / 1000) + 3600)
    .sign(privateKey);
}

async function api(
  path: string,
  user = users[0],
  method = "GET",
  body?: unknown,
) {
  return mf.dispatchFetch("https://local" + path, {
    method,
    headers: {
      "CF-Connecting-IP": "127.0.0.1",
      Authorization: `Bearer ${await token(user)}`,
    },
    ...(body === undefined ? {} : { body: JSON.stringify(body) }),
  });
}

async function guardSpecial(path: string, data?: unknown) {
  const ns = await mf.getDurableObjectNamespace("PILOT_GUARD");
  return ns
    .get(ns.idFromName("pilot-v1"))
    .fetch("https://guard/__test/" + path, {
      method: data ? "POST" : "GET",
      body: data ? JSON.stringify(data) : undefined,
    });
}

async function guardControl(data: unknown) {
  const ns = await mf.getDurableObjectNamespace("PILOT_GUARD");
  return ns.get(ns.idFromName("pilot-v1")).fetch("https://guard/control", {
    method: "POST",
    body: JSON.stringify(data),
  });
}

async function matchSpecial(matchId: string, path: string, data?: unknown) {
  const ns = await mf.getDurableObjectNamespace("MATCHES");
  return ns.get(ns.idFromName(matchId)).fetch("https://internal/__test/" + path, {
    method: data ? "POST" : "GET",
    body: data ? JSON.stringify(data) : undefined,
  });
}

const actionEnvelope = (action: unknown, expectedVersion = 0) => ({
  v: 1,
  type: "action",
  moveId: crypto.randomUUID(),
  expectedVersion,
  action,
});

test("3-minute inactivity watchdog in PilotGuard self-terminates idle Staging reservations and clears UNRESOLVED state", async () => {
  assert.equal(INACTIVITY_TTL, 180_000);
  const t0 = Math.floor(Date.now() / 60000) * 60000 + 1000;
  await guardSpecial("clock", { now: t0 });

  const createRes = await api("/matches", users[0], "POST", {});
  assert.equal(createRes.status, 200);
  const { matchId } = (await createRes.json()) as { matchId: string };

  // Capacity is full while reservation is active (maxMatches = 1)
  await guardSpecial("clock", { now: t0 + 179_999 });
  assert.equal((await api("/matches", users[1], "POST", {})).status, 429);

  // At 3 minutes of inactivity, PilotGuard watchdog resolves the stale reservation
  await guardSpecial("clock", { now: t0 + 180_000 });
  const listRes = await api("/matches", users[1], "GET");
  assert.equal(listRes.status, 200);
  assert.deepEqual(await listRes.json(), { v: 1, type: "rooms", rooms: [] });

  const state = (await (await guardSpecial("inspect")).json()) as any;
  const oldRow = state.matches.find((r: any) => r.id === matchId);
  assert.equal(oldRow?.active, 0, "abandoned reservation must be resolved (active=0)");

  // New match can now be created immediately without 2-hour block
  const nextRes = await api("/matches", users[1], "POST", {});
  assert.equal(nextRes.status, 200);
});

test("PilotGuard activity refreshes 3-minute watchdog window and disconnect schedules cleanup", async () => {
  const t0 = Math.floor(Date.now() / 60000) * 60000 + 1000;
  await guardSpecial("clock", { now: t0 });

  const createRes = await api("/matches", users[0], "POST", {});
  assert.equal(createRes.status, 200);
  const { matchId } = (await createRes.json()) as { matchId: string };

  // Connect at +2 minutes -> extends watchdog to +5 minutes
  await guardSpecial("clock", { now: t0 + 120_000 });
  const connRes = await guardControl({
    op: "connect",
    user: users[0],
    matchId,
    expiresAt: t0 + 3600_000,
  });
  assert.equal(connRes.status, 200);
  const { lease } = (await connRes.json()) as { lease: string };

  // At +3.5 minutes, lease_check activity extends watchdog further
  await guardSpecial("clock", { now: t0 + 210_000 });
  assert.equal(
    (await guardControl({ op: "lease_check", user: users[0], lease })).status,
    200,
  );
  let state = (await (await guardSpecial("inspect")).json()) as any;
  assert.equal(state.matches[0].active, 1);

  // Disconnect at +3.5 minutes, then remain completely idle for 3 minutes (+6.5m)
  await guardControl({ op: "disconnect", user: users[0], lease });
  await guardSpecial("clock", { now: t0 + 210_000 + 180_000 });
  await guardControl({ op: "preauth", bucket: 0 });
  state = (await (await guardSpecial("inspect")).json()) as any;
  assert.equal(state.matches[0].active, 0);
  assert.equal(state.connections.length, 0);
});

test("MatchDurableObject 3-minute inactivity watchdog self-terminates abandoned waiting and playing matches and resolves PilotGuard", async () => {
  const t0 = Date.now();
  await guardSpecial("clock", { now: t0 });

  // 1) Waiting lobby abandoned after 3 minutes
  const lobbyRes = await api("/matches", users[0], "POST", {});
  assert.equal(lobbyRes.status, 200);
  const lobbyId = ((await lobbyRes.json()) as any).matchId as string;

  const alarmInfo = (await (await matchSpecial(lobbyId, "alarm_time")).json()) as {
    alarm: number;
    now: number;
  };
  assert.ok(
    alarmInfo.alarm !== null && alarmInfo.alarm <= alarmInfo.now + 180_000,
    "MatchDurableObject must arm watchdog alarm within 3 minutes",
  );

  await matchSpecial(lobbyId, "advance", { advanceMs: 180_001 });
  await matchSpecial(lobbyId, "alarm", {});

  const lobbySnap = await api(`/matches/${lobbyId}/snapshot`, users[0], "GET");
  assert.equal(lobbySnap.status, 200);
  assert.equal(((await lobbySnap.json()) as any).payload.public.status, "abandoned");

  let guardState = (await (await guardSpecial("inspect")).json()) as any;
  assert.equal(
    guardState.matches.find((r: any) => r.id === lobbyId)?.active,
    0,
    "MatchDurableObject watchdog must mark PilotGuard reservation resolved (active=0)",
  );

  // 2) Active playing match where all 4 players abandon without sending moves/pings for 3 minutes
  const playRes = await api("/matches", users[1], "POST", {});
  assert.equal(playRes.status, 200);
  const playId = ((await playRes.json()) as any).matchId as string;

  for (const u of [users[0], users[2], users[3]]) {
    assert.equal(
      (await api(`/matches/${playId}/join`, u, "POST", actionEnvelope({ type: "join_match" }, 0))).status,
      200,
    );
  }
  for (let seat = 0; seat < 4; seat++) {
    const u = [users[1], users[0], users[2], users[3]][seat];
    let s = (await (await api(`/matches/${playId}/snapshot`, u)).json()) as any;
    assert.equal(
      (await api(`/matches/${playId}/action`, u, "POST", actionEnvelope({ type: "select_seat", seat }, s.stateVersion))).status,
      200,
    );
    s = (await (await api(`/matches/${playId}/snapshot`, u)).json()) as any;
    assert.equal(
      (await api(`/matches/${playId}/action`, u, "POST", actionEnvelope({ type: "set_ready", ready: true }, s.stateVersion))).status,
      200,
    );
  }
  const hostSnap = (await (await api(`/matches/${playId}/snapshot`, users[1])).json()) as any;
  assert.equal(
    (await api(`/matches/${playId}/action`, users[1], "POST", actionEnvelope({ type: "start_match", target: 3 }, hostSnap.stateVersion))).status,
    200,
  );

  // Advance 3 minutes with zero human actions/pings -> alarm self-terminates instead of endless auto-moves
  await matchSpecial(playId, "advance", { advanceMs: 180_001 });
  await matchSpecial(playId, "alarm", {});

  const afterPlaySnap = (await (await api(`/matches/${playId}/snapshot`, users[1])).json()) as any;
  assert.equal(afterPlaySnap.payload.public.status, "abandoned");
  guardState = (await (await guardSpecial("inspect")).json()) as any;
  assert.equal(
    guardState.matches.find((r: any) => r.id === playId)?.active,
    0,
  );
});
