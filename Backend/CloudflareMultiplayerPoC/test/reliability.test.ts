import test, { before, beforeEach, after } from "node:test";
import assert from "node:assert/strict";
import { Miniflare, createFetchMock } from "miniflare";
import { build } from "esbuild";
import { fileURLToPath } from "node:url";
import { mkdir } from "node:fs/promises";
import { spawnSync } from "node:child_process";
import { join } from "node:path";
import { createRequire } from "node:module";
import { createMatch, publicState, type Match } from "../src/match/MatchEngine";
import { tile, place } from "../src/match/DominoRules";
import { pilotBindings } from "./pilot-fixtures";
import { lifecycle, tracedFetch } from "./lifecycle-trace";
import { assertFrameEnvelope } from "../scripts/master99-live-round-privacy";
const users = [1, 2, 3, 4].map(
  (i) => `00000000-0000-4000-8000-${i.toString().padStart(12, "0")}`,
);
let mf: Miniflare, script: string;
let persist: string;
function runtime() {
  const fetchMock = createFetchMock();
  fetchMock.disableNetConnect();
  fetchMock.get("https://props-fixture.supabase.co")
    .intercept({ path: "/rest/v1/rpc/verify_table_props", method: "POST" })
    .reply(200, ["drink_cola", "prop_hookah_royal", "drink_ayran", "snack_nuts"]).persist();
  return new Miniflare({
    name: "verification",
    modules: true,
    script,
    compatibilityDate: "2026-07-30",
    durableObjects: {
      MATCHES: { className: "VerificationMatch", useSQLite: true },
      PILOT_GUARD: { className: "VerificationGuard", useSQLite: true },
    },
    bindings: { ...pilotBindings, SUPABASE_URL: "https://props-fixture.supabase.co",
      SUPABASE_SERVICE_ROLE_KEY: "sb_secret_fixture" },
    fetchMock,
    durableObjectsPersist: persist,
  });
}
before(async () => {
  const root = fileURLToPath(new URL("../", import.meta.url));
  await mkdir(join(root, ".verification"), { recursive: true });
  const discovered = spawnSync(
    "cmd.exe",
    ["/d", "/c", "for %I in (.verification) do @echo %~sI"],
    { cwd: root, encoding: "utf8", windowsVerbatimArguments: true },
  );
  assert.equal(discovered.status, 0);
  const shortRoot = discovered.stdout.trim();
  persist = join(shortRoot, "r-" + crypto.randomUUID().slice(0, 8));
  await mkdir(persist, { recursive: true });
  const result = await build({
    entryPoints: [
      fileURLToPath(new URL("./verification-worker.ts", import.meta.url)),
    ],
    bundle: true,
    format: "esm",
    platform: "browser",
    external: ["cloudflare:workers"],
    write: false,
  });
  script = result.outputFiles[0].text;
  mf = runtime();
  await mf.ready;
  lifecycle("runtime_ready", { peer: (await mf.ready).origin });
});
after(async () => {
  lifecycle("dispose_begin");
  await mf?.dispose();
  lifecycle("dispose_end");
});
beforeEach(async () => {
  // Each regression has its own budget history; production has no reset endpoint.
  const ns = await mf.getDurableObjectNamespace("PILOT_GUARD");
  await ns
    .get(ns.idFromName("pilot-v1"))
    .fetch("https://guard/__test/reset-limits");
});
function fixture(): Match {
  const m = createMatch(
    crypto.randomUUID().replaceAll("-", ""),
    users[0],
    Date.now(),
  );
  m.players = users.map((userId, seat) => ({ userId, seat, ready: true }));
  m.status = "playing";
  m.firstOfSet = false;
  m.opening = false;
  m.turn = 0;
  m.deadline = Date.now() + 120000;
  m.hands = [
    [tile(1, 2), tile(1, 3)],
    [tile(2, 3), tile(3, 5)],
    [tile(3, 4)],
    [tile(4, 5)],
  ];
  m.board = place([], tile(1, 1), "left", 0);
  m.sequence = 1;
  m.round = 1;
  return m;
}
async function stub(id: string) {
  return {
    fetch: (url: string, options: any = {}) =>
      tracedFetch(mf, url, {
        ...options,
        headers: { ...options.headers, "x-test-id": id },
      }),
  };
}
async function call(
  s: any,
  path: string,
  user = users[0],
  body?: unknown,
  expiresAt = Date.now() + 3600000,
) {
  return s.fetch(`https://internal${path}`, {
    method: body === undefined ? "GET" : "POST",
    headers: {
      "x-user": user,
      "x-exp": String(expiresAt),
      "x-match": "a".repeat(32),
    },
    body: body === undefined ? undefined : JSON.stringify(body),
  });
}
async function seed(m = fixture()) {
  const s = await stub(m.id);
  const r = await call(s, "/__test/seed", users[0], m);
  assert.equal(r.status, 200, await r.text());
  return { s, m };
}
const envelope = (m: Match, moveId: string = crypto.randomUUID()) => ({
  v: 1,
  type: "action",
  moveId,
  expectedVersion: m.version,
  action: { type: "play_tile", tileId: tile(1, 2), side: "right" },
});
async function inspect(s: any) {
  return (await call(s, "/__test/inspect")).json() as Promise<any>;
}
async function connect(s: any, user = users[0], tableProps = false) {
  const headers: Record<string, string> = tableProps ? { "X-Domino-Table-Props": "1" } : {};
  const ticket = (await (await s.fetch("https://internal/ticket", {
    method: "POST",
    headers: { ...headers, "x-user": user, "x-exp": String(Date.now() + 3600000) },
    body: "{}",
  })).json()) as any;
  const r = await s.fetch(`https://internal/ws`, {
    headers: {
      ...headers,
      Upgrade: "websocket",
      "X-WebSocket-Ticket": ticket.ticket,
      "x-user": user,
      "x-exp": String(Date.now() + 3600000),
    },
  });
  assert.equal(r.status, 101);
  const ws = r.webSocket!,
    messages: any[] = [];
  ws.addEventListener("message", (e: any) => {
    messages.push(JSON.parse(String(e.data)));
  });
  ws.accept();
  return { ws, messages, ticket: ticket.ticket, tableProps: ticket.tableProps };
}
async function waitFor(pred: () => boolean) {
  const limit = Date.now() + 4000;
  while (!pred()) {
    if (Date.now() > limit) throw Error("websocket event wait expired");
    await new Promise((r) => setTimeout(r, 5));
  }
}

