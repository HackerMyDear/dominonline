import test from "node:test";
import assert from "node:assert/strict";
import { createServer } from "node:http";
import { once } from "node:events";
import { Agent, fetch } from "undici";
import { lifecycle } from "./lifecycle-trace";

test("MASTER6 actual peer TCP reset is propagated and a later request uses a healthy socket", async () => {
  const server = createServer((request, response) => {
    if (request.url === "/reset") {
      lifecycle("controlled_peer_reset");
      request.socket.resetAndDestroy();
    } else response.end("healthy");
  });
  server.listen(0, "127.0.0.1");
  await once(server, "listening");
  const address = server.address();
  assert.ok(address && typeof address !== "string");
  const base = `http://127.0.0.1:${address.port}`,
    dispatcher = new Agent({ connections: 1 });
  try {
    await assert.rejects(
      fetch(base + "/reset", { dispatcher }),
      (error: any) => {
        lifecycle("controlled_client_error", {
          peer: base,
          code: error.cause?.code,
        });
        return error.cause?.code === "ECONNRESET";
      },
    );
    const response = await fetch(base + "/healthy", { dispatcher });
    assert.equal(response.status, 200);
    assert.equal(await response.text(), "healthy");
  } finally {
    await dispatcher.close();
    await new Promise<void>((r) => server.close(() => r()));
  }
});

test("MASTER6 orderly teardown drains the body before socket ownership is released", async () => {
  const server = createServer((_request, response) => {
    response.writeHead(200, { "content-type": "text/plain" });
    response.write("first-");
    setTimeout(() => response.end("last"), 20);
  });
  server.listen(0, "127.0.0.1");
  await once(server, "listening");
  const address = server.address();
  assert.ok(address && typeof address !== "string");
  const dispatcher = new Agent({ connections: 1 });
  try {
    const response = await fetch(`http://127.0.0.1:${address.port}`, {
      dispatcher,
    });
    assert.equal(await response.text(), "first-last");
    lifecycle("controlled_body_drained");
  } finally {
    await dispatcher.close();
    await new Promise<void>((r) => server.close(() => r()));
    lifecycle("controlled_orderly_shutdown_complete");
  }
});
