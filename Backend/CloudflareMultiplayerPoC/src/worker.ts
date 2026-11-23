import { playerAccess } from "./auth/PlayerAccess";
import type { ForwardEnv } from "./results/ResultForwarder";
import { handleAdMobSsv, type AdsEnv } from "./ads/AdMobSsv";
import { handleVenueContent, type VenueEnv } from "./venues/VenueContent";
import {
  verifyToken,
  bearer,
  type AuthEnv,
} from "./auth/SupabaseTokenVerifier";
import {
  readLimited,
  parseEnvelope,
  validateCreateRequest,
} from "./protocol/validation";
import { tablePropsHeader } from "./match/TableProps";
import { tournamentScheduler, tournamentObjectName, type TournamentEnv } from "./tournaments/TournamentHost";
import {
  authorize,
  guard,
  ipBucket,
  policy,
  PilotError,
  type PilotEnv,
} from "./pilot/policy";
import { sendPushBatch, type PushEnv } from "./push/PushSender";
import { quickPlayRequest, type QuickPlayEnv } from "./quickplay/QuickPlayQueue";
export { QuickPlayQueue } from "./quickplay/QuickPlayQueue";
export { MatchDurableObject } from "./match/MatchDurableObject";
export { PilotGuard } from "./pilot/PilotGuard";
export interface Env
  extends AuthEnv,
    PilotEnv,
    Omit<ForwardEnv, "SUPABASE_URL">,
    Omit<AdsEnv, "SUPABASE_URL">,
    Omit<TournamentEnv, "SUPABASE_URL">,
    VenueEnv, QuickPlayEnv, Omit<PushEnv, "SUPABASE_URL"> {
  MATCHES: DurableObjectNamespace;
  ROOM_LIST_LIMIT?: string;
  FRIENDS_VS_BOTS?: string;
}
const json = (x: unknown, status = 200, retry = 0) =>
  new Response(JSON.stringify(x), {
    status,
    headers: {
      "content-type": "application/json",
      "cache-control": "no-store",
      ...(retry ? { "retry-after": String(retry) } : {}),
    },
  });
