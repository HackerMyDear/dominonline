import assert from "node:assert/strict";
import { before, test } from "node:test";
import { build } from "esbuild";
import { exportJWK, generateKeyPair, SignJWT } from "jose";
import { Miniflare } from "miniflare";
import {
  apply,
  createMatch,
  finalResult,
  onDeadline,
  publicState,
  resumeTimers,
} from "../src/match/MatchEngine";
import { socialRosterActive } from "../src/match/SocialRoster";
import { tile } from "../src/match/DominoRules";
import { pilotBindings, users } from "./pilot-fixtures";

const supabase = "https://quickplay-test.supabase.co";
let script: string;
let tokens: string[];
let jwk: object;
before(async () => {
  const { privateKey, publicKey } = await generateKeyPair("ES256");
  jwk = {
    ...(await exportJWK(publicKey)),
    alg: "ES256",
    kid: "quickplay-test",
  };
  tokens = await Promise.all(
    users.map((sub) =>
      new SignJWT({ role: "authenticated" })
        .setSubject(sub)
        .setIssuer(supabase + "/auth/v1")
        .setAudience("authenticated")
        .setProtectedHeader({ alg: "ES256", kid: "quickplay-test" })
        .setExpirationTime("1h")
        .sign(privateKey),
    ),
  );
  script = (
    await build({
      stdin: {
        resolveDir: process.cwd(),
        loader: "ts",
        contents: `
      import worker, { MatchDurableObject, QuickPlayQueue } from "./src/worker";
      export { PilotGuard } from "./src/worker";
      export class TestMatch extends MatchDurableObject {
        offset = 0;
        now() { return Date.now() + this.offset; }
        async fetch(request) {
          if (new URL(request.url).pathname === "/advance") {
            this.offset += Number(request.headers.get("x-ms"));
            await this.alarm();
            return Response.json({ openSockets: this.ctx.getWebSockets().filter(ws => ws.readyState === WebSocket.OPEN).length });
          }
          if (new URL(request.url).pathname === "/quickplay-bootstrap" && this.env.REJECT_ROSTER_USER) {
            const input = await request.clone().json();
            if (input.roster.some(p => p.userId === this.env.REJECT_ROSTER_USER))
              return new Response(null, { status: 403 });
          }
          return super.fetch(request);
        }
      }
      export default worker;
      export class TestQueue extends QuickPlayQueue {
        offset = 0;
        now() { return Date.now() + this.offset; }
        async fetch(request) {
          const path = new URL(request.url).pathname;
          if (path === "/advance") {
            this.offset += Number(request.headers.get("x-ms"));
            await this.alarm();
            return Response.json({});
          }
          return super.fetch(request);
        }
      }
    `,
      },
      bundle: true,
      format: "esm",
      external: ["cloudflare:workers"],
      write: false,
    })
  ).outputFiles[0].text;
});

