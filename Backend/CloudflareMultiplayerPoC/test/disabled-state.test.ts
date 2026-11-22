import test, { before, afterEach } from "node:test";
import assert from "node:assert/strict";
import { build } from "esbuild";
import { Miniflare, createFetchMock } from "miniflare";
import { fileURLToPath } from "node:url";
import { mkdirSync } from "node:fs";
import { spawnSync } from "node:child_process";
import { join } from "node:path";
import {
  createMatch,
  resumeTimers,
  type Match,
} from "../src/match/MatchEngine";
import { tile, place } from "../src/match/DominoRules";
import { PAUSED_ALARM, MATCH_TTL } from "../src/pilot/policy";
import { pilotBindings, users } from "./pilot-fixtures";
import { lifecycle, tracedFetch } from "./lifecycle-trace";

let script: string,
  shortRoot: string,
  mf: Miniflare | undefined,
  persist: string;
let resultMock: ReturnType<typeof createFetchMock> | undefined;
let resultLogs: { level: string; message: string }[] = [];
before(async () => {
  const root = fileURLToPath(new URL("../", import.meta.url));
  mkdirSync(join(root, ".verification"), { recursive: true });
  const found = spawnSync(
    "cmd.exe",
    ["/d", "/c", "for %I in (.verification) do @echo %~sI"],
    { cwd: root, encoding: "utf8", windowsVerbatimArguments: true },
  );
  assert.equal(found.status, 0);
  shortRoot = found.stdout.trim();
  script = (
    await build({
      entryPoints: [
        fileURLToPath(new URL("./disabled-state-worker.ts", import.meta.url)),
      ],
      bundle: true,
      format: "esm",
      platform: "browser",
      external: ["cloudflare:workers"],
      write: false,
    })
  ).outputFiles[0].text;
});
afterEach(async () => {
  lifecycle("disabled_dispose_begin");
  await mf?.dispose();
  lifecycle("disabled_dispose_end");
  mf = undefined;
  resultMock = undefined;
  resultLogs = [];
});
async function start(
  enabled: string,
  fresh = false,
  extra: Record<string, string> = {},
) {
  lifecycle("disabled_restart_begin", { enabled });
  await mf?.dispose();
  if (fresh) {
    persist = join(shortRoot, "p51-" + crypto.randomUUID().slice(0, 8));
    mkdirSync(persist, { recursive: true });
  }
  mf = new Miniflare({
    name: "disabled-state",
    modules: true,
    script,
    compatibilityDate: "2026-07-30",
    durableObjects: {
      MATCHES: { className: "DisabledStateMatch", useSQLite: true },
      PILOT_GUARD: { className: "DisabledStateGuard", useSQLite: true },
    },
    bindings: { ...pilotBindings, PILOT_ENABLED: enabled, ...extra },
    durableObjectsPersist: persist,
    ...(resultMock ? { fetchMock: resultMock } : {}),
    handleStructuredLogs: (log: { level: string; message: string }) => {
      resultLogs.push(log);
    },
  });
  await mf.ready;
  lifecycle("disabled_runtime_ready", {
    peer: (await mf.ready).origin,
    enabled,
  });
}
async function call(
  binding: "MATCHES" | "PILOT_GUARD",
  path: string,
  body?: unknown,
  headers: Record<string, string> = {},
) {
  const r = await tracedFetch(mf!, "https://local" + path, {
    method: body === undefined ? "GET" : "POST",
    headers: {
      "x-test-binding": binding,
      Connection: "close",
      "x-user": users[0],
      "x-exp": String(Date.now() + 3600000),
      ...headers,
    },
    body:
      body === undefined
        ? undefined
        : typeof body === "string"
          ? body
          : JSON.stringify(body),
  });
  // Drain responses before disposing/restarting workerd; avoid allocating
  // Miniflare proxy handles on every call in this restart-heavy suite.
  return new Response(await r.text(), { status: r.status });
}
async function inspect(binding: "MATCHES" | "PILOT_GUARD") {
  return (await call(binding, "/__pause/inspect")).json() as Promise<any>;
}
const data = (s: any) => ({ schema: s.schema, rows: s.rows });
function match(status: Match["status"] = "playing"): Match {
  const now = Date.now(),
    m = createMatch("a".repeat(32), users[0], now);
  m.players = users.map((userId, seat) => ({ userId, seat, ready: true }));
  m.status = status;
  m.firstOfSet = false;
  m.opening = false;
  m.turn = 0;
  m.deadline = now - 60000;
  m.expiresAt = now - 1;
  m.hands = [
    [tile(1, 2), tile(1, 3)],
    [tile(2, 3)],
    [tile(3, 4)],
    [tile(4, 5)],
  ];
  m.board = place([], tile(1, 1), "left", 0);
  m.sequence = 1;
  m.round = 1;
  if (status === "extension_vote") {
    m.deadline = null;
    m.voteDeadline = now - 60000;
  }
  if (status === "abandoned" || status === "completed") {
    m.deadline = null;
    m.turn = null;
  }
  return m;
}
async function seed(m = match(), expiresAt?: number) {
  await start("true", true);
  assert.equal((await call("MATCHES", "/__pause/fixture", m)).status, 200);
  assert.equal(
    (await call("PILOT_GUARD", "/__pause/fixture", { expiresAt })).status,
    200,
  );
}