export default {
  scheduled(_event: ScheduledController, env: Env, ctx: ExecutionContext) {
    ctx.waitUntil(tournamentScheduler(env).catch(() => { console.error("TOURNAMENT_SCHEDULER_FAILED"); }));
    if (env.PUSH_SENDING === "on")
      ctx.waitUntil(sendPushBatch(env).catch(() => { console.error("PUSH_SENDER_FAILED"); }));
  },
  async fetch(request: Request, env: Env): Promise<Response> {
    const url = new URL(request.url),
      parts = url.pathname.split("/").filter(Boolean);
    // Reject cleartext before reading credentials, contacting auth/DOs or
    // allocating room state. Never redirect an authenticated HTTP request.
    if (url.protocol !== "https:")
      return json({ error: "https_required" }, 403);
    if (url.pathname === "/health" && request.method === "GET") {
      const cf = (request as Request & { cf?: { country?: string; colo?: string } }).cf;
      const country = typeof cf?.country === "string" ? cf.country.toUpperCase() : "";
      const colo = typeof cf?.colo === "string" ? cf.colo.toUpperCase() : "";
      const brand = country === "AZ" || colo === "GYD" ? "az" : "global";
      return json({ ok: true, protocol: 1, brand, country, colo });
    }
    // Google's signed rewarded-ad callback carries its proof in the query string.
    if (url.pathname === "/ads/admob-ssv") return handleAdMobSsv(request, env);
    // Optional venue paks: public, read-only, served from R2 (VENUE_R2_PLAN.md).
    if (parts[0] === "venues") return handleVenueContent(request, env);
    if (url.pathname === "/friends-vs-bots" && request.method === "GET")
      return env.FRIENDS_VS_BOTS === "on" ? json({ enabled: true }) : json({ error: "not_found" }, 404);
    if (url.pathname === "/quickplay" && request.method === "GET")
      return env.QUICKPLAY === "on" ? json({ enabled: true }) : json({ error: "not_found" }, 404);
    const tournament = parts[0] === "tournament-sessions";
    const quickPlay = parts[0] === "quickplay" && env.QUICKPLAY === "on";
    const quickPlayReceivedAt = quickPlay ? Date.now() : 0;
    if (parts[0] !== "matches" && !tournament && !quickPlay) return json({ error: "not_found" }, 404);
    try {
      policy(env);
      if (url.search && !(quickPlay && url.pathname === "/quickplay/status" &&
          request.method === "GET" && [...url.searchParams.keys()].length === 1 && url.searchParams.has("ticket")))
        return json({ error: "query_credentials_forbidden" }, 400);
      const bucket = await ipBucket(request, env);
      await guard(env, { op: "preauth", bucket });
      let auth;
      try {
        auth = await verifyToken(bearer(request), env);
      } catch (e) {
        const code = e instanceof Error ? e.message : "invalid_token";
        if (!["auth_unavailable", "invalid_auth_config"].includes(code))
          await guard(env, { op: "auth_failure", bucket });
        throw new Error(
          ["auth_unavailable", "invalid_auth_config"].includes(code)
            ? code
            : code === "unauthenticated"
              ? code
              : "invalid_token",
        );
      }
      authorize(env, auth.userId);
      await guard(env, { op: "http", user: auth.userId });
      const admission = tournament ||
        (quickPlay && url.pathname === "/quickplay/join" && request.method === "POST") ||
        (parts[0] === "matches" && (request.method === "POST" || parts[2] === "ws"));
      const access = admission ? await playerAccess(env, auth.userId) : null;
      if (access?.banned) return json({ error: "player_banned" }, 403);
      const anonymous = auth.anonymous === true || access?.anonymous === true;
      if (anonymous && (tournament || quickPlay || (parts.length === 1 && request.method === "GET"))) return json({ error: "guest_friend_room_only" }, 403);
      if (quickPlay) return await quickPlayRequest(request, env, auth, quickPlayReceivedAt);
      if (!tournament && request.method === "GET" && parts.length === 1) {
        const listing = await guard(env, { op: "list", user: auth.userId });
        const rooms = [];
        const configuredLimit = Number(env.ROOM_LIST_LIMIT);
        // Released clients reject a room list longer than two rows
        // (Source/Dominonline/DominoOnlineTransport.cpp:24).
        const roomLimit = Number.isSafeInteger(configuredLimit) && configuredLimit > 0
          ? configuredLimit : 2;
        for (const id of listing.matches as string[]) {
          const preview = await env.MATCHES.getByName(id).fetch("https://internal/lobby-preview", {
            headers: { "x-user": auth.userId, "x-match": id, "x-exp": String(auth.expiresAt) }
          });
          if (!preview.ok) throw new PilotError("pilot_unavailable", 503);
          const lobby = await preview.json() as { joinable: boolean; players: number; resume: boolean };
          if (lobby.joinable) rooms.push({ matchId: id, players: lobby.players, capacity: 4, resume: lobby.resume });
          if (rooms.length >= roomLimit) break;
        }
        return json({ v: 1, type: "rooms", rooms });
      }
      if (!tournament && request.method === "POST" && parts.length === 1) {
        const mode = await validateCreateRequest(request);
        if (mode && env.FRIENDS_VS_BOTS !== "on") return json({ error: "not_found" }, 404);
        if (anonymous && !mode) return json({ error: "guest_friend_room_only" }, 403);
        const id = crypto.randomUUID().replaceAll("-", "");
        await guard(env, { op: "reserve", user: auth.userId, matchId: id });
        const r = await env.MATCHES.getByName(id).fetch(
          "https://internal/create",
          {
            method: "POST",
            headers: {
              ...(mode ? { "x-room-mode": mode } : {}),
              "x-user": auth.userId,
              "x-match": id,
              "x-exp": String(auth.expiresAt),
              "x-display-name": encodeURIComponent(auth.displayName??""),
            },
          },
        );
        if (r.status !== 200)
          await guard(env, { op: "cancel", user: auth.userId, matchId: id });
        return r;
      }
      if (parts.length !== 3 || !(tournament
        ? /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/.test(parts[1])
        : /^[0-9a-f]{32}$/.test(parts[1])))
        return json({ error: "not_found" }, 404);
      const id = tournament ? tournamentObjectName(parts[1]) : parts[1],
        endpoint = parts[2],
        headers: Record<string, string> = {
          "x-user": auth.userId,
          "x-match": id,
          "x-exp": String(auth.expiresAt),
          "x-display-name": encodeURIComponent(auth.displayName??""),
        };
      if (anonymous) headers["x-player-anonymous"] = "1";
      if (request.headers.get("x-domino-expected-mode") === "friends_vs_bots")
        headers["x-domino-expected-mode"] = "friends_vs_bots";
      if (request.headers.get("x-domino-room-modes") === "1") headers["x-domino-room-modes"] = "1";
      if (tournament) headers["x-tournament-session"] = parts[1];
      if (request.headers.get(tablePropsHeader) === "1") headers[tablePropsHeader] = "1";
      let body: string | undefined;
      if (["action", "join"].includes(endpoint) && request.method === "POST") {
        body = await readLimited(request);
        let data: unknown;
        try {
          data = JSON.parse(body);
        } catch {
          throw Error("malformed_message");
        }
        if (tournament && endpoint === "join") {
          if (!data || typeof data !== "object" || Array.isArray(data)) throw Error("malformed_message");
          await guard(env, { op: "join", user: auth.userId });
        } else {
          const envelope = parseEnvelope(data);
          if (endpoint === "join" && envelope.action.type !== "join_match")
            throw Error("malformed_message");
          if (envelope.action.type === "join_match")
            await guard(env, { op: "join", user: auth.userId });
        }
      }
      if (endpoint === "ticket" && request.method === "POST")
        await guard(env, { op: "ticket", user: auth.userId });
      if (
        endpoint === "ws" &&
        request.method === "GET" &&
        request.headers.get("Upgrade") === "websocket"
      )
        await guard(env, { op: "upgrade", user: auth.userId });
      // Tournament objects are allocated from a service-only SQL roster. They
      // aren't public rooms in PilotGuard; the DO enforces membership/admission.
      if (!tournament) await guard(env, {
        op: "access",
        user: auth.userId,
        matchId: id,
        touch: request.method === "POST" || endpoint === "ws",
      });
      if (
        endpoint === "ws" &&
        request.method === "GET" &&
        request.headers.get("Upgrade") === "websocket"
      ) {
        const ticket = request.headers.get("X-WebSocket-Ticket");
        if (!ticket || !/^[0-9a-f]{64}$/.test(ticket))
          return json({ error: "invalid_ticket" }, 401);
        headers.Upgrade = "websocket";
        headers["x-websocket-ticket"] = ticket;
      } else if (
        !(
          ["snapshot", "result"].includes(endpoint) && request.method === "GET"
        ) &&
        !(request.method === "POST" && ["action", "join", "ticket"].includes(endpoint))
      )
        return json({ error: "not_found" }, 404);
      return await env.MATCHES.getByName(id).fetch(`https://internal/${endpoint}`, {
        method: request.method,
        headers,
        body,
      });
    } catch (e) {
      if (e instanceof PilotError)
        return json({ error: e.code }, e.status, e.retryAfter);
      const code = e instanceof Error ? e.message : "";
      if (code === "pilot_forbidden") return json({ error: code }, 403);
      if (
        [
          "pilot_disabled",
          "pilot_config_invalid",
          "invalid_auth_config",
          "auth_unavailable",
        ].includes(code)
      )
        return json({ error: code }, 503);
      if (code === "message_too_large") return json({ error: code }, 413);
      if (code === "malformed_message") return json({ error: code }, 400);
      if (["unauthenticated", "invalid_token"].includes(code))
        return json({ error: code }, 401);
      return json({ error: "internal_error" }, 500);
    }
  },
} satisfies ExportedHandler<Env>;
