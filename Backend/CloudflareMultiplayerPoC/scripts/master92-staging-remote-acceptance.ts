// Operator-only private stdin runner. Never imported by the deployed Worker.
import { randomUUID } from "node:crypto";
import { resolve } from "node:path";
import { fileURLToPath } from "node:url";
import WebSocket from "ws";

export const ACCEPTANCE_TARGET = {
  projectRef: "hlqwjmijgnodkrzsabpm",
  supabaseUrl: "https://hlqwjmijgnodkrzsabpm.supabase.co",
  workerUrl: "https://dominonline-multiplayer-staging.poslandika.workers.dev",
  publishableKey: "sb_publishable_xciZZNlip84FKQ4kqjUmyQ_kqRfEdII",
  users: [
    "be3052e4-d8a6-4eaa-a7b0-af1db5a5e6c3",
    "2308e948-989f-4ff3-b23e-ddec67334fdb",
    "1c640cfc-da3e-40dc-825b-196dddb51056",
    "338026bb-c9a2-499b-bc06-31bf3a6adf5d",
  ],
} as const;

export const CHECK_NAMES = [
  "https_tls_health", "missing_bearer_rejected", "invalid_jwt_rejected",
  "four_live_staging_logins", "authorized_jwt_room_creation",
  "four_account_room_and_private_snapshots", "ticket_single_use",
  "authorized_wss_tickets_four_users", "websocket_ping_pong",
  "ticket_reconnect_supersedes_old_socket", "websocket_close_cleanup",
  "room_leave_cleanup", "temporary_auth_sessions_logged_out",
] as const;
export const PHASES = [
  "input_read", "input_validation", "https_health", "missing_bearer", "invalid_jwt",
  "staging_login", "room_create", "room_join", "room_snapshot", "ticket_issue",
  "websocket_connect", "ticket_replay", "websocket_ping", "reconnect_ticket",
  "websocket_reconnect", "websocket_cleanup", "room_cleanup", "session_logout", "complete",
] as const;
export const FAILURE_CODES = [
  "private_stdin_required", "input_too_large", "invalid_utf8", "invalid_json",
  "input_pins_mismatch", "invalid_credentials_input", "stdin_read_failed",
  "network_timeout", "network_tls_validation_failed", "network_dns_failed",
  "network_connection_failed", "network_request_failed", "http_response_rejected",
  "response_not_json", "response_too_large", "health_contract_mismatch",
  "missing_bearer_contract_mismatch", "invalid_jwt_contract_mismatch", "signin_rejected",
  "signin_rate_limited", "signin_provider_unavailable", "signin_response_invalid",
  "signin_identity_mismatch", "create_contract_mismatch", "join_contract_mismatch",
  "snapshot_contract_mismatch", "ticket_contract_mismatch", "websocket_upgrade_rejected",
  "websocket_connect_timeout", "websocket_closed", "websocket_frame_timeout",
  "websocket_error", "ticket_replay_accepted", "ticket_replay_not_rejected",
  "reconnect_not_superseded", "cleanup_close_failed", "cleanup_leave_failed",
  "cleanup_logout_failed", "unexpected_runtime_failure",
] as const;
export const CATEGORIES = [
  "input_validation", "authentication", "network_tls", "worker_response",
  "script_runtime", "test_assertion",
] as const;
export const NETWORK_CODES = [
  "ENOTFOUND", "EAI_AGAIN", "ECONNREFUSED", "ECONNRESET", "ETIMEDOUT", "EPIPE",
  "UND_ERR_CONNECT_TIMEOUT", "UND_ERR_SOCKET", "CERT_HAS_EXPIRED",
  "DEPTH_ZERO_SELF_SIGNED_CERT", "SELF_SIGNED_CERT_IN_CHAIN", "ERR_TLS_CERT_ALTNAME_INVALID",
  "UNABLE_TO_VERIFY_LEAF_SIGNATURE", "UNABLE_TO_GET_ISSUER_CERT_LOCALLY",
] as const;
export const RESPONSE_CODES = [
  "unauthenticated", "invalid_token", "invalid_ticket", "pilot_disabled", "pilot_config_invalid",
  "invalid_auth_config", "auth_unavailable", "pilot_forbidden", "rate_limited",
  "active_match_limit", "connection_limit", "not_found", "not_member", "stale_version",
  "resource_limit", "pilot_unavailable", "ingress_identity_required", "invalid_phase",
] as const;

