// Controlled local synthetic load against wrangler.test.jsonc only.
import { performance } from "node:perf_hooks";
import WebSocket from "ws";
import { canPlace } from "../src/match/DominoRules";
const base = process.env.LOCAL_MATCH_URL ?? "http://127.0.0.1:8787";
if (!["127.0.0.1", "localhost", "[::1]"].includes(new URL(base).hostname))
  throw Error("load harness only accepts loopback");
const count = Number(process.argv[2] ?? 1);
const reconnectAll = process.argv[3] === "--reconnect-all";
if (process.argv.length > (reconnectAll ? 4 : 3))
  throw Error("usage: npm run load -- <1|5|25|50> [--reconnect-all]");
if (![1, 5, 25, 50].includes(count))
  throw Error("choose 1, 5, 25 or 50 matches");
const user = (match: number, seat: number) =>
  `00000000-0000-4000-8000-${(match * 4 + seat + 1).toString(16).padStart(12, "0")}`;
type Session = {
  id: string;
  version: number;
  users: string[];
  sockets: WebSocket[];
  received: Map<number, number[]>;
};
const actionLatency: number[] = [],
  moveLatency: number[] = [],
  reconnectLatency: number[] = [],
  connectLatency: number[] = [],
  propagate: number[] = [],
  sessions: Session[] = [];
let errors = 0,
  creates = 0,
  joins = 0,
  httpRequests = 0,
  websocketMessagesReceived = 0,
  successfulConnections = 0,
  failedConnections = 0,
  failedMatches = 0,
  privateSnapshotsChecked = 0,
  privateSnapshotFailures = 0,
  duplicates = 0,
  staleRejected = 0,
  illegalRejected = 0,
  reconnects = 0,
  raceOneAccepted = 0;