test("social hello isolates legacy sockets while two clients exchange reactions outside gameplay receipts", async () => {
  const { s, m } = await seed();
  // Exercise real loopback TCP WebSockets, not just dispatchFetch's in-process pair.
  const RealWebSocket = createRequire(import.meta.url)("ws");
  const connectReal = async (user: string) => {
    const issued = await (await call(s, "/ticket", user, {})).json() as any;
    const messages: any[] = [];
    const ws = new RealWebSocket((await mf.ready).origin.replace(/^http/, "ws") + "/ws", {
      headers: { "x-test-id": m.id, "x-user": user, "x-exp": String(Date.now() + 3600000),
        "X-WebSocket-Ticket": issued.ticket },
    });
    ws.on("message", (data: Buffer) => messages.push(JSON.parse(String(data))));
    ws.on("error", () => {});
    await waitFor(() => messages.some(x => x.type === "snapshot"));
    return { ws, messages, social: issued.social };
  };
  const first = await connectReal(users[0]);
  const second = await connectReal(users[1]);
  const legacy = await connectReal(users[2]);
  let resumed: Awaited<ReturnType<typeof connectReal>> | undefined;
  try {
    const ticket = await (await call(s, "/ticket", users[3], {})).json() as any;
    assert.equal(ticket.social, true);
    await waitFor(() => [first, second, legacy].every(c => c.messages.some(x => x.type === "snapshot")));
    for (const client of [first, second]) {
      client.ws.send(JSON.stringify({ v: 1, type: "social_hello" }));
      client.ws.send(JSON.stringify({ v: 1, type: "get_snapshot" }));
    }
    await waitFor(() => [first, second].every(c => c.messages.filter(x => x.type === "snapshot").length === 2));
    await waitFor(() => [first, second].every(c => c.messages.some(x => x.type === "social_state")));
    assert.ok([first, second].every(c => c.messages.find(x => x.type === "social_state").giftsEnabled === false));
    const before = await inspect(s);
    first.ws.send(JSON.stringify({ v: 1, type: "social", social: { type: "table_gift",
      eventId: "22222222-2222-4222-8222-222222222222", toSeat: 1, itemKey: "drink_classic_tea" } }));
    first.ws.send(JSON.stringify({ v: 1, type: "social", social: { type: "reaction", reactionId: 7 } }));
    await waitFor(() => second.messages.some(x => x.type === "social"));
    second.ws.send(JSON.stringify({ v: 1, type: "social", social: { type: "reaction", reactionId: 0 } }));
    await waitFor(() => first.messages.filter(x => x.type === "social").length === 2);
    assert.deepEqual(second.messages.filter(x => x.type === "social")[0], {
      v: 1, type: "social", matchId: m.id, seat: 0, social: { type: "reaction", reactionId: 7 },
    });
    // Same-seat cooldown persists across socket replacement and cannot spend a receipt.
    first.ws.close();
    resumed = await connectReal(users[0]);
    resumed.ws.send(JSON.stringify({ v: 1, type: "social_hello" }));
    resumed.ws.send(JSON.stringify({ v: 1, type: "social", social: { type: "reaction", reactionId: 1 } }));
    resumed.ws.send(JSON.stringify({ v: 1, type: "get_snapshot" }));
    legacy.ws.send(JSON.stringify({ v: 1, type: "get_snapshot" }));
    const returned = resumed;
    await waitFor(() => returned.messages.filter(x => x.type === "snapshot").length === 2 && legacy.messages.filter(x => x.type === "snapshot").length === 2);
    assert.equal(second.messages.filter(x => x.type === "social").length, 2);
    assert.ok(legacy.messages.every(x => x.type === "snapshot"));
    const after = await inspect(s);
    assert.deepEqual(after.state, before.state);
    assert.equal(after.requests, before.requests);
    assert.equal(after.quota, before.quota);
    assert.equal(after.events, before.events);
    assert.ok([first, second, returned].every(c => !c.messages.some(x => x.type === "ack" || x.type === "error")));
    // A gameplay command prepared before the reactions still succeeds.
    returned.ws.send(JSON.stringify(envelope(m)));
    await waitFor(() => legacy.messages.some(x => x.type === "event" && x.stateVersion === m.version + 1));
  } finally {
    for (const client of [first, second, legacy, resumed])
      if (client?.ws.readyState === 1) client.ws.close();
  }
});