type Check = typeof CHECK_NAMES[number];
type Phase = typeof PHASES[number];
type Category = typeof CATEGORIES[number];
type Code = typeof FAILURE_CODES[number];
type Credential = { expectedUserId: string; email: string; password: string };
type Input = { projectRef: string; supabaseUrl: string; workerUrl: string; publishableKey: string; credentials: Credential[] };
type Session = { accessToken: string; refreshToken: string; userId: string };
type Context = { phase: Phase; playerIndex?: number };
type Failure = Context & { category: Category; code: Code; httpStatus?: number; networkCode?: string; responseCode?: string };
type Dependencies = {
  fetch: typeof fetch;
  createWebSocket: (url: string, options: any) => any;
  requestTimeoutMs: number;
  websocketTimeoutMs: number;
};

export class SafeFailure extends Error {
  constructor(readonly category: Category, readonly code: Code,
    readonly detail: { httpStatus?: number; networkCode?: string; responseCode?: string } = {}) {
    super(code);
  }
}
function fail(category: Category, code: Code, detail: SafeFailure["detail"] = {}): never {
  throw new SafeFailure(category, code, detail);
}
function safeFailure(error: unknown, context: Context): Failure {
  // Never serialize Error.message/stack, provider bodies, frames, headers or request URLs.
  return error instanceof SafeFailure
    ? { ...context, category: error.category, code: error.code, ...error.detail }
    : { ...context, category: "script_runtime", code: "unexpected_runtime_failure" };
}
export function networkFailure(error: unknown): SafeFailure {
  const value = error as { name?: unknown; code?: unknown; cause?: { code?: unknown } };
  const rawCode = value?.cause?.code ?? value?.code;
  const code = typeof rawCode === "string" && (NETWORK_CODES as readonly string[]).includes(rawCode) ? rawCode : undefined;
  if (value?.name === "TimeoutError" || value?.name === "AbortError" || code?.includes("TIMEOUT") || code === "ETIMEDOUT")
    return new SafeFailure("network_tls", "network_timeout", code ? { networkCode: code } : {});
  if (code && /CERT|TLS|ISSUER|SIGNATURE/.test(code))
    return new SafeFailure("network_tls", "network_tls_validation_failed", { networkCode: code });
  if (code === "ENOTFOUND" || code === "EAI_AGAIN")
    return new SafeFailure("network_tls", "network_dns_failed", { networkCode: code });
  return new SafeFailure("network_tls", code ? "network_connection_failed" : "network_request_failed", code ? { networkCode: code } : {});
}
function newEvidence() {
  return {
    schemaVersion: 2, utc: new Date().toISOString(),
    scope: "Private four-account staging Worker acceptance; credentials and tokens are never recorded",
    endpoint: ACCEPTANCE_TARGET.workerUrl, projectRef: ACCEPTANCE_TARGET.projectRef,
    status: "FAIL" as "PASS" | "FAIL", phase: "input_validation" as Phase,
    checks: Object.fromEntries(CHECK_NAMES.map(name => [name, "NOT TESTED"])) as Record<Check, string>,
    loginProgress: { attempted: 0, succeeded: 0 },
    failure: undefined as Failure | undefined, cleanupFailures: [] as Failure[],
    cleanupState: "NOT TESTED" as "NOT TESTED" | "PASS" | "UNRESOLVED",
  };
}
export function parseInput(bytes: Uint8Array): Input {
  if (bytes.length > 32768) fail("input_validation", "input_too_large");
  let text: string;
  try { text = new TextDecoder("utf-8", { fatal: true }).decode(bytes); }
  catch { fail("input_validation", "invalid_utf8"); }
  let value: any;
  try { value = JSON.parse(text); }
  catch { fail("input_validation", "invalid_json"); }
  if (!value || value.projectRef !== ACCEPTANCE_TARGET.projectRef ||
      value.supabaseUrl !== ACCEPTANCE_TARGET.supabaseUrl || value.workerUrl !== ACCEPTANCE_TARGET.workerUrl ||
      value.publishableKey !== ACCEPTANCE_TARGET.publishableKey) fail("input_validation", "input_pins_mismatch");
  if (!Array.isArray(value.credentials) || value.credentials.length !== 4 ||
      value.credentials.some((credential: any, index: number) => !credential ||
        credential.expectedUserId !== ACCEPTANCE_TARGET.users[index] ||
        typeof credential.email !== "string" || !credential.email || credential.email.length > 320 ||
        typeof credential.password !== "string" || !credential.password || credential.password.length > 1024))
    fail("input_validation", "invalid_credentials_input");
  return value;
}

