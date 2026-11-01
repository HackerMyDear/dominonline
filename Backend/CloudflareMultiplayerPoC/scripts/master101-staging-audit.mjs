// Read-only Cloudflare inventory. OAuth is captured only in memory; output is
// restricted to deployment IDs, binding names, hashes and Boolean assertions.
import { spawnSync } from "node:child_process";
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { resolve } from "node:path";
import { createHash } from "node:crypto";
const backend = process.cwd(), config = JSON.parse(readFileSync("wrangler.staging.jsonc", "utf8"));
const output = resolve(process.argv[2] ?? "../../Saved/Master10_1/staging-before.json");
const worker = "dominonline-multiplayer-staging", account = "2626ba6ac36db4e82f6338fb8b4b56d3";
let authorization = "";
const evidence = { utc: new Date().toISOString(), status: "BLOCKED", worker, account, scope: "Read-only staging and pilot inventory; no credentials or private match data recorded" };
try {
  if (config.name !== worker || config.account_id !== account || config.routes.length || config.preview_urls !== false || config.vars.SUPABASE_URL !== "https://hlqwjmijgnodkrzsabpm.supabase.co") throw Error("pins");
  const r = spawnSync(process.execPath, [resolve("node_modules/wrangler/bin/wrangler.js"), "auth", "token", "--json", "--config", "wrangler.staging.jsonc"], {
    cwd: backend, encoding: "utf8", windowsHide: true, timeout: 45000,
    env: { ...process.env, WRANGLER_WRITE_LOGS: "false", WRANGLER_SEND_METRICS: "false", CI: "true", BROWSER: "none" }
  });
  if (r.status !== 0) throw Error("auth");
  const auth = JSON.parse(r.stdout); r.stdout = "";
  if (typeof auth.token !== "string" || !auth.token) throw Error("auth");
  authorization = `Bearer ${auth.token}`; auth.token = "";
  async function get(path) {
    const response = await fetch(`https://api.cloudflare.com/client/v4/accounts/${account}/${path}`, {
      headers: { authorization }, redirect: "error", signal: AbortSignal.timeout(25000)
    });
    const b = await response.json();
    if (!response.ok || b.success !== true) throw Error("inventory");
    return b.result;
  }
  const [deployments, settings, namespaces, pilotDeployments] = await Promise.all([
    get(`workers/scripts/${worker}/deployments`), get(`workers/scripts/${worker}/settings`),
    get("workers/durable_objects/namespaces?per_page=1000"), get("workers/scripts/dominonline-secure-pilot/deployments")
  ]);
  evidence.deployments = deployments.deployments.map(d => ({ id: d.id, createdOn: d.created_on, versions: d.versions }));
  evidence.pilotDeployments = pilotDeployments.deployments.map(d => ({ id: d.id, createdOn: d.created_on, versions: d.versions }));
  evidence.namespaces = namespaces.filter(n => n.script === worker).map(n => ({ id: n.id, class: n.class, script: n.script, sqlite: n.use_sqlite }));
  evidence.bindings = settings.bindings.filter(b => b.type === "durable_object_namespace").map(b => ({ name: b.name, class: b.class_name, namespaceId: b.namespace_id }));
  evidence.secretNames = settings.bindings.filter(b => b.type === "secret_text").map(b => b.name).sort();
  const content = await fetch(`https://api.cloudflare.com/client/v4/accounts/${account}/workers/scripts/${worker}`, {
    headers: { authorization }, redirect: "error", signal: AbortSignal.timeout(25000)
  });
  if (!content.ok) throw Error("content");
  const source = await content.text();
  evidence.remoteBundle = { sha256: createHash("sha256").update(source).digest("hex"),
    lastRoundAllowlistPresent: source.includes("function publicLastRound("),
    roomBrowserPresent: source.includes("/lobby-preview") && source.includes('type: "rooms"'),
    typedProjectionHotfixPresent: source.includes("phantom_expired") && source.includes("Number.isSafeInteger(v)") };
  evidence.namespaceCheck = evidence.namespaces.length === 2 && evidence.namespaces.every(n => n.sqlite === true) &&
    ["MatchDurableObject", "PilotGuard"].every(c => evidence.namespaces.some(n => n.class === c)) &&
    evidence.bindings.length === 2 && evidence.bindings.every(b => evidence.namespaces.some(n => n.id === b.namespaceId && n.class === b.class)) ? "PASS" : "FAIL";
  const health = await fetch("https://dominonline-multiplayer-staging.poslandika.workers.dev/health", { redirect: "error", signal: AbortSignal.timeout(15000) });
  const body = await health.json(); evidence.health = health.status === 200 && body.ok === true && body.protocol === 1 ? "PASS" : "FAIL";
  evidence.authProbes = [];
  for (const auth of [null, "Bearer invalid.master101.fixture"]) {
    const response = await fetch("https://dominonline-multiplayer-staging.poslandika.workers.dev/matches", { method: "POST", headers: auth ? { authorization: auth } : {}, redirect: "error", signal: AbortSignal.timeout(15000) });
    const value = await response.json(); evidence.authProbes.push({ kind: auth ? "invalid_jwt" : "missing_bearer", httpStatus: response.status, status: response.status === 401 && ["unauthenticated", "invalid_token"].includes(value.error) ? "PASS" : "FAIL" });
  }
  evidence.status = evidence.namespaceCheck === "PASS" && evidence.health === "PASS" && evidence.authProbes.every(p => p.status === "PASS") ? "PASS" : "BLOCKED";
} catch { evidence.failureCode = "staging_audit_failed"; }
finally { authorization = ""; }
mkdirSync(resolve(output, ".."), { recursive: true });
writeFileSync(output, JSON.stringify(evidence, null, 2) + "\n");
console.log(JSON.stringify(evidence, null, 2));
process.exitCode = evidence.status === "PASS" ? 0 : 1;