for (const status of [
  "playing",
  "abandoned",
  "completed",
  "round_completed",
  "extension_vote",
] as const) {
  test(`disabled MATCHES alarm preserves expired ${status} and all SQLite records across eviction`, async () => {
    await seed(match(status));
    const before = await inspect("MATCHES");
    await start("false");
    assert.deepEqual(data(await inspect("MATCHES")), data(before));
    for (let i = 0; i < 3; i++) {
      assert.equal((await call("MATCHES", "/__pause/alarm")).status, 200);
      const after = await inspect("MATCHES");
      assert.deepEqual(data(after), data(before));
      assert.equal(after.alarm, PAUSED_ALARM);
    }
    await start("false");
    assert.deepEqual(data(await inspect("MATCHES")), data(before));
  });
}
test("disabled PILOT_GUARD alarms preserve expired budgets, reservations and leases", async () => {
  await seed();
  const before = await inspect("PILOT_GUARD");
  await start("false");
  for (let i = 0; i < 3; i++) {
    await call("PILOT_GUARD", "/__pause/alarm");
    const after = await inspect("PILOT_GUARD");
    assert.deepEqual(data(after), data(before));
    assert.equal(after.alarm, PAUSED_ALARM);
  }
  assert.equal(
    (
      await call("PILOT_GUARD", "/control", {
        op: "disconnect",
        user: users[0],
        lease: "preserve-lease",
      })
    ).status,
    503,
  );
  assert.deepEqual(data(await inspect("PILOT_GUARD")), data(before));
});
test("disabled active turn timeout is preserved even before match retention expires", async () => {
  const m = match();
  m.expiresAt = Date.now() + MATCH_TTL;
  await seed(m);
  const before = await inspect("MATCHES");
  await start("false");
  for (let i = 0; i < 3; i++) await call("MATCHES", "/__pause/alarm");
  assert.deepEqual(data(await inspect("MATCHES")), data(before));
});
test("resuming a parked match still requires valid auth expiry and existing membership", async () => {
  const m = match();
  m.players = m.players.slice(0, 3);
  await seed(m);
  await start("false");
  await call("MATCHES", "/__pause/alarm");
  await start("true");
  const before = await inspect("MATCHES");
  assert.equal(
    (
      await call("MATCHES", "/snapshot", undefined, {
        "x-user": users[0],
        "x-exp": "1",
      })
    ).status,
    401,
  );
  assert.equal(
    (await call("MATCHES", "/snapshot", undefined, { "x-user": users[3] }))
      .status,
    403,
  );
  const after = await inspect("MATCHES");
  assert.deepEqual(data(after), data(before));
  assert.equal(after.alarm, PAUSED_ALARM);
});
for (const event of ["close", "error", "message"]) {
  test(`disabled WebSocket ${event} preserves attachments, match and pilot-guard records`, async () => {
    await seed();
    const m = await inspect("MATCHES"),
      g = await inspect("PILOT_GUARD");
    await start("false");
    const result: any = await (
      await call("MATCHES", "/__pause/socket", event)
    ).json();
    assert.equal(result.writes, 0);
    assert.equal(result.closes, 1);
    assert.deepEqual(data(await inspect("MATCHES")), data(m));
    assert.deepEqual(data(await inspect("PILOT_GUARD")), data(g));
  });
}
for (const flag of ["false", "", "TRUE"]) {
  test(`fresh disabled constructors and alarms never create SQL tables (flag=${JSON.stringify(flag)})`, async () => {
    await start(flag, true);
    for (const binding of ["MATCHES", "PILOT_GUARD"] as const) {
      const before = await inspect(binding);
      assert.equal(before.schema.length, 0);
      await call(binding, "/__pause/alarm");
      assert.deepEqual(data(await inspect(binding)), data(before));
    }
  });
}
test("disable -> long wait -> enable: one explicit resume, no overdue timeout storm or auth extension", async () => {
  const m = match();
  m.deadline = Date.now() - 7 * 86400000;
  m.expiresAt = m.deadline;
  await seed(m);
  const before = await inspect("MATCHES");
  await start("false");
  await call("MATCHES", "/__pause/alarm");
  await call("PILOT_GUARD", "/__pause/alarm");
  await start("true");
  const guardBefore = await inspect("PILOT_GUARD");
  // Constructor's parked latch also protects a consumed/retried alarm, whose
  // getAlarm() cannot return the pending timestamp during the handler itself.
  await call("MATCHES", "/__pause/consumed-alarm");
  await call("PILOT_GUARD", "/__pause/consumed-alarm");
  assert.deepEqual(data(await inspect("PILOT_GUARD")), data(guardBefore));
  // Merely enabling, reconstructing and delivering duplicate alarms cannot play.
  for (let i = 0; i < 5; i++) {
    await call("MATCHES", "/__pause/alarm");
    await call("PILOT_GUARD", "/__pause/alarm");
  }
  assert.deepEqual(data(await inspect("MATCHES")), data(before));
  const at = Date.now();
  assert.equal((await call("MATCHES", "/snapshot")).status, 200);
  const resumed = await inspect("MATCHES"),
    state = JSON.parse(resumed.rows.state[0].payload);
  assert.equal(state.version, m.version + 1);
  assert.equal(state.turn, m.turn);
  assert.deepEqual(state.hands, m.hands);
  assert.deepEqual(state.board, m.board);
  assert.ok(state.deadline >= at + 30000);
  assert.ok(state.expiresAt >= at + MATCH_TTL);
  assert.deepEqual(resumed.rows.tickets, before.rows.tickets);
  assert.deepEqual(resumed.rows.sessions, before.rows.sessions);
  for (let i = 0; i < 5; i++) await call("MATCHES", "/__pause/alarm");
  assert.deepEqual(data(await inspect("MATCHES")), data(resumed));
  const guardResponse = await call("PILOT_GUARD", "/control", {
    op: "access",
    user: users[0],
    matchId: m.id,
  });
  assert.equal(guardResponse.status, 200);
  const g = await inspect("PILOT_GUARD");
  assert.equal(g.rows.matches.length, 1);
  assert.equal(g.rows.matches[0].active, 1);
  assert.equal(g.rows.connections.length, 0); // expired auth lease is never revived
  assert.notEqual(g.alarm, PAUSED_ALARM);
});
test("invalid enabled configuration fails closed for both constructors and alarms", async () => {
  await start("true", true, { PILOT_IP_HASH_KEY: "invalid" });
  for (const binding of ["MATCHES", "PILOT_GUARD"] as const) {
    const before = await inspect(binding);
    assert.equal(before.schema.length, 0);
    await call(binding, "/__pause/alarm");
    assert.deepEqual(data(await inspect(binding)), data(before));
  }
});
test("match-only pause synchronizes live guard retention before resuming gameplay", async () => {
  await seed(match(), Date.now() + 60000);
  await start("false");
  await call("MATCHES", "/__pause/alarm");
  await start("true");
  const at = Date.now();
  assert.equal((await call("MATCHES", "/snapshot")).status, 200);
  const g = await inspect("PILOT_GUARD");
  assert.equal(g.rows.matches[0].active, 1);
  assert.ok(g.rows.matches[0].expires >= at + MATCH_TTL);
});
test("missing or expired unparked guard reservation blocks resume and preserves paused match", async () => {
  await seed();
  await start("false");
  await call("MATCHES", "/__pause/alarm");
  await start("true");
  const before = await inspect("MATCHES");
  assert.equal((await call("MATCHES", "/snapshot")).status, 404);
  const after = await inspect("MATCHES");
  assert.deepEqual(data(after), data(before));
  assert.equal(after.alarm, PAUSED_ALARM);
});
test("actual workerd alarm wake-ups park both disabled objects without SQL mutation", async () => {
  await seed();
  const m = await inspect("MATCHES"),
    g = await inspect("PILOT_GUARD");
  await start("false");
  for (const binding of ["MATCHES", "PILOT_GUARD"] as const) {
    await call(binding, "/__pause/wake");
    let after = await inspect(binding);
    for (let i = 0; i < 100 && after.alarm !== PAUSED_ALARM; i++) {
      await new Promise((resolve) => setTimeout(resolve, 20));
      after = await inspect(binding);
    }
    assert.equal(after.alarm, PAUSED_ALARM);
    assert.deepEqual(data(after), data(binding === "MATCHES" ? m : g));
  }
});
test("disabled internal HTTP paths reject without consuming tickets or cleaning guard records", async () => {
  await seed();
  const m = await inspect("MATCHES"),
    g = await inspect("PILOT_GUARD");
  await start("false");
  for (const path of ["/create", "/ticket", "/action", "/ws", "/snapshot"])
    assert.equal(
      (await call("MATCHES", path, path === "/snapshot" ? undefined : {}))
        .status,
      503,
    );
  for (const op of [
    "preauth",
    "http",
    "gameplay",
    "reserve",
    "finish",
    "cancel",
    "connect",
    "disconnect",
  ])
    assert.equal(
      (
        await call("PILOT_GUARD", "/control", {
          op,
          user: users[0],
          bucket: 0,
          matchId: "a".repeat(32),
        })
      ).status,
      503,
    );
  assert.deepEqual(data(await inspect("MATCHES")), data(m));
  assert.deepEqual(data(await inspect("PILOT_GUARD")), data(g));
});
test("timer resume grants one fresh phase interval and never executes an overdue action", () => {
  const now = Date.now();
  for (const [status, interval] of [
    ["playing", 30000],
    ["round_completed", 30000],
    ["extension_vote", 15000],
  ] as const) {
    const m = match(status),
      n = resumeTimers(m, now);
    assert.equal(
      status === "extension_vote" ? n.voteDeadline : n.deadline,
      now + interval,
    );
    assert.equal(n.version, m.version + 1);
    assert.equal(n.turn, m.turn);
    assert.deepEqual(n.hands, m.hands);
  }
  const m = match();
  m.hands[0] = [tile(2, 2)];
  assert.equal(resumeTimers(m, now).deadline, now + 5000);
  m.hands[0] = [tile(1, 2), tile(1, 3), tile(1, 4), tile(1, 5)];
  assert.equal(resumeTimers(m, now).deadline, now + 15000);
});