export async function runAcceptance(bytes: Uint8Array, overrides: Partial<Dependencies> = {}) {
  const evidence = newEvidence();
  const deps: Dependencies = {
    fetch: globalThis.fetch,
    createWebSocket: (url, options) => new (WebSocket as any)(url, options),
    requestTimeoutMs: 20000, websocketTimeoutMs: 8000, ...overrides,
  };
  let input: Input | undefined;
  let context: Context = { phase: "input_validation" };
  let activeCheck: Check | undefined;
  let matchId = "";
  let uncertainSession = false, uncertainRoom = false;
  const sessions: Session[] = [], joined: Session[] = [], sockets: ReturnType<typeof frameClient>[] = [];
  function phase(value: Phase, check?: Check, playerIndex?: number) {
    context = { phase: value, ...(playerIndex === undefined ? {} : { playerIndex }) };
    evidence.phase = value; activeCheck = check;
  }
  function assert(condition: unknown, code: Code, detail: SafeFailure["detail"] = {}): asserts condition {
    if (!condition) fail("test_assertion", code, detail);
  }
  async function request(url: string, init: RequestInit): Promise<Response> {
    try { return await deps.fetch(url, { ...init, redirect: "error", signal: AbortSignal.timeout(deps.requestTimeoutMs) }); }
    catch (error) { throw networkFailure(error); }
  }
  async function body(response: Response, category: "authentication" | "worker_response") {
    const chunks: Uint8Array[] = [];
    const reader = response.body?.getReader();
    let bytes: Buffer | undefined;
    try {
      if (!reader) fail(category, "response_not_json", { httpStatus: response.status });
      let length = 0;
      for (;;) {
        let part;
        try { part = await reader.read(); } catch (error) { throw networkFailure(error); }
        if (part.done) break;
        chunks.push(part.value); length += part.value.length;
        if (length > 65536) fail(category, "response_too_large", { httpStatus: response.status });
      }
      bytes = Buffer.concat(chunks);
      try { return JSON.parse(new TextDecoder("utf-8", { fatal: true }).decode(bytes)); }
      catch { fail(category, "response_not_json", { httpStatus: response.status }); }
    } finally {
      bytes?.fill(0); for (const chunk of chunks) chunk.fill(0);
      try { await reader?.cancel(); } catch { /* No response details enter evidence. */ }
    }
  }
  function responseDetail(status: number, value: any) {
    const code = value?.error;
    return { httpStatus: status, ...(typeof code === "string" && (RESPONSE_CODES as readonly string[]).includes(code) ? { responseCode: code } : {}) };
  }
  async function worker(path: string, method: string, expectedStatus: number, session?: Session, payload?: unknown, extraHeaders: Record<string, string> = {}) {
    const response = await request(ACCEPTANCE_TARGET.workerUrl + path, {
      method, headers: {
        ...(payload === undefined ? {} : { "content-type": "application/json" }),
        ...(session ? { authorization: `Bearer ${session.accessToken}` } : {}), ...extraHeaders,
      }, ...(payload === undefined ? {} : { body: JSON.stringify(payload) }),
    });
    let value: any;
    try { value = await body(response, "worker_response"); }
    catch (error) {
      if (response.status !== expectedStatus && error instanceof SafeFailure && error.code === "response_not_json")
        fail("worker_response", "http_response_rejected", { httpStatus: response.status });
      throw error;
    }
    if (response.status !== expectedStatus) fail("worker_response", "http_response_rejected", responseDetail(response.status, value));
    return value;
  }
  async function signin(credential: Credential) {
    let response: Response;
    try {
      uncertainSession = true;
      response = await request(ACCEPTANCE_TARGET.supabaseUrl + "/auth/v1/token?grant_type=password", {
        method: "POST", headers: { apikey: ACCEPTANCE_TARGET.publishableKey, "content-type": "application/json" },
        body: JSON.stringify({ email: credential.email, password: credential.password }),
      });
    } finally { credential.email = ""; credential.password = ""; }
    if (!response.ok) {
      uncertainSession = false;
      await response.body?.cancel().catch(() => {});
      fail("authentication", response.status === 429 ? "signin_rate_limited" : response.status >= 500 ? "signin_provider_unavailable" : "signin_rejected", { httpStatus: response.status });
    }
    const value = await body(response, "authentication");
    // Track any acquired session before validation so a mistyped account also gets logged out locally.
    const session: Session = {
      userId: typeof value?.user?.id === "string" ? value.user.id : "",
      accessToken: typeof value?.access_token === "string" ? value.access_token : "",
      refreshToken: typeof value?.refresh_token === "string" ? value.refresh_token : "",
    };
    if (session.accessToken) { sessions.push(session); uncertainSession = false; }
    if (!session.accessToken || !session.refreshToken) fail("authentication", "signin_response_invalid", { httpStatus: response.status });
    if (session.userId !== credential.expectedUserId) fail("authentication", "signin_identity_mismatch", { httpStatus: response.status });
    return session;
  }
  function frameClient(ws: any) {
    const queued: unknown[] = [];
    const waiters: Array<{ match: (value: any) => boolean; resolve: (value: any) => void; reject: (error: unknown) => void; timer: ReturnType<typeof setTimeout> }> = [];
    let closed = false;
    function rejectWaiters(error: SafeFailure) { closed = true; for (const waiter of waiters.splice(0)) { clearTimeout(waiter.timer); waiter.reject(error); } }
    ws.on("close", () => rejectWaiters(new SafeFailure("network_tls", "websocket_closed")));
    ws.on("error", () => rejectWaiters(new SafeFailure("network_tls", "websocket_error")));
    ws.on("message", (data: unknown) => {
      const text = String(data);
      let value: unknown = text;
      try { value = JSON.parse(text); } catch { /* "pong" is a plain protocol frame. */ }
      const index = waiters.findIndex(waiter => waiter.match(value));
      if (index < 0) { if (queued.length < 64) queued.push(value); return; }
      const [waiter] = waiters.splice(index, 1); clearTimeout(waiter.timer); waiter.resolve(value);
    });
    return {
      ws,
      waitFor(match: (value: any) => boolean): Promise<any> {
        const index = queued.findIndex(match);
        if (index >= 0) return Promise.resolve(queued.splice(index, 1)[0]);
        if (closed) return Promise.reject(new SafeFailure("network_tls", "websocket_closed"));
        return new Promise((resolve, reject) => {
          const waiter = { match, resolve, reject, timer: setTimeout(() => {
            const index = waiters.indexOf(waiter); if (index >= 0) waiters.splice(index, 1);
            reject(new SafeFailure("network_tls", "websocket_frame_timeout"));
          }, deps.websocketTimeoutMs) };
          waiters.push(waiter);
        });
      },
    };
  }
  async function connect(session: Session, ticket: string) {
    return new Promise<{ client?: ReturnType<typeof frameClient>; status?: number }>((resolve, reject) => {
      const ws = deps.createWebSocket(ACCEPTANCE_TARGET.workerUrl.replace(/^https:/, "wss:") + `/matches/${matchId}/ws`, {
        headers: { Authorization: `Bearer ${session.accessToken}`, "X-WebSocket-Ticket": ticket }, handshakeTimeout: deps.websocketTimeoutMs,
      });
      // Install frame listeners before open so an immediate initial snapshot cannot be lost.
      const client = frameClient(ws);
      let settled = false;
      const timer = setTimeout(() => {
        if (settled) return; settled = true; ws.terminate(); reject(new SafeFailure("network_tls", "websocket_connect_timeout"));
      }, deps.websocketTimeoutMs);
      ws.once("open", () => { if (settled) return; settled = true; clearTimeout(timer); sockets.push(client); resolve({ client }); });
      ws.once("unexpected-response", (_request: unknown, response: any) => {
        if (settled) return; settled = true; clearTimeout(timer);
        const status = Number(response.statusCode); response.resume(); ws.terminate();
        resolve({ status: Number.isInteger(status) && status >= 100 && status <= 599 ? status : 0 });
      });
      ws.once("error", (error: unknown) => {
        if (settled) return; settled = true; clearTimeout(timer); ws.terminate(); reject(networkFailure(error));
      });
      ws.once("close", () => {
        if (settled) return; settled = true; clearTimeout(timer); reject(new SafeFailure("network_tls", "websocket_closed"));
      });
    });
  }
  async function close(client: ReturnType<typeof frameClient>) {
    if (client.ws.readyState === 3) return;
    await new Promise<void>((resolve, reject) => {
      const timer = setTimeout(() => { client.ws.terminate(); reject(new SafeFailure("network_tls", "cleanup_close_failed")); }, deps.websocketTimeoutMs);
      client.ws.once("close", () => { clearTimeout(timer); resolve(); });
      if (client.ws.readyState === 1) client.ws.close(1000, "staging_test_cleanup"); else client.ws.terminate();
    });
  }
  function snapshot(value: any, session: Session) {
    const payload = value?.payload;
    const seat = (ACCEPTANCE_TARGET.users as readonly string[]).indexOf(session.userId);
    const players = payload?.public?.players;
    const seats = Array.isArray(players) ? players.map((player: any) => player?.seat) : [];
    const lobbyUnseated = seats.length === 4 && seats.every((value: unknown) => value === null);
    const fullySeated = seats.length === 4 && seats.every((value: unknown, index: number) => value === index);
    assert(value?.type === "snapshot" && value.matchId === matchId && Number.isSafeInteger(value.stateVersion) &&
      payload?.public?.id === matchId && seat >= 0 &&
      Array.isArray(players) && players.length === 4 &&
      players.every((player: any) => player && typeof player.ready === "boolean" &&
        Object.keys(player).every((key: string) => key === "seat" || key === "ready" || key === "displayName") &&
        !Object.hasOwn(player, "userId") && !Object.hasOwn(player, "hand")) &&
      !Object.hasOwn(payload.public, "hands") && !Object.hasOwn(payload.public, "hand") && !Object.hasOwn(payload, "hands") &&
      Array.isArray(payload.public.handCounts) && payload.public.handCounts.length === 4 &&
      Array.isArray(payload.hand) &&
      ((lobbyUnseated && payload.seat === null && payload.hand.length === 0 && payload.public.handCounts.every((count: unknown) => count === 0)) ||
       (fullySeated && payload.seat === seat && payload.public.handCounts[seat] === payload.hand.length)), "snapshot_contract_mismatch");
  }
  const envelope = (version: number, type: string) => ({ v: 1, type: "action", moveId: randomUUID().replaceAll("-", ""), expectedVersion: version, action: { type } });
  async function ticket(session: Session) {
    const value = await worker(`/matches/${matchId}/ticket`, "POST", 200, session, {});
    assert(value?.type === "ticket" && /^[0-9a-f]{64}$/.test(value.ticket ?? "") && Number.isSafeInteger(value.expiresAt) && value.expiresAt > Date.now(), "ticket_contract_mismatch");
    return value.ticket as string;
  }
  async function connected(session: Session, value: string) {
    const attempt = await connect(session, value);
    if (!attempt.client) fail("worker_response", "websocket_upgrade_rejected", { httpStatus: attempt.status });
    snapshot(await attempt.client.waitFor(frame => frame?.type === "snapshot"), session);
    return attempt.client;
  }

  try {
    input = parseInput(bytes);
    phase("https_health", "https_tls_health");
    const health = await worker("/health", "GET", 200);
    assert(health?.ok === true && health.protocol === 1, "health_contract_mismatch"); evidence.checks.https_tls_health = "PASS";
    phase("missing_bearer", "missing_bearer_rejected");
    const missing = await worker("/matches", "POST", 401, undefined, {});
    assert(missing?.error === "unauthenticated", "missing_bearer_contract_mismatch"); evidence.checks.missing_bearer_rejected = "PASS";
    phase("invalid_jwt", "invalid_jwt_rejected");
    const header = Buffer.from(JSON.stringify({ alg: "ES256", kid: "master92-negative-test" })).toString("base64url");
    const invalid = await worker("/matches", "POST", 401, undefined, {}, { authorization: `Bearer ${header}.e30.AA` });
    assert(invalid?.error === "invalid_token", "invalid_jwt_contract_mismatch"); evidence.checks.invalid_jwt_rejected = "PASS";
    for (const [index, credential] of input.credentials.entries()) {
      phase("staging_login", "four_live_staging_logins", index + 1); evidence.loginProgress.attempted++;
      await signin(credential); evidence.loginProgress.succeeded++;
    }
    evidence.checks.four_live_staging_logins = "PASS";
    phase("room_create", "authorized_jwt_room_creation");
    uncertainRoom = true;
    const created = await worker("/matches", "POST", 200, sessions[0], {});
    // Even a malformed success may identify a room that now requires cleanup.
    if (/^[0-9a-f]{32}$/.test(created?.matchId ?? "")) {
      matchId = created.matchId; joined.push(sessions[0]); uncertainRoom = false;
    }
    assert(created?.type === "created" && /^[0-9a-f]{32}$/.test(created.matchId ?? ""), "create_contract_mismatch");
    evidence.checks.authorized_jwt_room_creation = "PASS";
    for (const [index, session] of sessions.slice(1).entries()) {
      phase("room_join", "four_account_room_and_private_snapshots", index + 2);
      // A lost/malformed reply does not prove that membership was never created.
      joined.push(session);
      const value = await worker(`/matches/${matchId}/join`, "POST", 200, session, envelope(0, "join_match"));
      assert(value?.type === "ack", "join_contract_mismatch");
    }
    for (const [index, session] of sessions.entries()) {
      phase("room_snapshot", "four_account_room_and_private_snapshots", index + 1);
      snapshot(await worker(`/matches/${matchId}/snapshot`, "GET", 200, session), session);
    }
    evidence.checks.four_account_room_and_private_snapshots = "PASS";
    phase("ticket_issue", "ticket_single_use", 1); const first = await ticket(sessions[0]);
    phase("websocket_connect", "ticket_single_use", 1); const owner = await connected(sessions[0], first);
    phase("ticket_replay", "ticket_single_use", 1); const replay = await connect(sessions[0], first);
    assert(!replay.client, "ticket_replay_accepted"); assert(replay.status === 401, "ticket_replay_not_rejected"); evidence.checks.ticket_single_use = "PASS";
    for (const [index, session] of sessions.slice(1).entries()) {
      phase("ticket_issue", "authorized_wss_tickets_four_users", index + 2); const value = await ticket(session);
      phase("websocket_connect", "authorized_wss_tickets_four_users", index + 2); await connected(session, value);
    }
    evidence.checks.authorized_wss_tickets_four_users = "PASS";
    phase("websocket_ping", "websocket_ping_pong", 1); const pong = owner.waitFor(frame => frame === "pong"); owner.ws.send("ping"); await pong; evidence.checks.websocket_ping_pong = "PASS";
    phase("reconnect_ticket", "ticket_reconnect_supersedes_old_socket", 1); const next = await ticket(sessions[0]);
    phase("websocket_reconnect", "ticket_reconnect_supersedes_old_socket", 1);
    let closeTimer: ReturnType<typeof setTimeout>;
    const closed = new Promise<number>(resolve => {
      closeTimer = setTimeout(() => resolve(0), deps.websocketTimeoutMs);
      owner.ws.once("close", (code: number) => { clearTimeout(closeTimer); resolve(code); });
    });
    try { await connected(sessions[0], next); assert(await closed === 4002, "reconnect_not_superseded"); }
    finally { clearTimeout(closeTimer!); }
    evidence.checks.ticket_reconnect_supersedes_old_socket = "PASS";
  } catch (error) {
    evidence.failure = safeFailure(error, context);
    if (activeCheck) evidence.checks[activeCheck] = "FAIL";
  } finally {
    bytes.fill(0);
    for (const credential of input?.credentials ?? []) { credential.email = ""; credential.password = ""; }
    const primaryPhase = evidence.phase;
    async function cleanup(check: Check, cleanupPhase: Phase, resources: unknown[], action: (resource: any) => Promise<void>) {
      if (resources.length === 0) return;
      let passed = true;
      for (const resource of resources) {
        phase(cleanupPhase);
        try { await action(resource); }
        catch (error) { passed = false; evidence.cleanupFailures.push(safeFailure(error, context)); }
      }
      evidence.checks[check] = passed ? "PASS" : "FAIL";
    }
    await cleanup("websocket_close_cleanup", "websocket_cleanup", sockets, close);
    await cleanup("room_leave_cleanup", "room_cleanup", [...joined].reverse(), async (session: Session) => {
      const value = await worker(`/matches/${matchId}/snapshot`, "GET", 200, session);
      assert(Number.isSafeInteger(value?.stateVersion), "cleanup_leave_failed");
      const left = await worker(`/matches/${matchId}/action`, "POST", 200, session, envelope(value.stateVersion, "leave_match"));
      assert(left?.type === "ack", "cleanup_leave_failed");
    });
    await cleanup("temporary_auth_sessions_logged_out", "session_logout", sessions, async (session: Session) => {
      try {
        const response = await request(ACCEPTANCE_TARGET.supabaseUrl + "/auth/v1/logout?scope=local", {
          method: "POST", headers: { apikey: ACCEPTANCE_TARGET.publishableKey, authorization: `Bearer ${session.accessToken}` },
        });
        await response.body?.cancel().catch(() => {});
        if (!response.ok) fail("authentication", "cleanup_logout_failed", { httpStatus: response.status });
      } finally { session.accessToken = ""; session.refreshToken = ""; }
    });
    evidence.phase = primaryPhase;
    if (!evidence.failure && evidence.cleanupFailures.length > 0) {
      evidence.failure = evidence.cleanupFailures[0]; evidence.phase = evidence.failure.phase;
    }
    const cleanupChecks = ["websocket_close_cleanup", "room_leave_cleanup", "temporary_auth_sessions_logged_out"] as const;
    if (uncertainSession || uncertainRoom || cleanupChecks.some(name => evidence.checks[name] === "FAIL")) evidence.cleanupState = "UNRESOLVED";
    else if (cleanupChecks.some(name => evidence.checks[name] === "PASS")) evidence.cleanupState = "PASS";
  }
  if (!evidence.failure && CHECK_NAMES.every(name => evidence.checks[name] === "PASS")) { evidence.status = "PASS"; evidence.phase = "complete"; }
  return { ...evidence, ...(evidence.failure ? { reason: evidence.failure.code } : {}) };
}