test("table props reach both WebSocket clients and survive reconnect", async () => {
  const { s, m } = await seed();
  const first = await connect(s, users[0], true);
  const second = await connect(s, users[1], true);
  const legacy = await connect(s, users[2]);
  let reconnected: Awaited<ReturnType<typeof connect>> | undefined;
  try {
    assert.equal(first.tableProps, true);
    assert.equal(legacy.tableProps, undefined);
    const firstProps = { drink: "drink_cola", snack: "", hookah: "prop_hookah_royal" };
    const secondProps = { drink: "drink_ayran", snack: "snack_nuts", hookah: "" };
    first.ws.send(JSON.stringify({
      ...envelope(m),
      action: { type: "set_table_props", tableProps: { ...firstProps, snack: "drink_cola" } },
    }));
    second.ws.send(JSON.stringify({
      ...envelope(m),
      action: { type: "set_table_props", tableProps: secondProps },
    }));
    await waitFor(() => second.messages.some(x => x.type === "private_snapshot" && x.payload.public.players[0].tableProps));
    const firstUpdate = second.messages.find(x => x.type === "private_snapshot" && x.payload.public.players[0].tableProps);
    assert.deepEqual(firstUpdate.payload.public.players[0].tableProps, firstProps);
    assert.equal(firstUpdate.stateVersion, m.version);
    await waitFor(() => first.messages.some(x => x.type === "private_snapshot" && x.payload.public.players[1].tableProps));
    const secondUpdate = first.messages.find(x => x.type === "private_snapshot" && x.payload.public.players[1].tableProps);
    assert.deepEqual(secondUpdate.payload.public.players[1].tableProps, secondProps);
    assert.equal(secondUpdate.stateVersion, m.version);
    assert.equal((await inspect(s)).requests, 0);
    assert.equal((await inspect(s)).events, 0);
    assert.equal(first.messages.some(x => x.type === "ack"), false);
    assert.equal(second.messages.some(x => x.type === "ack"), false);
    assert.equal(legacy.messages.some(x => x.type === "event" || x.type === "private_snapshot"), false);

    // A gameplay action already prepared against the old view remains valid.
    first.ws.send(JSON.stringify(envelope(m)));
    await waitFor(() => legacy.messages.some(x => x.type === "event" && x.stateVersion === m.version + 1));

    first.ws.close();
    reconnected = await connect(s, users[0], true);
    const resumed = reconnected;
    await waitFor(() => resumed.messages.some(x => x.type === "snapshot"));
    const snapshot = resumed.messages.find(x => x.type === "snapshot");
    assert.deepEqual(snapshot.payload.public.players.slice(0, 2).map((p: any) => p.tableProps),
      [firstProps, secondProps]);
    assert.deepEqual(snapshot.payload.hand, m.hands[0].slice(1));
    legacy.ws.send(JSON.stringify({ v: 1, type: "get_snapshot" }));
    await waitFor(() => legacy.messages.some(x => x.type === "snapshot" && x.stateVersion === m.version + 1));
    const legacySnapshot = legacy.messages.find(x => x.type === "snapshot" && x.stateVersion === m.version + 1);
    assert.ok(legacySnapshot.payload.public.players.every((p: any) => p.tableProps === undefined));
  } finally {
    for (const client of [first, second, legacy, reconnected])
      if (client?.ws.readyState === 1) client.ws.close();
  }
});

