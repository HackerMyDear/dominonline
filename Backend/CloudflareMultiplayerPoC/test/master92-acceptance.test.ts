import test from "node:test";
import assert from "node:assert/strict";
import { EventEmitter } from "node:events";
import {
  ACCEPTANCE_TARGET,
  runAcceptance,
} from "../scripts/master92-staging-remote-acceptance";

// Every credential/token in these fixtures is a public, deliberately non-secret
// marker. Injected transports never contact Supabase, Cloudflare, or localhost.
const marker = "NON_SECRET_FIXTURE_MUST_NOT_APPEAR_IN_EVIDENCE";
const matchId = "a".repeat(32);
const json = (value: unknown, status = 200) =>
  new Response(JSON.stringify(value), {
    status,
    headers: { "content-type": "application/json" },
  });

function inputBytes(change?: (input: any) => void) {
  const input: any = {
    projectRef: ACCEPTANCE_TARGET.projectRef,
    supabaseUrl: ACCEPTANCE_TARGET.supabaseUrl,
    workerUrl: ACCEPTANCE_TARGET.workerUrl,
    publishableKey: ACCEPTANCE_TARGET.publishableKey,
    credentials: ACCEPTANCE_TARGET.users.map((user: string, i: number) => ({
      expectedUserId: user,
      email: `fixture-${i}@example.invalid`,
      password: marker,
    })),
  };
  change?.(input);
  return new TextEncoder().encode(JSON.stringify(input));
}

type FixtureOptions = {
  healthError?: Error;
  loginStatus?: number;
  loginNonJson?: boolean;
  wrongUser?: boolean;
  createStatus?: number;
  createNonJson?: boolean;
  createWrongType?: boolean;
  joinWrongType?: boolean;
  wrongSnapshotShape?: boolean;
  wrongSnapshotSeat?: boolean;
  seatedSnapshots?: boolean;
  leakOpponentHand?: boolean;
  socketReject?: number;
  socketCloseBeforeSnapshot?: boolean;
  socketFactoryError?: boolean;
  logoutStatus?: number;
};

