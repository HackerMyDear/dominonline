import test from "node:test";
import assert from "node:assert/strict";
import { DatabaseSync } from "node:sqlite";
import {
  forwardFinalizations,
  forwardingEnabled,
} from "../src/results/ResultForwarder";

// The Durable Object SQL surface over an in-memory SQLite database.
function storage() {
  const db = new DatabaseSync(":memory:");
  db.exec(
    "CREATE TABLE finalizations(id TEXT PRIMARY KEY, payload TEXT NOT NULL)",
  );
  return {
    db,
    sql: {
      exec(query: string, ...bindings: unknown[]) {
        const statement = db.prepare(query);
        const rows = /^\s*SELECT/i.test(query)
          ? statement.all(...(bindings as never[]))
          : (statement.run(...(bindings as never[])), []);
        return { toArray: () => rows as unknown[] };
      },
    },
  };
}
const env = {
  SUPABASE_URL: "https://example.supabase.co",
  SUPABASE_SERVICE_ROLE_KEY: "eyJservice-secret",
  RESULT_FORWARDING: "on",
};
const payload = (id: string) =>
  JSON.stringify({ matchId: id, finalizationId: `${id}:final:v1`, winner: 0 });

test("forwarding stays off without the switch or the service key", async () => {
  assert.equal(
    forwardingEnabled({ ...env, RESULT_FORWARDING: undefined }),
    false,
  );
  assert.equal(
    forwardingEnabled({ ...env, SUPABASE_SERVICE_ROLE_KEY: "" }),
    false,
  );
  const { sql } = storage();
  let calls = 0;
  const sent = await forwardFinalizations(
    sql,
    { SUPABASE_URL: env.SUPABASE_URL },
    async () => {
      calls++;
      return new Response("{}");
    },
  );
  assert.deepEqual(sent, { sent: 0, pending: 0 });
  assert.equal(calls, 0);
});

test("each finalization is sent once with the service key and the stored payload", async () => {
  const { db, sql } = storage();
  db.prepare("INSERT INTO finalizations VALUES(?,?)").run(
    "a:final:v1",
    payload("a"),
  );
  db.prepare("INSERT INTO finalizations VALUES(?,?)").run(
    "b:final:v1",
    payload("b"),
  );
  const requests: { url: string; init: RequestInit }[] = [];
  const fetchImpl = (async (url: URL | string, init?: RequestInit) => {
    requests.push({ url: String(url), init: init! });
    return new Response(JSON.stringify({ recorded: true }));
  }) as typeof fetch;
  assert.deepEqual(await forwardFinalizations(sql, env, fetchImpl), {
    sent: 2,
    pending: 0,
  });
  assert.equal(requests.length, 2);
  assert.equal(
    requests[0].url,
    "https://example.supabase.co/rest/v1/rpc/record_online_match_result",
  );
  const headers = requests[0].init.headers as Record<string, string>;
  assert.equal(headers.authorization, "Bearer eyJservice-secret");
  assert.equal(headers.apikey, "eyJservice-secret");
  assert.equal(headers["content-type"], "application/json");
  assert.equal(JSON.parse(String(requests[0].init.body)).p_result.matchId, "a");
  assert.deepEqual(await forwardFinalizations(sql, env, fetchImpl), {
    sent: 0,
    pending: 0,
  });
  assert.equal(requests.length, 2);
});

test("an sb_secret service key is sent only as apikey, never as a Bearer token", async () => {
  const { db, sql } = storage();
  db.prepare("INSERT INTO finalizations VALUES(?,?)").run(
    "a:final:v1",
    payload("a"),
  );
  const requests: RequestInit[] = [];
  const fetchImpl = (async (_url: URL | string, init?: RequestInit) => {
    requests.push(init!);
    return new Response(JSON.stringify({ recorded: true }));
  }) as typeof fetch;
  assert.deepEqual(
    await forwardFinalizations(
      sql,
      { ...env, SUPABASE_SERVICE_ROLE_KEY: "sb_secret_abc" },
      fetchImpl,
    ),
    { sent: 1, pending: 0 },
  );
  assert.deepEqual(requests[0].headers, {
    apikey: "sb_secret_abc",
    "content-type": "application/json",
  });
});

