import test from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { tracedFetch } from "./lifecycle-trace";
test("MASTER7 lifecycle diagnostics preserve lazy body ownership and propagate body reset without suppression", async () => {
  const previous = process.env.DOMINONLINE_LIFECYCLE_TRACE;
  const trace = join(
    mkdtempSync(join(tmpdir(), "domino-trace-")),
    "trace.jsonl",
  );
  process.env.DOMINONLINE_LIFECYCLE_TRACE = trace;
  let pulls = 0;
  const body = new ReadableStream(
    {
      pull(controller) {
        pulls++;
        controller.error(
          Object.assign(new Error("read ECONNRESET"), { code: "ECONNRESET" }),
        );
      },
    },
    { highWaterMark: 0 },
  );
  const source = new Response(body, { status: 503 });
  const runtime = {
    ready: Promise.resolve(new URL("http://127.0.0.1:9999")),
    dispatchFetch: async () => source,
  };
  try {
    const response = await tracedFetch(
      runtime as any,
      "https://local/reject",
      {},
    );
    await Promise.resolve();
    assert.equal(pulls, 0, "diagnostics cannot begin an unowned read");
    await assert.rejects(response.text(), { code: "ECONNRESET" });
    assert.equal(pulls, 1);
    const events = readFileSync(trace, "utf8")
      .trim()
      .split("\n")
      .map((x) => JSON.parse(x));
    assert.ok(
      events.some((x) => x.event === "body_error" && x.code === "ECONNRESET"),
    );
  } finally {
    if (previous === undefined) delete process.env.DOMINONLINE_LIFECYCLE_TRACE;
    else process.env.DOMINONLINE_LIFECYCLE_TRACE = previous;
  }
});
