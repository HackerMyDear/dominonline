// Operator-only real-account test. This file is never part of the Worker bundle.
import { randomUUID } from "node:crypto";
import WebSocket from "ws";
import { ACCEPTANCE_TARGET as TARGET, parseInput, networkFailure, SafeFailure,
  FAILURE_CODES, RESPONSE_CODES } from "./master92-staging-remote-acceptance";

export const PRIVACY_PHASES = ["input_validation", "staging_login", "room_create", "room_join",
  "lobby_setup", "websocket_connect", "initial_hands", "round_play", "round_http_privacy",
  "round_ws_privacy", "match_completion", "cleanup", "complete"] as const;
export const PRIVACY_CODES = [...FAILURE_CODES, "public_projection_leak", "round_summary_invalid",
  "private_snapshot_invalid", "frame_contract_invalid", "frame_queue_limit", "action_rejected",
  "action_contract_invalid", "round_snapshot_version_mismatch", "round_broadcast_mismatch",
  "initial_deal_invalid", "run_budget_exhausted", "match_not_completed", "no_round_observed", "prior_room_cleanup_unresolved"] as const;
export const PRIVACY_CHECKS = ["four_real_staging_logins", "four_player_lobby", "own_hand_isolation",
  "round_end_http_privacy", "round_end_four_ws_privacy", "terminal_match_cleanup",
  "websocket_cleanup", "temporary_sessions_logout"] as const;
type Session = { userId: string; accessToken: string; refreshToken: string };
type Deps = { fetch: typeof fetch; createWebSocket: (url: string, options: any) => any;
  delay: (ms: number) => Promise<void>; now: () => number; paceMs: number; timeoutMs: number;
  maxActions: number; maxDurationMs: number; priorMatchId?: string };
class Failure extends Error {
  constructor(readonly category: string, readonly code: typeof PRIVACY_CODES[number],
    readonly detail: { httpStatus?: number; networkCode?: string; responseCode?: string } = {}) { super(code); }
}
const ensure: (condition: unknown, code: typeof PRIVACY_CODES[number]) => asserts condition = (condition, code) => {
  if (!condition) throw new Failure("test_assertion", code);
};
export function privacyEvidence() {
  return { status: "NOT TESTED", phase: "input_validation", checks: Object.fromEntries(PRIVACY_CHECKS.map(k => [k, "NOT TESTED"])),
    roundsVerified: 0, httpSnapshotsVerified: 0, websocketBroadcastsVerified: 0, actionsAccepted: 0,
    loginCount: 0, matchId: "", priorRoomCleanup: "NOT TESTED", cleanupState: "NOT TESTED", failure: undefined as any, cleanupFailures: [] as any[] };
}
function sanitized(error: unknown, phase: string) {
  if (error instanceof Failure || error instanceof SafeFailure) return { phase, category: error.category, code: error.code, ...error.detail };
  return { phase, category: "script_runtime", code: "unexpected_runtime_failure" };
}
const publicKeys = new Set(["id", "version", "status", "ownerSeat", "players", "board", "placement", "ends",
  "handCounts", "turn", "deadline", "requiredDouble", "opening", "setScores", "matchWins", "target", "round",
  "lastRound", "continued", "winner", "completedAt", "vote", "voteDeadline"]);
export function assertFrameEnvelope(frame: any) {
  const keys: Record<string, string[]> = {
    snapshot: ["v", "type", "matchId", "stateVersion", "serverTime", "payload"],
    private_snapshot: ["v", "type", "matchId", "stateVersion", "serverTime", "payload"],
    event: ["v", "type", "matchId", "stateVersion", "moveId", "serverTime", "patch"],
    ack: ["v", "type", "matchId", "stateVersion", "moveId", "serverTime", "duplicate"],
    error: ["v", "type", "error", "serverTime"],
  };
  ensure(frame && frame.v === 1 && keys[frame.type] && Object.keys(frame).every(k => keys[frame.type].includes(k)), "public_projection_leak");
  // Real Durable Object ACKs include the public idempotency flag. Accept only a
  // Boolean; an object/string here must never become a private-data escape hatch.
  if (frame.duplicate !== undefined) ensure(typeof frame.duplicate === "boolean", "frame_contract_invalid");
  if (frame.serverTime !== undefined) ensure(Number.isSafeInteger(frame.serverTime), "frame_contract_invalid");
  if (frame.moveId !== undefined) ensure(frame.moveId === null || /^[0-9a-f]{32}$/.test(frame.moveId), "frame_contract_invalid");
}

