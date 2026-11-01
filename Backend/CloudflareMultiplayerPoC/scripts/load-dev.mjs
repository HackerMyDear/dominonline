import { existsSync, mkdirSync } from "node:fs";
import { spawn } from "node:child_process";
import { resolve } from "node:path";

if (process.argv.length > 2)
  throw Error("Local load server accepts no extra arguments");
const outputRoot = process.env.DOMINONLINE_TEST_OUTPUT;
if (!outputRoot)
  throw Error("Set DOMINONLINE_TEST_OUTPUT to a new run directory first");
const persistTo = resolve(outputRoot, "load-state");
if (existsSync(persistTo))
  throw Error("Refusing to overwrite existing local load state");
mkdirSync(persistTo, { recursive: true });

const child = spawn(
  process.execPath,
  [
    resolve("node_modules/wrangler/bin/wrangler.js"),
    "dev",
    "--config",
    "wrangler.load.test.jsonc",
    "--local",
    "--ip",
    "127.0.0.1",
    "--port",
    "8787",
    "--persist-to",
    persistTo,
  ],
  {
    stdio: "inherit",
    env: {
      ...process.env,
      DOMINONLINE_LOCAL_FIXTURE_BUILD: "loopback-dev-only",
    },
  },
);
child.on("exit", (code) => process.exit(code ?? 1));
