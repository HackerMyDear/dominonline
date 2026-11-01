// Read-only local preparation. Does not invoke Wrangler, authenticate or deploy.
import { readFileSync } from "node:fs";
import assert from "node:assert/strict";
import { checkConfig } from "./pilot-build-check.mjs";

const config = JSON.parse(readFileSync("wrangler.staging.jsonc", "utf8"));
assert.equal(config.name, "dominonline-multiplayer-staging");
assert.match(config.account_id ?? "", /^[0-9a-f]{32}$/);
assert.equal(config.workers_dev, false);
assert.equal(config.preview_urls, false);
assert.deepEqual(config.routes, []);
assert(config.durable_objects.bindings.every(b => !b.script_name && !b.environment));
assert.deepEqual(config.migrations.map(m => m.tag), ["v1", "v2-pilot-guard"]);
assert.equal(config.vars.PILOT_MAX_ACTIVE_MATCHES, "1");
const bundle = await checkConfig("wrangler.staging.jsonc");
console.log(JSON.stringify({
  status: "PASS", scope: "local staging separation and fixture-free bundle only",
  deployment: "NOT TESTED", activation: "BLOCKED",
  blockers: ["Verified isolated staging auth project and provider acceptance",
    "Staging secrets and real identities", "Reviewed HTTPS route and client compile-time pin"],
  ...bundle
}, null, 2));
