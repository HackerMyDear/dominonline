export type PilotEnv = {
  PILOT_ENABLED?: string;
  PILOT_ALLOWLIST?: string;
  PILOT_IP_HASH_KEY?: string;
  PILOT_MAX_ACTIVE_MATCHES?: string;
  // Literal "true" admits every signed-in account; the allowlist is then ignored.
  PILOT_OPEN_ACCESS?: string;
  PILOT_GUARD: DurableObjectNamespace;
};
export const UUID =
  /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/;
export const MATCH_TTL = 2 * 3600000;
export const INACTIVITY_TTL = 3 * 60000;
export const MAX_RECEIPTS = 4096;
export const MAX_ACTIVE_MATCHES = 50;
// Alarm metadata is the only durable write permitted while paused. A parked
// alarm survives eviction without a new SQL/KV record or a polling loop.
export const PAUSED_ALARM = Date.UTC(2100, 0, 1);
export function pilotActive(env: PilotEnv): boolean {
  try {
    policy(env);
    return true;
  } catch {
    return false;
  }
}
export async function parkAlarm(storage: DurableObjectStorage) {
  if ((await storage.getAlarm()) !== PAUSED_ALARM)
    await storage.setAlarm(PAUSED_ALARM);
}
export function policy(env: PilotEnv) {
  if (env.PILOT_ENABLED !== "true") throw Error("pilot_disabled");
  if (
    (env.PILOT_IP_HASH_KEY?.length ?? 0) < 32 ||
    env.PILOT_IP_HASH_KEY?.startsWith("REPLACE_")
  )
    throw Error("pilot_config_invalid");
  let users: unknown;
  try {
    users = JSON.parse(env.PILOT_ALLOWLIST ?? "[]");
  } catch {
    throw Error("pilot_config_invalid");
  }
  const maxMatches = Number(env.PILOT_MAX_ACTIVE_MATCHES ?? "1");
  if (
    !Array.isArray(users) ||
    users.length > 4 ||
    users.some((u) => typeof u !== "string" || !UUID.test(u)) ||
    new Set(users).size !== users.length ||
    !(Number.isInteger(maxMatches) && maxMatches >= 1 && maxMatches <= MAX_ACTIVE_MATCHES)
  )
    throw Error("pilot_config_invalid");
  return {
    users: users as string[],
    maxMatches,
    open: env.PILOT_OPEN_ACCESS === "true",
  };
}
export function authorize(env: PilotEnv, user: string) {
  const config = policy(env);
  if (!config.open && !config.users.includes(user))
    throw Error("pilot_forbidden");
}
export function permitted(env: PilotEnv, user: string) {
  try {
    authorize(env, user);
    return true;
  } catch {
    return false;
  }
}
export class PilotError extends Error {
  constructor(
    public code: string,
    public status: number,
    public retryAfter = 0,
  ) {
    super(code);
  }
}
export async function guard(
  env: PilotEnv,
  input: Record<string, unknown>,
): Promise<any> {
  policy(env);
  try {
    const r = await env.PILOT_GUARD.getByName("pilot-v1").fetch(
      "https://guard/control",
      {
        method: "POST",
        body: JSON.stringify(input),
      },
    );
    const body = (await r.json()) as any;
    if (!r.ok)
      throw new PilotError(
        body.error ?? "pilot_unavailable",
        r.status,
        body.retryAfter ?? 0,
      );
    return body;
  } catch (e) {
    if (e instanceof PilotError) throw e;
    throw new PilotError("pilot_unavailable", 503);
  }
}
export async function ipBucket(request: Request, env: PilotEnv) {
  // CF-Connecting-IP is set by Cloudflare ingress; no X-Forwarded-For fallback.
  const ip = request.headers.get("CF-Connecting-IP");
  if (!ip || ip.length > 64)
    throw new PilotError("ingress_identity_required", 403);
  const key = await crypto.subtle.importKey(
    "raw",
    new TextEncoder().encode(env.PILOT_IP_HASH_KEY!),
    { name: "HMAC", hash: "SHA-256" },
    false,
    ["sign"],
  );
  const hash = new Uint8Array(
    await crypto.subtle.sign("HMAC", key, new TextEncoder().encode(ip)),
  );
  // Fixed cardinality: attacks cannot allocate an unbounded row per IP.
  return hash[0] % 64;
}
