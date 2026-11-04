// Trusted outbox consumer: sends each completed match from the Durable Object's
// finalizations table to Supabase exactly once, where it records rewards and
// rating. Off unless RESULT_FORWARDING is "on" and the service key secret is set,
// so a deployment without the secret behaves exactly as before.

export type ForwardEnv = {
  SUPABASE_URL?: string;
  SUPABASE_SERVICE_ROLE_KEY?: string;
  RESULT_FORWARDING?: string;
};

type Sql = {
  exec(query: string, ...bindings: unknown[]): { toArray(): unknown[] };
};

export function forwardingEnabled(env: ForwardEnv): boolean {
  return (
    env.RESULT_FORWARDING === "on" &&
    !!env.SUPABASE_URL &&
    !!env.SUPABASE_SERVICE_ROLE_KEY
  );
}

/** Forwards unsent finalizations; returns how many Supabase accepted. A failure stops the batch and is retried on the next call. */
export async function forwardFinalizations(
  sql: Sql,
  env: ForwardEnv,
  fetchImpl: typeof fetch = fetch,
): Promise<number> {
  if (!forwardingEnabled(env)) return 0;
  sql.exec(
    "CREATE TABLE IF NOT EXISTS forwarded_finalizations(id TEXT PRIMARY KEY, forwarded_at INTEGER NOT NULL)",
  );
  const rows = sql
    .exec(
      "SELECT f.id AS id, f.payload AS payload FROM finalizations f LEFT JOIN forwarded_finalizations s ON s.id=f.id WHERE s.id IS NULL LIMIT 4",
    )
    .toArray() as { id: string; payload: string }[];
  const key = env.SUPABASE_SERVICE_ROLE_KEY!;
  const endpoint = new URL("/rest/v1/rpc/record_online_match_result", env.SUPABASE_URL);
  let sent = 0;
  for (const row of rows) {
    let response: Response;
    try {
      response = await fetchImpl(endpoint, {
        method: "POST",
        headers: {
          apikey: key,
          authorization: `Bearer ${key}`,
          "content-type": "application/json",
        },
        body: JSON.stringify({ p_result: JSON.parse(row.payload) }),
      });
    } catch {
      break;
    }
    if (!response.ok) break;
    const body = (await response.json().catch(() => null)) as {
      recorded?: boolean;
      duplicate?: boolean;
    } | null;
    if (!body || !(body.recorded || body.duplicate)) break;
    sql.exec(
      "INSERT OR IGNORE INTO forwarded_finalizations(id, forwarded_at) VALUES(?,?)",
      row.id,
      Date.now(),
    );
    sent++;
  }
  return sent;
}