function fixture(options: FixtureOptions = {}) {
  const calls: Array<{ path: string; method: string }> = [];
  const closed: number[] = [];
  const logouts: string[] = [];
  const left: string[] = [];
  const liveSockets = new Map<string, FixtureSocket>();
  const usedTickets = new Set<string>();
  let loginIndex = 0;
  let ticketCounter = 0;
  let version = 3;
  const snapshot = (auth: string) => {
    const seat = Number(/^Bearer fixture-access-(\d)-/.exec(auth)?.[1] ?? 0);
    const seated = options.seatedSnapshots === true;
    const hand = seated ? Array.from({ length: 7 }, (_, index) => seat * 7 + index) : [];
    return ({
    v: 1,
    type: "snapshot",
    matchId,
    stateVersion: version,
    payload: options.wrongSnapshotShape
      ? { players: ACCEPTANCE_TARGET.users.map((userId: string) => ({ userId })) }
      : {
          public: {
            id: matchId,
            players: ACCEPTANCE_TARGET.users.map((_: string, i: number) => ({
              seat: seated ? i : null,
              ready: false,
              displayName: `Fixture player ${i + 1}`,
              ...(options.leakOpponentHand && i !== seat ? { hand: [i * 7] } : {}),
            })),
            handCounts: seated ? [7, 7, 7, 7] : [0, 0, 0, 0],
          },
          seat: seated && !options.wrongSnapshotSeat ? seat : null,
          hand,
        },
    });
  };

  const fetchFixture = (async (url: string | URL | Request, init?: RequestInit) => {
    const path = new URL(typeof url === "string" ? url : url instanceof URL ? url.href : url.url).pathname;
    const method = init?.method ?? "GET";
    calls.push({ path, method });
    const headers = new Headers(init?.headers);
    const auth = headers.get("authorization") ?? "";
    if (path === "/health") {
      if (options.healthError) throw options.healthError;
      return json({ ok: true, protocol: 1 });
    }
    if (path === "/auth/v1/token") {
      const index = loginIndex++;
      if (options.loginStatus) return json({ error: marker }, options.loginStatus);
      if (options.loginNonJson) return new Response(marker, { status: 200 });
      return json({
        user: {
          id: options.wrongUser
            ? "00000000-0000-4000-8000-000000000099"
            : ACCEPTANCE_TARGET.users[index],
        },
        access_token: `fixture-access-${index}-${marker}`,
        refresh_token: `fixture-refresh-${index}-${marker}`,
      });
    }
    if (path === "/auth/v1/logout") {
      logouts.push(auth);
      if (options.logoutStatus) return json({ error: marker }, options.logoutStatus);
      return new Response(null, { status: 204 });
    }
    if (path === "/matches") {
      if (!auth) return json({ error: "unauthenticated" }, 401);
      if (!auth.startsWith("Bearer fixture-access-")) return json({ error: "invalid_token" }, 401);
      if (options.createNonJson) return new Response(marker, { status: 200 });
      if (options.createStatus) return json({ error: marker }, options.createStatus);
      return json({ type: options.createWrongType ? "fixture_malformed_created" : "created", matchId });
    }
    if (path === `/matches/${matchId}/join`) return json({ type: options.joinWrongType ? "fixture_malformed_ack" : "ack" });
    if (path === `/matches/${matchId}/snapshot`) return json(snapshot(auth));
    if (path === `/matches/${matchId}/ticket`) {
      return json({ type: "ticket", ticket: (++ticketCounter).toString(16).padStart(64, "0"), expiresAt: Date.now() + 60_000 });
    }
    if (path === `/matches/${matchId}/action`) {
      const body = JSON.parse(String(init?.body));
      assert.equal(body.action.type, "leave_match");
      assert.equal(body.expectedVersion, version);
      left.push(auth);
      version++;
      return json({ type: "ack" });
    }
    throw new Error(`Unexpected fixture route ${path}`);
  }) as typeof fetch;

  class FixtureSocket extends EventEmitter {
    readyState = 0;
    constructor(readonly auth: string) {
      super();
    }
    send(data: string) {
      assert.equal(data, "ping");
      queueMicrotask(() => this.emit("message", Buffer.from("pong")));
    }
    close(code = 1000) {
      this.readyState = 3;
      closed.push(code);
      queueMicrotask(() => this.emit("close", code, Buffer.alloc(0)));
    }
    terminate() {
      this.close(1006);
    }
  }

  function createWebSocket(_url: string, socketOptions: any) {
    if (options.socketFactoryError) throw new RangeError(marker);
    const auth = String(socketOptions.headers.Authorization ?? socketOptions.headers.authorization);
    const ticket = String(socketOptions.headers["X-WebSocket-Ticket"]);
    const socket = new FixtureSocket(auth);
    const rejectedStatus = options.socketReject ?? (usedTickets.has(ticket) ? 401 : undefined);
    if (rejectedStatus) {
      queueMicrotask(() =>
        socket.emit("unexpected-response", { abort() {}, destroy() {} }, {
          statusCode: rejectedStatus,
          resume() {},
          destroy() {},
        }),
      );
      return socket;
    }
    usedTickets.add(ticket);
    const old = liveSockets.get(auth);
    liveSockets.set(auth, socket);
    queueMicrotask(() => {
      socket.readyState = 1;
      socket.emit("open");
      if (old) old.close(4002);
      queueMicrotask(() => {
        if (options.socketCloseBeforeSnapshot) socket.close(1006);
        else socket.emit("message", Buffer.from(JSON.stringify(snapshot(auth))));
      });
    });
    return socket;
  }

  return {
    calls,
    closed,
    logouts,
    left,
    transport: {
      fetch: fetchFixture,
      createWebSocket,
      websocketTimeoutMs: 30,
      requestTimeoutMs: 30,
    },
  };
}

function assertSanitized(report: unknown) {
  const serialized = JSON.stringify(report);
  assert(!serialized.includes(marker));
  assert(!serialized.includes("fixture-access-"));
  assert(!serialized.includes("fixture-refresh-"));
  assert(!serialized.includes("@example.invalid"));
}

test("MASTER 9.2 acceptance: full offline flow accepts UTF-8 BOM and private snapshot contract", async () => {
  const f = fixture();
  const bytes = inputBytes((input) => { input.credentials[0].password += " şә 🎲"; });
  const report = await runAcceptance(Buffer.concat([Buffer.from([0xef, 0xbb, 0xbf]), bytes]), f.transport);
  assert.equal(report.schemaVersion, 2);
  assert.equal(report.status, "PASS");
  assert.equal(report.checks.four_live_staging_logins, "PASS");
  assert.equal(report.checks.four_account_room_and_private_snapshots, "PASS");
  assert.equal(report.checks.ticket_single_use, "PASS");
  assert.equal(report.checks.ticket_reconnect_supersedes_old_socket, "PASS");
  assert.equal(f.left.length, 4);
  assert.equal(f.logouts.length, 4);
  assert(f.closed.includes(4002));
  assert.equal(report.cleanupFailures.length, 0);
  assertSanitized(report);
});

test("MASTER 9.2 acceptance: four joined lobby snapshots keep seats unassigned and private hands empty", async () => {
  const f = fixture();
  const report = await runAcceptance(inputBytes(), f.transport);
  assert.equal(report.status, "PASS");
  assert.equal(report.checks.four_account_room_and_private_snapshots, "PASS");
  assert.equal(f.left.length, 4);
  assert.equal(f.logouts.length, 4);
  assertSanitized(report);
});