test("expired match retains pending result through three 503s and deletes only after success", async () => {
  await seed(match("completed"));
  await call("MATCHES", "/__pause/finalization");
  resultMock = createFetchMock();
  resultMock.disableNetConnect();
  const upstream = resultMock.get("https://results.example");
  for (let i = 0; i < 3; i++)
    upstream
      .intercept({
        path: "/rest/v1/rpc/record_online_match_result",
        method: "POST",
      })
      .reply(503, "unavailable");
  upstream
    .intercept({
      path: "/rest/v1/rpc/record_online_match_result",
      method: "POST",
    })
    .reply(
      200,
      { recorded: true },
      { headers: { "content-type": "application/json" } },
    );
  await start("true", false, {
    RESULT_FORWARDING: "on",
    SUPABASE_URL: "https://results.example",
    SUPABASE_SERVICE_ROLE_KEY: "fixture-key",
  });
  let attempts = 0;
  for (const delay of [5000, 30000, 300000]) {
    const before = Date.now();
    await call("MATCHES", "/__pause/alarm");
    const state = await inspect("MATCHES");
    assert.equal(state.rows.finalizations.length, 1);
    assert.equal(state.rows.state.length, 1);
    assert.equal(state.rows.forwarded_finalizations.length, 0);
    assert.equal(state.retry.attempts, ++attempts);
    assert.ok(
      state.alarm >= before + delay && state.alarm <= Date.now() + delay,
    );
    await call("MATCHES", "/__pause/retry-now");
  }
  await call("MATCHES", "/__pause/alarm");
  const state = await inspect("MATCHES");
  assert.equal(state.rows.finalizations, undefined);
  assert.equal(state.rows.state, undefined);
  assert.equal(state.alarm, null);
  assert.equal(state.retry, undefined);
  assert.equal(resultMock.pendingInterceptors().length, 0);
});

