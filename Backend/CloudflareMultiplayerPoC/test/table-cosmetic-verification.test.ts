import test from "node:test";
import assert from "node:assert/strict";
import { Miniflare, createFetchMock } from "miniflare";
import { build } from "esbuild";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
import { createMatch } from "../src/match/MatchEngine";
import { users, pilotBindings } from "./pilot-fixtures";

async function waitFor(predicate: () => boolean) {
  const until = Date.now() + 10000;
  while (!predicate()) {
    if (Date.now() > until) throw Error("cosmetic condition timed out");
    await new Promise(resolve => setTimeout(resolve, 10));
  }
}

test("table cosmetic ownership and paid receipts are enforced without breaking gameplay", async t => {
  const compiled = await build({ entryPoints: [fileURLToPath(new URL("./verification-worker.ts", import.meta.url))],
    bundle: true, format: "esm", platform: "browser", external: ["cloudflare:workers"], write: false });
  const mock = createFetchMock();
  mock.disableNetConnect();
  const origin = "https://cosmetics-fixture.supabase.co";
  const pool = mock.get(origin);
  const id = "b".repeat(32);
  let mode: "owned" | "unowned" | "error" | "timeout" = "owned";
  let paid: unknown = true;
  let giftCalls = 0;
  const requests: Promise<{ path: string; body: any; headers: any }>[] = [];
  const record = (path: string, options: any) => requests.push(new Response(options.body).json()
    .then(body => ({ path, body, headers: options.headers })));
  pool.intercept({ path: "/rest/v1/rpc/sync_social_match_roster", method: "POST" }).reply(200,
    { match_id: "bbbbbbbb-bbbb-bbbb-bbbb-bbbbbbbbbbbb", active: true,
      expires_at: new Date(Date.now() + 3600000).toISOString() }).persist();
  const propResponder = pool.intercept({ path: "/rest/v1/rpc/verify_table_props", method: "POST" }).reply(options => {
    record("props", options);
    return { statusCode: mode === "error" ? 503 : 200,
      data: mode === "owned" ? ["drink_classic_tea", "prop_hookah_royal"] : [] };
  }).persist();
  const giftResponder = pool.intercept({ path: "/rest/v1/rpc/verify_table_gift", method: "POST" }).reply(options => {
    giftCalls++;
    record("gift", options);
    return { statusCode: mode === "error" ? 503 : 200, data: JSON.stringify(paid) };
  }).persist();
  const mf = new Miniflare({ modules: true, script: compiled.outputFiles[0].text,
    compatibilityDate: "2026-07-30", fetchMock: mock,
    bindings: { ...pilotBindings, SUPABASE_URL: origin, SUPABASE_SERVICE_ROLE_KEY: "sb_secret_fixture" },
    durableObjects: { MATCHES: { className: "VerificationMatch", useSQLite: true },
      PILOT_GUARD: { className: "VerificationGuard", useSQLite: true } } });
  const call = (path: string, body?: unknown, user = users[0]) => mf.dispatchFetch("https://internal" + path, {
    method: body === undefined ? "GET" : "POST",
    headers: { "x-test-id": id, "x-match": id, "x-user": user, "x-exp": String(Date.now() + 3600000) },
    body: body === undefined ? undefined : JSON.stringify(body),
  });
  const sockets: any[] = [];
  const connect = async (user: string) => {
    const ticket = await (await call("/ticket", {}, user)).json() as any;
    const WS = createRequire(import.meta.url)("ws");
    const ws = new WS((await mf.ready).origin.replace(/^http/, "ws") + "/ws", {
      headers: { "x-test-id": id, "x-user": user, "x-exp": String(Date.now() + 3600000),
        "X-WebSocket-Ticket": ticket.ticket, "X-Domino-Table-Props": "1" },
    });
    sockets.push(ws);
    const messages: any[] = [];
    ws.on("message", (raw: Buffer) => messages.push(JSON.parse(String(raw))));
    ws.on("error", () => {});
    await waitFor(() => messages.some(x => x.type === "snapshot"));
    ws.send(JSON.stringify({ v: 1, type: "social_hello" }));
    await waitFor(() => messages.some(x => x.type === "social_state" && x.giftsEnabled));
    return { ws, messages };
  };
  try {
    const m = createMatch(id, users[0], Date.now());
    m.players = users.map((userId, seat) => ({ userId, seat, ready: true }));
    m.status = "playing"; m.deadline = Date.now() + 120000;
    assert.equal((await call("/__test/seed", m)).status, 200);
    const sender = await connect(users[0]), observer = await connect(users[1]);
    const inspect = async () => (await (await call("/__test/inspect")).json()) as any;
    const props = { drink: "drink_classic_tea", snack: "snack_nuts", hookah: "prop_hookah_royal" };
    const assign = () => call("/action", { v: 1, type: "action", moveId: crypto.randomUUID(),
      expectedVersion: m.version, action: { type: "set_table_props", tableProps: props } });
    await t.test("owned props stay in their slots and unowned props become empty with an ACK", async () => {
      const response = await assign();
      assert.equal(response.status, 200);
      assert.equal((await response.json() as any).type, "ack");
      assert.deepEqual((await inspect()).state.players[0].tableProps,
        { drink: "drink_classic_tea", snack: "", hookah: "prop_hookah_royal" });
      assert.deepEqual((await Promise.all(requests)).find(r => r.path === "props")?.body,
        { p_user: users[0], p_keys: ["drink_classic_tea", "snack_nuts", "prop_hookah_royal"] });
    });
    await t.test("WebSocket assignment clears unowned props without changing gameplay", async () => {
      mode = "unowned";
      const before = await inspect();
      const count = observer.messages.length;
      sender.ws.send(JSON.stringify({ v: 1, type: "action", moveId: crypto.randomUUID(), expectedVersion: m.version,
        action: { type: "set_table_props", tableProps: props } }));
      await waitFor(() => observer.messages.slice(count).some(x => x.type === "private_snapshot"));
      const after = await inspect();
      assert.equal(after.state.players[0].tableProps, undefined);
      assert.equal(after.state.version, before.state.version);
      assert.equal(after.state.deadline, before.state.deadline);
      assert.equal(after.requests, before.requests);
    });
    await t.test("Supabase prop failure clears slots and still accepts the assignment", async () => {
      mode = "owned"; await (await assign()).text();
      mode = "error";
      assert.equal((await assign()).status, 200);
      assert.equal((await inspect()).state.players[0].tableProps, undefined);
    });
    await t.test("a delayed ownership check cannot restore props after a newer clear", async () => {
      mode = "owned";
      propResponder.delay(300);
      const count = requests.length;
      const older = assign();
      await waitFor(() => requests.length > count);
      const clear = await call("/action", { v: 1, type: "action", moveId: crypto.randomUUID(),
        expectedVersion: m.version, action: { type: "set_table_props", tableProps: {} } });
      assert.equal(clear.status, 200);
      assert.equal((await older).status, 200);
      assert.equal((await inspect()).state.players[0].tableProps, undefined);
      propResponder.delay(1);
    });
    const gift = (n: number, itemKey = "drink_lemon_tea") => ({ v: 1, type: "social", social: {
      type: "table_gift", eventId: `${String(n).padStart(8, "0")}-1111-4111-8111-111111111111`, toSeat: 1, itemKey } });
    const sendAndSnapshot = async (message: unknown) => {
      await new Promise(resolve => setTimeout(resolve, 1100)); // Stay outside the real per-second admission limit.
      const count = sender.messages.filter(x => x.type === "snapshot").length;
      sender.ws.send(JSON.stringify(message));
      sender.ws.send(JSON.stringify({ v: 1, type: "get_snapshot" }));
      await waitFor(() => sender.messages.filter(x => x.type === "snapshot").length > count);
    };
    await t.test("unverified, malformed and failed gift checks never broadcast or persist a gift", async () => {
      for (const [n, answer, failure] of [[1, false, false], [2, "true", false], [3, true, true]] as const) {
        paid = answer; mode = failure ? "error" : "owned";
        const message = gift(n), before = await inspect();
        await sendAndSnapshot(message);
        await waitFor(() => giftCalls >= n);
        // Allow the immediate mock RPC to resume before checking absence of delivery.
        await new Promise(resolve => setTimeout(resolve, 100));
        assert.ok(!observer.messages.some(x => x.social?.eventId === message.social.eventId));
        assert.ok(!sender.messages.some(x => x.social?.eventId === message.social.eventId));
        assert.equal(observer.messages.filter(x => x.type === "social_state").at(-1).seats[1].giftedDrinkKey, "");
        assert.deepEqual((await inspect()).state, before.state);
      }
    });
    await t.test("verified gift broadcasts and caches only the sender, receipt and item tuple", async () => {
      mode = "owned"; paid = true;
      const message = gift(4);
      await sendAndSnapshot(message);
      await waitFor(() => observer.messages.some(x => x.social?.eventId === message.social.eventId));
      assert.deepEqual((await Promise.all(requests)).filter(r => r.path === "gift").at(-1)?.body,
        { p_sender: users[0], p_event: message.social.eventId, p_item_key: "drink_lemon_tea" });
      const calls = giftCalls;
      mode = "error";
      await sendAndSnapshot(message);
      await waitFor(() => sender.messages.filter(x => x.social?.eventId === message.social.eventId).length === 2);
      assert.equal(giftCalls, calls);
      assert.equal(observer.messages.filter(x => x.social?.eventId === message.social.eventId).length, 1);
    });
    await t.test("gift timeout fails closed while snapshot processing continues", async () => {
      mode = "owned"; paid = true;
      giftResponder.delay(4000);
      const message = gift(5), before = await inspect();
      await sendAndSnapshot(message);
      await new Promise(resolve => setTimeout(resolve, 4200));
      assert.ok(!observer.messages.some(x => x.social?.eventId === message.social.eventId));
      assert.ok(!sender.messages.some(x => x.social?.eventId === message.social.eventId));
      assert.deepEqual((await inspect()).state, before.state);
    });
  } finally {
    for (const ws of sockets) ws.terminate();
    await mf.dispose();
  }
});