const setupFailuresByCode: Record<string, number> = {};
const started = performance.now();
const cpuStart = process.cpuUsage();
const memoryStart = process.memoryUsage().rss;
let peakRssBytes = memoryStart;
const memorySampler = setInterval(() => {
  peakRssBytes = Math.max(peakRssBytes, process.memoryUsage().rss);
}, 50);
async function api(path: string, who: string, method = "GET", body?: unknown) {
  httpRequests++;
  const r = await fetch(base + path, {
    method,
    headers: {
      "x-test-user": who,
      ...(body ? { "content-type": "application/json" } : {}),
    },
    body: body ? JSON.stringify(body) : undefined,
  });
  const data = (await r.json()) as Record<string, any>;
  return { status: r.status, data };
}
function ident() {
  return crypto.randomUUID();
}
async function act(
  s: Session,
  who: string,
  action: Record<string, unknown>,
  expected = s.version,
  moveId = ident(),
) {
  const start = performance.now();
  const r = await api(`/matches/${s.id}/action`, who, "POST", {
    v: 1,
    type: "action",
    moveId,
    expectedVersion: expected,
    action,
  });
  if (r.status === 200 && !r.data.duplicate) {
    s.version = r.data.stateVersion;
    actionLatency.push(performance.now() - start);
    if (action.type === "play_tile")
      moveLatency.push(performance.now() - start);
  }
  return r;
}
async function wsOpen(s: Session, who: string): Promise<WebSocket> {
  const startedAt = performance.now();
  const t = await api(`/matches/${s.id}/ticket`, who, "POST");
  if (t.status !== 200)
    throw Error("ticket_http_" + t.status);
  const ticket = t.data.ticket;
  if (typeof ticket !== "string" || !/^[0-9a-f]{64}$/.test(ticket))
    throw Error("ticket_malformed");
  const url = base.replace(/^http/, "ws") + "/matches/" + s.id + "/ws";
  const ws = new WebSocket(url, {
    headers: { "x-test-user": who, "X-WebSocket-Ticket": ticket },
  });
  try {
    await new Promise<void>((resolve, reject) => {
      const fail = (reason: string) => {
        clearTimeout(timeout);
        failedConnections++;
        ws.terminate();
        reject(Error(reason));
      };
      const timeout = setTimeout(() => fail("websocket_timeout"), 10000);
      const onError = () => fail("websocket_connect_failed");
      ws.once("open", () => {
        clearTimeout(timeout);
        ws.off("error", onError);
        resolve();
      });
      ws.once("error", onError);
    });
  } catch {
    throw Error("local_websocket_connect_failed");
  }
  ws.on("error", () => {});
  successfulConnections++;
  connectLatency.push(performance.now() - startedAt);
  ws.on("message", (frame) => {
    try {
      const data = JSON.parse(String(frame));
      websocketMessagesReceived++;
      if (data.type === "event") {
        const list = s.received.get(data.stateVersion) ?? [];
        list.push(performance.now());
        s.received.set(data.stateVersion, list);
      }
    } catch {}
  });
  return ws;
}
async function wsClose(ws: WebSocket): Promise<void> {
  if (ws.readyState === WebSocket.CLOSED) return;
  await new Promise<void>((resolve) => {
    const timeout = setTimeout(() => {
      ws.terminate();
      resolve();
    }, 2000);
    ws.once("close", () => {
      clearTimeout(timeout);
      resolve();
    });
    ws.close();
  });
}
async function build(index: number): Promise<Session> {
  const users = [0, 1, 2, 3].map((seat) => user(index, seat));
  const c = await api("/matches", users[0], "POST");
  if (c.status !== 200)
    throw Error("create_http_" + c.status);
  creates++;
  const s: Session = {
    id: c.data.matchId,
    version: 0,
    users,
    sockets: [],
    received: new Map(),
  };
  for (let seat = 0; seat < 4; seat++) {
    if (seat) {
      const j = await act(s, users[seat], { type: "join_match" });
      if (j.status !== 200)
        throw Error("join_http_" + j.status);
      joins++;
    }
    for (const action of [
      { type: "select_seat", seat },
      { type: "set_ready", ready: true },
    ]) {
      const r = await act(s, users[seat], action);
      if (r.status !== 200)
        throw Error("lobby_http_" + r.status);
    }
  }
  const start = await act(s, users[0], { type: "start_match", target: 3 });
  if (start.status !== 200)
    throw Error("start_http_" + start.status);
  const sockets = await Promise.allSettled(users.map((who) => wsOpen(s, who)));
  if (sockets.some((result) => result.status === "rejected")) {
    for (const result of sockets)
      if (result.status === "fulfilled") result.value.close();
    throw Error("websocket_group_connect_failed");
  }
  s.sockets = sockets.map((result) =>
    result.status === "fulfilled" ? result.value : ({} as WebSocket),
  );
  return s;
}
for (let offset = 0; offset < count; offset += 5) {
  const batch = await Promise.allSettled(
    Array.from({ length: Math.min(5, count - offset) }, (_, i) =>
      build(offset + i),
    ),
  );
  for (const b of batch) {
    if (b.status === "fulfilled") sessions.push(b.value);
    else {
      errors++;
      failedMatches++;
      const reason =
        b.reason instanceof Error ? b.reason.message : "setup_failed";
      const safeCode = /^[a-z_]+(?:_http_[1-5][0-9]{2})?$/.test(reason)
        ? reason
        : "setup_failed";
      setupFailuresByCode[safeCode] = (setupFailuresByCode[safeCode] ?? 0) + 1;
    }
  }
}
for (const s of sessions) {
  const privateSnapshots = await Promise.all(
    s.users.map((who) => api(`/matches/${s.id}/snapshot`, who)),
  );
  const hands: number[][] = [];
  let privacyOk = privateSnapshots.every((snapshot, seat) => {
    const payload = snapshot.data.payload;
    const hand = payload?.hand;
    const publicState = payload?.public;
    if (
      snapshot.status !== 200 ||
      payload?.seat !== seat ||
      !Array.isArray(hand) ||
      !publicState ||
      "hands" in publicState ||
      "hand" in publicState ||
      !Array.isArray(publicState.handCounts) ||
      publicState.handCounts[seat] !== hand.length
    )
      return false;
    hands.push(hand);
    return true;
  });
  const dealtIds = hands.flat();
  if (new Set(dealtIds).size !== dealtIds.length) privacyOk = false;
  privateSnapshotsChecked += 4;
  if (!privacyOk) {
    privateSnapshotFailures++;
    errors++;
    continue;
  }
  const snap = await api(`/matches/${s.id}/snapshot`, s.users[0]);
  if (snap.status !== 200) {
    errors++;
    continue;
  }
  const turn = snap.data.payload.public.turn as number;
  const self = await api(`/matches/${s.id}/snapshot`, s.users[turn]);
  const id =
    self.data.payload.public.requiredDouble * 7 +
    self.data.payload.public.requiredDouble;
  const old = s.version,
    moveId = ident(),
    at = performance.now();
  const played = await act(
    s,
    s.users[turn],
    { type: "play_tile", tileId: id, side: "left" },
    old,
    moveId,
  );
  if (played.status !== 200) {
    errors++;
    continue;
  }
  const d = await act(
    s,
    s.users[turn],
    { type: "play_tile", tileId: id, side: "left" },
    old,
    moveId,
  );
  if (d.status === 200 && d.data.duplicate) duplicates++;
  else errors++;
  const stale = await act(s, s.users[turn], { type: "pass_turn" }, old);
  if (stale.status === 409) staleRejected++;
  else errors++;
  const illegal = await act(s, s.users[turn], {
    type: "play_tile",
    tileId: 48,
    side: "left",
  });
  if (illegal.status >= 400) illegalRejected++;
  else errors++;
  const deadline = performance.now() + 10000;
  while (
    (s.received.get(s.version)?.length ?? 0) < 4 &&
    performance.now() < deadline
  )
    await new Promise((r) => setTimeout(r, 10));
  const times = s.received.get(s.version);
  if (times?.length === 4) propagate.push(Math.max(...times) - at);
  else errors++;
}
if (sessions.length) {
  const s = sessions[0],
    sr = await api(`/matches/${s.id}/snapshot`, s.users[0]),
    pub = sr.data.payload.public,
    seat = pub.turn as number,
    own = await api(`/matches/${s.id}/snapshot`, s.users[seat]);
  s.version = own.data.stateVersion;
  const candidate = (own.data.payload.hand as number[]).find(
    (id) => canPlace(pub.board, id, "left") || canPlace(pub.board, id, "right"),
  );
  const action =
    candidate === undefined
      ? { type: "pass_turn" }
      : {
          type: "play_tile",
          tileId: candidate,
          side: canPlace(pub.board, candidate, "left") ? "left" : "right",
        };
  const envelope = (moveId: string) => ({
    v: 1,
    type: "action",
    moveId,
    expectedVersion: s.version,
    action,
  });
  const raced = await Promise.all([
    api(`/matches/${s.id}/action`, s.users[seat], "POST", envelope(ident())),
    api(`/matches/${s.id}/action`, s.users[seat], "POST", envelope(ident())),
  ]);
  if (
    raced.filter((r) => r.status === 200).length === 1 &&
    raced.filter((r) => r.status === 409).length === 1
  )
    raceOneAccepted++;
  else errors++;
  s.version = Math.max(...raced.map((r) => r.data.stateVersion ?? s.version));
}
for (const s of sessions) {
  const seats = reconnectAll ? [0, 1, 2, 3] : [0];
  for (const seat of seats) s.sockets[seat].close();
  for (const seat of seats) {
    const reconnectStarted = performance.now();
    const ws = await wsOpen(s, s.users[seat]);
    reconnectLatency.push(performance.now() - reconnectStarted);
    s.sockets[seat] = ws;
  }
  for (const seat of seats) {
    const snap = await api(`/matches/${s.id}/snapshot`, s.users[seat]);
    if (
      snap.status === 200 &&
      snap.data.stateVersion >= s.version &&
      snap.data.payload.seat === seat &&
      Array.isArray(snap.data.payload.hand)
    ) {
      reconnects++;
    } else errors++;
  }
}
await Promise.all(sessions.flatMap((s) => s.sockets.map(wsClose)));
clearInterval(memorySampler);
const pct = (values: number[], p: number) =>
  values.length
    ? Number(
        [...values]
          .sort((a, b) => a - b)
          [
            Math.min(values.length - 1, Math.ceil(values.length * p) - 1)
          ].toFixed(2),
      )
    : null;