test("MASTER101 privacy runner accepts real SQLite Durable Object WSS ACK and duplicate replay", async () => {
  const { s, m } = await seed();
  const client = await connect(s);
  const command = envelope(m, crypto.randomUUID().replaceAll("-", ""));
  client.ws.send(JSON.stringify(command));
  await waitFor(() => client.messages.some(x => x.type === "ack"));
  const first = client.messages.find(x => x.type === "ack");
  assert.equal(first.duplicate, false);
  assert.doesNotThrow(() => assertFrameEnvelope(first));
  client.ws.send(JSON.stringify(command));
  await waitFor(() => client.messages.filter(x => x.type === "ack").length === 2);
  const replay = client.messages.filter(x => x.type === "ack")[1];
  assert.equal(replay.duplicate, true);
  assert.equal(replay.stateVersion, first.stateVersion);
  assert.doesNotThrow(() => assertFrameEnvelope(replay));
  client.ws.close();
});
test("MASTER102 active room preview permits member return while hiding gameplay from outsiders", async () => {
  const m=fixture();m.players=m.players.slice(0,3);
  const {s}=await seed(m);
  assert.deepEqual(await (await call(s,"/lobby-preview",users[0])).json(),{joinable:true,players:3,resume:true});
  assert.deepEqual(await (await call(s,"/lobby-preview",users[3])).json(),{joinable:false,players:3,resume:false});
});

const publicRoundKeys = [
  "actor",
  "award",
  "base",
  "carry",
  "carryIn",
  "initial13",
  "kind",
  "players",
  "round",
  "setScores",
  "winner",
].sort();
function assertPublicRoundSummary(summary: any) {
  assert.ok(summary && typeof summary === "object", "round summary exists");
  assert.deepEqual(
    Object.keys(summary).sort(),
    publicRoundKeys,
    "public round summary contains only the supported contract fields",
  );
  assert.equal(summary.players.length, 4, "public summary has four seats");
  assert.deepEqual(
    Object.keys(summary.initial13).sort(),
    ["active", "committed", "hands", "officialAward", "phantomTeam", "points", "reason", "wasInitial"].sort(),
    "public initial-13 metadata excludes unknown private fields",
  );
  for (let seat = 0; seat < 4; seat++) {
    const player = summary.players[seat];
    assert.deepEqual(
      Object.keys(player).sort(),
      ["pips", "points", "seat"],
      "each public player summary contains only seat, points, and pips",
    );
    assert.equal(player.seat, seat, "public player summaries preserve seat order");
    assert.equal(typeof player.points, "number", "public points are numeric");
    assert.equal(typeof player.pips, "number", "public pips are numeric");
  }
}
function assertNoPublicIdentityOrCredential(frame: unknown, ticket?: string) {
  const serialized = JSON.stringify(frame);
  for (const user of users)
    assert.equal(
      serialized.includes(user),
      false,
      "public frame excludes account UUIDs",
    );
  assert.equal(
    serialized.includes("PRIVATE-ROUND-PROJECTION-SENTINEL"),
    false,
    "public frame excludes private metadata markers",
  );
  for (const field of ["userId", "accountId", "token", "accessToken", "refreshToken", "ticket"])
    assert.equal(
      serialized.includes(`"${field}"`),
      false,
      "public frame excludes identity and credential fields",
    );
  if (ticket)
    assert.equal(
      serialized.includes(ticket),
      false,
      "public frame excludes the socket ticket",
    );
}

test("normal round completion keeps scoring authoritative and HTTP snapshots redact final hands", async () => {
  const m = fixture();
  m.hands = [
    [tile(1, 2)],
    [tile(2, 3), tile(3, 5)],
    [tile(3, 4)],
    [tile(4, 5)],
  ];
  const { s } = await seed(m);
  const r = await call(s, "/action", users[0], envelope(m));
  assert.equal(r.status, 200, "normal finishing move succeeds");

  const state = await inspect(s);
  assert.equal(state.state.status, "round_completed", "round reaches completion");
  assert.equal(state.state.lastRound.kind, "normal", "normal finish remains classified");
  assert.equal(state.state.lastRound.base, 22, "normal scoring still uses opposing hands");
  assert.equal(state.state.hands[0].length, 0, "winning hand is empty after the move");
  assert.equal(state.state.hands[1].length, 2, "opponent hand remains in authority state");
  assert.equal(state.state.hands[2].length, 1, "partner hand remains in authority state");
  assert.equal(state.state.hands[3].length, 1, "opponent hand remains in authority state");
  assert.equal(
    Object.prototype.hasOwnProperty.call(state.state.lastRound.players[1], "hand"),
    false,
    "resolved summaries do not duplicate private hands in persisted round metadata",
  );

  const postRoundHands = [[], m.hands[1], m.hands[2], m.hands[3]];
  for (let seat = 0; seat < 4; seat++) {
    const response = await call(s, "/snapshot", users[seat]);
    assert.equal(response.status, 200, "member snapshot is available after the round");
    const frame = (await response.json()) as any;
    assertPublicRoundSummary(frame.payload.public.lastRound);
    assertNoPublicIdentityOrCredential(frame);
    assert.equal(
      JSON.stringify(frame.payload.hand) === JSON.stringify(postRoundHands[seat]),
      true,
      "member keeps only their own current hand in the private envelope",
    );
  }
});

