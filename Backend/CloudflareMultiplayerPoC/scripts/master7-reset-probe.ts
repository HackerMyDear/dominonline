// Local workerd HTTP lifecycle probe; contains no game/auth services.
import { Miniflare } from "miniflare";
import { mkdirSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";
import { tracedFetch } from "../test/lifecycle-trace";
const output = resolve("../../Saved/Master7");
mkdirSync(output, { recursive: true });
const mf = new Miniflare({
  host: "127.0.0.1",
  modules: true,
  compatibilityDate: "2026-07-30",
  durableObjects: { PROBE: { className: "ProbeObject", useSQLite: true } },
  script: `import {DurableObject} from 'cloudflare:workers';
  export class ProbeObject extends DurableObject {async fetch(r){if(new URL(r.url).pathname.endsWith('/drain'))await r.arrayBuffer();return Response.json({error:'disabled'},{status:503});}}
  export default {async fetch(r,e){if(new URL(r.url).pathname.startsWith('/object/'))return e.PROBE.getByName('probe').fetch(r);if(new URL(r.url).pathname==='/drain')await r.arrayBuffer();return Response.json({error:'disabled'},{status:503});}}`,
});
const results: any[] = [];
try {
  await mf.ready;
  for (const path of ["/early", "/drain", "/object/early", "/object/drain"])
    for (const close of [true, false]) {
      let resets = 0,
        other = 0,
        ok = 0;
      for (let i = 0; i < 150; i++) {
        try {
          const r = await tracedFetch(mf, "https://local" + path, {
            method: "POST",
            headers: close ? { Connection: "close" } : {},
            body: JSON.stringify({ op: "fixture", n: i }),
          });
          const body = await r.json();
          if (r.status !== 503 || (body as any).error !== "disabled")
            throw Error("bad_response");
          ok++;
        } catch (error: any) {
          if ((error.cause?.code ?? error.code) === "ECONNRESET") resets++;
          else {
            other++;
            console.error(error);
          }
        }
      }
      results.push({ path, close, ok, resets, other });
    }
} finally {
  await mf.dispose();
}
writeFileSync(
  resolve(output, "reset-object-probe.json"),
  JSON.stringify({ pid: process.pid, node: process.version, results }, null, 2),
);
console.log(JSON.stringify(results, null, 2));
