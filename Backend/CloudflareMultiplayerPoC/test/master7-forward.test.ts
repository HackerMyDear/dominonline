import test from "node:test";
import assert from "node:assert/strict";
import { Miniflare } from "miniflare";
import { build } from "esbuild";
import { fileURLToPath } from "node:url";
import { lifecycle } from "./lifecycle-trace";

test("MASTER7 buffered local ingress completes 300 real workerd/DO early rejections with exact bodies", async () => {
  const script = (
    await build({
      stdin: {
        contents: `
    import {DurableObject} from 'cloudflare:workers';
    import {bufferedForward} from './buffered-forward';
    export class RejectingObject extends DurableObject {
      fetch(){return Response.json({error:'pilot_disabled'},{status:503});}
    }
    export default {fetch(r,e){return bufferedForward(r,e.REJECT.getByName('local'));}};
  `,
        resolveDir: fileURLToPath(new URL("./", import.meta.url)),
        sourcefile: "master7-buffered-worker.ts",
      },
      bundle: true,
      format: "esm",
      platform: "browser",
      external: ["cloudflare:workers"],
      write: false,
    })
  ).outputFiles[0].text;
  const mf = new Miniflare({
    modules: true,
    script,
    host: "127.0.0.1",
    compatibilityDate: "2026-07-30",
    durableObjects: {
      REJECT: { className: "RejectingObject", useSQLite: true },
    },
  });
  try {
    await mf.ready;
    for (let i = 0; i < 300; i++) {
      const r = await mf.dispatchFetch("https://local/create", {
        method: "POST",
        headers: i % 2 ? { Connection: "close" } : {},
        body: JSON.stringify({ fixture: i }),
      });
      assert.equal(r.status, 503);
      assert.deepEqual(await r.json(), { error: "pilot_disabled" });
    }
    lifecycle("master7_buffered_300_complete");
  } finally {
    await mf.dispose();
  }
});