test("blocked round completion keeps scores while exposing only redacted player summaries", async () => {
  const m = fixture();
  m.hands = [
    [tile(2, 3)],
    [tile(3, 5)],
    [tile(4, 5)],
    [tile(4, 6)],
  ];
  const { s } = await seed(m);
  const r = await call(s, "/action", users[0], {
    v: 1,
    type: "action",
    moveId: crypto.randomUUID(),
    expectedVersion: m.version,
    action: { type: "pass_turn" },
  });
  assert.equal(r.status, 200, "blocked current seat can pass");

  const snapshot = (await (await call(s, "/snapshot")).json()) as any;
  assert.equal(snapshot.payload.public.lastRound.kind, "locked", "blocked round remains classified");
  assert.equal(snapshot.payload.public.lastRound.winner, 0, "locked-round winner remains authoritative");
  assert.equal(snapshot.payload.public.lastRound.base, 18, "locked-round score remains authoritative");
  assertPublicRoundSummary(snapshot.payload.public.lastRound);
  assertNoPublicIdentityOrCredential(snapshot.payload.public);
});

test("reconnect snapshot redacts legacy persisted hands and private metadata", async () => {
  const m = fixture();
  m.status = "round_completed";
  m.turn = null;
  m.lastRound = {
    kind: "locked",
    winner: 0,
    award: 18,
    base: 18,
    carry: 0,
    carryIn: 0,
    actor: 0,
    setScores: [18, 0],
    round: 1,
    initial13: {
      ...m.initial13,
      privateMetadata: "PRIVATE-ROUND-PROJECTION-SENTINEL",
    },
    players: m.hands.map((hand, seat) => ({
      seat,
      hand: [...hand],
      points: hand.reduce((sum, id) => sum + tilePipTotal(id), 0),
      pips: hand.reduce((sum, id) => sum + tilePipTotal(id), 0),
      userId: users[seat],
      refreshToken: "PRIVATE-ROUND-PROJECTION-SENTINEL",
    })),
    accountId: users[3],
    accessToken: "PRIVATE-ROUND-PROJECTION-SENTINEL",
  };
  const { s } = await seed(m);

  for (let seat = 0; seat < 4; seat++) {
    const connection = await connect(s, users[seat]);
    await waitFor(() => connection.messages.some((x) => x.type === "snapshot"));
    const snapshot = connection.messages.find((x) => x.type === "snapshot");
    assertPublicRoundSummary(snapshot.payload.public.lastRound);
    assertNoPublicIdentityOrCredential(snapshot, connection.ticket);
    assert.equal(
      JSON.stringify(snapshot.payload.hand) === JSON.stringify(m.hands[seat]),
      true,
      "reconnect retains the member's private hand",
    );
    connection.ws.close();
  }
});

for (const [index, poison] of [
    (r: any) => r.players[1].points = { hand: [0], token: "PRIVATE-ROUND-PROJECTION-SENTINEL" },
    (r: any) => r.players[2].pips = [0],
    (r: any) => r.players[3].seat = { hand: [0] },
    (r: any) => r.actor = { hand: [0] },
    (r: any) => r.setScores = [[0], 0],
    (r: any) => r.initial13.hands = [0],
    (r: any) => r.initial13.reason = "PRIVATE-ROUND-PROJECTION-SENTINEL",
  ].entries()) test(`MASTER101 persisted nested private data case ${index + 1} is redacted on HTTP and WSS`, async () => {
    const m = fixture();
    m.status = "round_completed"; m.turn = null;
    m.lastRound = { kind: "locked", winner: 0, award: 18, base: 18, carry: 0,
      actor: 0, setScores: [18, 0], round: 1, initial13: { ...m.initial13 },
      players: m.hands.map((hand, seat) => ({ seat, points: 0, pips: 0, hand: [...hand] })) };
    poison(m.lastRound);
    assert.equal(publicState(m).lastRound, null);
    const { s } = await seed(m);
    const snapshot = await (await call(s, "/snapshot", users[0])).json() as any;
    assert.equal(snapshot.payload.public.lastRound, null);
    const client = await connect(s, users[0]);
    await waitFor(() => client.messages.some((x) => x.type === "snapshot"));
    const frame = client.messages.find((x) => x.type === "snapshot");
    assert.equal(frame.payload.public.lastRound, null);
    assertNoPublicIdentityOrCredential(frame, client.ticket);
    assert.deepEqual(frame.payload.hand, m.hands[0]);
    client.ws.close();
});

