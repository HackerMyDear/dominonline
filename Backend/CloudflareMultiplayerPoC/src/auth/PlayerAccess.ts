import { serviceRpc } from "../supabase/ServiceRpc";

export const PLAYER_ACCESS_TTL = 60_000;
type Verdict = { banned: boolean; banned_until: string | null; anonymous: boolean; exists: boolean };
type Env = { SUPABASE_URL?: string; SUPABASE_SERVICE_ROLE_KEY?: string };
const cache = new Map<string, { verdict: Verdict; expires: number }>();

export async function playerAccess(
  env: Env, user: string, now = Date.now(), fetchImpl: typeof fetch = fetch,
): Promise<Verdict | null> {
  if (!env.SUPABASE_URL || !env.SUPABASE_SERVICE_ROLE_KEY) return null;
  const key = env.SUPABASE_URL + ":" + user;
  const cached = cache.get(key);
  if (cached && cached.expires > now) return cached.verdict;
  try {
    const response = await serviceRpc(env, "get_player_access", { p_user: user }, fetchImpl);
    const verdict = await response.json() as Verdict | null;
    if (typeof verdict?.banned !== "boolean" || typeof verdict.anonymous !== "boolean" ||
        typeof verdict.exists !== "boolean" ||
        (verdict.banned_until !== null && typeof verdict.banned_until !== "string"))
      throw Error("invalid_player_access");
    if (cache.size >= 2048) cache.delete(cache.keys().next().value!);
    const until = verdict.banned_until ? Date.parse(verdict.banned_until) : NaN;
    cache.set(key, { verdict, expires: verdict.banned && until > now ? Math.min(until, now + PLAYER_ACCESS_TTL) : now + PLAYER_ACCESS_TTL });
    return verdict;
  } catch {
    console.warn("DOMINO_PLAYER_ACCESS_UNAVAILABLE");
    return null;
  }
}