async function fixture(
  ratings = [1000, 1000, 1000, 1000],
  flag = "on",
  banned = -1,
  rejectRosterUser = "",
  onProfile?: () => Promise<void>,
  friendsFlag = "off",
  playerAccess?: (user: string) => { banned: boolean; anonymous?: boolean },
  reliability?: (user: string) => string | null,
) {
  const mf = new Miniflare({
    modules: true,
    script,
    compatibilityDate: "2026-07-30",
    bindings: {
      ...pilotBindings,
      SUPABASE_URL: supabase,
      SUPABASE_PUBLISHABLE_KEY: "test-public-key",
      SUPABASE_SERVICE_ROLE_KEY: "test-service-key",
      QUICKPLAY: flag,
      FRIENDS_VS_BOTS: friendsFlag,
      REJECT_ROSTER_USER: rejectRosterUser,
      FAIR_PLAY_QUICKPLAY: reliability ? "on" : "off",
    },
    durableObjects: {
      MATCHES: { className: "TestMatch", useSQLite: true },
      PILOT_GUARD: { className: "PilotGuard", useSQLite: true },
      QUICKPLAY_QUEUE: { className: "TestQueue", useSQLite: true },
    },
    outboundService: async (request: Request) => {
      const url = new URL(request.url);
      assert.equal(url.origin, supabase);
      if (url.pathname === "/auth/v1/.well-known/jwks.json")
        return Response.json({ keys: [jwk] });
      if (url.pathname === "/rest/v1/rpc/get_player_access") {
        const { p_user } = await request.json() as { p_user: string };
        const verdict = playerAccess?.(p_user);
        return Response.json({ banned: verdict?.banned ?? false, banned_until: null,
          anonymous: verdict?.anonymous ?? false, exists: true });
      }
      if (url.pathname === "/rest/v1/rpc/get_quickplay_reliability") {
        assert.ok(reliability, "reliability is only queried when FAIR_PLAY_QUICKPLAY is on");
        const { p_user } = (await request.json()) as { p_user: string };
        const tier = reliability!(p_user);
        return tier === null ? new Response("down", { status: 500 }) : Response.json({ tier });
      }
      assert.equal(url.pathname, "/rest/v1/rpc/get_quickplay_profile");
      assert.equal(request.method, "POST");
      assert.equal(request.headers.get("apikey"), "test-service-key");
      const { p_user } = (await request.json()) as { p_user: string };
      if (onProfile) await onProfile();
      const i = users.indexOf(p_user);
      assert.ok(i >= 0);
      return Response.json({
        rating: ratings[i],
        matches: 10,
        banned: i === banned,
      });
    },
  });
  async function request(
    i: number,
    path: string,
    body?: object,
    upgrade?: string,
    headers: Record<string, string> = {},
  ) {
    return mf.dispatchFetch("https://local" + path, {
      method: body === undefined ? "GET" : "POST",
      headers: {
        Authorization: "Bearer " + tokens[i],
        "CF-Connecting-IP": "127.0.0.1",
        ...headers,
        ...(upgrade
          ? { Upgrade: "websocket", "X-WebSocket-Ticket": upgrade }
          : {}),
      },
      body: body === undefined ? undefined : JSON.stringify(body),
    });
  }
  const join = async (i: number) =>
    (await request(i, "/quickplay/join", {})).json() as Promise<any>;
  const status = async (i: number, id: string) =>
    (await request(i, "/quickplay/status?ticket=" + id)).json() as Promise<any>;
  const advance = async (ms: number) => {
    const ns = await mf.getDurableObjectNamespace("QUICKPLAY_QUEUE");
    const r = await ns
      .get(ns.idFromName("quickplay-v1"))
      .fetch("https://internal/advance", { headers: { "x-ms": String(ms) } });
    assert.equal(r.status, 200, await r.text());
  };
  const advanceMatch = async (id: string, ms: number) => {
    const ns = await mf.getDurableObjectNamespace("MATCHES");
    const r = await ns.get(ns.idFromName(id))
      .fetch("https://internal/advance", { headers: { "x-ms": String(ms) } });
    assert.equal(r.status, 200, await r.clone().text());
    return r.json() as Promise<{ openSockets: number }>;
  };
  return { mf, join, status, advance, advanceMatch, request };
}

test("four compatible humans share a room and use the existing join route", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());
  const tickets = await Promise.all(users.map((_, i) => f.join(i)));
  assert.ok(tickets.every((ticket) => ticket.status === "searching"));
  const found = await Promise.all(
    tickets.map((ticket, i) => f.status(i, ticket.ticket_id)),
  );
  assert.ok(
    found.every(
      (result) =>
        result.status === "matched" && result.room_id === found[0].room_id,
    ),
  );
  assert.equal((await f.status(1, tickets[0].ticket_id)).status, "expired");
  assert.ok(found.every((result) => result.bot_seats.length === 0));
  const room = "/matches/" + found[0].room_id;
  const sockets = [];
  for (let i = 0; i < 4; i++) {
    const response = await f.request(i, room + "/join", {
      v: 1,
      type: "action",
      moveId: "resume-" + i,
      expectedVersion: found[i].join.stateVersion,
      action: { type: "join_match" },
    });
    assert.equal(response.status, 200, await response.text());
    const ticket = (await (
      await f.request(i, room + "/ticket", {})
    ).json()) as any;
    const socketResponse = await f.request(
      i,
      room + "/ws",
      undefined,
      ticket.ticket,
    );
    assert.equal(socketResponse.status, 101);
    socketResponse.webSocket!.accept();
    sockets.push(socketResponse.webSocket!);
  }
  const snapshots = await Promise.all(
    users.map(
      async (_, i) =>
        ((await (await f.request(i, room + "/snapshot")).json()) as any)
          .payload,
    ),
  );
  assert.ok(
    snapshots.every(
      (p) =>
        p.public.status === "playing" &&
        !Object.hasOwn(p.public, "bot_seats") &&
        p.hand.length === 7,
    ),
  );
  assert.equal(new Set(snapshots.flatMap((p) => p.hand)).size, 28);
  sockets.forEach((socket) => socket.close());
});

