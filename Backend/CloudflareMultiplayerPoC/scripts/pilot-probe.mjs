// Standalone backend measurement CLI. No Unreal code or account/login storage.
import WebSocket from "ws";
import { fetch } from "undici";
import { performance } from "node:perf_hooks";
const args = process.argv.slice(2),
  value = (name) => args[args.indexOf(name) + 1];
const base = new URL(
  args.includes("--base") ? value("--base") : "http://127.0.0.1:8787",
);
const loopback = ["localhost", "127.0.0.1", "[::1]"].includes(base.hostname);
if (
  base.username ||
  base.password ||
  base.search ||
  base.hash ||
  base.pathname !== "/"
)
  throw Error("invalid_base");
if (
  !loopback &&
  (!args.includes("--allow-remote") || base.protocol !== "https:")
)
  throw Error("remote_requires_explicit_flag_and_https");
if (!["http:", "https:"].includes(base.protocol)) throw Error("invalid_scheme");
const access = process.env.PILOT_ACCESS_TOKEN;
if (!access) throw Error("token_required_in_process_environment");
const headers = {
  Authorization: `Bearer ${access}`,
  ...(loopback && args.includes("--loopback-ingress")
    ? { "CF-Connecting-IP": "127.0.0.1" }
    : {}),
};
const samples = Number(args.includes("--samples") ? value("--samples") : 20);
if (!Number.isInteger(samples) || samples < 2 || samples > 60)
  throw Error("samples_range_2_to_60");
const httpTimes = [],
  wsTimes = [];
let socket;
const delay = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
async function api(path, method = "GET", body) {
  const start = performance.now();
  const r = await fetch(new URL(path, base), {
    method,
    headers: {
      ...headers,
      ...(body ? { "content-type": "application/json" } : {}),
    },
    ...(body ? { body: JSON.stringify(body) } : {}),
    redirect: "error",
    signal: AbortSignal.timeout(10000),
  });
  const data = await r.json();
  if (!r.ok)
    throw Error(
      `http_${r.status}_${typeof data.error === "string" ? data.error : "rejected"}`,
    );
  httpTimes.push(performance.now() - start);
  return data;
}
let match = args.includes("--match") ? value("--match") : null;
try {
  if (args.includes("--create"))
    match = (await api("/matches", "POST")).matchId;
  if (!match || !/^[0-9a-f]{32}$/.test(match)) throw Error("match_id_required");
  const action = async (action) => {
    const s = await api(`/matches/${match}/snapshot`);
    await api(`/matches/${match}/action`, "POST", {
      v: 1,
      type: "action",
      moveId: crypto.randomUUID(),
      expectedVersion: s.stateVersion,
      action,
    });
  };
  if (args.includes("--join")) await action({ type: "join_match" });
  if (args.includes("--seat")) {
    const seat = Number(value("--seat"));
    if (!Number.isInteger(seat) || seat < 0 || seat > 3)
      throw Error("invalid_seat");
    await action({ type: "select_seat", seat });
  }
  if (args.includes("--ready"))
    await action({ type: "set_ready", ready: true });
  if (args.includes("--start"))
    await action({ type: "start_match", target: 3 });
  const snapshot = await api(`/matches/${match}/snapshot`);
  const ticket = await api(`/matches/${match}/ticket`, "POST");
  const wsUrl = new URL(`/matches/${match}/ws`, base);
  wsUrl.protocol = base.protocol === "https:" ? "wss:" : "ws:";
  socket = new WebSocket(wsUrl, {
    headers: { ...headers, "X-WebSocket-Ticket": ticket.ticket },
    perMessageDeflate: false,
    handshakeTimeout: 10000,
  });
  let pendingPong,
    events = 0,
    lastVersion = snapshot.stateVersion,
    gaps = 0;
  const first = new Promise((resolve, reject) => {
    const timeout = setTimeout(() => reject(Error("snapshot_timeout")), 10000);
    socket.on("message", (data) => {
      if (String(data) === "pong") {
        pendingPong?.();
        return;
      }
      let message;
      try {
        message = JSON.parse(String(data));
      } catch {
        return;
      }
      if (message.type === "snapshot") {
        clearTimeout(timeout);
        lastVersion = message.stateVersion;
        resolve();
      }
      if (message.type === "event") {
        events++;
        if (message.stateVersion !== lastVersion + 1) gaps++;
        lastVersion = message.stateVersion;
      }
      if (message.type === "error") {
        clearTimeout(timeout);
        reject(Error("websocket_rejected"));
      }
    });
    socket.on("error", () => {
      clearTimeout(timeout);
      reject(Error("websocket_connect_failed"));
    });
  });
  await first;
  for (let i = 0; i < samples; i++) {
    const start = performance.now();
    await new Promise((resolve, reject) => {
      const timeout = setTimeout(() => {
        pendingPong = null;
        reject(Error("pong_timeout"));
      }, 10000);
      pendingPong = () => {
        clearTimeout(timeout);
        pendingPong = null;
        resolve();
      };
      socket.send("ping");
    });
    wsTimes.push(performance.now() - start);
    if (i < samples - 1) await delay(2000);
  }
  const percentile = (values, p) =>
    Number(
      [...values]
        .sort((a, b) => a - b)
        [Math.ceil(values.length * p) - 1].toFixed(2),
    );
  console.log(
    JSON.stringify({
      kind: loopback ? "local_probe" : "real_network_probe",
      matchId: match,
      seat: snapshot.payload.seat,
      phase: snapshot.payload.public.status,
      samples: wsTimes.length,
      httpRttMs: {
        samples: httpTimes.length,
        p50: percentile(httpTimes, 0.5),
        p95: percentile(httpTimes, 0.95),
      },
      websocketApplicationRttMs: {
        p50: percentile(wsTimes, 0.5),
        p95: percentile(wsTimes, 0.95),
      },
      events,
      versionGaps: gaps,
    }),
  );
} catch (e) {
  // Never stringify fetch/WebSocket error objects, headers, JWT, tickets or hands.
  const message = e instanceof Error ? e.message : "probe_failed";
  console.error(
    JSON.stringify({
      error: /^(http_\d+_[a-z_]+|[a-z_]+)$/.test(message)
        ? message
        : "probe_failed",
    }),
  );
  process.exitCode = 1;
} finally {
  socket?.close();
  delete process.env.PILOT_ACCESS_TOKEN;
}
