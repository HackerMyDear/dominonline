import { spawn } from "node:child_process";
import { resolve } from "node:path";
if (process.argv.length > 2)
  throw Error("Fixture dev accepts no extra arguments");
const child = spawn(
  process.execPath,
  [
    resolve("node_modules/wrangler/bin/wrangler.js"),
    "dev",
    "--config",
    "wrangler.test.jsonc",
    "--local",
    "--ip",
    "127.0.0.1",
    "--port",
    "8787",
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