test("result past the seven-day failure ceiling can be cleaned up", async () => {
  await seed(match("completed"));
  await call("MATCHES", "/__pause/finalization");
  await call("MATCHES", "/__pause/old-retry");
  resultMock = createFetchMock();
  resultMock.disableNetConnect();
  resultMock
    .get("https://results.example")
    .intercept({
      path: "/rest/v1/rpc/record_online_match_result",
      method: "POST",
    })
    .reply(503, "unavailable");
  await start("true", false, {
    RESULT_FORWARDING: "on",
    SUPABASE_URL: "https://results.example",
    SUPABASE_SERVICE_ROLE_KEY: "fixture-key",
  });
  await call("MATCHES", "/__pause/alarm");
  const state = await inspect("MATCHES");
  assert.equal(state.rows.finalizations, undefined);
  assert.equal(state.rows.state, undefined);
  const deadline = Date.now() + 2000;
  while (
    !resultLogs.some((log) =>
      log.message.includes("DOMINO_FINALIZATION_DROPPED"),
    ) &&
    Date.now() < deadline
  )
    await new Promise((resolve) => setTimeout(resolve, 10));
  const dropped = resultLogs.find((log) =>
    log.message.includes("DOMINO_FINALIZATION_DROPPED"),
  );
  assert.ok(dropped, "full structured payload must be logged before cleanup");
  assert.equal(dropped.level, "error");
  const record = JSON.parse(dropped.message);
  assert.equal(record.event, "DOMINO_FINALIZATION_DROPPED");
  assert.equal(record.id, "fixture-final");
  assert.deepEqual(JSON.parse(record.payload), { matchId: "fixture" });
  assert.equal(record.attempts, 11);
});

