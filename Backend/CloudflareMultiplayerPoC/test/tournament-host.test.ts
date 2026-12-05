import test, { before, beforeEach, afterEach } from "node:test";
import assert from "node:assert/strict";
import { build } from "esbuild";
import { Miniflare } from "miniflare";
import { fileURLToPath } from "node:url";
import { pilotBindings, users } from "./pilot-fixtures";
import { generateKeyPair, exportJWK, SignJWT } from "jose";

const sessionId = "10000000-0000-4000-8000-000000000001";
const tournamentId = "20000000-0000-4000-8000-000000000001";
const tournamentMatchId = "30000000-0000-4000-8000-000000000001";
const teamIds = [
  "40000000-0000-4000-8000-000000000001",
  "40000000-0000-4000-8000-000000000002",
];
const reference = "50000000-0000-4000-8000-000000000001";
const pending = () => ({
  session_id: sessionId,
  tournament_id: tournamentId,
  tournament_match_id: tournamentMatchId,
  expected_player_count: 4,
  expires_at: new Date(Date.now() + 7200000).toISOString(),
  players: users.map((user_id, seat) => ({ user_id, seat, team: seat % 2 })),
});
let mf: Miniflare;
let rows: ReturnType<typeof pending>[];
let calls: { rpc: string; body: any; headers: Headers }[] = [];
let remote: any;
let failRegister = 0;
let failClaim = 0;
let failWeeklyCup = 0;
let failAck = 0;
let failResult = false;
let script: string;
let assignments: string[];
let admissions: Map<string, string>;
let jwk: any, privateKey: CryptoKey;
let runtimeBindings: Record<string, string>;
let runtimeOptions: any;
function envelope() {
  return {
    session: remote,
    match: {
      id: tournamentMatchId,
      game_session_id: sessionId,
      match_instance_id: remote.server_instance_id,
      server_result_reference: reference,
      team_a_id: teamIds[0],
      team_b_id: teamIds[1],
    },
    team_mode: "team_2v2",
    players: users.map((user_id, seat_index) => ({
      user_id,
      seat_index,
      team_index: seat_index % 2,
      tournament_team_id: teamIds[seat_index % 2],
      assignment_status: assignments[seat_index],
    })),
  };
}
before(async () => {
  const pair = await generateKeyPair("ES256");
  privateKey = pair.privateKey;
  jwk = {
    ...(await exportJWK(pair.publicKey)),
    alg: "ES256",
    kid: "tournament-fixture",
  };
  script = (
    await build({
      entryPoints: [
        fileURLToPath(new URL("./tournament-worker.ts", import.meta.url)),
      ],
      bundle: true,
      format: "esm",
      platform: "browser",
      external: ["cloudflare:workers"],
      write: false,
    })
  ).outputFiles[0].text;
});
beforeEach(async () => {
  calls = [];
  failRegister = 0;
  failClaim = 0;
  failWeeklyCup = 0;
  failAck = 0;
  failResult = false;
  assignments = ["assigned", "assigned", "assigned", "assigned"];
  admissions = new Map();
  rows = [pending()];
  remote = {
    id: sessionId,
    tournament_id: tournamentId,
    tournament_match_id: tournamentMatchId,
    expected_player_count: 4,
    status: "requested",
    expires_at: rows[0].expires_at,
    build_version: "dominonline-2",
    protocol_version: 2,
  };
  runtimeBindings = {
    ...pilotBindings,
    PILOT_OPEN_ACCESS: "true",
    SUPABASE_URL: "https://tournament-fixture.supabase.co",
    SUPABASE_SERVICE_ROLE_KEY: "sb_secret_fixture",
    SUPABASE_PUBLISHABLE_KEY: "sb_publishable_fixture",
    TOURNAMENT_HOSTING: "on",
    TOURNAMENT_WORKER_HOST: "tournament.example.com",
    RESULT_FORWARDING: "on",
  };
  runtimeOptions = {
    modules: true,
    script,
    compatibilityDate: "2026-07-30",
    durableObjects: {
      MATCHES: { className: "TournamentTestMatch", useSQLite: true },
      PILOT_GUARD: { className: "PilotGuard", useSQLite: true },
    },
    bindings: runtimeBindings,
    outboundService: async (request: Request) => {
      assert.equal(
        new URL(request.url).origin,
        "https://tournament-fixture.supabase.co",
      );
      if (new URL(request.url).pathname === "/auth/v1/.well-known/jwks.json")
        return Response.json({ keys: [jwk] });
      const rpc = new URL(request.url).pathname.split("/").at(-1)!;
      const body = (await request.json()) as any;
      calls.push({ rpc, body, headers: request.headers });
      if (rpc === "list_pending_tournament_sessions")
        return Response.json(rows);
      if (rpc === "weekly_cup_tick") {
        if (failWeeklyCup-- > 0)
          return Response.json({ error: "temporary" }, { status: 503 });
        return Response.json({ enabled: true, failures: [] });
      }
      if (rpc === "tournament_tick")
        return Response.json({ sessions_opened: 1 });
      if (rpc === "claim_match_server") {
        if (remote.server_instance_id)
          assert.equal(body.instance_id, remote.server_instance_id);
        remote.server_instance_id = body.instance_id;
        remote.status = "server_starting";
        if (failClaim-- > 0) return Response.json({}, { status: 503 });
        return Response.json(remote);
      }
      if (rpc === "match_server_command" && body.action === "register") {
        if (failRegister-- > 0)
          return Response.json({ error: "temporary" }, { status: 503 });
        if (remote.status === "server_starting") remote.status = "ready";
        return Response.json(envelope());
      }
      if (rpc === "match_server_command" && body.action === "encryption_key")
        return Response.json({
          session_id: sessionId,
          encryption_key: "ab".repeat(32),
        });
      if (rpc === "match_server_command" && body.action === "validate_join") {
        const seat = users.indexOf(body.payload.user_id);
        assert.ok(seat >= 0);
        assert.equal(body.payload.seat_index, seat);
        assert.equal(body.payload.team_index, seat % 2);
        const admission_id = crypto.randomUUID();
        admissions.set(admission_id, body.payload.user_id);
        assignments[seat] = "admitting";
        return Response.json({
          admission_id,
          session_id: sessionId,
          user_id: body.payload.user_id,
          seat_index: seat,
          team_index: seat % 2,
          expires_at: new Date(Date.now() + 30000).toISOString(),
        });
      }
      if (rpc === "match_server_command" && body.action === "connected") {
        const user = admissions.get(body.payload.admission_id)!;
        assignments[users.indexOf(user)] = "connected";
        remote.status =
          remote.status === "in_progress"
            ? "in_progress"
            : "players_connecting";
        return Response.json(envelope());
      }
      if (rpc === "match_server_command" && body.action === "disconnected") {
        assignments[users.indexOf(body.payload.user_id)] = "disconnected";
        return Response.json(envelope());
      }
      if (rpc === "match_server_command" && body.action === "heartbeat") {
        assert.equal(
          body.payload.connected_player_count,
          assignments.filter((x) => x === "connected").length,
        );
        if (
          body.payload.state === "in_progress" &&
          remote.status !== "in_progress"
        ) {
          assert.equal(assignments.filter((x) => x === "connected").length, 4);
          assert.equal(remote.status, "players_connecting");
        }
        remote.status = body.payload.state;
        return Response.json(envelope());
      }
      if (rpc === "match_server_command" && body.action === "result") {
        if (failResult) return Response.json({}, { status: 503 });
        assert.ok(["in_progress", "completed"].includes(remote.status));
        remote.status = "completed";
        assignments.fill("completed");
        return Response.json({
          accepted: true,
          duplicate: false,
          conflict: false,
          match_id: tournamentMatchId,
          game_session_id: sessionId,
          server_result_reference: reference,
        });
      }
      if (rpc === "match_server_command" && body.action === "completion_ack") {
        if (failAck-- > 0) return Response.json({}, { status: 503 });
        return Response.json({
          session_id: sessionId,
          session_completed: true,
        });
      }
      if (rpc === "match_server_command" && body.action === "failure") {
        remote.status = "failed";
        return Response.json(envelope());
      }
      throw Error(`Unexpected RPC ${rpc}/${body.action}`);
    },
  };
  mf = new Miniflare(runtimeOptions);
  await mf.ready;
});
afterEach(async () => {
  await mf?.dispose();
});
async function inspect() {
  const ns = await mf.getDurableObjectNamespace("MATCHES");
  return (await (
    await ns
      .get(ns.idFromName(sessionId.replaceAll("-", "")))
      .fetch("https://internal/__test/inspect")
  ).json()) as any;
}
test("scheduled pending → claim → register persists fixed seats and credentials before retry", async () => {
  failRegister = 1;
  assert.equal(
    (await mf.dispatchFetch("https://worker/__test/tick")).status,
    200,
  );
  const first = await inspect();
  assert.ok(first.host, "claim credentials must survive a failed register");
  assert.ok(
    first.alarm > Date.now(),
    "a claimed session disappears from pending, so its own alarm must retry",
  );
  const claim = calls.find((c) => c.rpc === "claim_match_server")!;
  assert.match(claim.body.instance_id, /^[a-f0-9-]{36}$/);
  assert.match(claim.body.startup_nonce, /^[a-f0-9-]{36}$/);
  assert.match(claim.body.server_proof, /^[a-f0-9]{64}$/);
  assert.equal(claim.headers.get("apikey"), "sb_secret_fixture");
  assert.equal(claim.headers.get("authorization"), null);
  // The DO alarm must finish startup even though SQL no longer lists this claim.
  rows = [];
  const ns = await mf.getDurableObjectNamespace("MATCHES");
  const stub = ns.get(ns.idFromName(sessionId.replaceAll("-", "")));
  assert.equal((await stub.fetch("https://internal/__test/alarm")).status, 200);
  const after = await inspect();
  assert.equal(after.match.players.length, 4);
  assert.deepEqual(
    after.match.players.map((p: any) => [p.userId, p.seat]),
    users.map((u, i) => [u, i]),
  );
  const registers = calls.filter((c) => c.body.action === "register");
  assert.ok(registers.length >= 2);
  assert.deepEqual(
    registers[0].body,
    registers[1].body,
    "register retries must use the original proof/nonce/instance",
  );
  assert.equal(registers[1].body.payload.host, "tournament.example.com");
  assert.equal(registers[1].body.payload.port, 8443);
  assert.equal(registers[1].body.payload.encryption, "aes-256-gcm");
  assert.equal(
    calls.some((c) => c.rpc === "record_online_match_result"),
    false,
  );
});
test("scheduled rejects every expected_player_count except 4 before claim", async () => {
  calls = [];
  rows = [2, 0, 3, 5].map((count, i) => ({
    ...pending(),
    session_id: `10000000-0000-4000-8000-${String(i + 2).padStart(12, "0")}`,
    expected_player_count: count,
  }));
  assert.equal(
    (await mf.dispatchFetch("https://worker/__test/tick")).status,
    200,
  );
  assert.deepEqual(
    calls.map((c) => c.rpc),
    ["list_pending_tournament_sessions"],
  );
  assert.deepEqual(calls[0].body, { p_limit: 20 });
});
test("a lost claim response retries the identical proof, instance and nonce", async () => {
  failClaim = 1;
  await mf.dispatchFetch("https://worker/__test/tick");
  const ns = await mf.getDurableObjectNamespace("MATCHES");
  await ns
    .get(ns.idFromName(sessionId.replaceAll("-", "")))
    .fetch("https://internal/__test/alarm");
  const claims = calls.filter((c) => c.rpc === "claim_match_server");
  assert.equal(claims.length, 2);
  assert.deepEqual(claims[0].body, claims[1].body);
  assert.equal((await inspect()).match.status, "lobby_ready");
});
async function client(
  path: string,
  user = users[0],
  body?: unknown,
  headers: Record<string, string> = {},
) {
  const ns = await mf.getDurableObjectNamespace("MATCHES");
  return ns
    .get(ns.idFromName(sessionId.replaceAll("-", "")))
    .fetch(`https://internal/${path}`, {
      method: body === undefined ? "GET" : "POST",
      headers: {
        "x-user": user,
        "x-exp": String(Date.now() + 3600000),
        "x-match": sessionId.replaceAll("-", ""),
        "x-tournament-session": sessionId,
        ...headers,
      },
      body: body === undefined ? undefined : JSON.stringify(body),
    });
}
const joinInput = (i = 0) => ({
  join_token: String(i + 1).repeat(64),
  encryption_token: `${sessionId}.60000000-0000-4000-8000-${String(i + 1).padStart(12, "0")}`,
});
test("only assigned users with join proof are admitted; fixed seats and startup cannot be changed", async () => {
  await mf.dispatchFetch("https://worker/__test/tick");
  assert.equal((await client("snapshot")).status, 403);
  assert.equal(
    (await client("join", "00000000-0000-4000-8000-000000000099", joinInput()))
      .status,
    403,
  );
  assert.equal((await client("join", users[0], {})).status, 403);
  assert.equal((await client("join", users[0], joinInput())).status, 200);
  const json = (await (await client("snapshot")).json()) as any;
  assert.equal(json.payload.public.players[0].seat, 0);
  for (const action of [
    { type: "select_seat", seat: 3 },
    { type: "leave_match" },
    { type: "start_match", target: 3 },
  ]) {
    const r = await client("action", users[0], {
      v: 1,
      type: "action",
      moveId: crypto.randomUUID(),
      expectedVersion: 0,
      action,
    });
    assert.equal(((await r.json()) as any).error, "tournament_roster_fixed");
  }
  const text = JSON.stringify(json);
  const host = (await inspect()).host;
  for (const secret of [
    host.server_proof,
    host.startup_nonce,
    joinInput().join_token,
    "ab".repeat(32),
  ])
    assert.equal(text.includes(secret), false);
  assert.equal(
    (await inspect()).match.status,
    "lobby_ready",
    "join proof alone does not start gameplay",
  );
});
test("four WebSockets start gameplay and a completed tournament retries result/ack without online rewards", async () => {
  await mf.dispatchFetch("https://worker/__test/tick");
  const sockets: any[] = [];
  for (const [i, user] of users.entries()) {
    assert.equal((await client("join", user, joinInput(i))).status, 200);
    const ticket = (await (await client("ticket", user, {})).json()) as any;
    const r = await client("ws", user, undefined, {
      Upgrade: "websocket",
      "x-websocket-ticket": ticket.ticket,
    });
    assert.equal(r.status, 101);
    const ws = r.webSocket!;
    ws.accept();
    sockets.push(ws);
  }
  const ns = await mf.getDurableObjectNamespace("MATCHES");
  const stub = ns.get(ns.idFromName(sessionId.replaceAll("-", "")));
  await stub.fetch("https://internal/__test/alarm");
  assert.equal((await inspect()).match.status, "playing");
  failAck = 1;
  await stub.fetch("https://internal/__test/complete");
  await stub.fetch("https://internal/__test/alarm");
  const results = calls.filter((c) => c.body.action === "result");
  assert.ok(results.length >= 2);
  assert.deepEqual(results[0].body, results[1].body);
  assert.equal(results[0].body.payload.winner_team_id, teamIds[1]);
  assert.equal(
    results[0].body.payload.authoritative_game_session_id,
    sessionId,
  );
  assert.equal(results[0].body.payload.server_result_reference, reference);
  assert.equal((await inspect()).host.done, true);
  assert.equal(
    calls.some((c) => c.rpc === "record_online_match_result"),
    false,
  );
  for (const ws of sockets) ws.close();
});
test("failed WebSocket admission cannot mark the fourth player connected or start the game", async () => {
  await mf.dispatchFetch("https://worker/__test/tick");
  const sockets: any[] = [];
  for (const [i, user] of users.entries()) {
    assert.equal((await client("join", user, joinInput(i))).status, 200);
    const ticket = (await (await client("ticket", user, {})).json()) as any;
    if (i === 3) {
      const ns = await mf.getDurableObjectNamespace("PILOT_GUARD");
      await ns.get(ns.idFromName("pilot-v1")).fetch("https://guard/control", {
        method: "POST",
        body: JSON.stringify({
          op: "connect",
          user,
          matchId: "f".repeat(32),
          expiresAt: Date.now() + 3600000,
        }),
      });
    }
    const r = await client("ws", user, undefined, {
      Upgrade: "websocket",
      "x-websocket-ticket": ticket.ticket,
    });
    assert.equal(r.status, i === 3 ? 429 : 101);
    if (r.webSocket) {
      r.webSocket.accept();
      sockets.push(r.webSocket);
    }
  }
  await client("__test/alarm");
  assert.notEqual(assignments[3], "connected");
  assert.equal((await inspect()).match.status, "lobby_ready");
  for (const ws of sockets) ws.close();
});
test("turning tournament hosting off parks claimed objects and sends no service calls", async () => {
  await mf.dispatchFetch("https://worker/__test/tick");
  await mf.setOptions({
    ...runtimeOptions,
    bindings: { ...runtimeBindings, TOURNAMENT_HOSTING: "off" },
  });
  calls = [];
  await mf.dispatchFetch("https://worker/__test/tick");
  await client("__test/alarm");
  assert.equal(calls.length, 0);
  assert.ok(
    (await inspect()).alarm > Date.now() + 86400000,
    "disabled hosts must not poll every thirty seconds",
  );
});
test("an expired unsent tournament result stops retrying and releases its outbox instead of a busy alarm", async () => {
  await mf.dispatchFetch("https://worker/__test/tick");
  remote.status = "in_progress";
  failResult = true;
  await client("__test/complete");
  await client("__test/advance", users[0], { ms: 7200001 });
  await client("__test/alarm");
  const state = await inspect();
  assert.equal(state.host, undefined);
  assert.equal(state.match, null);
  assert.equal(state.alarm, null);
  assert.equal(
    calls.some((c) => c.rpc === "record_online_match_result"),
    false,
  );
});
test("abandonment sends failure without fabricating a tournament winner", async () => {
  await mf.dispatchFetch("https://worker/__test/tick");
  await client("__test/abandon");
  assert.equal((await inspect()).host.done, true);
  assert.equal(calls.filter((c) => c.body.action === "failure").length, 1);
  assert.equal(
    calls.some(
      (c) =>
        c.body.action === "result" || c.rpc === "record_online_match_result",
    ),
    false,
  );
});
test("optional Worker tick fallback runs before listing; duplicate polling preserves engine and claim", async () => {
  await mf.setOptions({
    ...runtimeOptions,
    bindings: { ...runtimeBindings, TOURNAMENT_TICK_FALLBACK: "on" },
  });
  await mf.dispatchFetch("https://worker/__test/tick");
  assert.deepEqual(
    calls.slice(0, 4).map((c) => c.rpc),
    [
      "weekly_cup_tick",
      "tournament_tick",
      "list_pending_tournament_sessions",
      "claim_match_server",
    ],
  );
  const first = await inspect();
  await mf.dispatchFetch("https://worker/__test/tick");
  const second = await inspect();
  assert.deepEqual(second.match, first.match);
  assert.equal(second.host.instance_id, first.host.instance_id);
  assert.equal(calls.filter((c) => c.rpc === "claim_match_server").length, 1);
});
test("a failing weekly cup tick never blocks the tournament tick or hosting", async () => {
  await mf.setOptions({
    ...runtimeOptions,
    bindings: { ...runtimeBindings, TOURNAMENT_TICK_FALLBACK: "on" },
  });
  failWeeklyCup = 1;
  await mf.dispatchFetch("https://worker/__test/tick");
  assert.deepEqual(
    calls.slice(0, 3).map((c) => c.rpc),
    ["weekly_cup_tick", "tournament_tick", "list_pending_tournament_sessions"],
  );
  assert.equal(calls.filter((c) => c.rpc === "claim_match_server").length, 1);
});
test("without the fallback flag the Worker never calls the weekly cup tick (pg_cron owns it)", async () => {
  await mf.dispatchFetch("https://worker/__test/tick");
  assert.equal(calls.some((c) => c.rpc === "weekly_cup_tick"), false);
});
test("public tournament gateway accepts the SQL join shape and rejects bootstrap and ordinary-room aliases", async () => {
  await mf.dispatchFetch("https://worker/__test/tick");
  const token = await new SignJWT({ role: "authenticated" })
    .setProtectedHeader({ alg: "ES256", kid: jwk.kid })
    .setSubject(users[0])
    .setIssuer("https://tournament-fixture.supabase.co/auth/v1")
    .setAudience("authenticated")
    .setExpirationTime("1h")
    .sign(privateKey);
  const headers = {
    Authorization: `Bearer ${token}`,
    "CF-Connecting-IP": "192.0.2.22",
  };
  const path = `https://worker/tournament-sessions/${sessionId}`;
  assert.equal(
    (await mf.dispatchFetch(`${path}/snapshot`, { headers })).status,
    403,
  );
  assert.equal(
    (
      await mf.dispatchFetch(`${path}/join`, {
        method: "POST",
        headers,
        body: JSON.stringify(joinInput()),
      })
    ).status,
    200,
  );
  const r = await mf.dispatchFetch(`${path}/snapshot`, { headers });
  assert.equal(r.status, 200);
  assert.equal(((await r.json()) as any).payload.seat, 0);
  assert.equal(
    (
      await mf.dispatchFetch(`${path}/tournament-bootstrap`, {
        method: "POST",
        headers,
        body: "{}",
      })
    ).status,
    404,
  );
  assert.equal(
    (
      await mf.dispatchFetch(
        `https://worker/matches/${sessionId.replaceAll("-", "")}/snapshot`,
        { headers },
      )
    ).status,
    404,
  );
});
test("a persisted lost disconnect ACK is drained before a fresh admission and cannot disconnect its new socket", async () => {
  await mf.dispatchFetch("https://worker/__test/tick");
  // SQL committed the old disconnect, but the DO still has its retry intent.
  assignments[0] = "disconnected";
  await client("__test/disconnect-intent", users[0], { user: users[0] });
  assert.equal((await client("join", users[0], joinInput())).status, 200);
  const ticket = (await (await client("ticket", users[0], {})).json()) as any;
  const r = await client("ws", users[0], undefined, {
    Upgrade: "websocket",
    "x-websocket-ticket": ticket.ticket,
  });
  assert.equal(r.status, 101);
  const ws = r.webSocket!;
  ws.accept();
  await client("__test/alarm");
  assert.equal(assignments[0], "connected");
  assert.deepEqual((await inspect()).host.disconnecting, []);
  const transitions = calls
    .filter((c) =>
      ["disconnected", "validate_join", "connected"].includes(c.body.action),
    )
    .map((c) => c.body.action);
  assert.deepEqual(transitions, ["disconnected", "validate_join", "connected"]);
  ws.close();
});
test("a claim paused before registration retains a bounded wakeup and recovers when hosting is re-enabled", async () => {
  failRegister = 1;
  await mf.dispatchFetch("https://worker/__test/tick");
  assert.equal((await inspect()).match, null);
  rows = []; // A claimed SQL session cannot be rediscovered by cron.
  await mf.setOptions({
    ...runtimeOptions,
    bindings: { ...runtimeBindings, TOURNAMENT_HOSTING: "off" },
  });
  calls = [];
  await client("__test/alarm");
  const paused = await inspect();
  assert.equal(calls.length, 0);
  assert.ok(paused.alarm > Date.now() && paused.alarm <= Date.now() + 35000);
  await mf.setOptions(runtimeOptions);
  await client("__test/alarm");
  assert.equal((await inspect()).match.status, "lobby_ready");
  assert.equal(
    calls.filter((c) => c.rpc === "claim_match_server").length,
    0,
    "the stored claim must be reused",
  );
});
test("a repeated old socket close cannot revoke a newer admission before its WebSocket upgrade", async () => {
  await mf.dispatchFetch("https://worker/__test/tick");
  await client("join", users[0], joinInput());
  const ticket = (await (await client("ticket", users[0], {})).json()) as any;
  const r = await client("ws", users[0], undefined, {
    Upgrade: "websocket",
    "x-websocket-ticket": ticket.ticket,
  });
  r.webSocket!.accept();
  await client("__test/remember-socket");
  await client("__test/close-remembered");
  const fresh = { ...joinInput(), join_token: "e".repeat(64) };
  assert.equal((await client("join", users[0], fresh)).status, 200);
  const freshAdmission = (await inspect()).host.admissions[users[0]];
  assert.ok(freshAdmission);
  await client("__test/close-remembered");
  assert.deepEqual((await inspect()).host.admissions[users[0]], freshAdmission);
  assert.equal(assignments[0], "admitting");
});
