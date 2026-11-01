import { readFileSync } from "node:fs";
import { build } from "esbuild";
import { resolve } from "node:path";
import { fileURLToPath } from "node:url";
export async function checkConfig(path) {
  const config = JSON.parse(readFileSync(path, "utf8"));
  if (
    config.main !== "src/worker.ts" ||
    config.vars?.PILOT_ENABLED !== undefined ||
    config.vars?.PILOT_ALLOWLIST !== undefined ||
    config.vars?.PILOT_IP_HASH_KEY !== undefined ||
    config.vars?.LOCAL_DIAGNOSTICS !== undefined
  )
    throw Error(
      "Production config must use src/worker.ts and secret-only enable/allowlist/IP key; absent enable is disabled, no local diagnostics",
    );
  const bindings = config.durable_objects?.bindings ?? [];
  if (
    !bindings.some(
      (b) => b.name === "MATCHES" && b.class_name === "MatchDurableObject",
    ) ||
    !bindings.some(
      (b) => b.name === "PILOT_GUARD" && b.class_name === "PilotGuard",
    )
  )
    throw Error("Missing production DO bindings");
  if (config.observability?.enabled !== false)
    throw Error(
      "Raw observability must be disabled for pilot credentials/privacy",
    );
  const result = await build({
    entryPoints: [resolve("src/worker.ts")],
    bundle: true,
    format: "esm",
    platform: "browser",
    external: ["cloudflare:workers"],
    write: false,
    metafile: true,
  });
  if (Object.keys(result.metafile.inputs).some((p) => /(^|\/)test\//.test(p)))
    throw Error("Production dependency graph imports a test fixture");
  if (
    /__test\/|x-test-user|fixture-only-public-key|local match diagnostic/.test(
      result.outputFiles[0].text,
    )
  )
    throw Error("Production bundle contains a test bypass/diagnostic marker");
  return {
    productionEntry: config.main,
    testImports: 0,
    bundleBytes: result.outputFiles[0].contents.length,
  };
}
if (
  process.argv[1] &&
  resolve(process.argv[1]) === resolve(fileURLToPath(import.meta.url))
) {
  console.log(
    JSON.stringify(await checkConfig(process.argv[2] ?? "wrangler.jsonc")),
  );
}
