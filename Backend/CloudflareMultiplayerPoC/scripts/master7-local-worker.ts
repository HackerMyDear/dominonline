// MASTER7 rerun of the native authenticated Worker contract, including result-not-ready rejection.
// Explicit local-only Unreal transport contract. Never used by wrangler deploy.
import { Miniflare, createFetchMock } from "miniflare";
import { build } from "esbuild";
import { spawn, spawnSync } from "node:child_process";
import { mkdirSync, existsSync, readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { resolve, join } from "node:path";
import assert from "node:assert/strict";
import { pilotBindings, users } from "../test/pilot-fixtures";
import { canPlace } from "../src/match/DominoRules";
import { generateKeyPair, exportJWK, SignJWT } from "jose";

if (process.argv.length > 2)
  throw Error("This local fixture accepts no arguments");
const project = resolve(fileURLToPath(new URL("../../..", import.meta.url)));
const active = spawnSync(
  "powershell.exe",
  [
    "-NoProfile",
    "-Command",
    "(@(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue)).Count",
  ],
  { encoding: "utf8", windowsHide: true },
);
assert.equal(active.status, 0, "Cannot inspect local Unreal process count");
assert.equal(
  Number(active.stdout.trim()),
  0,
  "Run this contract separately from Unreal multi-process QA; a fifth instance exceeded this host's commit budget.",
);
const output = join(
  project,
  "Saved",
  "Master7",
  "Worker-" + crypto.randomUUID(),
);
mkdirSync(output, { recursive: true });
const script = (
  await build({
    entryPoints: [fileURLToPath(new URL("../test/local-https-worker.ts", import.meta.url))],
    bundle: true,
    format: "esm",
    platform: "browser",
    external: ["cloudflare:workers"],
    write: false,
  })
).outputFiles[0].text;
const mock = createFetchMock();
mock.disableNetConnect();
const authUrl = "https://master6-isolated.supabase.co";
const pair = await generateKeyPair("ES256");
const jwk = {
  ...(await exportJWK(pair.publicKey)),
  alg: "ES256",
  kid: "master6-local-only",
};
mock
  .get(authUrl)
  .intercept({ path: "/auth/v1/.well-known/jwks.json" })
  .reply(
    200,
    { keys: [jwk] },
    { headers: { "content-type": "application/json" } },
  )
  .persist();
const tokens = await Promise.all(
  users.map((user) =>
    new SignJWT({ sub: user, role: "authenticated" })
      .setProtectedHeader({ alg: "ES256", kid: jwk.kid })
      .setIssuer(authUrl + "/auth/v1")
      .setAudience("authenticated")
      .setExpirationTime(Math.floor(Date.now() / 1000) + 600)
      .sign(pair.privateKey),
  ),
);
let mf: Miniflare | undefined = new Miniflare({
  host: "127.0.0.1",
  port: 18786,
  modules: true,
  script,
  compatibilityDate: "2026-07-30",
  bindings: {
    ...pilotBindings,
    SUPABASE_URL: authUrl,
    SUPABASE_PUBLISHABLE_KEY: "fixture-only-public-key",
  },
  fetchMock: mock,
  durableObjects: {
    MATCHES: { className: "MatchDurableObject", useSQLite: true },
    PILOT_GUARD: { className: "PilotGuard", useSQLite: true },
  },
});
await mf.ready;
writeFileSync(
  join(output, "lifecycle.jsonl"),
  JSON.stringify({
    utc: new Date().toISOString(),
    event: "worker_ready",
    peer: "http://127.0.0.1:18786",
  }) + "\n",
);
const editor =
  "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe";
const child = spawn(
  editor,
  [
    join(project, "Dominonline.uproject"),
    "-game",
    "-NullRHI",
    "-unattended",
    "-nosound",
    "-nop4",
    "-nosplash",
    "-NoAutoSave",
    "-DominoMaster6Worker",
    `-DominoMaster6Root=${output}`,
    "-ExecCmds=Automation RunTests ^Dominonline.Master6.Worker.Contract$",
    "-TestExit=Automation Test Queue Empty",
    `-ReportExportPath=${join(output, "Automation")}`,
    `-abslog=${join(output, "native.log")}`,
  ],
  {
    cwd: project,
    windowsHide: true,
    stdio: "ignore",
    env: { ...process.env, DOMINONLINE_MASTER6_TOKEN: tokens[0] },
  },
);
const exited = new Promise<number | null>((r) => child.once("exit", r));
let didExit = false;
child.once("exit", () => (didExit = true));
const deadline = Date.now() + 180000;
const wait = async (predicate: () => boolean) => {
  while (!predicate()) {
    if (didExit)
      throw Error(
        "Unreal exited before contract completed; inspect native.log",
      );
    if (Date.now() > deadline) throw Error("Local contract timeout");
    await new Promise((r) => setTimeout(r, 50));
  }
};
const base = "http://127.0.0.1:18786";
async function api(path: string, user: string, body?: unknown) {
  const response = await fetch(base + path, {
    method: body === undefined ? "GET" : "POST",
    headers: {
      "CF-Connecting-IP": "127.0.0.1",
      Authorization: "Bearer " + tokens[users.indexOf(user)],
      ...(body === undefined ? {} : { "content-type": "application/json" }),
    },
    body: body === undefined ? undefined : JSON.stringify(body),
  });
  const payload = (await response.json()) as any;
  assert.equal(
    response.status,
    200,
    `local fixture ${path}: ${response.status} ${String(payload.error ?? "")}`,
  );
  return payload;
}
try {
  await wait(() => existsSync(join(output, "created.json")));
  const { matchId } = JSON.parse(
    readFileSync(join(output, "created.json"), "utf8").replace(/^\uFEFF/, ""),
  );
  let version = 0;
  async function action(user: string, data: any) {
    const r = await api(`/matches/${matchId}/action`, user, {
      v: 1,
      type: "action",
      moveId: crypto.randomUUID(),
      expectedVersion: version,
      action: data,
    });
    version = r.stateVersion;
  }
  for (let seat = 0; seat < 4; seat++) {
    if (seat) await action(users[seat], { type: "join_match" });
    await action(users[seat], { type: "select_seat", seat });
    await action(users[seat], { type: "set_ready", ready: true });
  }
  await action(users[0], { type: "start_match", target: 3 });
  for (let count = 0; count < 12; count++) {
    const snapshot = await api(`/matches/${matchId}/snapshot`, users[0]);
    const p = snapshot.payload.public;
    const nativeHasMove = snapshot.payload.hand.some((tile: number) =>
      p.opening
        ? p.requiredDouble === null || tile === p.requiredDouble * 8
        : canPlace(p.board, tile, "left") || canPlace(p.board, tile, "right"),
    );
    if (p.turn === 0 && nativeHasMove) {
      writeFileSync(
        join(output, "setup.json"),
        JSON.stringify({
          hand: snapshot.payload.hand,
          version: snapshot.stateVersion,
          public: p,
        }),
      );
      break;
    }
    const own = await api(`/matches/${matchId}/snapshot`, users[p.turn]);
    const id = own.payload.hand.find((tile: number) =>
      p.opening
        ? tile === p.requiredDouble * 8
        : canPlace(p.board, tile, "left") || canPlace(p.board, tile, "right"),
    );
    await action(
      users[p.turn],
      id === undefined
        ? { type: "pass_turn" }
        : {
            type: "play_tile",
            tileId: id,
            side: p.opening || canPlace(p.board, id, "left") ? "left" : "right",
          },
    );
  }
  assert.ok(
    existsSync(join(output, "setup.json")),
    "No native own turn reached",
  );
  await wait(() => existsSync(join(output, "stop-worker")));
  await mf.dispose();
  mf = undefined;
  writeFileSync(
    join(output, "worker-stopped.json"),
    JSON.stringify({
      utc: new Date().toISOString(),
      event: "actual_workerd_disposed",
    }),
  );
  await wait(() => didExit);
  assert.equal(await exited, 0, "Unreal test exit status");
  const report = JSON.parse(
    readFileSync(join(output, "Automation", "index.json"), "utf8").replace(
      /^\uFEFF/,
      "",
    ),
  );
  assert.equal(report.succeeded, 1);
  assert.equal(report.failed, 0);
  const summary = JSON.parse(
    readFileSync(join(output, "native-summary.json"), "utf8").replace(
      /^\uFEFF/,
      "",
    ),
  );
  console.log(JSON.stringify({ ...summary, evidence: output }, null, 2));
} finally {
  if (mf) await mf.dispose();
  if (!didExit) {
    child.kill();
    await exited;
  }
}
