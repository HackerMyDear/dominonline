import type { Match } from "./MatchEngine";
import { serviceHeaders } from "../supabase/ServiceHeaders";

type SocialEnv = { SUPABASE_URL?: string; SUPABASE_SERVICE_ROLE_KEY?: string };
export function socialRosterActive(m: Match, now = Date.now()): boolean {
  return !m.botSeats?.length && m.expiresAt > now && ["playing", "round_completed", "extension_vote"].includes(m.status) &&
    m.players.length === 4 && m.players.every(p => Number.isInteger(p.seat) && p.seat! >= 0 && p.seat! < 4) &&
    new Set(m.players.map(p => p.seat)).size === 4;
}
export function socialMatchId(id: string): string {
  return id.replace(/^([0-9a-f]{8})([0-9a-f]{4})([0-9a-f]{4})([0-9a-f]{4})([0-9a-f]{12})$/i, "$1-$2-$3-$4-$5").toLowerCase();
}
/** Narrow service-only membership bridge. No player-provided roster is accepted.
 * Failure disables paid gifts and never prevents a gameplay action or reaction. */
export async function syncSocialRoster(env: SocialEnv, m: Match, fetchImpl: typeof fetch = fetch): Promise<boolean> {
  // The gift service requires four real account IDs for a paid roster.
  if (m.botSeats?.length || !env.SUPABASE_URL || !env.SUPABASE_SERVICE_ROLE_KEY) return false;
  const active = socialRosterActive(m);
  const matchId = socialMatchId(m.id);
  const abort = new AbortController();
  const timeout = setTimeout(() => abort.abort(), 3000);
  try {
    const endpoint = new URL("/rest/v1/rpc/sync_social_match_roster", env.SUPABASE_URL);
    if (endpoint.protocol !== "https:") return false;
    const response = await fetchImpl(endpoint, {
      method: "POST", signal: abort.signal,
      headers: serviceHeaders(env.SUPABASE_SERVICE_ROLE_KEY),
      body: JSON.stringify({ match_id: matchId, active,
        roster: active ? m.players.map(p => ({ userId: p.userId, seat: p.seat })) : [] }),
    });
    if (!response.ok) return false;
    const confirmation = await response.json() as { match_id?: string; active?: boolean; expires_at?: string };
    return active && confirmation.active === true && confirmation.match_id === matchId &&
      typeof confirmation.expires_at === "string" && Date.parse(confirmation.expires_at) >= Date.now() + 60000;
  } catch {
    return false;
  } finally {
    clearTimeout(timeout);
  }
}
