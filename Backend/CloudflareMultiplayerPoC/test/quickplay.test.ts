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
        async fetch(request) {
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
      REJECT_ROSTER_USER: rejectRosterUser,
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
  ) {
    return mf.dispatchFetch("https://local" + path, {
      method: body === undefined ? "GET" : "POST",
      headers: {
        Authorization: "Bearer " + tokens[i],
        "CF-Connecting-IP": "127.0.0.1",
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
  return { mf, join, status, advance, request };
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
  await f.advance(15000);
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
  await f.advance(15000);
  assert.deepEqual(await f.status(1, ticket.ticket_id), { status: "busy" });
});

test("a rejected roster releases capacity and the next ticket still matches", async (t) => {
  const f = await fixture([1000, 2000, 1000, 1000], "on", -1, users[0]);
  t.after(() => f.mf.dispose());
  const rejected = await f.join(0);
  const next = await f.join(1);
  await f.advance(15000);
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