test("a rejected or failed send is retried later and stops the batch", async () => {
  const { db, sql } = storage();
  db.prepare("INSERT INTO finalizations VALUES(?,?)").run(
    "a:final:v1",
    payload("a"),
  );
  db.prepare("INSERT INTO finalizations VALUES(?,?)").run(
    "b:final:v1",
    payload("b"),
  );
  let calls = 0;
  const failing = (async () => {
    calls++;
    return new Response("nope", { status: 500 });
  }) as typeof fetch;
  assert.deepEqual(await forwardFinalizations(sql, env, failing), {
    sent: 0,
    pending: 2,
  });
  assert.equal(calls, 1);
  const offline = (async () => {
    throw new Error("offline");
  }) as typeof fetch;
  assert.deepEqual(await forwardFinalizations(sql, env, offline), {
    sent: 0,
    pending: 2,
  });
  const unconfirmed = (async () =>
    new Response(JSON.stringify({ error: "x" }))) as typeof fetch;
  assert.deepEqual(await forwardFinalizations(sql, env, unconfirmed), {
    sent: 0,
    pending: 2,
  });
  const duplicate = (async () =>
    new Response(JSON.stringify({ duplicate: true }))) as typeof fetch;
  assert.deepEqual(await forwardFinalizations(sql, env, duplicate), {
    sent: 2,
    pending: 0,
  });
});

test("reports pending results after a failed send and after forwarding is disabled", async () => {
  const { db, sql } = storage();
  db.prepare("INSERT INTO finalizations VALUES(?,?)").run("a", payload("a"));
  assert.deepEqual(
    await forwardFinalizations(
      sql,
      env,
      async () => new Response("", { status: 503 }),
    ),
    { sent: 0, pending: 1 },
  );
  assert.deepEqual(
    await forwardFinalizations(sql, { ...env, RESULT_FORWARDING: "off" }),
    { sent: 0, pending: 1 },
  );
  assert.deepEqual(
    await forwardFinalizations(sql, env, async () =>
      Response.json({ recorded: true }),
    ),
    { sent: 1, pending: 0 },
  );
});

test("pending includes rows beyond the four-result batch", async () => {
  const { db, sql } = storage();
  for (const id of ["a", "b", "c", "d", "e"])
    db.prepare("INSERT INTO finalizations VALUES(?,?)").run(id, payload(id));
  const accepted = async () => Response.json({ recorded: true });
  assert.deepEqual(await forwardFinalizations(sql, env, accepted), {
    sent: 4,
    pending: 1,
  });
  assert.deepEqual(await forwardFinalizations(sql, env, accepted), {
    sent: 1,
    pending: 0,
  });
});

test("a stalled upstream is aborted after five seconds and remains pending", async (t) => {
  const { db, sql } = storage();
  db.prepare("INSERT INTO finalizations VALUES(?,?)").run("a", payload("a"));
  t.mock.timers.enable({ apis: ["setTimeout"] });
  let signal: AbortSignal | null | undefined;
  const result = forwardFinalizations(sql, env, async (_url, init) => {
    signal = init?.signal;
    return new Promise<Response>((_resolve, reject) => {
      signal?.addEventListener("abort", () => reject(signal!.reason), {
        once: true,
      });
    });
  });
  assert.ok(signal, "upstream calls require a bounded deadline");
  t.mock.timers.tick(5000);
  assert.deepEqual(await result, { sent: 0, pending: 1 });
});
test("a legacy unknown-player rejection is retired without blocking the next result", async () => {
  const { db, sql } = storage();
  db.prepare("INSERT INTO finalizations VALUES(?,?)").run("a", payload("a"));
  db.prepare("INSERT INTO finalizations VALUES(?,?)").run("b", payload("b"));
  let calls = 0;
  const send = async () => ++calls === 1
    ? Response.json({ error: "result_unknown_player" })
    : Response.json({ recorded: true });
  assert.deepEqual(await forwardFinalizations(sql, env, send), { sent: 1, pending: 0 });
  assert.deepEqual(await forwardFinalizations(sql, env, send), { sent: 0, pending: 0 });
  assert.equal(calls, 2);
});
