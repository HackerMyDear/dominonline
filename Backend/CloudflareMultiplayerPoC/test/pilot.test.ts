import test, { before, beforeEach, afterEach } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, mkdirSync } from "node:fs";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { join } from "node:path";
import { createRequire } from "node:module";
import { build } from "esbuild";
import { Miniflare, createFetchMock } from "miniflare";
import { generateKeyPair, exportJWK, SignJWT } from "jose";
import { authorize, policy, MATCH_TTL } from "../src/pilot/policy";
import { pilotBindings, users } from "./pilot-fixtures";
import { checkConfig } from "../scripts/pilot-build-check.mjs";
let mf: Miniflare, script: string, privateKey: CryptoKey, jwk: any;
const authUrl = "https://phase3-isolated.supabase.co",
  stranger = "00000000-0000-4000-8000-000000000099",
  replacementAdmin = "b169a368-5062-4484-99f6-968eecd8e5a5",
  removedUser = "a492ffd5-1c7b-4b0c-927e-2ecd2f7b8838";
let bindings: Record<string, string>;
function runtimeOptions(persist?: string): ConstructorParameters<typeof Miniflare>[0] {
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
  return {
    modules: true,
    script,
    compatibilityDate: "2026-07-30",
    bindings,
    durableObjects: {
      MATCHES: { className: "MatchDurableObject", useSQLite: true },
      PILOT_GUARD: { className: "VerificationPilotGuard", useSQLite: true },
    },
    fetchMock: mock,
    ...(persist ? { durableObjectsPersist: persist } : {}),
  };
}
function runtime(persist?: string) {
  return new Miniflare(runtimeOptions(persist));
}
before(async () => {
  const pair = await generateKeyPair("ES256");
  privateKey = pair.privateKey;
  jwk = { ...(await exportJWK(pair.publicKey)), alg: "ES256", kid: "phase3" };
  const result = await build({
    entryPoints: [
      fileURLToPath(new URL("./phase3-worker.ts", import.meta.url)),
    ],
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
  await special("clock", {
    now: Math.floor(Date.now() / 60000) * 60000 + 1000,
  });
});
afterEach(async () => mf?.dispose());
async function token(user = users[0]) {
  return new SignJWT({
    sub: user,
    role: "authenticated",
    email: "PRIVATE-CLAIM-NEVER-RETURN",
  })
    .setProtectedHeader({ alg: "ES256", kid: "phase3" })
    .setIssuer(authUrl + "/auth/v1")
    .setAudience("authenticated")
    .setExpirationTime(Math.floor(Date.now() / 1000) + 3600)
    .sign(privateKey);
}
async function api(
  path: string,
  user = users[0],
  method = "GET",
  body?: any,
  extra: Record<string, string> = {},
) {
  return mf.dispatchFetch("https://local" + path, {
    method,
    headers: {
      "CF-Connecting-IP": "127.0.0.1",
      Authorization: `Bearer ${await token(user)}`,
      ...extra,
    },
    ...(body === undefined ? {} : { body: JSON.stringify(body) }),
  });
}
async function control(data: any) {
  const ns = await mf.getDurableObjectNamespace("PILOT_GUARD");
  return ns.get(ns.idFromName("pilot-v1")).fetch("https://guard/control", {
    method: "POST",
    body: JSON.stringify(data),
  });
}
async function special(path: string, data?: any) {
  const ns = await mf.getDurableObjectNamespace("PILOT_GUARD");
  return ns
    .get(ns.idFromName("pilot-v1"))
    .fetch("https://guard/__test/" + path, {
      method: data ? "POST" : "GET",
      body: data ? JSON.stringify(data) : undefined,
    });
}
const input = (action: any, version = 0) => ({
  v: 1,
  type: "action",
  moveId: crypto.randomUUID(),
  expectedVersion: version,
  action,
});
async function create() {
  const r = await api("/matches", users[0], "POST");
  assert.equal(r.status, 200, await r.clone().text());
  return (await r.json()) as any;
}
test("MASTER102 authenticated room browser lists only joinable public metadata and joins without typing an ID", async () => {
  assert.deepEqual(await (await api("/matches")).json(), { v: 1, type: "rooms", rooms: [] });
  const room = await create();
  const list = await api("/matches", users[1]);
  assert.equal(list.headers.get("cache-control"), "no-store");
  assert.deepEqual(await list.json(), { v: 1, type: "rooms", rooms: [{ matchId: room.matchId, players: 1, capacity: 4, resume: false }] });
  for (const user of users.slice(1)) {
    const joined = await api(`/matches/${room.matchId}/join`, user, "POST", input({type:"join_match"}));
    assert.equal(joined.status, 200);
  }
  assert.deepEqual(await (await api("/matches")).json(), { v: 1, type: "rooms", rooms: [{matchId:room.matchId,players:4,capacity:4,resume:true}] }, "members can return to their own full room");
  assert.equal((await api(`/matches/${room.matchId}/snapshot`, users[3])).status, 200, "members retain normal snapshots");
});
test("MASTER102 room browser requires allowed authentication and applies a bounded refresh budget", async () => {
  const noAuth=await mf.dispatchFetch("https://local/matches", {headers:{"CF-Connecting-IP":"127.0.0.1"}});
  assert.equal(noAuth.status,401);
  assert.equal((await api("/matches","00000000-0000-4000-8000-000000000099")).status,403);
  for(let i=0;i<12;i++) assert.equal((await api("/matches")).status,200);
  const limited=await api("/matches");assert.equal(limited.status,429);
  assert.ok(Number(limited.headers.get("retry-after"))>0);
});
async function open(id: string, user = users[0]) {
  const ticket = await api(`/matches/${id}/ticket`, user, "POST");
  assert.equal(ticket.status, 200);
  const t = (await ticket.json()) as any;
  return api(`/matches/${id}/ws`, user, "GET", undefined, {
    Upgrade: "websocket",
    "X-WebSocket-Ticket": t.ticket,
  });
}
async function waitFor(fn: () => boolean) {
  const end = Date.now() + 4000;
  while (!fn()) {
    if (Date.now() > end) throw Error("event timeout");
    await new Promise((r) => setTimeout(r, 5));
  }
}

test("user-authorized configuration IDs are data, empty/malformed/wildcard allowlists fail closed", () => {
  const configured = JSON.parse(
    readFileSync(
      new URL("../config/pilot-authorized.local.json", import.meta.url),
      "utf8",
    ),
  );
  assert.equal(configured.PILOT_ENABLED, "false");
  assert.equal(configured.PILOT_ALLOWLIST.length, 4);
  const env = {
    ...pilotBindings,
    PILOT_ALLOWLIST: JSON.stringify(configured.PILOT_ALLOWLIST),
    PILOT_GUARD: {} as DurableObjectNamespace,
  };
  configured.PILOT_ALLOWLIST.forEach((id: string) => authorize(env, id));
  assert.throws(() => authorize(env, stranger), /pilot_forbidden/);
  // Open access admits any signed-in account; only literal "true" opens it.
  authorize({ ...env, PILOT_OPEN_ACCESS: "true", PILOT_ALLOWLIST: "[]" }, stranger);
  assert.throws(() => authorize({ ...env, PILOT_OPEN_ACCESS: "true\n" }, stranger), /pilot_forbidden/);
  assert.throws(() => authorize({ ...env, PILOT_OPEN_ACCESS: "true", PILOT_ENABLED: "false" }, stranger), /pilot_disabled/);
  assert.equal(policy({ ...env, PILOT_MAX_ACTIVE_MATCHES: "20" }).maxMatches, 20);
  for (const max of ["0", "51", "2.5"])
    assert.throws(() => policy({ ...env, PILOT_MAX_ACTIVE_MATCHES: max }), /pilot_config_invalid/);
  assert.throws(
    () =>
      authorize(
        { ...env, PILOT_ALLOWLIST: "[]" },
        configured.PILOT_ALLOWLIST[0],
      ),
    /pilot_forbidden/,
  );
  assert.throws(
    () =>
      policy({
        ...env,
        PILOT_IP_HASH_KEY: "REPLACE_WITH_AT_LEAST_32_RANDOM_SECRET_CHARACTERS",
      }),
    /pilot_config_invalid/,
  );
  for (const list of [
    "*",
    '"*"',
    '["*"]',
    '["invalid"]',
    JSON.stringify([users[0], users[0]]),
  ])
    assert.throws(
      () => policy({ ...env, PILOT_ALLOWLIST: list }),
      /pilot_config_invalid/,
    );
});
test("production stays disabled despite test headers or invented auth bypass flags", async () => {
  await mf.dispose();
  bindings = {
    ...bindings,
    PILOT_ENABLED: "false",
    AUTH_BYPASS: "true",
    LOCAL_DIAGNOSTICS: "1",
  };
  mf = runtime();
  await mf.ready;
  const r = await api("/matches", users[0], "POST", undefined, {
    "x-test-user": users[0],
  });
  assert.equal(r.status, 503);
  assert.equal(((await r.json()) as any).error, "pilot_disabled");
});

test("MASTER5 invalid create bodies cannot allocate a match or consume its reservation", async () => {
  const authorization = `Bearer ${await token()}`;
  for (const [body, status] of [
    ["{bad", 400],
    ["[]", 400],
    ['{"seat":0}', 400],
    ["x".repeat(4097), 413],
  ] as const) {
    const response = await mf.dispatchFetch("https://local/matches", {
      method: "POST",
      headers: {
        "CF-Connecting-IP": "127.0.0.1",
        Authorization: authorization,
      },
      body,
    });
    assert.equal(response.status, status);
    const state = (await (await special("inspect")).json()) as any;
    assert.equal(state.matches.length, 0);
  }
  // Empty JSON object is accepted for clients that serialize a bodiless create.
  assert.equal((await api("/matches", users[0], "POST", {})).status, 200);
});
test("valid signed nonallowlisted user cannot create, join, act, get ticket, snapshot or websocket", async () => {
  const { matchId: id } = await create();
  const calls = [
    api("/matches", stranger, "POST"),
    api(
      `/matches/${id}/action`,
      stranger,
      "POST",
      input({ type: "join_match" }),
    ),
    api(
      `/matches/${id}/action`,
      stranger,
      "POST",
      input({ type: "set_ready", ready: true }),
    ),
    api(`/matches/${id}/ticket`, stranger, "POST"),
    api(`/matches/${id}/snapshot`, stranger),
    api(`/matches/${id}/ws`, stranger, "GET", undefined, {
      Upgrade: "websocket",
      "X-WebSocket-Ticket": "b".repeat(64),
    }),
  ];
  for (const r of await Promise.all(calls)) assert.equal(r.status, 403);
  const state = (await (await api(`/matches/${id}/snapshot`)).json()) as any;
  assert.equal(state.payload.public.players.length, 1);
});
test("global active match reservation is atomic and abandoned expiration frees capacity", async () => {
  const rs = await Promise.all([
    api("/matches", users[0], "POST"),
    api("/matches", users[1], "POST"),
  ]);
  assert.deepEqual(rs.map((r) => r.status).sort(), [200, 429]);
  const c = (await rs.find((r) => r.status === 200)!.json()) as any;
  const unknown = await api(`/matches/${"f".repeat(32)}/snapshot`);
  assert.equal(unknown.status, 404);
  let state = (await (await special("inspect")).json()) as any;
  assert.equal(state.matches.length, 1);
  await special("clock", { now: Date.now() + MATCH_TTL + 1000 });
  const next = await control({
    op: "reserve",
    user: users[2],
    matchId: "d".repeat(32),
  });
  assert.equal(next.status, 200);
  state = (await (await special("inspect")).json()) as any;
  assert.equal(state.matches.length, 1);
  assert.equal(state.matches[0].id, "d".repeat(32));
  assert.notEqual(c.matchId, state.matches[0].id);
});
test("last lobby member leaves without owner identity and frees active reservation", async () => {
  const { matchId: id } = await create();
  const r = await api(
    `/matches/${id}/action`,
    users[0],
    "POST",
    input({ type: "leave_match" }),
  );
  assert.equal(r.status, 200);
  const state = (await (await special("inspect")).json()) as any;
  assert.equal(state.matches[0].active, 0);
  assert.equal((await api("/matches", users[1], "POST")).status, 200);
});
test("match create limits charge denied attempts and enforce ten-minute/day windows", async () => {
  // Fixed 12:00 UTC start: the test advances the fake clock 30 minutes and
  // must stay inside one UTC day bucket (floor(now / 86400000)).
  const start = Math.floor(Date.now() / 86400000) * 86400000 + 12 * 3600000;
  await special("clock", { now: start });
  for (let i = 0; i < 2; i++) {
    const id = crypto.randomUUID().replaceAll("-", "");
    assert.equal(
      (await control({ op: "reserve", user: users[0], matchId: id })).status,
      200,
    );
    await control({ op: "cancel", user: users[0], matchId: id });
  }
  assert.equal(
    (await control({ op: "reserve", user: users[0], matchId: "a".repeat(32) }))
      .status,
    429,
  );
  for (let block = 1; block <= 2; block++) {
    await special("clock", { now: start + block * 600000 });
    for (let i = 0; i < 2; i++) {
      const id = crypto.randomUUID().replaceAll("-", "");
      assert.equal(
        (await control({ op: "reserve", user: users[0], matchId: id })).status,
        200,
      );
      await control({ op: "cancel", user: users[0], matchId: id });
    }
  }
  await special("clock", { now: start + 1800000 });
  assert.equal(
    (await control({ op: "reserve", user: users[0], matchId: "b".repeat(32) }))
      .status,
    429,
  );
});
test("join and ticket attempts have persistent account limits", async () => {
  const { matchId: id } = await create();
  for (let i = 0; i < 6; i++)
    assert.equal(
      (
        await api(
          `/matches/${id}/action`,
          users[1],
          "POST",
          input({ type: "join_match" }, 999),
        )
      ).status,
      409,
    );
  assert.equal(
    (
      await api(
        `/matches/${id}/action`,
        users[1],
        "POST",
        input({ type: "join_match" }),
      )
    ).status,
    429,
  );
  for (let i = 0; i < 6; i++)
    assert.equal(
      (await api(`/matches/${id}/ticket`, users[0], "POST")).status,
      200,
    );
  assert.equal(
    (await api(`/matches/${id}/ticket`, users[0], "POST")).status,
    429,
  );
});
test("authentication failures block a bucket and fixed cardinality bounds attacker keys", async () => {
  for (let i = 0; i < 10; i++) {
    const r = await mf.dispatchFetch("https://local/matches", {
      method: "POST",
      headers: {
        "CF-Connecting-IP": "127.0.0.1",
        Authorization: "Bearer definitely-invalid",
      },
    });
    assert.equal(r.status, 401);
  }
  const blocked = await mf.dispatchFetch("https://local/matches", {
    method: "POST",
    headers: { "CF-Connecting-IP": "127.0.0.1" },
  });
  assert.equal(blocked.status, 429);
  assert(blocked.headers.has("retry-after"));
  for (let i = 0; i < 64; i++)
    assert(
      [200, 429].includes((await control({ op: "preauth", bucket: i })).status),
    );
  const inspect = (await (await special("inspect")).json()) as any;
  assert(inspect.limits.length <= 68);
  assert.equal(inspect.matches.length, 0);
  assert.equal((await control({ op: "preauth", bucket: 64 })).status, 400);
});
test("preauth and HTTP traffic limits reject before unbounded match allocation", async () => {
  for (let i = 0; i < 120; i++)
    assert.equal((await control({ op: "preauth", bucket: 3 })).status, 200);
  assert.equal((await control({ op: "preauth", bucket: 3 })).status, 429);
  for (let i = 0; i < 60; i++)
    assert.equal((await control({ op: "http", user: users[0] })).status, 200);
  assert.equal((await control({ op: "http", user: users[0] })).status, 429);
});
test("invalid websocket upgrade attempts are limited before ticket verification", async () => {
  const { matchId: id } = await create();
  for (let i = 0; i < 6; i++)
    assert.equal(
      (
        await api(`/matches/${id}/ws`, users[0], "GET", undefined, {
          Upgrade: "websocket",
          "X-WebSocket-Ticket": "a".repeat(64),
        })
      ).status,
      401,
    );
  const r = await api(`/matches/${id}/ws`, users[0], "GET", undefined, {
    Upgrade: "websocket",
    "X-WebSocket-Ticket": "a".repeat(64),
  });
  assert.equal(r.status, 429);
});
test("ticket and upgrade hourly limits persist across minute windows", async () => {
  const now = Math.floor(Date.now() / 3600000) * 3600000 + 1000;
  for (let minute = 0; minute < 5; minute++) {
    await special("clock", { now: now + minute * 60000 });
    for (let i = 0; i < 6; i++)
      assert.equal(
        (await control({ op: "ticket", user: users[0] })).status,
        200,
      );
  }
  await special("clock", { now: now + 5 * 60000 });
  assert.equal((await control({ op: "ticket", user: users[0] })).status, 429);
  for (let minute = 0; minute < 4; minute++) {
    await special("clock", { now: now + minute * 60000 });
    for (let i = 0; i < 5; i++)
      assert.equal(
        (await control({ op: "upgrade", user: users[1] })).status,
        200,
      );
  }
  await special("clock", { now: now + 4 * 60000 });
  assert.equal((await control({ op: "upgrade", user: users[1] })).status, 429);
});
test("provided configuration UUIDs pass signed gateway identity checks and empty list rejects them", async () => {
  const configured = JSON.parse(
    readFileSync(
      new URL("../config/pilot-authorized.local.json", import.meta.url),
      "utf8",
    ),
  );
  assert.ok(configured.PILOT_ALLOWLIST.includes(replacementAdmin));
  assert.ok(!configured.PILOT_ALLOWLIST.includes(removedUser));
  assert.equal(configured.PILOT_ENABLED, "false");
  assert.equal(configured.PILOT_ALLOWLIST.length, 4);
  assert.equal(new Set(configured.PILOT_ALLOWLIST).size, 4);
  assert.deepEqual([...configured.PILOT_ALLOWLIST].sort(), [
    replacementAdmin,
    "97bc7431-c327-4661-8226-2948cc8dd9b4",
    "ea7b1644-a1af-4ec5-b3d1-b1acb1fb8daa",
    "4f8bc507-0395-45a6-a4bb-59eaa2ebb93d",
  ].sort());
  await mf.dispose();
  bindings = {
    ...bindings,
    PILOT_ALLOWLIST: JSON.stringify(configured.PILOT_ALLOWLIST),
  };
  mf = runtime();
  await mf.ready;
  for (const id of configured.PILOT_ALLOWLIST) {
    // Unknown registry ID gives 404 only after signature and allowlist admission.
    assert.equal(
      (await api(`/matches/${"e".repeat(32)}/snapshot`, id)).status,
      404,
    );
  }
  assert.equal(
    (await api(`/matches/${"e".repeat(32)}/snapshot`, replacementAdmin)).status,
    404,
  );
  assert.equal((await api("/matches", removedUser, "POST")).status, 403);
  assert.equal((await api("/matches", stranger, "POST")).status, 403);
  await mf.dispose();
  bindings = { ...bindings, PILOT_ALLOWLIST: "[]" };
  mf = runtime();
  await mf.ready;
  for (const id of configured.PILOT_ALLOWLIST)
    assert.equal((await api("/matches", id, "POST")).status, 403);
});
test("expired connection lease and old minute budgets are cleaned before new admission", async () => {
  const now = Date.now();
  await special("clock", { now });
  const r = await control({
    op: "connect",
    user: users[0],
    matchId: "a".repeat(32),
    expiresAt: now + 1000,
  });
  assert.equal(r.status, 200);
  await special("clock", { now: now + 1001 });
  assert.equal(
    (
      await control({
        op: "connect",
        user: users[0],
        matchId: "b".repeat(32),
        expiresAt: now + 3600000,
      })
    ).status,
    200,
  );
  const state = (await (await special("inspect")).json()) as any;
  assert.equal(state.connections.length, 1);
  assert.equal(state.connections[0].match_id, "b".repeat(32));
});
test("one connection per account across matches and reconnect limit survives disconnect", async () => {
  const now = Date.now();
  await special("clock", { now });
  const first = await control({
    op: "connect",
    user: users[0],
    matchId: "a".repeat(32),
    expiresAt: now + 3600000,
  });
  assert.equal(first.status, 200);
  const lease = ((await first.json()) as any).lease;
  assert.equal(
    (
      await control({
        op: "connect",
        user: users[0],
        matchId: "b".repeat(32),
        expiresAt: now + 3600000,
      })
    ).status,
    429,
  );
  await control({ op: "disconnect", user: users[0], lease: "wrong" });
  assert.equal(
    (await control({ op: "lease_check", user: users[0], lease })).status,
    200,
  );
  await control({ op: "disconnect", user: users[0], lease });
  for (let i = 0; i < 4; i++) {
    const r = await control({
      op: "connect",
      user: users[0],
      matchId: "a".repeat(32),
      expiresAt: now + 3600000,
    });
    assert.equal(r.status, 200);
    await control({
      op: "disconnect",
      user: users[0],
      lease: ((await r.json()) as any).lease,
    });
  }
  assert.equal(
    (
      await control({
        op: "connect",
        user: users[0],
        matchId: "a".repeat(32),
        expiresAt: now + 3600000,
      })
    ).status,
    429,
  );
  assert.equal(
    (await control({ op: "lease_check", user: users[0], lease })).status,
    403,
  );
});
test("gameplay account budget remains after reconnect and resets only at fixed window", async () => {
  const now = Math.floor(Date.now() / 60000) * 60000;
  await special("clock", { now });
  for (let second = 0; second < 15; second++) {
    await special("clock", { now: now + second * 1000 });
    for (let i = 0; i < 8; i++)
      assert.equal(
        (await control({ op: "gameplay", user: users[0] })).status,
        200,
      );
    assert.equal(
      (await control({ op: "gameplay", user: users[0] })).status,
      429,
    );
  }
  await special("clock", { now: now + 16000 });
  assert.equal((await control({ op: "gameplay", user: users[0] })).status, 429);
  await special("clock", { now: now + 60000 });
  assert.equal((await control({ op: "gameplay", user: users[0] })).status, 200);
});
test("four local signed identities play, receive only own hand and reconnect through production gateway", async () => {
  const { matchId: id } = await create();
  let version = 0;
  const act = async (user: string, action: any) => {
    const r = await api(
      `/matches/${id}/action`,
      user,
      "POST",
      input(action, version),
    );
    assert.equal(r.status, 200, await r.clone().text());
    version = ((await r.json()) as any).stateVersion;
  };
  for (let seat = 0; seat < 4; seat++) {
    if (seat) await act(users[seat], { type: "join_match" });
    await act(users[seat], { type: "select_seat", seat });
    await act(users[seat], { type: "set_ready", ready: true });
  }
  await act(users[0], { type: "start_match", target: 3 });
  const sockets: any[] = [],
    messages: any[][] = [[], [], [], []];
  for (let seat = 0; seat < 4; seat++) {
    const r = await open(id, users[seat]);
    assert.equal(r.status, 101);
    const ws = r.webSocket!;
    ws.addEventListener("message", (e) =>
      messages[seat].push(JSON.parse(String(e.data))),
    );
    ws.accept();
    sockets.push(ws);
  }
  await waitFor(() => messages.every((m) => m.length > 0));
  const allHands = messages.map((m) => m[0].payload.hand);
  assert.equal(new Set(allHands.flat()).size, 28);
  for (let seat = 0; seat < 4; seat++) {
    const snap = messages[seat][0];
    assert.equal(snap.payload.hand.length, 7);
    assert(!JSON.stringify(snap).includes("userId"));
    assert(!JSON.stringify(snap).includes("PRIVATE-CLAIM"));
    assert(!JSON.stringify(snap).includes(bindings.PILOT_IP_HASH_KEY));
  }
  const turn = messages[0][0].payload.public.turn;
  sockets[turn].send(
    JSON.stringify(
      input({ type: "play_tile", tileId: 8, side: "left" }, version),
    ),
  );
  await waitFor(() => messages.every((m) => m.some((x) => x.type === "event")));
  for (const m of messages) {
    const event = m.find((x) => x.type === "event");
    assert(!JSON.stringify(event).includes('"hand"'));
    assert(!JSON.stringify(event).includes("Bearer"));
  }
  const duplicate = await open(id, users[0]);
  assert.equal(duplicate.status, 101);
  duplicate.webSocket!.accept();
  duplicate.webSocket!.close();
  await new Promise((r) => setTimeout(r, 50));
  const re = await open(id, users[0]);
  assert.equal(re.status, 101);
  re.webSocket!.accept();
  re.webSocket!.close();
  for (const ws of sockets.slice(1)) ws.close();
});
test("query ticket rejected, oversized messages rejected and WebSocket flood closes without private payload", async () => {
  const { matchId: id } = await create();
  assert.equal(
    (await api(`/matches/${id}/ws?ticket=${"a".repeat(64)}`)).status,
    400,
  );
  const body = "x".repeat(4097);
  assert.equal(
    (
      await mf.dispatchFetch(`https://local/matches/${id}/action`, {
        method: "POST",
        headers: {
          "CF-Connecting-IP": "127.0.0.1",
          Authorization: `Bearer ${await token()}`,
        },
        body,
      })
    ).status,
    413,
  );
  const r = await open(id);
  assert.equal(r.status, 101);
  const ws = r.webSocket!,
    messages: any[] = [];
  let closed = false;
  ws.addEventListener("message", (e) =>
    messages.push(JSON.parse(String(e.data))),
  );
  ws.addEventListener("close", () => {
    closed = true;
  });
  ws.accept();
  await waitFor(() => messages.length > 0);
  for (let i = 0; i < 9; i++)
    ws.send(JSON.stringify({ v: 1, type: "get_snapshot" }));
  await waitFor(() => closed);
  assert(messages.length <= 9);
});
test("half-open same-match reconnect fences old lease and concurrent ticket replay accepts once", async () => {
  const { matchId: id } = await create();
  const RealWebSocket = createRequire(import.meta.url)("ws");
  const realOpen = async () => {
    const t = (await (
      await api(`/matches/${id}/ticket`, users[0], "POST")
    ).json()) as any;
    const base = await mf.ready,
      messages: any[] = [];
    const socket = new RealWebSocket(
      base.origin.replace(/^http/, "ws") + `/matches/${id}/ws`,
      {
        headers: {
          "CF-Connecting-IP": "127.0.0.1",
          Authorization: `Bearer ${await token()}`,
          "X-WebSocket-Ticket": t.ticket,
        },
      },
    );
    socket.on("message", (data: Buffer) =>
      messages.push(JSON.parse(String(data))),
    );
    socket.on("error", () => {});
    await waitFor(() => messages.some((m) => m.type === "snapshot"));
    return { socket, messages };
  };
  const first = await realOpen(),
    old = first.socket;
  let closed = false;
  old.on("close", () => {
    closed = true;
  });
  const before = (await (await special("inspect")).json()) as any;
  const fresh = await realOpen();
  // A delayed packet on the superseded connection must not get another hand.
  try {
    old.send(JSON.stringify({ v: 1, type: "get_snapshot" }));
  } catch {
    closed = true;
  }
  // The old transport may remain CLOSING until its TCP handshake finishes.
  await waitFor(() => closed || old.readyState >= RealWebSocket.CLOSING);
  assert.equal(first.messages.filter((m) => m.type === "snapshot").length, 1);
  old.terminate();
  const after = (await (await special("inspect")).json()) as any;
  assert.equal(after.connections.length, 1);
  assert.notEqual(after.connections[0].lease, before.connections[0].lease);
  assert.equal(
    (
      await control({
        op: "lease_check",
        user: users[0],
        lease: before.connections[0].lease,
      })
    ).status,
    403,
  );
  const t = (await (
    await api(`/matches/${id}/ticket`, users[0], "POST")
  ).json()) as any;
  const rs = await Promise.all(
    [1, 2].map(() =>
      api(`/matches/${id}/ws`, users[0], "GET", undefined, {
        Upgrade: "websocket",
        "X-WebSocket-Ticket": t.ticket,
      }),
    ),
  );
  assert.deepEqual(rs.map((r) => r.status).sort(), [101, 401]);
  const winner = rs.find((r) => r.status === 101)!.webSocket!;
  winner.accept();
  winner.close();
  fresh.socket.close();
});
test("global rate and connection leases survive full local guard restart", async () => {
  await mf.dispose();
  const root = fileURLToPath(new URL("../", import.meta.url));
  mkdirSync(join(root, ".verification"), { recursive: true });
  const short = spawnSync(
    "cmd.exe",
    ["/d", "/c", "for %I in (.verification) do @echo %~sI"],
    { cwd: root, encoding: "utf8", windowsVerbatimArguments: true },
  );
  assert.equal(short.status, 0);
  const persist = join(
    short.stdout.trim(),
    "p3-" + crypto.randomUUID().slice(0, 8),
  );
  mf = runtime(persist);
  await mf.ready;
  const now = Date.now();
  const r = await control({
    op: "connect",
    user: users[0],
    matchId: "a".repeat(32),
    expiresAt: now + 3600000,
  });
  assert.equal(r.status, 200);
  for (let i = 0; i < 6; i++) await control({ op: "join", user: users[0] });
  await mf.dispose();
  mf = runtime(persist);
  await mf.ready;
  assert.equal(
    (
      await control({
        op: "connect",
        user: users[0],
        matchId: "b".repeat(32),
        expiresAt: now + 3600000,
      })
    ).status,
    429,
  );
  assert.equal((await control({ op: "join", user: users[0] })).status, 429);
});
test("production build excludes fixtures and direct fixture deployment build is blocked", async () => {
  const result = await checkConfig("wrangler.jsonc");
  assert.equal(result.testImports, 0);
  await assert.rejects(() => checkConfig("wrangler.test.jsonc"));
  const r = spawnSync(
    process.execPath,
    [
      fileURLToPath(
        new URL("../scripts/fixture-build-check.mjs", import.meta.url),
      ),
    ],
    {
      env: { ...process.env, DOMINONLINE_LOCAL_FIXTURE_BUILD: "" },
      encoding: "utf8",
    },
  );
  assert.notEqual(r.status, 0);
  assert(r.stderr.includes("Test-only entrypoint blocked"));
});
test("measurement CLI runs locally without printing its JWT, private claims or ticket", async () => {
  const { matchId: id } = await create(),
    base = await mf.ready,
    secret = await token();
  const child = await import("node:child_process");
  const result = await new Promise<{
    code: number | null;
    stdout: string;
    stderr: string;
  }>((resolve) => {
    const proc = child.spawn(
      process.execPath,
      [
        fileURLToPath(new URL("../scripts/pilot-probe.mjs", import.meta.url)),
        "--base",
        base.origin,
        "--match",
        id,
        "--loopback-ingress",
        "--samples",
        "2",
      ],
      { env: { ...process.env, PILOT_ACCESS_TOKEN: secret } },
    );
    let stdout = "",
      stderr = "";
    proc.stdout.on("data", (data) => (stdout += String(data)));
    proc.stderr.on("data", (data) => (stderr += String(data)));
    proc.on("exit", (code) => resolve({ code, stdout, stderr }));
  });
  assert.equal(result.code, 0, result.stderr);
  const report = JSON.parse(result.stdout);
  assert.equal(report.kind, "local_probe");
  assert.equal(report.samples, 2);
  assert(!result.stdout.includes(secret));
  assert(!result.stdout.includes("PRIVATE-CLAIM"));
  assert(!result.stdout.includes("ticket"));
});

test("failed authentication in other buckets cannot block a legitimate preauth", async () => {
  for (let bucket = 0; bucket < 5; bucket++)
    for (let i = 0; i < 10; i++)
      assert.equal((await control({ op: "auth_failure", bucket })).status, 200);
  assert.equal((await control({ op: "preauth", bucket: 20 })).status, 200);
});

test("global preauth volume cannot block an unrelated bucket", async () => {
  for (let bucket = 0; bucket < 6; bucket++)
    for (let i = 0; i < 101; i++)
      assert.equal((await control({ op: "preauth", bucket })).status, 200);
  assert.equal((await control({ op: "preauth", bucket: 20 })).status, 200);
});

test("room list uses the configured limit", async () => {
  for (const [setting, expected] of [
    ["2", 2],
    ["3", 3],
  ] as const) {
    await mf.dispose();
    bindings = { ...bindings, PILOT_MAX_ACTIVE_MATCHES: "3", ROOM_LIST_LIMIT: setting };
    mf = runtime();
    await mf.ready;
    for (const user of users.slice(0, 3))
      assert.equal((await api("/matches", user, "POST")).status, 200);
    const result = (await (await api("/matches", users[3])).json()) as any;
    assert.equal(result.rooms.length, expected);
  }
});

test("room list without ROOM_LIST_LIMIT returns only two of three joinable rooms", async () => {
  await mf.dispose();
  bindings = { ...bindings, PILOT_MAX_ACTIVE_MATCHES: "3" };
  delete bindings.ROOM_LIST_LIMIT;
  mf = runtime();
  await mf.ready;
  const matchIds: string[] = [];
  for (const user of users.slice(0, 3)) {
    const created = await api("/matches", user, "POST");
    assert.equal(created.status, 200);
    matchIds.push(((await created.json()) as any).matchId);
  }
  const response = await api("/matches", users[3]);
  assert.equal(response.status, 200);
  const result = (await response.json()) as any;
  assert.equal(result.rooms.length, 2);
  assert.equal(new Set(result.rooms.map((room: any) => room.matchId)).size, 2);
  for (const room of result.rooms) {
    assert.ok(matchIds.includes(room.matchId));
    assert.equal(room.players, 1);
    assert.equal(room.capacity, 4);
    assert.equal(room.resume, false);
  }
});

test("fifty failed auth attempts in one bucket leave another bucket usable", async () => {
  for (let i = 0; i < 50; i++) await control({ op: "auth_failure", bucket: 1 });
  assert.equal((await control({ op: "preauth", bucket: 1 })).status, 429);
  assert.equal((await control({ op: "preauth", bucket: 2 })).status, 200);
});

test("room list honors a configured limit above twenty and defaults to two", async () => {
  await mf.dispose();
  bindings = {
    ...bindings,
    PILOT_OPEN_ACCESS: "true",
    PILOT_MAX_ACTIVE_MATCHES: "21",
    ROOM_LIST_LIMIT: "21",
  };
  mf = runtime();
  await mf.ready;
  for (let i = 1; i <= 21; i++) {
    const user = `00000000-0000-4000-8000-${String(i).padStart(12, "0")}`;
    assert.equal((await api("/matches", user, "POST")).status, 200);
  }
  assert.equal(
    ((await (await api("/matches")).json()) as any).rooms.length,
    21,
  );
  for (const setting of [undefined, "", "0", "-1", "1.5", "invalid"]) {
    if (setting === undefined) delete bindings.ROOM_LIST_LIMIT;
    else bindings.ROOM_LIST_LIMIT = setting;
    await mf.setOptions(runtimeOptions());
    const result = (await (await api("/matches")).json()) as any;
    assert.equal(result.rooms.length, 2, `setting=${setting}`);
  }
});

test("combined admission validates the live lease before charging and touches activity even when rate limited", async () => {
  const now = Math.floor(Date.now() / 60000) * 60000;
  const matchId = "a".repeat(32);
  await special("clock", { now });
  assert.equal((await control({ op: "reserve", user: users[0], matchId })).status, 200);
  const connect = async () => {
    const r = await control({ op: "connect", user: users[0], matchId, expiresAt: now + 3600000 });
    assert.equal(r.status, 200);
    return ((await r.json()) as any).lease as string;
  };
  const lease = await connect();
  const admit = (current = lease) => control({ op: "admit_gameplay", user: users[0], lease: current });
  await special("clock", { now: now + 1000 });
  assert.equal((await admit()).status, 200);
  let state = (await (await special("inspect")).json()) as any;
  assert.equal(state.matches[0].inactive_expires, now + 1000 + 180000);
  assert.equal(state.limits.find((r: any) => r.key === `game:${users[0]}`).count, 1);
  assert.equal(state.limits.find((r: any) => r.key === `game1:${users[0]}`).count, 1);
  for (let i = 1; i < 8; i++) assert.equal((await admit()).status, 200);
  await special("clock", { now: now + 1001 });
  const limited = await admit();
  assert.equal(limited.status, 429);
  assert.deepEqual(await limited.json(), { error: "rate_limited", retryAfter: 1 });
  state = (await (await special("inspect")).json()) as any;
  assert.equal(state.matches[0].inactive_expires, now + 1001 + 180000);
  assert.equal(state.limits.find((r: any) => r.key === `game:${users[0]}`).count, 8);
  const replacement = await connect();
  const before = await (await special("inspect")).json();
  // No clock advance or TTL wait: a replaced lease must win over rate limiting.
  const superseded = await admit();
  assert.equal(superseded.status, 403);
  assert.deepEqual(await superseded.json(), { error: "session_superseded", retryAfter: 0 });
  assert.deepEqual(await (await special("inspect")).json(), before);
  await special("clock", { now: now + 2000 });
  assert.equal((await admit(replacement)).status, 200);
  await control({ op: "disconnect", user: users[0], lease: replacement });
  assert.equal((await admit(replacement)).status, 403);
  assert.equal((await control({ op: "admit_gameplay", user: users[1] })).status, 403);
});

test("combined admission keeps account budgets across reconnect and rejects expired leases", async () => {
  const now = Math.floor(Date.now() / 60000) * 60000;
  await special("clock", { now });
  const connect = async (user = users[0], expiresAt = now + 3600000) => {
    const r = await control({ op: "connect", user, matchId: "a".repeat(32), expiresAt });
    assert.equal(r.status, 200);
    return ((await r.json()) as any).lease;
  };
  let lease = await connect();
  for (let second = 0; second < 15; second++) {
    await special("clock", { now: now + second * 1000 });
    if (second === 7) lease = await connect();
    for (let i = 0; i < 8; i++)
      assert.equal((await control({ op: "admit_gameplay", user: users[0], lease })).status, 200);
    assert.equal((await control({ op: "admit_gameplay", user: users[0], lease })).status, 429);
  }
  await special("clock", { now: now + 16000 });
  assert.equal((await control({ op: "admit_gameplay", user: users[0], lease })).status, 429);
  const expired = await connect(users[1], now + 17000);
  await special("clock", { now: now + 17000 });
  const denied = await control({ op: "admit_gameplay", user: users[1], lease: expired });
  assert.equal(denied.status, 403);
  assert.equal(((await denied.json()) as any).error, "session_superseded");
  await special("clock", { now: now + 60000 });
  assert.equal((await control({ op: "admit_gameplay", user: users[0], lease })).status, 200);
});

test("WebSocket uses one admission RPC per ping or snapshot, preserves social budgets and fences a Guard-only replacement immediately", async () => {
  const { matchId } = await create();
  const r = await open(matchId);
  assert.equal(r.status, 101);
  const ws = r.webSocket!;
  const messages: string[] = [];
  ws.addEventListener("message", e => messages.push(String(e.data)));
  ws.accept();
  await waitFor(() => messages.length > 0);
  await special("trace", {});
  const send = async (data: string) => {
    const count = messages.length;
    ws.send(data);
    await waitFor(() => messages.length > count);
  };
  await send("ping");
  assert.equal(messages.at(-1), "pong");
  await send(JSON.stringify({ v: 1, type: "get_snapshot" }));
  assert.equal(JSON.parse(messages.at(-1)!).type, "snapshot");
  let state = (await (await special("inspect")).json()) as any;
  assert.deepEqual(state.admissions, ["admit_gameplay", "admit_gameplay"]);
  const budgets = state.limits.filter((r: any) => r.key.startsWith("game"));
  assert.equal(budgets.find((r: any) => r.key === `game:${users[0]}`).count, 2);
  await send(JSON.stringify({ v: 1, type: "social_hello" }));
  await send(JSON.stringify({ v: 1, type: "social" }));
  await send("{");
  state = (await (await special("inspect")).json()) as any;
  assert.deepEqual(state.admissions, ["admit_gameplay", "admit_gameplay", "lease_check", "lease_check", "lease_check"]);
  assert.deepEqual(state.limits.filter((r: any) => r.key.startsWith("game")), budgets);
  // Replace only the Guard lease, leaving the Match session/socket untouched.
  const renewed = await control({ op: "connect", user: users[0], matchId, expiresAt: Date.now() + 3600000 });
  assert.equal(renewed.status, 200);
  const pongs = messages.filter(m => m === "pong").length;
  await send("ping");
  assert.equal(JSON.parse(messages.at(-1)!).error, "session_superseded");
  assert.equal(messages.filter(m => m === "pong").length, pongs);
  ws.close();
});

test("measures sequential and combined gameplay admission RPCs on the real local guard", async () => {
  const now = Date.now();
  await special("clock", { now });
  const connected = await control({
    op: "connect",
    user: users[0],
    matchId: "a".repeat(32),
    expiresAt: now + 3600000,
  });
  assert.equal(connected.status, 200);
  const { lease } = (await connected.json()) as { lease: string };
  const leaseTimes: number[] = [],
    gameplayTimes: number[] = [],
    pairTimes: number[] = [],
    combinedTimes: number[] = [];
  for (let i = 0; i < 36; i++) {
    await special("clock", { now: now + i * 1001 });
    const begin = performance.now();
    const checked = await control({ op: "lease_check", user: users[0], lease });
    assert.equal(checked.status, 200);
    await checked.json();
    const middle = performance.now();
    const gameplay = await control({ op: "gameplay", user: users[0] });
    assert.equal(gameplay.status, 200);
    await gameplay.json();
    const end = performance.now();
    const admitted = await control({ op: "admit_gameplay", user: users[0], lease });
    assert.equal(admitted.status, 200);
    await admitted.json();
    const combinedEnd = performance.now();
    if (i >= 4) {
      leaseTimes.push(middle - begin);
      gameplayTimes.push(end - middle);
      pairTimes.push(end - begin);
      combinedTimes.push(combinedEnd - end);
    }
  }
  const percentiles = (values: number[]) => {
    const sorted = [...values].sort((a, b) => a - b);
    return { p50Ms: +sorted[15].toFixed(3), p95Ms: +sorted[30].toFixed(3) };
  };
  console.log(
    JSON.stringify({
      event: "DOMINO_PILOT_RPC_MEASUREMENT",
      environment: "local Miniflare/workerd",
      samples: 32,
      leaseCheck: percentiles(leaseTimes),
      gameplay: percentiles(gameplayTimes),
      pair: percentiles(pairTimes),
      combined: percentiles(combinedTimes),
      admissionRPCs: { sequential: 2, combined: 1 },
    }),
  );
});