test("MASTER 9.2 acceptance: seated private snapshots expose only the caller hand", async () => {
  const f = fixture({ seatedSnapshots: true });
  const report = await runAcceptance(inputBytes(), f.transport);
  assert.equal(report.status, "PASS");
  assert.equal(report.checks.four_account_room_and_private_snapshots, "PASS");
  assertSanitized(report);
});

test("MASTER 9.2 acceptance: opponent hand fields in public players are rejected", async () => {
  const f = fixture({ seatedSnapshots: true, leakOpponentHand: true });
  const report = await runAcceptance(inputBytes(), f.transport);
  assert.equal(report.status, "FAIL");
  assert.equal(report.failure?.code, "snapshot_contract_mismatch");
  assert.equal(report.failure?.category, "test_assertion");
  assert.equal(f.left.length, 4);
  assert.equal(f.logouts.length, 4);
  assertSanitized(report);
});

test("MASTER 9.2 acceptance: malformed UTF-8/JSON or pinned input mismatch performs no requests", async () => {
  const cases = [
    { bytes: new Uint8Array([0xc3, 0x28]), code: "invalid_utf8" },
    { bytes: new TextEncoder().encode("{"), code: "invalid_json" },
    { bytes: inputBytes((input) => { input.projectRef = "fixture-invalid-project"; }), code: "input_pins_mismatch" },
    { bytes: inputBytes((input) => { input.credentials[0].expectedUserId = ACCEPTANCE_TARGET.users[1]; }), code: "invalid_credentials_input" },
  ];
  for (const { bytes, code } of cases) {
    const f = fixture();
    const report = await runAcceptance(bytes, f.transport);
    assert.equal(report.status, "FAIL");
    assert.equal(report.failure?.category, "input_validation");
    assert.equal(report.failure?.code, code);
    assert.equal(f.calls.length, 0);
    for (const value of Object.values(report.checks)) assert.equal(value, "NOT TESTED");
    assertSanitized(report);
  }
});

test("MASTER 9.2 acceptance: DNS/TLS and timeouts are classified without error text", async () => {
  const errors = [
    { error: new TypeError(marker, { cause: Object.assign(new Error(marker), { code: "ENOTFOUND" }) }), code: "network_dns_failed" },
    { error: new TypeError(marker, { cause: Object.assign(new Error(marker), { code: "CERT_HAS_EXPIRED" }) }), code: "network_tls_validation_failed" },
    { error: new DOMException(marker, "TimeoutError"), code: "network_timeout" },
  ];
  for (const { error, code } of errors) {
    const f = fixture({ healthError: error });
    const report = await runAcceptance(inputBytes(), f.transport);
    assert.equal(report.status, "FAIL");
    assert.equal(report.failure?.category, "network_tls");
    assert.equal(report.failure?.code, code);
    assert.equal(report.checks.four_live_staging_logins, "NOT TESTED");
    assert.equal(report.checks.websocket_close_cleanup, "NOT TESTED");
    assert.equal(report.checks.room_leave_cleanup, "NOT TESTED");
    assert.equal(report.checks.temporary_auth_sessions_logged_out, "NOT TESTED");
    assertSanitized(report);
  }
});

test("MASTER 9.2 acceptance: auth rejection and wrong account are distinct and temporary sessions are cleaned", async () => {
  for (const options of [{ loginStatus: 401 }, { wrongUser: true }]) {
    const f = fixture(options);
    const report = await runAcceptance(inputBytes(), f.transport);
    assert.equal(report.status, "FAIL");
    assert.equal(report.failure?.category, "authentication");
    assert.equal(report.failure?.playerIndex, 1);
    assert.equal(report.loginProgress.attempted, 1);
    assert.equal(report.loginProgress.succeeded, 0);
    if (options.loginStatus) {
      assert.equal(report.failure?.httpStatus, 401);
      assert.equal(report.failure?.code, "signin_rejected");
      assert.equal(f.logouts.length, 0);
    } else {
      assert.equal(report.failure?.code, "signin_identity_mismatch");
      assert.equal(f.logouts.length, 1);
      assert.equal(report.checks.temporary_auth_sessions_logged_out, "PASS");
    }
    assertSanitized(report);
  }
});

test("MASTER 9.2 acceptance: Worker rejection/non-JSON is distinguished from authentication", async () => {
  for (const options of [{ createStatus: 403 }, { createStatus: 500 }, { createNonJson: true }]) {
    const f = fixture(options);
    const report = await runAcceptance(inputBytes(), f.transport);
    assert.equal(report.status, "FAIL");
    assert.equal(report.failure?.category, "worker_response");
    if (options.createStatus) assert.equal(report.failure?.httpStatus, options.createStatus);
    assert.equal(report.checks.four_live_staging_logins, "PASS");
    assert.equal(f.logouts.length, 4);
    assert.equal(f.left.length, 0);
    if (options.createNonJson) assert.equal(report.cleanupState, "UNRESOLVED");
    assertSanitized(report);
  }
});