test("older resolved snapshots keep optional round fields absent while redacting hands", () => {
  const m = fixture();
  m.lastRound = {
    kind: "locked",
    winner: 0,
    award: 18,
    base: 18,
    carry: 0,
    actor: 0,
    setScores: [18, 0],
    round: 1,
    players: m.hands.map((hand, seat) => ({
      seat,
      hand: [...hand],
      points: hand.reduce((sum, id) => sum + tilePipTotal(id), 0),
      pips: hand.reduce((sum, id) => sum + tilePipTotal(id), 0),
      userId: users[seat],
    })),
  };
  const projected = publicState(m);
  const summary = projected.lastRound! as any;
  assert.deepEqual(
    Object.keys(summary).sort(),
    ["actor", "award", "base", "carry", "kind", "players", "round", "setScores", "winner"].sort(),
    "legacy optional fields stay omitted from the public contract",
  );
  assert.equal(summary.players.length, 4, "legacy snapshot retains all resolved seats");
  for (const player of summary.players)
    assert.deepEqual(
      Object.keys(player).sort(),
      ["pips", "points", "seat"],
      "legacy player summaries redact hand and account fields",
    );
  assertNoPublicIdentityOrCredential(projected);
});

test("round-completion WebSocket event broadcasts a redacted summary to all four players", async () => {
  const m = fixture();
  m.hands = [
    [tile(1, 2)],
    [tile(2, 3), tile(3, 5)],
    [tile(3, 4)],
    [tile(4, 5)],
  ];
  const { s } = await seed(m);
  const clients = [] as Awaited<ReturnType<typeof connect>>[];
  for (let seat = 0; seat < 4; seat++) clients.push(await connect(s, users[seat]));
  await waitFor(() => clients.every((client) => client.messages.some((x) => x.type === "snapshot")));

  const r = await call(s, "/action", users[0], envelope(m));
  assert.equal(r.status, 200, "normal finishing move succeeds");
  await waitFor(() => clients.every((client) => client.messages.some((x) => x.type === "event")));
  for (const client of clients) {
    const event = client.messages.find((x) => x.type === "event");
    assert.equal(event.patch.status, "round_completed", "round completion reaches every socket");
    assertPublicRoundSummary(event.patch.lastRound);
    assertNoPublicIdentityOrCredential(event, client.ticket);
  }

  let expectedVersion = m.version + 1;
  for (let seat = 0; seat < 4; seat++) {
    const continued = await call(s, "/action", users[seat], {
      v: 1,
      type: "action",
      moveId: crypto.randomUUID(),
      expectedVersion,
      action: { type: "start_next_round" },
    });
    assert.equal(continued.status, 200, "seated player can acknowledge the next round");
    expectedVersion++;
  }
  await waitFor(() => clients.every((client) => client.messages.some((x) => x.type === "private_snapshot")));
  for (const client of clients) {
    const snapshot = client.messages.find((x) => x.type === "private_snapshot");
    assertPublicRoundSummary(snapshot.payload.public.lastRound);
    assertNoPublicIdentityOrCredential(snapshot, client.ticket);
    assert.equal(snapshot.payload.hand.length, 7, "new deal sends this socket its private hand");
  }
  for (const client of clients) client.ws.close();
});

function tilePipTotal(id: number) {
  return Math.floor(id / 7) + (id % 7);
}

