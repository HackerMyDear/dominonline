// Trusted outbox consumer: sends each completed match from the Durable Object's
// finalizations table to Supabase exactly once, where it records rewards and
// rating. Off unless RESULT_FORWARDING is "on" and the service key secret is set,
// while disabled, unsent records remain pending and are not sent.

import { serviceHeaders } from "../supabase/ServiceHeaders";

export type ForwardEnv = {
  SUPABASE_URL?: string;
  SUPABASE_SERVICE_ROLE_KEY?: string;
  RESULT_FORWARDING?: string;
};

type Sql = {
  exec(query: string, ...bindings: unknown[]): { toArray(): unknown[] };
};

export function pendingFinalizations(
  sql: Sql,
): { id: string; payload: string }[] {
  sql.exec(
    "CREATE TABLE IF NOT EXISTS forwarded_finalizations(id TEXT PRIMARY KEY, forwarded_at INTEGER NOT NULL)",
  );
  return sql
    .exec(
      "SELECT f.id, f.payload FROM finalizations f LEFT JOIN forwarded_finalizations s ON s.id=f.id WHERE s.id IS NULL",
    )
    .toArray() as { id: string; payload: string }[];
}

export function forwardingEnabled(env: ForwardEnv): boolean {
  return (
    env.RESULT_FORWARDING === "on" &&
    !!env.SUPABASE_URL &&
    !!env.SUPABASE_SERVICE_ROLE_KEY
  );
}

/** Forwards a batch and reports accepted and remaining records. A failure stops the batch. */
export async function forwardFinalizations(
  sql: Sql,
  env: ForwardEnv,
  fetchImpl: typeof fetch = fetch,
): Promise<{ sent: number; pending: number }> {
  const rows = pendingFinalizations(sql);
  if (!forwardingEnabled(env)) return { sent: 0, pending: rows.length };
  const key = env.SUPABASE_SERVICE_ROLE_KEY!;
  const endpoint = new URL(
    "/rest/v1/rpc/record_online_match_result",
    env.SUPABASE_URL,
  );
  let sent = 0;
  for (const row of rows.slice(0, 4)) {
    const abort = new AbortController();
    const timeout = setTimeout(() => abort.abort(), 5000);
    try {
      const response = await fetchImpl(endpoint, {
        method: "POST",
        signal: abort.signal,
        headers: serviceHeaders(key),
        body: JSON.stringify({ p_result: JSON.parse(row.payload) }),
      });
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
    } catch {
      break;
    } finally {
      clearTimeout(timeout);
    }
  }
  return { sent, pending: pendingFinalizations(sql).length };
}