test("15-second alarm fills three bot seats and bot turns use the short timer", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());
  const ticket = await f.join(0);
  await f.advance(8000);
  assert.equal((await f.status(0, ticket.ticket_id)).status, "searching");
  await f.advance(7000);
  const found = await f.status(0, ticket.ticket_id);
  assert.equal(found.status, "matched");
  assert.deepEqual(found.bot_seats, [1, 2, 3]);
  assert.deepEqual(
    ((await (await f.request(0, "/matches")).json()) as any).rooms,
    [],
  );
  const room = "/matches/" + found.room_id;
  assert.equal((await f.request(1, room + "/snapshot")).status, 403);
  const entry = (await (
    await f.request(0, room + "/ticket", {})
  ).json()) as any;
  const response = await f.request(0, room + "/ws", undefined, entry.ticket);
  assert.equal(response.status, 101);
  response.webSocket!.accept();
  const result = (await (await f.request(0, room + "/snapshot")).json()) as any;
  const { public: state, hand } = result.payload;
  assert.deepEqual(
    state.players
      .filter((p: { displayName?: string }) => p.displayName === "Bot")
      .map((p: { seat: number }) => p.seat),
    [1, 2, 3],
  );
  assert.equal(Object.hasOwn(state, "bot_seats"), false);
  assert.equal(hand.length, 7);
  assert.equal(state.hands, undefined);
  if (state.turn !== 0) assert.ok(state.deadline - result.serverTime <= 1800);
  response.webSocket!.close();
});

test("matchmaking widens the rating window after five seconds", async (t) => {
  const f = await fixture([1000, 1000, 1200, 1200]);
  t.after(() => f.mf.dispose());
  const tickets = await Promise.all(users.map((_, i) => f.join(i)));
  assert.equal((await f.status(0, tickets[0].ticket_id)).status, "searching");
  await f.advance(5200);
  assert.equal((await f.status(0, tickets[0].ticket_id)).status, "matched");
});

test("cancel expires the owner's ticket and a banned user cannot join", async (t) => {
  const f = await fixture(undefined, "on", 1);
  t.after(() => f.mf.dispose());
  const ticket = await f.join(0);
  assert.equal((await f.join(0)).ticket_id, ticket.ticket_id);
  assert.equal((await f.request(1, "/quickplay/join", {})).status, 403);
  const cancel = await f.request(0, "/quickplay/cancel", {
    ticket_id: ticket.ticket_id,
  });
  assert.deepEqual(await cancel.json(), { status: "cancelled" });
  await f.advance(15000);
  assert.equal((await f.status(0, ticket.ticket_id)).status, "expired");
});

test("cancelling before the join response prevents a delayed profile from enqueueing", async (t) => {
  let start!: () => void;
  let unblock!: () => void;
  const started = new Promise<void>((resolve) => {
    start = resolve;
  });
  const release = new Promise<void>((resolve) => {
    unblock = resolve;
  });
  const f = await fixture(undefined, "on", -1, "", async () => {
    start();
    await release;
  });
  t.after(() => f.mf.dispose());
  const joining = f.join(0);
  await started;
  try {
    assert.deepEqual(
      await (await f.request(0, "/quickplay/cancel", {})).json(),
      { status: "cancelled" },
    );
  } finally {
    unblock();
  }
  assert.deepEqual(await joining, { status: "expired" });
});

test("ordinary rooms retain their payload and make Quick Play report busy at the PilotGuard cap", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());
  const response = await f.request(0, "/matches", {});
  assert.equal(response.status, 200);
  const room = (await response.json()) as any;
  const snapshot = (await (
    await f.request(0, "/matches/" + room.matchId + "/snapshot")
  ).json()) as any;
  assert.equal(snapshot.payload.public.status, "waiting");
  assert.equal(snapshot.payload.public.bot_seats, undefined);
  const ticket = await f.join(1);
  await f.advance(8000);
  assert.equal((await f.status(1, ticket.ticket_id)).status, "searching");
  await f.advance(7000);
  assert.deepEqual(await f.status(1, ticket.ticket_id), { status: "busy" });
});