test("real SQLite rollback includes state, move receipt, event and alarm", async () => {
  const { s, m } = await seed();
  const initial = await inspect(s);
  await call(s, "/__test/fault", users[0], {});
  const r = await call(s, "/action", users[0], envelope(m));
  assert.equal(r.status, 500);
  const failed = await inspect(s);
  assert.deepEqual(failed.state, initial.state);
  assert.equal(failed.requests, 0);
  assert.equal(failed.quota, 0);
  assert.equal(failed.events, 0);
  assert.equal(failed.alarm, initial.alarm);
  await call(s, "/__test/clear_fault", users[0], {});
  assert.equal((await call(s, "/action", users[0], envelope(m))).status, 200);
});
test("real SQLite concurrent moves accept once and canonical retry is idempotent", async () => {
  const { s, m } = await seed(),
    e = envelope(m);
  const rs = await Promise.all([
    call(s, "/action", users[0], e),
    call(s, "/action", users[0], { ...e, moveId: crypto.randomUUID() }),
  ]);
  assert.deepEqual(rs.map((r) => r.status).sort(), [200, 409]);
  const winner = (await rs.find((r) => r.status === 200)!.json()) as any;
  const swapped = {
    ...e,
    moveId: winner.moveId,
    action: { side: "right", tileId: tile(1, 2), type: "play_tile" },
  };
  assert.equal(
    ((await (await call(s, "/action", users[0], swapped)).json()) as any)
      .duplicate,
    true,
  );
  const after = await inspect(s);
  assert.equal(after.state.version, 1);
  assert.equal(after.requests, 1);
  assert.equal(after.quota, 1);
});
test("real websocket ticket identity, one-use replay, expiry and bounded issuance", async () => {
  const { s } = await seed();
  const t = (await (await call(s, "/ticket", users[0], {})).json()) as any;
  const wrong = await s.fetch(`https://internal/ws`, {
    headers: {
      Upgrade: "websocket",
      "X-WebSocket-Ticket": t.ticket,
      "x-user": users[1],
      "x-exp": String(Date.now() + 3600000),
    },
  });
  assert.equal(wrong.status, 401);
  for (let i = 0; i < 5; i++) await call(s, "/ticket", users[0], {});
  assert.equal((await inspect(s)).tickets, 1);
  await call(s, "/__test/ticket_expire", users[0], {});
  const expired = (await (
    await call(s, "/ticket", users[1], {})
  ).json()) as any;
  await call(s, "/__test/ticket_expire", users[0], {});
  const denied = await s.fetch(`https://internal/ws`, {
    headers: {
      Upgrade: "websocket",
      "X-WebSocket-Ticket": expired.ticket,
      "x-user": users[1],
      "x-exp": String(Date.now() + 3600000),
    },
  });
  assert.equal(denied.status, 401);
  const a = await connect(s);
  await waitFor(() => a.messages.length > 0);
  assert.equal(a.messages[0].payload.hand.length, 2);
  const replay = await s.fetch(`https://internal/ws`, {
    headers: {
      Upgrade: "websocket",
      "X-WebSocket-Ticket": a.ticket,
      "x-user": users[0],
      "x-exp": String(Date.now() + 3600000),
    },
  });
  assert.equal(replay.status, 401);
  a.ws.close();
});
test("real websocket private snapshots, events and duplicate-session fencing", async () => {
  const { s, m } = await seed(),
    a = await connect(s),
    b = await connect(s, users[1]);
  await waitFor(() => a.messages.length > 0 && b.messages.length > 0);
  assert.deepEqual(a.messages[0].payload.hand, m.hands[0]);
  assert.deepEqual(b.messages[0].payload.hand, m.hands[1]);
  assert(!JSON.stringify(b.messages[0]).includes("userId"));
  const fresh = await connect(s);
  await waitFor(() => fresh.messages.length > 0);
  const fence = await call(s, "/__test/fence", users[0], {
    user: users[0],
    session: "superseded-session",
    expiresAt: Date.now() + 3600000,
    envelope: envelope(m),
  });
  assert.equal(((await fence.json()) as any).error, "session_superseded");
  fresh.ws.send(JSON.stringify(envelope(m)));
  await waitFor(() => fresh.messages.some((x) => x.type === "ack"));
  await waitFor(() => b.messages.some((x) => x.type === "event"));
  const event = b.messages.find((x) => x.type === "event");
  assert(!JSON.stringify(event).includes("hands"));
  assert(!JSON.stringify(event).includes("userId"));
  assert.equal(event.stateVersion, 1);
  fresh.ws.close();
  b.ws.close();
});
test("deadline race and duplicate alarm advance one turn only", async () => {
  const m = fixture();
  m.deadline = Date.now() - 1;
  const { s } = await seed(m);
  const raced = await Promise.all([
    call(s, "/__test/alarm", users[0], {}),
    call(s, "/action", users[0], envelope(m)),
  ]);
  assert([400, 409].includes(raced[1].status));
  await call(s, "/__test/alarm", users[0], {});
  const state = await inspect(s);
  assert.equal(state.state.version, 1);
  assert.equal(state.state.turn, 1);
  assert.equal((await call(s, "/action", users[0], envelope(m))).status, 409);
});
test("websocket round transition explicitly clears obsolete continue and vote fields", async () => {
  const m = fixture();
  m.status = "round_completed";
  m.continued = [true, true, true, false];
  m.previousWinner = 0;
  const { s } = await seed(m),
    a = await connect(s);
  await waitFor(() => a.messages.length > 0);
  const r = await call(s, "/action", users[3], {
    v: 1,
    type: "action",
    moveId: crypto.randomUUID(),
    expectedVersion: m.version,
    action: { type: "start_next_round" },
  });
  assert.equal(r.status, 200);
  await waitFor(() => a.messages.some((x) => x.type === "event"));
  const event = a.messages.find((x) => x.type === "event");
  assert.equal(event.patch.continued, null);
  await waitFor(() => a.messages.some((x) => x.type === "private_snapshot"));
  assert.equal(
    a.messages.find((x) => x.type === "private_snapshot").payload.public.vote,
    null,
  );
  a.ws.close();
});
test("durable finalization row is once-only and survives expiry while not forwarded", async () => {
  const m = fixture();
  m.target = 3;
  m.hands[0] = [tile(1, 2)];
  m.setScores = [100, 2];
  m.matchWins = [2, 0];
  const { s } = await seed(m),
    e = envelope(m);
  assert.equal((await call(s, "/action", users[0], e)).status, 200);
  assert.equal((await call(s, "/action", users[0], e)).status, 200);
  assert.equal((await inspect(s)).finalizations, 1);
  await call(s, "/__test/expire", users[0], {});
  await call(s, "/__test/alarm", users[0], {});
  const retained = await inspect(s);
  assert.equal(retained.state.status, "completed");
  assert.equal(retained.finalizations, 1);
});
test("MASTER7 final result is member-only, authority-derived, stable and never accepts client rewards", async () => {
  const m = fixture();
  m.target = 3;
  m.hands[0] = [tile(1, 2)];
  m.setScores = [100, 2];
  m.matchWins = [2, 0];
  const { s } = await seed(m),
    e = envelope(m);
  let r = await call(s, "/result");
  assert.equal(r.status, 409);
  await r.text();
  r = await call(s, "/action", users[0], e);
  assert.equal(r.status, 200);
  await r.text();
  const first = (await (await call(s, "/result")).json()) as any;
  assert.equal(first.type, "result");
  assert.equal(first.rewardPersistence, "blocked");
  assert.equal(first.payload.matchId, m.id);
  assert.equal(first.payload.finalizationId, m.id + ":final:v1");
  assert.equal(first.payload.winner, 0);
  assert.deepEqual(first.payload.matchWins, [3, 0]);
  assert.equal(first.payload.players.length, 4);
  assert.equal("hands" in first.payload, false);
  const second = (await (await call(s, "/result", users[1])).json()) as any;
  assert.deepEqual(second.payload, first.payload);
  r = await call(s, "/result", "00000000-0000-4000-8000-000000000099");
  assert.equal(r.status, 403);
  await r.text();
  r = await call(s, "/result", users[0], undefined, 1);
  assert.equal(r.status, 401);
  await r.text();
  r = await call(s, "/result", users[0], {
    winner: 1,
    xp: 99999,
    coins: 99999,
  });
  assert.equal(r.status, 404);
  await r.text();
  assert.equal((await inspect(s)).finalizations, 1);
});
test("unknown matches and unauthorized identity do not create game tables or reveal hands", async () => {
  const unknown = await stub(crypto.randomUUID().replaceAll("-", ""));
  assert.equal((await call(unknown, "/snapshot")).status, 404);
  assert.equal((await inspect(unknown)).tables, 0);
  const { s, m } = await seed();
  const stranger = "00000000-0000-4000-8000-000000000099";
  assert.equal((await call(s, "/snapshot", stranger)).status, 403);
  assert.equal((await call(s, "/action", stranger, envelope(m))).status, 403);
  const forged = {
    ...envelope(m),
    action: { type: "select_seat", seat: 1, userId: users[1] },
  };
  assert.equal((await call(s, "/action", users[0], forged)).status, 400);
  assert.equal((await inspect(s)).state.version, 0);
  const expired = await call(s, "/__test/fence", users[0], {
    user: users[0],
    expiresAt: Date.now() - 1,
    envelope: envelope(m),
  });
  assert.equal(((await expired.json()) as any).error, "auth_expired");
});
test("state and duplicate receipt survive complete local runtime restart", async () => {
  const { s, m } = await seed(),
    e = envelope(m);
  assert.equal((await call(s, "/action", users[0], e)).status, 200);
  const before = await inspect(s);
  lifecycle("restart_dispose_begin");
  await mf.dispose();
  lifecycle("restart_dispose_end");
  mf = runtime();
  await mf.ready;
  lifecycle("restart_ready", { peer: (await mf.ready).origin });
  const restored = await stub(m.id),
    after = await inspect(restored);
  assert.deepEqual(after.state, before.state);
  assert.equal(after.requests, 1);
  assert.equal(
    ((await (await call(restored, "/action", users[0], e)).json()) as any)
      .duplicate,
    true,
  );
  const a = await connect(restored);
  await waitFor(() => a.messages.length > 0);
  assert.deepEqual(a.messages[0].payload.hand, after.state.hands[0]);
  a.ws.close();
});
test("pilot receipt ceiling preserves duplicates and abandoned cleanup deletes bounded state", async () => {
  const { s, m } = await seed(),
    e = envelope(m);
  assert.equal((await call(s, "/action", users[0], e)).status, 200);
  await call(s, "/__test/fill-receipts", users[0], {});
  assert.equal((await inspect(s)).requests, 4096);
  const duplicate = await call(s, "/action", users[0], e);
  assert.equal(duplicate.status, 200);
  assert.equal(((await duplicate.json()) as any).duplicate, true);
  const limited = await call(s, "/action", users[1], {
    ...e,
    moveId: crypto.randomUUID(),
    expectedVersion: 1,
    action: { type: "play_tile", tileId: tile(2, 3), side: "right" },
  });
  assert.equal(limited.status, 429);
  assert.equal((await inspect(s)).state.version, 1);
  await call(s, "/__test/expire", users[0], {});
  await call(s, "/__test/alarm", users[0], {});
  assert.equal((await inspect(s)).state.status, "abandoned");
  await call(s, "/__test/expire", users[0], {});
  try {
    await call(s, "/__test/alarm", users[0], {});
  } catch (e) {
    // Full storage deletion can evict the local object while its fixture HTTP
    // response is pending. Permit only this reset; deletion must still be proved.
    assert.equal(
      (e as { cause?: { code?: string } }).cause?.code,
      "ECONNRESET",
    );
  }
  const deleted = await inspect(s);
  assert.equal(deleted.state, null);
  assert.equal(deleted.tables, 0);
});