test("consumed TTL alarm rearms a future retry without dropping pending storage", async () => {
  await seed(match("completed"));
  await call("MATCHES", "/__pause/finalization");
  await call("MATCHES", "/__pause/future-retry");
  const before = await inspect("MATCHES");
  await call("MATCHES", "/__pause/consumed-alarm");
  const after = await inspect("MATCHES");
  assert.equal(after.rows.finalizations.length, 1);
  assert.deepEqual(after.retry, before.retry);
  assert.equal(after.alarm, before.retry.nextAt);
});

test("completion retries before TTL with persisted backoff through hourly retries", async () => {
  const m = match("completed");
  m.expiresAt = Date.now() + MATCH_TTL;
  await seed(m);
  await call("MATCHES", "/__pause/finalization");
  // Disabled forwarding must also retain the outbox until enabled or logged.
  for (const [index, delay] of [
    5000, 30000, 300000, 3600000, 3600000,
  ].entries()) {
    const begin = Date.now();
    await call(
      "MATCHES",
      index === 0 ? "/__pause/finish" : "/__pause/consumed-alarm",
    );
    const current = await inspect("MATCHES");
    assert.equal(current.retry.attempts, index + 1);
    assert.equal(current.rows.finalizations.length, 1);
    assert.ok(
      current.alarm >= begin + delay && current.alarm <= Date.now() + delay,
    );
    if (index === 0) {
      await start("true");
      assert.deepEqual((await inspect("MATCHES")).retry, current.retry);
      await call("MATCHES", "/__pause/consumed-alarm");
      assert.deepEqual(
        (await inspect("MATCHES")).retry,
        current.retry,
        "early alarm must not consume an attempt",
      );
    }
    await call("MATCHES", "/__pause/retry-now");
  }
});

test("a failed PilotGuard finish cannot delay the durable result retry until TTL", async () => {
  const m = match("completed");
  m.expiresAt = Date.now() + MATCH_TTL;
  await seed(m);
  await call("MATCHES", "/__pause/finalization");
  await call("PILOT_GUARD", "/__pause/fail-finish");
  const begin = Date.now();
  assert.equal((await call("MATCHES", "/__pause/finish")).status, 503);
  const state = await inspect("MATCHES");
  assert.equal(state.rows.finalizations.length, 1);
  assert.equal(state.retry?.attempts, 1);
  assert.ok(state.alarm >= begin + 5000 && state.alarm <= Date.now() + 5000);
});