test("a rejected roster releases capacity and the next ticket still matches", async (t) => {
  const f = await fixture([1000, 2000, 1000, 1000], "on", -1, users[0]);
  t.after(() => f.mf.dispose());
  const rejected = await f.join(0);
  const next = await f.join(1);
  await f.advance(8000);
  assert.equal((await f.status(0, rejected.ticket_id)).status, "searching");
  assert.equal((await f.status(1, next.ticket_id)).status, "searching");
  await f.advance(7100);
  assert.deepEqual(await f.status(0, rejected.ticket_id), {
    status: "expired",
  });
  assert.equal((await f.status(1, next.ticket_id)).status, "matched");
});

test("Quick Play off returns 404 for every endpoint and normal creation still works", async (t) => {
  // The previous test also exercises flag-on compatibility with the old route.
  const f = await fixture(undefined, "off");
  t.after(() => f.mf.dispose());
  assert.equal((await f.request(0, "/quickplay/join", {})).status, 404);
  assert.equal(
    (await f.request(0, "/quickplay/status?ticket=" + crypto.randomUUID()))
      .status,
    404,
  );
  assert.equal((await f.request(0, "/quickplay/cancel", {})).status, 404);
  assert.equal((await f.request(0, "/matches", {})).status, 200);
});

test("bot alarms use C7 choice rules, advance reviews and preserve result metadata", () => {
  const now = Date.now();
  let match = createMatch("a".repeat(32), users[0], now);
  match = {
    ...match,
    status: "playing",
    firstOfSet: false,
    opening: false,
    turn: 1,
    round: 1,
    botSeats: [1, 2, 3],
    players: users.map((userId, seat) => ({ userId, seat, ready: true })),
    hands: [[tile(1, 6)], [tile(1, 2), tile(1, 3)], [tile(0, 4)], [tile(0, 5)]],
    board: [{ id: tile(1, 1), left: 1, right: 1, sequence: 0, side: "left" }],
    sequence: 1,
  };
  match = resumeTimers(match, now);
  assert.ok(match.deadline! >= now + 600 && match.deadline! <= now + 1800);
  assert.equal(onDeadline(match, match.deadline! - 1), null);
  const after = onDeadline(match, match.deadline!)!;
  assert.equal(after.board[0].id, tile(1, 3));
  assert.equal(after.board[0].side, "left");
  assert.equal("hands" in publicState(after), false);
  assert.equal(socialRosterActive(after, now), false);
  assert.equal(socialRosterActive({ ...after, botSeats: [] }, now), true);

  const review = {
    ...after,
    status: "round_completed" as const,
    pendingExtensionVote: true,
    continued: [false, true, true, true],
  };
  const vote = apply(review, users[0], { type: "start_next_round" }, now);
  assert.deepEqual(vote.vote, [null, true, true, true]);
  assert.deepEqual(
    finalResult({ ...after, status: "completed", winner: 0 })?.bot_seats,
    [1, 2, 3],
  );
  assert.equal(
    Object.hasOwn(
      finalResult({
        ...after,
        status: "completed",
        winner: 0,
        botSeats: undefined,
      })!,
      "bot_seats",
    ),
    false,
  );
});
test("a silent Quick Play ticket expires before it can be assigned", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());
  const ticket = await f.join(0);
  await f.advance(16000);
  assert.equal((await f.status(0, ticket.ticket_id)).status, "expired");
});

test("cancellation reports a match that was already assigned", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());
  const tickets = await Promise.all(users.map((_, i) => f.join(i)));
  const found = await f.status(0, tickets[0].ticket_id);
  assert.deepEqual(await (await f.request(0, "/quickplay/cancel", { ticket: tickets[0].ticket_id })).json(), {
    status: "already_matched", room_id: found.room_id,
  });
});