async function cli() {
  const chunks: Buffer[] = [];
  let bytes: Buffer | undefined;
  let evidence;
  try {
    if (process.stdin.isTTY) fail("input_validation", "private_stdin_required");
    let length = 0;
    for await (const part of process.stdin) {
      const chunk = Buffer.from(part); chunks.push(chunk); length += chunk.length;
      if (length > 32768) fail("input_validation", "input_too_large");
    }
    const inputBytes = Buffer.concat(chunks); bytes = inputBytes; evidence = await runAcceptance(inputBytes);
  } catch (error) {
    evidence = newEvidence(); evidence.phase = "input_read";
    evidence.failure = safeFailure(error, { phase: "input_read" });
  } finally { bytes?.fill(0); for (const chunk of chunks) chunk.fill(0); }
  process.stdout.write(JSON.stringify(evidence) + "\n");
  process.exitCode = evidence.status === "PASS" ? 0 : 1;
}
if (process.argv[1] && resolve(process.argv[1]) === resolve(fileURLToPath(import.meta.url))) {
  void cli().catch(() => {
    const evidence = newEvidence(); evidence.failure = { phase: "input_read", category: "script_runtime", code: "unexpected_runtime_failure" };
    process.stdout.write(JSON.stringify(evidence) + "\n"); process.exitCode = 1;
  });
}