// Check every received public projection, including intermediate events and deal snapshots.
export function assertPublicProjection(value: any, forbiddenValues: string[] = []) {
  ensure(value && typeof value === "object" && !Array.isArray(value) && Object.keys(value).every(k => publicKeys.has(k)), "public_projection_leak");
  const walk = (v: any, path: string) => {
    if (typeof v === "string") ensure(!forbiddenValues.some(s => s && v.includes(s)) &&
      !/\b[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}\b|eyJ[\w-]+\.[\w-]+\.[\w-]+|[\w.+-]+@[\w.-]+\.[a-z]{2,}/i.test(v), "public_projection_leak");
    if (v && typeof v === "object") for (const [key, child] of Object.entries(v)) {
      const initialHandCounter = path === "lastRound.initial13" && key === "hands" && Number.isSafeInteger(child) && Number(child) >= 0;
      ensure(initialHandCounter || !/^(hand|hands|user_?id|uuid|owner|session.*|.*token|password|secret|.*key|authorization|cookie|email)$/i.test(key), "public_projection_leak");
      walk(child, path ? `${path}.${key}` : key);
    }
  };
  walk(value, "");
  if (value.players !== undefined) ensure(Array.isArray(value.players) && value.players.length === 4 && value.players.every((p: any) =>
    p && Object.keys(p).every(k => ["seat", "ready", "displayName"].includes(k)) && typeof p.ready === "boolean" &&
    (p.seat === null || Number.isInteger(p.seat) && p.seat >= 0 && p.seat < 4)), "public_projection_leak");
  const numbers = (v: any, length: number, max = Number.MAX_SAFE_INTEGER) => Array.isArray(v) && v.length === length && v.every(n => Number.isSafeInteger(n) && n >= 0 && n <= max);
  for (const key of ["handCounts", "ends", "setScores", "matchWins"]) if (value[key] != null)
    ensure(numbers(value[key], key === "handCounts" ? 4 : 2, key === "handCounts" ? 7 : key === "ends" ? 6 : Number.MAX_SAFE_INTEGER), "public_projection_leak");
  const boardTile = (t: any) => t && Object.keys(t).sort().join(",") === "id,left,right,sequence,side" &&
    [t.id, t.left, t.right, t.sequence].every(n => Number.isSafeInteger(n) && n >= 0) && t.id < 49 && t.left <= 6 && t.right <= 6 && ["left", "right"].includes(t.side);
  if (value.board !== undefined) ensure(Array.isArray(value.board) && value.board.length <= 28 && value.board.every(boardTile), "public_projection_leak");
  if (value.placement != null) ensure(boardTile(value.placement), "public_projection_leak");
  if (value.lastRound != null) {
    const r = value.lastRound;
    ensure(Object.keys(r).every(k => ["kind", "winner", "award", "base", "carry", "actor", "setScores", "round", "carryIn", "initial13", "players"].includes(k)) &&
      ["normal", "locked", "tie"].includes(r.kind) && Number.isInteger(r.round) && r.round > 0 &&
      Array.isArray(r.players) && r.players.length === 4 && r.players.every((p: any, i: number) =>
        p && Object.keys(p).sort().join(",") === "pips,points,seat" && p.seat === i &&
        Number.isSafeInteger(p.points) && p.points >= 0 && Number.isSafeInteger(p.pips) && p.pips >= 0), "round_summary_invalid");
    for (const key of ["award", "base", "carry", "carryIn"]) if (r[key] !== undefined) ensure(Number.isSafeInteger(r[key]) && r[key] >= 0, "round_summary_invalid");
    if (r.actor !== undefined) ensure(Number.isInteger(r.actor) && r.actor >= 0 && r.actor < 4, "round_summary_invalid");
    if (r.winner !== undefined) ensure(r.winner === null || r.winner === 0 || r.winner === 1, "round_summary_invalid");
    if (r.setScores !== undefined) ensure(numbers(r.setScores, 2), "round_summary_invalid");
    if (r.initial13 != null) for (const [k, v] of Object.entries(r.initial13)) {
      ensure(["active", "committed", "phantomTeam", "points", "hands", "officialAward", "wasInitial", "reason"].includes(k), "round_summary_invalid");
      ensure(k === "reason" ? ["new_match", "non_scoring", "normal", "first_official", "interrupted", "phantom_added", "phantom_expired"].includes(String(v)) :
        ["active", "committed", "wasInitial"].includes(k) ? typeof v === "boolean" : k === "phantomTeam" ? v === null || v === 0 || v === 1 : Number.isSafeInteger(v) && Number(v) >= 0, "round_summary_invalid");
    }
  }
}
function assertSnapshot(frame: any, index: number, matchId: string, secrets: string[]) {
  assertFrameEnvelope(frame);
  const p = frame?.payload;
  ensure(["snapshot", "private_snapshot"].includes(frame?.type) && frame.v === 1 && frame.matchId === matchId &&
    Number.isSafeInteger(frame.stateVersion) && p && Object.keys(p).sort().join(",") === "hand,public,seat" &&
    p.seat === index && p.public?.id === matchId && p.public.version === frame.stateVersion &&
    Array.isArray(p.hand) && p.hand.length <= 7 && new Set(p.hand).size === p.hand.length &&
    p.hand.every((id: any) => Number.isInteger(id) && id >= 0 && id < 49 && Math.floor(id / 7) <= id % 7) &&
    Array.isArray(p.public.handCounts) && p.public.handCounts.length === 4 && p.public.handCounts[index] === p.hand.length,
    "private_snapshot_invalid");
  assertPublicProjection(p.public, secrets);
  return frame;
}

