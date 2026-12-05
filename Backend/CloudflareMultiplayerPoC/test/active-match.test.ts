import assert from "node:assert/strict";
import { before, test } from "node:test";
import { build } from "esbuild";
import { exportJWK, generateKeyPair, SignJWT } from "jose";
import { Miniflare } from "miniflare";
import { pilotBindings, users } from "./pilot-fixtures";

const supabase = "https://active-match-test.supabase.co";
const stranger = "00000000-0000-4000-8000-000000000099";
let script: string;
let tokens: string[];
let strangerToken: string;
let jwk: object;

before(async () => {
  const { privateKey, publicKey } = await generateKeyPair("ES256");
  jwk = {
    ...(await exportJWK(publicKey)),
    alg: "ES256",
    kid: "active-match-test",
  };
  const sign = (sub: string) =>
    new SignJWT({ role: "authenticated" })
      .setSubject(sub)
      .setIssuer(supabase + "/auth/v1")
      .setAudience("authenticated")
      .setProtectedHeader({ alg: "ES256", kid: "active-match-test" })
      .setExpirationTime("1h")
      .sign(privateKey);
  tokens = await Promise.all(users.map(sign));
  strangerToken = await sign(stranger);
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
                return Response.json({ ok: true });
              }
              return super.fetch(request);
            }
          }
          export class TestQueue extends QuickPlayQueue {
            offset = 0;
            now() { return Date.now() + this.offset; }
            async fetch(request) {
              if (new URL(request.url).pathname === "/advance") {
                this.offset += Number(request.headers.get("x-ms"));
                await this.alarm();
                return Response.json({ ok: true });
              }
              return super.fetch(request);
            }
          }
          export default worker;
        `,
      },
      bundle: true,
      format: "esm",
      external: ["cloudflare:workers"],
      write: false,
    })
  ).outputFiles[0].text;
});

async function fixture(options?: {
  bannedUser?: string;
  maxMatches?: number;
}) {
  const mf = new Miniflare({
    modules: true,
    script,
    compatibilityDate: "2026-07-30",
    bindings: {
      ...pilotBindings,
      PILOT_MAX_ACTIVE_MATCHES: String(options?.maxMatches ?? 1),
      SUPABASE_URL: supabase,
      SUPABASE_PUBLISHABLE_KEY: "test-public-key",
      SUPABASE_SERVICE_ROLE_KEY: "test-service-key",
      QUICKPLAY: "on",
      FRIENDS_VS_BOTS: "on",
    },
    durableObjects: {
      MATCHES: { className: "TestMatch", useSQLite: true },
      PILOT_GUARD: { className: "PilotGuard", useSQLite: true },
      QUICKPLAY_QUEUE: { className: "TestQueue", useSQLite: true },
    },
    outboundService: async (request: Request) => {
      const url = new URL(request.url);
      if (url.pathname === "/auth/v1/.well-known/jwks.json")
        return Response.json({ keys: [jwk] });
      if (url.pathname === "/rest/v1/rpc/get_player_access") {
        const { p_user } = (await request.json()) as { p_user: string };
        return Response.json({
          banned: p_user === options?.bannedUser,
          banned_until: null,
          anonymous: false,
          exists: true,
        });
      }
      if (url.pathname === "/rest/v1/rpc/get_quickplay_profile") {
        return Response.json({ rating: 1000, matches: 10, banned: false });
      }
      return new Response(null, { status: 404 });
    },
  });

  async function request(
    userIndex: number,
    path: string,
    body?: object,
    upgrade?: string,
    headers: Record<string, string> = {},
  ) {
    const authToken = userIndex === -1 ? strangerToken : tokens[userIndex];
    return mf.dispatchFetch("https://local" + path, {
      method: body === undefined ? "GET" : "POST",
      headers: {
        Authorization: "Bearer " + authToken,
        "CF-Connecting-IP": "127.0.0.1",
        ...headers,
        ...(upgrade
          ? { Upgrade: "websocket", "X-WebSocket-Ticket": upgrade }
          : {}),
      },
      body: body === undefined ? undefined : JSON.stringify(body),
    });
  }

  const advanceQueue = async (ms: number) => {
    const ns = await mf.getDurableObjectNamespace("QUICKPLAY_QUEUE");
    const r = await ns
      .get(ns.idFromName("quickplay-v1"))
      .fetch("https://internal/advance", { headers: { "x-ms": String(ms) } });
    assert.equal(r.status, 200);
  };

  const advanceMatch = async (id: string, ms: number) => {
    const ns = await mf.getDurableObjectNamespace("MATCHES");
    const r = await ns
      .get(ns.idFromName(id))
      .fetch("https://internal/advance", { headers: { "x-ms": String(ms) } });
    assert.equal(r.status, 200);
  };

  const openSocket = async (userIndex: number, matchId: string) => {
    const ticketResp = await request(userIndex, `/matches/${matchId}/ticket`, {});
    assert.equal(ticketResp.status, 200, await ticketResp.clone().text());
    const { ticket } = (await ticketResp.json()) as { ticket: string };
    const wsResp = await request(
      userIndex,
      `/matches/${matchId}/ws`,
      undefined,
      ticket,
      { "X-Domino-Room-Modes": "1" },
    );
    assert.equal(wsResp.status, 101);
    const ws = wsResp.webSocket!;
    const messages: any[] = [];
    ws.addEventListener("message", (event) => {
      if (typeof event.data === "string" && event.data !== "pong")
        messages.push(JSON.parse(event.data));
    });
    ws.accept();
    const deadline = Date.now() + 3000;
    while (!messages.some((m) => m.type === "snapshot") && Date.now() < deadline) {
      await new Promise((r) => setTimeout(r, 10));
    }
    const snapshot = messages.find((m) => m.type === "snapshot");
    assert.ok(snapshot, "expected initial snapshot");
    return { ws, snapshot };
  };

  return { mf, request, advanceQueue, advanceMatch, openSocket };
}

const actionEnvelope = (action: object, expectedVersion = 0) => ({
  v: 1,
  type: "action",
  moveId: crypto.randomUUID(),
  expectedVersion,
  action,
});

test("GET /my-active-match enforces auth, allowlist, bans, and returns 204 when idle", async (t) => {
  const f = await fixture({ bannedUser: users[2] });
  t.after(() => f.mf.dispose());

  const unauth = await f.mf.dispatchFetch("https://local/my-active-match", {
    headers: { "CF-Connecting-IP": "127.0.0.1" },
  });
  assert.equal(unauth.status, 401);
  assert.equal((await f.request(-1, "/my-active-match")).status, 403);
  const banned = await f.request(2, "/my-active-match");
  assert.equal(banned.status, 403);
  assert.equal(((await banned.json()) as any).error, "player_banned");

  const idle = await f.request(0, "/my-active-match");
  assert.equal(idle.status, 204);
  assert.equal(idle.headers.get("cache-control"), "no-store");
});

test("Quick Play player can discover and rejoin their seat after socket drop; missed joiner gets 204", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());

  const tickets = await Promise.all(
    users.map(async (_, i) =>
      (await (await f.request(i, "/quickplay/join", {})).json()) as any,
    ),
  );
  const found = (await (
    await f.request(1, "/quickplay/status?ticket=" + tickets[1].ticket_id)
  ).json()) as any;
  assert.equal(found.status, "matched");
  const matchId: string = found.room_id;

  // Player 1 connects; players 0, 2, 3 never connect before join deadline.
  const firstConn = await f.openSocket(1, matchId);
  const originalSeat: number = firstConn.snapshot.payload.seat;
  assert.ok(Number.isInteger(originalSeat) && originalSeat >= 0 && originalSeat <= 3);

  // Advance past the 20 s Quick Play join window so the match starts and missing seats become bots.
  await f.advanceMatch(matchId, 20_000);

  // Simulate Android killing player 1's app (socket closes without calling /my-active-match/leave).
  firstConn.ws.close();
  await new Promise((r) => setTimeout(r, 30));

  // Missing human (player 0) was turned into a bot -> must get 204.
  assert.equal((await f.request(0, "/my-active-match")).status, 204);

  // Player 1 still holds their human seat -> GET /my-active-match returns the active match.
  const activeResp = await f.request(1, "/my-active-match");
  assert.equal(activeResp.status, 200, await activeResp.clone().text());
  const active = (await activeResp.json()) as any;
  assert.deepEqual(active, {
    v: 1,
    type: "active_match",
    matchId,
    mode: "quickplay",
    status: "playing",
    seat: originalSeat,
  });

  // Rejoin using the exact client BeginOnlineRoom path: POST /join -> POST /ticket -> GET /ws.
  const rejoin = await f.request(
    1,
    `/matches/${matchId}/join`,
    actionEnvelope({ type: "join_match" }, 0),
  );
  assert.equal(rejoin.status, 200, await rejoin.clone().text());

  const secondConn = await f.openSocket(1, matchId);
  assert.equal(secondConn.snapshot.payload.seat, originalSeat);
  assert.equal(secondConn.snapshot.payload.public.status, "playing");
  assert.ok(secondConn.snapshot.payload.hand.length > 0);
  secondConn.ws.close();
});

test("Friends-vs-Bots players discover and rejoin their seats, and intentional leave clears the banner", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());

  const createResp = await f.request(0, "/matches", { mode: "friends_vs_bots" });
  assert.equal(createResp.status, 200, await createResp.clone().text());
  const { matchId } = (await createResp.json()) as { matchId: string };

  const joinResp = await f.request(
    1,
    `/matches/${matchId}/join`,
    actionEnvelope({ type: "join_match" }, 0),
    undefined,
    { "X-Domino-Expected-Mode": "friends_vs_bots" },
  );
  assert.equal(joinResp.status, 200, await joinResp.clone().text());
  const { stateVersion } = (await joinResp.json()) as { stateVersion: number };

  const startResp = await f.request(
    0,
    `/matches/${matchId}/action`,
    actionEnvelope({ type: "start_match" }, stateVersion),
  );
  assert.equal(startResp.status, 200, await startResp.clone().text());

  // Both humans connect then drop (simulating app kill).
  const hostConn = await f.openSocket(0, matchId);
  const friendConn = await f.openSocket(1, matchId);
  assert.equal(hostConn.snapshot.payload.seat, 0);
  assert.equal(friendConn.snapshot.payload.seat, 2);
  hostConn.ws.close();
  friendConn.ws.close();
  await new Promise((r) => setTimeout(r, 30));

  // Both see their active FvB match.
  const hostActive = (await (await f.request(0, "/my-active-match")).json()) as any;
  const friendActive = (await (await f.request(1, "/my-active-match")).json()) as any;
  assert.deepEqual(hostActive, {
    v: 1,
    type: "active_match",
    matchId,
    mode: "friends_vs_bots",
    status: "playing",
    seat: 0,
  });
  assert.deepEqual(friendActive, {
    v: 1,
    type: "active_match",
    matchId,
    mode: "friends_vs_bots",
    status: "playing",
    seat: 2,
  });

  // Friend rejoins seat 2 using X-Domino-Expected-Mode: friends_vs_bots.
  const friendRejoin = await f.request(
    1,
    `/matches/${matchId}/join`,
    actionEnvelope({ type: "join_match" }, 0),
    undefined,
    { "X-Domino-Expected-Mode": "friends_vs_bots" },
  );
  assert.equal(friendRejoin.status, 200, await friendRejoin.clone().text());
  const friendReturned = await f.openSocket(1, matchId);
  assert.equal(friendReturned.snapshot.payload.seat, 2);
  assert.equal(friendReturned.snapshot.payload.public.mode, "friends_vs_bots");
  assert.deepEqual(friendReturned.snapshot.payload.public.bot_seats, [1, 3]);

  // Host leaves on purpose -> clears only host's active-match record; friend still has theirs.
  const leaveResp = await f.request(0, "/my-active-match/leave", { matchId });
  assert.equal(leaveResp.status, 200);
  assert.deepEqual(await leaveResp.json(), {
    v: 1,
    type: "active_match_left",
    cleared: true,
  });
  assert.equal((await f.request(0, "/my-active-match")).status, 204);
  assert.equal((await f.request(1, "/my-active-match")).status, 200);

  friendReturned.ws.close();
});

test("Dismissing an unstarted lobby via /my-active-match/leave abandons it and frees capacity", async (t) => {
  const f = await fixture({ maxMatches: 1 });
  t.after(() => f.mf.dispose());

  const created = (await (await f.request(0, "/matches", {})).json()) as {
    matchId: string;
  };
  const active = (await (await f.request(0, "/my-active-match")).json()) as any;
  assert.equal(active.matchId, created.matchId);
  assert.equal(active.mode, "online");
  assert.equal(active.status, "waiting");

  const leave = await f.request(0, "/my-active-match/leave", {
    matchId: created.matchId,
  });
  assert.equal(leave.status, 200);
  assert.equal((await f.request(0, "/my-active-match")).status, 204);

  // Capacity is immediately released (maxMatches = 1) so another player can create a room.
  const next = await f.request(1, "/matches", {});
  assert.equal(next.status, 200, await next.clone().text());
});

test("Online room lobby leave_match clears only the leaver's active match", async (t) => {
  const f = await fixture();
  t.after(() => f.mf.dispose());

  const { matchId } = (await (await f.request(0, "/matches", {})).json()) as {
    matchId: string;
  };
  const join = await f.request(
    1,
    `/matches/${matchId}/join`,
    actionEnvelope({ type: "join_match" }, 0),
  );
  assert.equal(join.status, 200);
  const { stateVersion } = (await join.json()) as { stateVersion: number };

  assert.equal((await f.request(0, "/my-active-match")).status, 200);
  assert.equal((await f.request(1, "/my-active-match")).status, 200);

  const leave = await f.request(
    1,
    `/matches/${matchId}/action`,
    actionEnvelope({ type: "leave_match" }, stateVersion),
  );
  assert.equal(leave.status, 200);

  assert.equal((await f.request(1, "/my-active-match")).status, 204);
  assert.equal((await f.request(0, "/my-active-match")).status, 200);
});