test("the join deadline fills missing seats and preserves the connected player", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());
  const tickets = await Promise.all(users.map((_, i) => f.join(i)));
  const found = await f.status(1, tickets[1].ticket_id);
  const room = "/matches/" + found.room_id;
  const entry = await (await f.request(1, room + "/ticket", {})).json() as any;
  const response = await f.request(1, room + "/ws", undefined, entry.ticket);
  assert.equal(response.status, 101);
  response.webSocket!.accept();
  await f.advanceMatch(found.room_id, 20000);
  const snapshot = await (await f.request(1, room + "/snapshot", undefined, undefined,
    { "x-domino-room-modes": "1" })).json() as any;
  assert.equal(snapshot.payload.public.status, "playing");
  assert.deepEqual(snapshot.payload.public.bot_seats, [0, 1, 2, 3].filter(seat => seat !== snapshot.payload.seat));
  assert.equal(snapshot.payload.hand.length, 7);
  assert.equal((await f.request(0, room + "/ticket", {})).status, 403);
  response.webSocket!.close();
});

test("a Quick Play room with no connected players releases its slot", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());
  const tickets = await Promise.all(users.map((_, i) => f.join(i)));
  const found = await f.status(0, tickets[0].ticket_id);
  await f.advanceMatch(found.room_id, 20000);
  const response = await f.request(1, "/matches", {});
  assert.equal(response.status, 200, await response.text());
});

test("the private friends room seats a guest as partner and adds two opposing bots", async (t) => {
  const f = await fixture(undefined, "on", -1, "", undefined, "on",
    user => ({ banned: false, anonymous: user === users[1] }));
  t.after(() => f.mf.dispose());
  assert.equal((await f.request(1, "/matches", {})).status, 403);
  assert.equal((await f.request(1, "/quickplay/join", {})).status, 403);
  const response = await f.request(0, "/matches", { mode: "friends_vs_bots" });
  assert.equal(response.status, 200, await response.clone().text());
  const { matchId } = await response.json() as any;
  assert.deepEqual((await (await f.request(2, "/matches")).json() as any).rooms, []);
  const route = "/matches/" + matchId;
  const action = (moveId: string, expectedVersion: number, type: string) =>
    ({ v: 1, type: "action", moveId, expectedVersion, action: { type } });
  const joined = await f.request(1, route + "/join", action("guest-join", 0, "join_match"));
  assert.equal(joined.status, 200, await joined.clone().text());
  const { stateVersion } = await joined.json() as any;
  const extra = await f.request(2, route + "/join", action("extra-join", stateVersion, "join_match"));
  assert.equal((await extra.json() as any).error, "match_full");
  const started = await f.request(0, route + "/action", action("start-fvb", stateVersion, "start_match"));
  assert.equal(started.status, 200, await started.clone().text());
  const read = await f.request(1, route + "/snapshot", undefined, undefined, { "x-domino-room-modes": "1" });
  const { payload } = await read.json() as any;
  assert.equal(payload.seat, 2);
  assert.equal(payload.public.mode, "friends_vs_bots");
  assert.deepEqual(payload.public.bot_seats, [1, 3]);
  assert.equal(payload.public.status, "playing");
  const saved = createMatch(matchId, users[0], Date.now());
  saved.mode = "friends_vs_bots";
  saved.players[0].seat = 0;
  saved.players[0].ready = true;
  const roster = apply(saved, users[1], { type: "join_match" }, Date.now());
  const playing = apply(roster, users[0], { type: "start_match" }, Date.now());
  const final = finalResult({ ...playing, status: "completed", winner: 0, completedAt: Date.now() })!;
  assert.equal(final.mode, "friends_vs_bots");
  assert.deepEqual(final.bot_seats, [1, 3]);
  assert.deepEqual(final.players.map(p => [p.seat, p.team, p.userId]), [[0, 0, users[0]], [2, 0, users[1]]]);
});

test("the friends room feature returns 404 when switched off", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());
  assert.equal((await f.request(0, "/friends-vs-bots")).status, 404);
  assert.equal((await f.request(0, "/matches", { mode: "friends_vs_bots" })).status, 404);
});