test("MASTER 9.2 acceptance: wrong snapshot contract fails locally and still leaves/logs out", async () => {
  for (const options of [{ wrongSnapshotShape: true }, { wrongSnapshotSeat: true, seatedSnapshots: true }]) {
    const f = fixture(options);
    const report = await runAcceptance(inputBytes(), f.transport);
    assert.equal(report.status, "FAIL");
    assert.equal(report.failure?.category, "test_assertion");
    assert.equal(report.failure?.code, "snapshot_contract_mismatch");
    assert.equal(f.left.length, 4);
    assert.equal(f.logouts.length, 4);
    assertSanitized(report);
  }
});

test("MASTER 9.2 acceptance: known created room and attempted join are cleaned after malformed success contracts", async () => {
  for (const options of [{ createWrongType: true }, { joinWrongType: true }]) {
    const f = fixture(options);
    const report = await runAcceptance(inputBytes(), f.transport);
    assert.equal(report.status, "FAIL");
    assert.equal(report.failure?.category, "test_assertion");
    assert.equal(report.failure?.code, options.createWrongType ? "create_contract_mismatch" : "join_contract_mismatch");
    assert.equal(f.left.length, options.createWrongType ? 1 : 2);
    assert.equal(report.checks.room_leave_cleanup, "PASS");
    assert.equal(f.logouts.length, 4);
    assertSanitized(report);
  }
});

test("MASTER 9.2 acceptance: rejected upgrade and early WSS close are bounded and sanitized", async () => {
  for (const options of [{ socketReject: 503 }, { socketCloseBeforeSnapshot: true }]) {
    const f = fixture(options);
    const report = await runAcceptance(inputBytes(), f.transport);
    assert.equal(report.status, "FAIL");
    assert.equal(report.failure?.category, options.socketReject ? "worker_response" : "network_tls");
    assert.equal(report.failure?.code, options.socketReject ? "websocket_upgrade_rejected" : "websocket_closed");
    assert.equal(f.left.length, 4);
    assert.equal(f.logouts.length, 4);
    assertSanitized(report);
  }
});

test("MASTER 9.2 acceptance: script/runtime errors are classified and clean temporary resources", async () => {
  const f = fixture({ socketFactoryError: true });
  const report = await runAcceptance(inputBytes(), f.transport);
  assert.equal(report.status, "FAIL");
  assert.equal(report.failure?.category, "script_runtime");
  assert.equal(f.left.length, 4);
  assert.equal(f.logouts.length, 4);
  assertSanitized(report);
});

test("MASTER 9.2 acceptance: cleanup failures preserve the primary failure and remain sanitized", async () => {
  const f = fixture({ createStatus: 403, logoutStatus: 500 });
  const report = await runAcceptance(inputBytes(), f.transport);
  assert.equal(report.status, "FAIL");
  assert.equal(report.failure?.category, "worker_response");
  assert.equal(report.failure?.httpStatus, 403);
  assert.equal(report.checks.temporary_auth_sessions_logged_out, "FAIL");
  assert(report.cleanupFailures.length > 0);
  assert.equal(f.logouts.length, 4);
  assertSanitized(report);
});

test("MASTER 9.2 acceptance: cleanup-only failure reports its actual phase", async () => {
  const f = fixture({ logoutStatus: 500 });
  const report = await runAcceptance(inputBytes(), f.transport);
  assert.equal(report.status, "FAIL");
  assert.equal(report.failure?.code, "cleanup_logout_failed");
  assert.equal(report.failure?.phase, "session_logout");
  assert.equal(report.phase, report.failure?.phase);
  assert.equal(report.checks.ticket_reconnect_supersedes_old_socket, "PASS");
  assert.equal(report.checks.temporary_auth_sessions_logged_out, "FAIL");
  assertSanitized(report);
});

test("MASTER 9.2 acceptance: unreadable successful signin leaves cleanup explicitly unresolved", async () => {
  const f = fixture({ loginNonJson: true });
  const report = await runAcceptance(inputBytes(), f.transport);
  assert.equal(report.status, "FAIL");
  assert.equal(report.failure?.category, "authentication");
  assert.equal(report.failure?.code, "response_not_json");
  assert.equal(report.cleanupState, "UNRESOLVED");
  assert.equal(report.checks.temporary_auth_sessions_logged_out, "NOT TESTED");
  assert.equal(f.logouts.length, 0);
  assertSanitized(report);
});
