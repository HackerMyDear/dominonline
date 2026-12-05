import test, { before, after } from "node:test";
import assert from "node:assert/strict";
import { Miniflare, createFetchMock } from "miniflare";
import { build } from "esbuild";
import { fileURLToPath } from "node:url";
import { generateKeyPair, exportJWK, SignJWT } from "jose";
import { pilotBindings } from "./pilot-fixtures";
let mf: Miniflare, privateKey: CryptoKey;
const authUrl = "https://gateway-phase2.supabase.co",
  users = [1, 2].map(
    (i) => `00000000-0000-4000-8000-${i.toString().padStart(12, "0")}`,
  );
async function token(user = users[0], expired = false) {
  return new SignJWT({ sub: user, role: "authenticated",user_metadata:{display_name:user===users[0]?"QA sahib":"QA qonaq"} })
    .setProtectedHeader({ alg: "ES256", kid: "isolated-phase2" })
    .setIssuer(authUrl + "/auth/v1")
    .setAudience("authenticated")
    .setExpirationTime(expired ? 1 : Math.floor(Date.now() / 1000) + 3600)
    .sign(privateKey);
}
before(async () => {
  const pair = await generateKeyPair("ES256");
  privateKey = pair.privateKey;
  const jwk = {
    ...(await exportJWK(pair.publicKey)),
    alg: "ES256",
    kid: "isolated-phase2",
  };
  const mock = createFetchMock();
  mock.disableNetConnect();
  mock
    .get(authUrl)
    .intercept({ path: "/auth/v1/.well-known/jwks.json" })
    .reply(
      200,
      { keys: [jwk] },
      {
        headers: {
          "CF-Connecting-IP": "127.0.0.1",
          "content-type": "application/json",
        },
      },
    )
    .persist();
  const compiled = await build({
    entryPoints: [fileURLToPath(new URL("../src/worker.ts", import.meta.url))],
    bundle: true,
    format: "esm",
    platform: "browser",
    external: ["cloudflare:workers"],
    write: false,
  });
  mf = new Miniflare({
    modules: true,
    script: compiled.outputFiles[0].text,
    compatibilityDate: "2026-07-30",
    bindings: {
      SUPABASE_URL: authUrl,
      SUPABASE_PUBLISHABLE_KEY: "isolated-public-key",
      ...pilotBindings,
    },
    durableObjects: {
      MATCHES: { className: "MatchDurableObject", useSQLite: true },
      PILOT_GUARD: { className: "PilotGuard", useSQLite: true },
    },
    fetchMock: mock,
  });
  await mf.ready;
});
after(async () => mf?.dispose());
test("production rejects HTTP admission and WS upgrade without allocating rooms or trusting forwarded scheme", async () => {
  const credential = await token();
  for (const [path, method] of [["/matches", "POST"], ["/health", "GET"],
    [`/matches/${"a".repeat(32)}/ws`, "GET"]]) {
    const response = await mf.dispatchFetch(`http://local${path}`, {
      method,
      headers: { Authorization: `Bearer ${credential}`, "CF-Connecting-IP": "127.0.0.1",
        "X-Forwarded-Proto": "https", ...(path.endsWith("/ws") ? { Upgrade: "websocket" } : {}) },
      ...(method === "POST" ? { body: "{}" } : {}),
    });
    assert.equal(response.status, 403);
    // Miniflare's rejected-upgrade response has no ordinary HTTP body lifetime.
    // Keep its handshake rejection separate from HTTP response-body checks.
    if (!path.endsWith("/ws"))
      assert.deepEqual(await response.json(), { error: "https_required" });
    assert.equal(response.headers.get("location"), null);
  }
  // No room was allocated: the existing HTTPS admission test below must still
  // create its room within the unchanged global one-room limit.
});
test("native loopback TLS adapter retains real JWT verification and refuses external hosts", async () => {
  const pair = await generateKeyPair("ES256");
  const mock = createFetchMock();
  mock.disableNetConnect();
  mock.get(authUrl).intercept({ path: "/auth/v1/.well-known/jwks.json" }).reply(200,
    { keys: [{ ...(await exportJWK(pair.publicKey)), alg: "ES256", kid: "local-adapter" }] },
    { headers: { "content-type": "application/json" } }).persist();
  const credential = await new SignJWT({ sub: users[0], role: "authenticated" })
    .setProtectedHeader({ alg: "ES256", kid: "local-adapter" }).setIssuer(authUrl + "/auth/v1")
    .setAudience("authenticated").setExpirationTime("5m").sign(pair.privateKey);
  const adapter = await build({
    entryPoints: [fileURLToPath(new URL("./local-https-worker.ts", import.meta.url))],
    bundle: true, format: "esm", platform: "browser", external: ["cloudflare:workers"], write: false,
  });
  const local = new Miniflare({
    modules: true, script: adapter.outputFiles[0].text, compatibilityDate: "2026-07-30", fetchMock: mock,
    bindings: { ...pilotBindings, SUPABASE_URL: authUrl, SUPABASE_PUBLISHABLE_KEY: "isolated-public-key" },
    durableObjects: { MATCHES: { className: "MatchDurableObject", useSQLite: true }, PILOT_GUARD: { className: "PilotGuard", useSQLite: true } },
  });
  try {
    const health = await local.dispatchFetch("http://127.0.0.1/health");
    assert.equal(health.status, 200);
    const anonymous = await local.dispatchFetch("http://127.0.0.1/matches", {
      method: "POST", headers: { "CF-Connecting-IP": "127.0.0.1" },
    });
    assert.equal(anonymous.status, 401);
    const headers = { Authorization: `Bearer ${credential}`, "CF-Connecting-IP": "127.0.0.1" };
    const room = await local.dispatchFetch("http://127.0.0.1/matches", { method: "POST", headers });
    assert.equal(room.status, 200);
    const id = ((await room.json()) as any).matchId;
    const ticket = await local.dispatchFetch(`http://127.0.0.1/matches/${id}/ticket`, { method: "POST", headers });
    assert.equal(ticket.status, 200);
    const issued = (await ticket.json()) as any;
    const upgrade = await local.dispatchFetch(`http://127.0.0.1/matches/${id}/ws`, {
      headers: { ...headers, Upgrade: "websocket", "X-WebSocket-Ticket": issued.ticket },
    });
    assert.equal(upgrade.status, 101);
    upgrade.webSocket!.accept();
    upgrade.webSocket!.close(1000);
    const external = await local.dispatchFetch("https://external.invalid/health");
    assert.equal(external.status, 403);
  } finally { await local.dispose(); }
});
test("production entrypoint rejects anonymous requests, expired JWT and unsigned seat headers", async () => {
  const unauth = await mf.dispatchFetch("https://local/matches", {
    method: "POST",
    headers: { "CF-Connecting-IP": "127.0.0.1", "x-user": users[0] },
  });
  assert.equal(unauth.status, 401);
  const ws = await mf.dispatchFetch(
    `https://local/matches/${"a".repeat(32)}/ws`,
    { headers: { "CF-Connecting-IP": "127.0.0.1", Upgrade: "websocket" } },
  );
  assert.equal(ws.status, 401);
  const exp = await mf.dispatchFetch("https://local/matches", {
    method: "POST",
    headers: {
      "CF-Connecting-IP": "127.0.0.1",
      Authorization: `Bearer ${await token(users[0], true)}`,
    },
  });
  assert.equal(exp.status, 401);
});
test("production entrypoint verifies a local ES256 JWT before membership and ticketed websocket access", async () => {
  const t0 = await token(),
    t1 = await token(users[1]);
  const r = await mf.dispatchFetch("https://local/matches", {
    method: "POST",
    headers: { "CF-Connecting-IP": "127.0.0.1", Authorization: `Bearer ${t0}` },
  });
  assert.equal(r.status, 200);
  const c = (await r.json()) as any,
    id = c.matchId;
  const unauthorized = await mf.dispatchFetch(
    `https://local/matches/${id}/snapshot`,
    {
      headers: {
        "CF-Connecting-IP": "127.0.0.1",
        Authorization: `Bearer ${t1}`,
      },
    },
  );
  assert.equal(unauthorized.status, 403);
  const spectatorResponse = await mf.dispatchFetch(`https://local/matches/${id}/ticket`, {
    method: "POST", headers: { "CF-Connecting-IP": "127.0.0.1", Authorization: `Bearer ${t1}`, "X-Domino-Spectate": "1" },
  });
  assert.equal(spectatorResponse.status, 200);
  const spectatorTicket = await spectatorResponse.json() as any;
  assert.equal(spectatorTicket.spectator, true, "Worker forwards the spectate header without joining");
  const spectated = await mf.dispatchFetch(`https://local/matches/${id}/ws`, {
    headers: { "CF-Connecting-IP": "127.0.0.1", Authorization: `Bearer ${t1}`, Upgrade: "websocket", "X-WebSocket-Ticket": spectatorTicket.ticket },
  });
  assert.equal(spectated.status, 101, "spectator ticket carries permission without another spectate header");
  spectated.webSocket!.accept();
  spectated.webSocket!.close(1000);
  const ticket = (await (
    await mf.dispatchFetch(`https://local/matches/${id}/ticket`, {
      method: "POST",
      headers: {
        "CF-Connecting-IP": "127.0.0.1",
        Authorization: `Bearer ${t0}`,
        "X-Domino-Table-Props": "1",
      },
    })
  ).json()) as any;
  assert.equal(ticket.tableProps, true);
  const stolen = await mf.dispatchFetch(`https://local/matches/${id}/ws`, {
    headers: {
      "CF-Connecting-IP": "127.0.0.1",
      Upgrade: "websocket",
      "X-WebSocket-Ticket": ticket.ticket,
      Authorization: `Bearer ${t1}`,
    },
  });
  assert.equal(stolen.status, 401);
  const upgrade = await mf.dispatchFetch(`https://local/matches/${id}/ws`, {
    headers: {
      "CF-Connecting-IP": "127.0.0.1",
      Upgrade: "websocket",
      "X-WebSocket-Ticket": ticket.ticket,
      Authorization: `Bearer ${t0}`,
      "x-user": users[1],
    },
  });
  assert.equal(upgrade.status, 101);
  const ws = upgrade.webSocket!;
  const first = new Promise<any>((resolve, reject) => {
    const timeout = setTimeout(
      () => reject(Error("initial snapshot timeout")),
      4000,
    );
    ws.addEventListener(
      "message",
      (e) => {
        clearTimeout(timeout);
        resolve(JSON.parse(String(e.data)));
      },
      { once: true },
    );
  });
  ws.accept();
  const snapshot = await first;
  assert.deepEqual(snapshot.payload.hand, []);
  assert.equal(snapshot.payload.seat, null);
  assert(!JSON.stringify(snapshot).includes("userId"));
  assert.equal(snapshot.payload.public.players[0].displayName,"QA sahib");
  ws.close();
  const post=async(endpoint:string,auth:string,envelope:unknown)=>mf.dispatchFetch(`https://local/matches/${id}/${endpoint}`,{
    method:"POST",headers:{"CF-Connecting-IP":"127.0.0.1",Authorization:`Bearer ${auth}`,"content-type":"application/json"},body:JSON.stringify(envelope)
  });
  const action=(type:string,extra:Record<string,unknown>={})=>({v:1,type:"action",moveId:crypto.randomUUID(),expectedVersion:0,action:{type,...extra}});
  const seat=await post("action",t0,action("select_seat",{seat:0}));assert.equal(seat.status,200);assert.equal((await seat.json() as any).stateVersion,1);
  const join=action("join_match");
  const malformed=await post("join",t1,action("start_match",{target:3}));assert.equal(malformed.status,400);
  const expiredJoin=await post("join",await token(users[1],true),join);assert.equal(expiredJoin.status,401);
  const joined=await post("join",t1,join);assert.equal(joined.status,200);assert.equal((await joined.json() as any).stateVersion,2);
  const duplicate=await post("join",t1,join);assert.equal(duplicate.status,200);assert.equal((await duplicate.json() as any).duplicate,true);
  const resume=action("join_match");
  const resumed=await post("join",t1,resume);assert.equal(resumed.status,200);assert.equal((await resumed.json() as any).stateVersion,2);
  const resumeRetry=await post("join",t1,resume);assert.equal(resumeRetry.status,200);assert.equal((await resumeRetry.json() as any).duplicate,true);
  const conflict=await post("action",t1,{...resume,action:{type:"select_seat",seat:1}});assert.equal(conflict.status,400);assert.equal((await conflict.json() as any).error,"move_id_conflict");
  const staleGameplay=await post("action",t0,action("set_ready",{ready:true}));assert.equal(staleGameplay.status,409);
});