test("M1 denies new admissions and a renewed socket access check closes a banned player", { timeout: 12000 }, async (t) => {
  let bannedUser = users[1];
  const checks: string[] = [];
  const f = await fixture(undefined, "on", -1, "", undefined, "on",
    user => { checks.push(user + (user === bannedUser ? ":banned" : ":allowed")); return { banned: user === bannedUser }; });
  t.after(() => f.mf.dispose());
  const create = await f.request(0, "/matches", {});
  const { matchId } = await create.json() as any;
  const room = "/matches/" + matchId;
  for (const [path, body] of [
    ["/matches", {}], ["/quickplay/join", {}], [room + "/ticket", {}],
    ["/tournament-sessions/11111111-1111-4111-8111-111111111111/join", {}],
    [room + "/join", { v: 1, type: "action", moveId: "test", expectedVersion: 0, action: { type: "join_match" } }],
  ] as const) {
    assert.equal((await (await f.request(1, path, body)).json() as any).error, "player_banned");
  }
  const entry = await (await f.request(0, room + "/ticket", {})).json() as any;
  const upgraded = await f.request(0, room + "/ws", undefined, entry.ticket);
  assert.equal(upgraded.status, 101);
  const ws = upgraded.webSocket!;
  ws.accept();
  bannedUser = users[0];
  const { openSockets } = await f.advanceMatch(matchId, 61000);
  assert.ok(checks.includes(users[0] + ":banned"), JSON.stringify(checks));
  assert.equal(openSockets, 0);
  ws.close();
});

test("fair play: remaining players see who left, only on opted-in sockets", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());
  const tickets = await Promise.all(users.map((_, i) => f.join(i)));
  const found = await Promise.all(tickets.map((ticket, i) => f.status(i, ticket.ticket_id)));
  const room = "/matches/" + found[0].room_id;
  const messages: any[][] = [[], [], [], []];
  const connect = async (i: number, fairPlay: boolean) => {
    const ticket = (await (await f.request(i, room + "/ticket", {})).json()) as any;
    const response = await f.request(i, room + "/ws", undefined, ticket.ticket,
      fairPlay ? { "x-domino-fair-play": "1" } : {});
    assert.equal(response.status, 101);
    const ws = response.webSocket!;
    ws.accept();
    ws.addEventListener("message", (e) => messages[i].push(JSON.parse(String(e.data))));
    return ws;
  };
  const sockets = [];
  for (let i = 0; i < 4; i++) sockets.push(await connect(i, i < 2));
  const seats = await Promise.all(users.map(async (_, i) =>
    ((await (await f.request(i, room + "/snapshot")).json()) as any).payload.seat as number));
  const presence = (i: number) => messages[i].filter(m => m.type === "seat_presence");
  const waitFor = async (check: () => boolean) => {
    for (let k = 0; k < 100 && !check(); k++) await new Promise(r => setTimeout(r, 20));
    assert.ok(check());
  };
  sockets[1].close();
  await waitFor(() => presence(0).some(m => m.seats.some((s: any) => s.seat === seats[1] && s.away)));
  const gone = presence(0).at(-1);
  assert.deepEqual(Object.keys(gone).sort(), ["matchId", "seats", "type", "v"]);
  assert.equal(gone.seats.length, 4);
  assert.ok(gone.seats.every((s: any) => typeof s.notResponding === "boolean" && typeof s.awaySeconds === "number"));
  assert.ok(gone.seats.filter((s: any) => s.seat !== seats[1]).every((s: any) => !s.away));
  sockets[1] = await connect(1, true);
  await waitFor(() => presence(0).at(-1)?.seats.every((s: any) => !s.away));
  // A legacy client fails closed on unknown message types, so it never receives one.
  assert.equal(presence(2).length + presence(3).length, 0);
  sockets.forEach((socket) => socket.close());
});

test("fair play: quick play keeps low-reliability players apart for ten seconds and fails open", async (t) => {
  const tiers = ["good", "good", "low", null];
  const f = await fixture(undefined, "on", -1, "", undefined, "off", undefined, (user) => tiers[users.indexOf(user)]);
  t.after(() => f.mf.dispose());
  const tickets = await Promise.all(users.map((_, i) => f.join(i)));
  assert.ok(tickets.every((ticket) => ticket.status === "searching"));
  await f.advance(5000);
  assert.equal((await f.status(2, tickets[2].ticket_id)).status, "searching");
  await f.advance(5000);
  const found = await Promise.all(tickets.map((ticket, i) => f.status(i, ticket.ticket_id)));
  assert.ok(found.every((r) => r.status === "matched" && r.room_id === found[0].room_id && r.bot_seats.length === 0));
});