export async function runRoundPrivacy(bytes: Uint8Array, overrides: Partial<Deps> = {}) {
  const deps: Deps = { fetch: globalThis.fetch, createWebSocket: (u, o) => new (WebSocket as any)(u, o),
    delay: ms => new Promise(r => setTimeout(r, ms)), now: Date.now, paceMs: 750, timeoutMs: 20000,
    maxActions: 1600, maxDurationMs: 20 * 60000, ...overrides };
  const result = privacyEvidence(); result.status = "FAIL";
  let input: ReturnType<typeof parseInput> | undefined, matchId = "", started = false, terminal = false;
  let uncertainSession = false, uncertainRoom = false, fatal: unknown;
  const sessions: Session[] = [], joined: Session[] = [], peers: any[] = [];
  const startedAt = deps.now(); let attempts = 0;
  const secrets = () => [...TARGET.users, ...sessions.flatMap(s => [s.accessToken, s.refreshToken])];
  const phase = (p: typeof PRIVACY_PHASES[number]) => { result.phase = p; };
  function budget() { ensure(++attempts <= deps.maxActions && deps.now() - startedAt < deps.maxDurationMs, "run_budget_exhausted"); if (fatal) throw fatal; }
  async function request(url: string, init: RequestInit) {
    try { return await deps.fetch(url, { ...init, redirect: "error", signal: AbortSignal.timeout(deps.timeoutMs) }); }
    catch (e) { throw networkFailure(e); }
  }
  async function json(r: Response) {
    const chunks: Uint8Array[] = []; let count = 0; const reader = r.body?.getReader(); let merged: Buffer | undefined;
    try {
      ensure(reader, "response_not_json");
      for (;;) { let part; try { part = await reader.read(); } catch (e) { throw networkFailure(e); }
        if (part.done) break; chunks.push(part.value); count += part.value.length; ensure(count <= 65536, "response_too_large"); }
      merged = Buffer.concat(chunks); try { return JSON.parse(new TextDecoder("utf-8", { fatal: true }).decode(merged)); }
      catch { throw new Failure("worker_response", "response_not_json"); }
    } finally { merged?.fill(0); chunks.forEach(c => c.fill(0)); await reader?.cancel().catch(() => {}); }
  }
  async function worker(path: string, session: Session, payload?: any) {
    const r = await request(TARGET.workerUrl + path, { method: payload === undefined ? "GET" : "POST",
      headers: { authorization: `Bearer ${session.accessToken}`, "content-type": "application/json" },
      ...(payload === undefined ? {} : { body: JSON.stringify(payload) }) });
    const value = await json(r);
    if (!r.ok) throw new Failure("worker_response", "http_response_rejected", { httpStatus: r.status,
      ...((RESPONSE_CODES as readonly string[]).includes(value?.error) ? { responseCode: value.error } : {}) });
    return value;
  }
  const envelope = (version: number, action: any) => ({ v: 1, type: "action", moveId: randomUUID().replaceAll("-", ""), expectedVersion: version, action });
  async function connect(index: number) {
    const t = await worker(`/matches/${matchId}/ticket`, sessions[index], {});
    ensure(t.type === "ticket" && /^[0-9a-f]{64}$/.test(t.ticket) && t.expiresAt > deps.now(), "ticket_contract_mismatch");
    const ws = deps.createWebSocket(TARGET.workerUrl.replace("https:", "wss:") + `/matches/${matchId}/ws`, {
      headers: { Authorization: `Bearer ${sessions[index].accessToken}`, "X-WebSocket-Ticket": t.ticket },
      handshakeTimeout: deps.timeoutMs, maxPayload: 65536, followRedirects: false });
    t.ticket = "";
    const queue: any[] = [], waiters: any[] = [];
    let closed = false;
    const rejectAll = (e: any) => { for (const w of waiters.splice(0)) { clearTimeout(w.timer); w.reject(e); } };
    const peer = { ws, index, public: null as any,
      wait(match: (f: any) => boolean): Promise<any> {
        if (fatal) return Promise.reject(fatal);
        const i = queue.findIndex(match); if (i >= 0) return Promise.resolve(queue.splice(i, 1)[0]);
        if (closed) return Promise.reject(new Failure("network_tls", "websocket_closed"));
        return new Promise((resolve, reject) => { const w: any = { match, resolve, reject };
          w.timer = setTimeout(() => { const i = waiters.indexOf(w); if (i >= 0) waiters.splice(i, 1); reject(new Failure("network_tls", "websocket_frame_timeout")); }, deps.timeoutMs); waiters.push(w); });
      },
      async snapshot() { const pending = peer.wait(f => f.type === "snapshot"); ws.send(JSON.stringify({ v: 1, type: "get_snapshot" })); return pending; },
      async close() {
        queue.length = 0;
        if (ws.readyState === 3) return;
        await new Promise<void>((resolve, reject) => { const timer = setTimeout(() => { ws.terminate(); reject(new Failure("network_tls", "cleanup_close_failed")); }, deps.timeoutMs);
          ws.once("close", () => { clearTimeout(timer); resolve(); }); if (ws.readyState === 1) ws.close(1000, "privacy_test_cleanup"); else ws.terminate(); });
      } };
    peers.push(peer);
    ws.on("close", () => { closed = true; rejectAll(new Failure("network_tls", "websocket_closed")); });
    ws.on("error", () => rejectAll(new Failure("network_tls", "websocket_error")));
    ws.on("message", (data: any) => {
      try {
        ensure(Buffer.byteLength(data) <= 65536, "response_too_large");
        const f = JSON.parse(String(data));
        ensure(f && f.v === 1 && ["snapshot", "private_snapshot", "event", "ack", "error"].includes(f.type), "frame_contract_invalid");
        assertFrameEnvelope(f);
        if (["snapshot", "private_snapshot"].includes(f.type)) { assertSnapshot(f, index, matchId, secrets()); peer.public = f.payload.public; }
        if (f.type === "event") {
          ensure(f.matchId === matchId && Number.isSafeInteger(f.stateVersion), "frame_contract_invalid");
          assertPublicProjection(f.patch, secrets()); peer.public = { ...peer.public, ...f.patch };
        }
        if (f.type === "private_snapshot") return; // Validated; never retain unsolicited private hands.
        const i = waiters.findIndex(w => w.match(f));
        if (i >= 0) { const [w] = waiters.splice(i, 1); clearTimeout(w.timer); w.resolve(f); }
        else { ensure(queue.length < 64, "frame_queue_limit"); queue.push(f); }
      } catch (e) { fatal = e instanceof Failure ? e : new Failure("test_assertion", "frame_contract_invalid"); rejectAll(fatal); }
    });
    await new Promise<void>((resolve, reject) => {
      const timer = setTimeout(() => { ws.terminate(); reject(new Failure("network_tls", "websocket_connect_timeout")); }, deps.timeoutMs);
      const done = (e?: any) => { clearTimeout(timer); e ? reject(e) : resolve(); };
      ws.once("open", () => done()); ws.once("error", (e: any) => done(networkFailure(e)));
      ws.once("close", () => done(new Failure("network_tls", "websocket_closed")));
      ws.once("unexpected-response", (_: any, r: any) => { r.resume(); ws.terminate(); done(new Failure("worker_response", "websocket_upgrade_rejected", { httpStatus: r.statusCode })); });
    });
    await peer.wait(f => f.type === "snapshot"); return peer;
  }
  async function act(index: number, state: any, action: any) {
    budget(); await deps.delay(deps.paceMs);
    const e = envelope(state.version, action), peer = peers[index];
    const pending = peer.wait((f: any) => f.type === "error" || f.type === "ack" && f.moveId === e.moveId);
    peer.ws.send(JSON.stringify(e)); const ack = await pending;
    if (ack.type === "error") {
      if (["tie_lock_forbidden", "stale_version", "not_your_turn", "turn_expired"].includes(ack.error)) return { retry: ack.error };
      throw new Failure("worker_response", "action_rejected", (RESPONSE_CODES as readonly string[]).includes(ack.error) ? { responseCode: ack.error } : {});
    }
    ensure(ack.matchId === matchId && ack.stateVersion === state.version + 1, "action_contract_invalid");
    result.actionsAccepted++;
    const events = await Promise.all(peers.map(p => p.wait((f: any) => f.type === "event" && f.stateVersion === ack.stateVersion)));
    if (events[0].patch.lastRound && ["round_completed", "completed"].includes(events[0].patch.status)) {
      phase("round_ws_privacy");
      const summary = JSON.stringify(events[0].patch.lastRound);
      ensure(events.every(f => JSON.stringify(f.patch.lastRound) === summary), "round_broadcast_mismatch");
      phase("round_http_privacy");
      const snapshots = await Promise.all(sessions.map((s, i) => worker(`/matches/${matchId}/snapshot`, s).then(f => assertSnapshot(f, i, matchId, secrets()))));
      ensure(snapshots.every(f => f.stateVersion === ack.stateVersion && JSON.stringify(f.payload.public.lastRound) === summary), "round_snapshot_version_mismatch");
      result.roundsVerified++; result.httpSnapshotsVerified += 4; result.websocketBroadcastsVerified += 4;
      result.checks.round_end_http_privacy = result.checks.round_end_four_ws_privacy = "PASS";
    }
    return { retry: "" };
  }
  try {
    input = parseInput(bytes); bytes.fill(0); phase("staging_login");
    for (const c of input.credentials) {
      uncertainSession = true;
      let r: Response;
      try { r = await request(TARGET.supabaseUrl + "/auth/v1/token?grant_type=password", { method: "POST",
        headers: { apikey: TARGET.publishableKey, "content-type": "application/json" }, body: JSON.stringify({ email: c.email, password: c.password }) }); }
      finally { c.email = c.password = ""; }
      if (!r.ok) { uncertainSession = false; await r.body?.cancel(); throw new Failure("authentication", "signin_rejected", { httpStatus: r.status }); }
      const v = await json(r), s = { userId: v.user?.id, accessToken: v.access_token, refreshToken: v.refresh_token };
      if (typeof s.accessToken === "string" && s.accessToken) { sessions.push(s); uncertainSession = false; }
      ensure(typeof s.accessToken === "string" && !!s.accessToken && typeof s.refreshToken === "string" && !!s.refreshToken, "signin_response_invalid");
      ensure(s.userId === c.expectedUserId, "signin_identity_mismatch"); result.loginCount++;
    }
    result.checks.four_real_staging_logins = "PASS";
    if (deps.priorMatchId) {
      phase("room_create");
      ensure(/^[0-9a-f]{32}$/.test(deps.priorMatchId), "prior_room_cleanup_unresolved");
      // Read only: do not purge an unresolved match or hide it by resetting the
      // admission guard. A missing old room plus fresh admission below proves
      // that the old reservation no longer blocks the single-room staging cap.
      const prior = await request(`${TARGET.workerUrl}/matches/${deps.priorMatchId}/snapshot`, {
        headers: { authorization: `Bearer ${sessions[0].accessToken}` }
      });
      const body = await json(prior);
      ensure(prior.status === 404 && body?.error === "not_found", "prior_room_cleanup_unresolved");
      result.priorRoomCleanup = "PASS";
    }
    phase("room_create"); uncertainRoom = true;
    const created = await worker("/matches", sessions[0], {});
    if (/^[0-9a-f]{32}$/.test(created.matchId)) { matchId = created.matchId; result.matchId = matchId; joined.push(sessions[0]); uncertainRoom = false; }
    ensure(created.type === "created" && matchId, "create_contract_mismatch");
    phase("room_join");
    for (const s of sessions.slice(1)) { joined.push(s); ensure((await worker(`/matches/${matchId}/join`, s, envelope(0, { type: "join_match" }))).type === "ack", "join_contract_mismatch"); }
    phase("lobby_setup");
    for (let i = 0; i < 4; i++) for (const action of [{ type: "select_seat", seat: i }, { type: "set_ready", ready: true }]) {
      const f = await worker(`/matches/${matchId}/snapshot`, sessions[i]);
      ensure((await worker(`/matches/${matchId}/action`, sessions[i], envelope(f.stateVersion, action))).type === "ack", "action_contract_invalid");
    }
    phase("websocket_connect"); for (let i = 0; i < 4; i++) await connect(i);
    result.checks.four_player_lobby = "PASS";
    const first = await peers[0].snapshot(); started = true; // A lost start reply can still have started authority timers.
    await act(0, first.payload.public, { type: "start_match", target: 3 });
    phase("initial_hands"); const dealt = await Promise.all(peers.map(p => p.snapshot()));
    const all = dealt.flatMap(f => f.payload.hand);
    ensure(dealt.every(f => f.payload.hand.length === 7) && all.length === 28 && new Set(all).size === 28, "initial_deal_invalid");
    result.checks.own_hand_isolation = "PASS";
    // Hands above are used only to check disjoint delivery. Move choice reads only the acting account's snapshot.
    for (const f of dealt) f.payload.hand.length = 0;
    all.length = 0;
    while (!terminal) {
      budget(); phase("round_play");
      const state = peers[0].public;
      if (state.status === "completed") { terminal = true; break; }
      if (state.status === "round_completed" || state.status === "extension_vote") {
        const type = state.status === "round_completed" ? "start_next_round" : "vote_extension";
        for (let i = 0; i < 4; i++) {
          const f = await peers[i].snapshot();
          if (f.payload.public.status !== state.status) break;
          const done = type === "start_next_round" ? f.payload.public.continued?.[i] : f.payload.public.vote?.[i] !== null;
          if (!done) await act(i, f.payload.public, { type, ...(type === "vote_extension" ? { vote: false } : {}) });
        }
        continue;
      }
      ensure(state.status === "playing" && Number.isInteger(state.turn) && state.turn >= 0 && state.turn < 4, "frame_contract_invalid");
      const i = state.turn, f = await peers[i].snapshot(), s = f.payload.public;
      if (s.status !== "playing" || s.turn !== i) continue;
      const choices: any[] = [];
      for (const id of f.payload.hand) for (const side of ["left", "right"]) {
        const ends = s.ends, pip = ends?.[side === "left" ? 0 : 1];
        if ((!s.opening || s.requiredDouble === null || id === s.requiredDouble * 8) &&
          (!ends || Math.floor(id / 7) === pip || id % 7 === pip)) choices.push({ type: "play_tile", tileId: id, side });
      }
      if (!choices.length) choices.push({ type: "pass_turn" });
      for (const action of choices) { const reply = await act(i, s, action); if (reply.retry !== "tie_lock_forbidden") break; }
      f.payload.hand.length = 0;
    }
    phase("match_completion"); ensure(terminal, "match_not_completed"); ensure(result.roundsVerified > 0, "no_round_observed");
    result.checks.terminal_match_cleanup = "PASS";
  } catch (e) { result.failure = sanitized(e, result.phase); }
  finally {
    bytes.fill(0); for (const c of input?.credentials ?? []) c.email = c.password = "";
    const primary = result.phase; phase("cleanup");
    const clean = async (work: () => Promise<void>) => { try { await work(); return true; } catch (e) { result.cleanupFailures.push(sanitized(e, "cleanup")); return false; } };
    let socketsOk = true, logoutOk = true, lobbyOk = !matchId;
    for (const p of peers) if (!await clean(() => p.close())) socketsOk = false;
    if (!started && matchId) {
      lobbyOk = true;
      for (const s of [...joined].reverse()) if (!await clean(async () => {
        const f = await worker(`/matches/${matchId}/snapshot`, s);
        ensure((await worker(`/matches/${matchId}/action`, s, envelope(f.stateVersion, { type: "leave_match" }))).type === "ack", "cleanup_leave_failed");
      })) lobbyOk = false;
    }
    for (const s of sessions) {
      if (!await clean(async () => {
        const r = await request(TARGET.supabaseUrl + "/auth/v1/logout?scope=local", { method: "POST", headers: { apikey: TARGET.publishableKey, authorization: `Bearer ${s.accessToken}` } });
        await r.body?.cancel(); if (!r.ok) throw new Failure("authentication", "cleanup_logout_failed", { httpStatus: r.status });
      })) logoutOk = false;
      s.accessToken = s.refreshToken = "";
    }
    result.checks.websocket_cleanup = socketsOk && peers.length === 4 ? "PASS" : peers.length ? "FAIL" : "NOT TESTED";
    result.checks.temporary_sessions_logout = logoutOk && sessions.length === 4 ? "PASS" : sessions.length ? logoutOk ? "NOT TESTED" : "FAIL" : "NOT TESTED";
    result.cleanupState = socketsOk && logoutOk && !uncertainRoom && !uncertainSession && (terminal || lobbyOk) ? "PASS" : "UNRESOLVED";
    if (!result.failure && result.cleanupFailures.length) result.failure = result.cleanupFailures[0];
    result.phase = primary;
  }
  if (!result.failure && PRIVACY_CHECKS.every(k => result.checks[k] === "PASS") && result.cleanupState === "PASS") { result.status = "PASS"; result.phase = "complete"; }
  return result;
}