console.log(
  JSON.stringify({
    kind: "local_synthetic",
    matchesRequested: count,
    matchesCreated: creates,
    failedMatches,
    joins,
    syntheticIdentitiesRequested: count * 4,
    distinctSyntheticIdentitiesCompleted: new Set(
      sessions.flatMap((s) => s.users),
    ).size,
    connectedClients: sessions.length * 4,
    successfulWebSocketConnections: successfulConnections,
    failedWebSocketConnections: failedConnections,
    httpRequests,
    websocketMessagesReceived,
    acceptedActions: actionLatency.length,
    duplicates,
    staleRejected,
    illegalRejected,
    raceOneAccepted,
    reconnects,
    reconnectAll,
    privateSnapshotsChecked,
    privateSnapshotFailures,
    errors,
    setupFailuresByCode,
    reconnectLatencyMs: {
      p50: pct(reconnectLatency, 0.5),
      p95: pct(reconnectLatency, 0.95),
      p99: pct(reconnectLatency, 0.99),
    },
    websocketConnectLatencyMs: {
      p50: pct(connectLatency, 0.5),
      p95: pct(connectLatency, 0.95),
      p99: pct(connectLatency, 0.99),
    },
    moveLatencyMs: {
      p50: pct(moveLatency, 0.5),
      p95: pct(moveLatency, 0.95),
      p99: pct(moveLatency, 0.99),
    },
    actionLatencyMs: {
      p50: pct(actionLatency, 0.5),
      p95: pct(actionLatency, 0.95),
      p99: pct(actionLatency, 0.99),
    },
    propagationMs: {
      p50: pct(propagate, 0.5),
      p95: pct(propagate, 0.95),
      p99: pct(propagate, 0.99),
    },
    processCpuMs: {
      user: Number((process.cpuUsage(cpuStart).user / 1000).toFixed(2)),
      system: Number((process.cpuUsage(cpuStart).system / 1000).toFixed(2)),
    },
    processMemory: {
      startRssBytes: memoryStart,
      endRssBytes: process.memoryUsage().rss,
      peakSampledRssBytes: Math.max(peakRssBytes, process.memoryUsage().rss),
    },
    wallMs: Number((performance.now() - started).toFixed(1)),
  }),
);
if (errors) process.exitCode = 1;
